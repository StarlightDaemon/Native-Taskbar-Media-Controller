// Runs in its own process. All providers and the message-only window belong
// to the host EXE, so they remain valid after FreeLibrary unmaps the fixture.
#include <windows.h>
#undef GetCurrentTime
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Media.Control.h>
#include <winrt/Windows.Storage.Streams.h>
#include <winrt/Windows.UI.Core.h>
#include <winrt/Windows.UI.Xaml.Hosting.h>
#include <winrt/Windows.UI.Xaml.Controls.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <atomic>
#include <cstdio>
#include <thread>

using namespace winrt;
using namespace Windows::Foundation;
using namespace Windows::Media::Control;
using namespace Windows::Storage::Streams;
using namespace Windows::UI::Core;

static void Check(bool ok, char const* reason) {
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s\n", reason);
        std::fflush(stderr);
        ExitProcess(1);
    }
}

struct Signal {
    handle event{CreateEventW(nullptr, TRUE, FALSE, nullptr)};
    void set() const { Check(SetEvent(event.get()), "SetEvent"); }
    bool signaled() const { return WaitForSingleObject(event.get(), 0) == WAIT_OBJECT_0; }
    void wait() const { Check(WaitForSingleObject(event.get(), 10000) == WAIT_OBJECT_0, "handshake timeout"); }
};

struct Delay {
    Signal cancel, release, finished;
    template<class Result>
    IAsyncOperation<Result> read() {
        auto token = co_await get_cancellation_token();
        token.callback([this] { cancel.set(); });
        co_await resume_on_signal(release.event.get());
        finished.set();
        co_return nullptr;
    }
};

using MediaHandler = TypedEventHandler<GlobalSystemMediaTransportControlsSession, MediaPropertiesChangedEventArgs>;

struct Session : implements<Session, IGlobalSystemMediaTransportControlsSession> {
    Delay delay, newer;
    Signal revoked;
    MediaHandler subscriber{nullptr}, copied{nullptr};
    bool retainCopy = false;
    std::atomic<unsigned> reads{0};

    auto TryGetMediaPropertiesAsync() {
        return (++reads == 1 ? delay : newer).read<GlobalSystemMediaTransportControlsSessionMediaProperties>();
    }
    event_token MediaPropertiesChanged(MediaHandler const& h) {
        subscriber = h;
        if (retainCopy) copied = h;
        return {1};
    }
    void MediaPropertiesChanged(event_token const&) {
        subscriber = nullptr;
        revoked.set();
    }
    hstring SourceAppUserModelId() { return L"offline"; }
    GlobalSystemMediaTransportControlsSessionTimelineProperties GetTimelineProperties() { return nullptr; }
    GlobalSystemMediaTransportControlsSessionPlaybackInfo GetPlaybackInfo() { return nullptr; }
    // Required interface members outside the exercised media path.
    event_token TimelinePropertiesChanged(auto const&) { return {}; }
    event_token PlaybackInfoChanged(auto const&) { return {}; }
#define UNUSED_CONTROL(method) IAsyncOperation<bool> method(auto const&...) { throw hresult_not_implemented(); }
    UNUSED_CONTROL(TryPlayAsync)
    UNUSED_CONTROL(TryPauseAsync)
    UNUSED_CONTROL(TryStopAsync)
    UNUSED_CONTROL(TryRecordAsync)
    UNUSED_CONTROL(TryFastForwardAsync)
    UNUSED_CONTROL(TryRewindAsync)
    UNUSED_CONTROL(TrySkipNextAsync)
    UNUSED_CONTROL(TrySkipPreviousAsync)
    UNUSED_CONTROL(TryChangeChannelUpAsync)
    UNUSED_CONTROL(TryChangeChannelDownAsync)
    UNUSED_CONTROL(TryTogglePlayPauseAsync)
    UNUSED_CONTROL(TryChangeAutoRepeatModeAsync)
    UNUSED_CONTROL(TryChangePlaybackRateAsync)
    UNUSED_CONTROL(TryChangeShuffleActiveAsync)
    UNUSED_CONTROL(TryChangePlaybackPositionAsync)
#undef UNUSED_CONTROL
};

struct Thumbnail : implements<Thumbnail, IRandomAccessStreamReference> {
    Delay delay;
    auto OpenReadAsync() { return delay.read<IRandomAccessStreamWithContentType>(); }
};

struct Dispatcher : implements<Dispatcher, ICoreDispatcher> {
    bool immediate = true;
    Signal canceled, release, delivered;
    DispatchedHandler queued{nullptr};
    bool HasThreadAccess() { return true; }
    void ProcessEvents(CoreProcessEventsOption) { throw hresult_not_implemented(); }
    IAsyncAction RunIdleAsync(IdleDispatchedHandler const&) { throw hresult_not_implemented(); }
    IAsyncAction RunAsync(CoreDispatcherPriority, DispatchedHandler const& handler) {
        if (immediate) {
            handler();
            co_return;
        }
        queued = handler;
        auto token = co_await get_cancellation_token();
        token.callback([this] { canceled.set(); });
        co_await resume_on_signal(release.event.get());
    }
    void deliver() {
        auto handler = std::exchange(queued, nullptr);
        Check(bool(handler), "queued handler exists");
        handler();
        delivered.set();
    }
};

static LRESULT CALLBACK HostWindow(HWND window, UINT msg, WPARAM w, LPARAM l) {
    if (msg == WM_APP) {
        reinterpret_cast<Dispatcher*>(l)->deliver();
        return 0;
    }
    return DefWindowProcW(window, msg, w, l);
}

enum class Scenario { Media, Artwork, Ui, CopiedEvent };

template<typename F>
static F Export(HMODULE dll, char const* name) {
    auto proc = GetProcAddress(dll, name);
    Check(proc != nullptr, name);
    return reinterpret_cast<F>(proc);
}

static void Run(wchar_t const* path, HWND window, Scenario scenario, DWORD holdMs) {
    HMODULE dll = LoadLibraryW(path);
    Check(dll != nullptr, "load offline fixture");
    auto media = Export<bool(*)(void*,HANDLE)>(dll, "StartMedia");
    auto art = Export<void(*)(void*)>(dll, "StartArt");
    auto post = Export<void(*)(void*,HANDLE)>(dll, "PostUi");
    auto stop = Export<void(*)()>(dll, "StopFixture");
    auto drained = Export<bool(*)()>(dll, "Drained");

    auto session = make_self<Session>();
    auto thumbnail = make_self<Thumbnail>();
    auto dispatcher = make_self<Dispatcher>();
    Signal started, effect, normalEffect, returned;
    auto uiAbi = get_abi(dispatcher.as<ICoreDispatcher>());
    post(uiAbi, normalEffect.event.get());
    Check(normalEffect.signaled(), "normal UI action runs");
    dispatcher->immediate = false;

    if (scenario == Scenario::Media || scenario == Scenario::CopiedEvent) {
        session->retainCopy = scenario == Scenario::CopiedEvent;
        Check(media(get_abi(session.as<IGlobalSystemMediaTransportControlsSession>()), started.event.get()),
              "failed enumeration retained the existing subscription");
        started.wait();
    } else if (scenario == Scenario::Artwork) {
        art(get_abi(thumbnail.as<IRandomAccessStreamReference>()));
    } else {
        post(uiAbi, effect.event.get());
    }

    std::thread controller([&] {
        init_apartment(apartment_type::multi_threaded);
        if (scenario == Scenario::Media || scenario == Scenario::CopiedEvent) {
            session->delay.cancel.wait();
            session->revoked.wait();
            if (scenario == Scenario::CopiedEvent) {
                session->delay.release.set();
                session->delay.finished.wait();
            }
        } else if (scenario == Scenario::Artwork) {
            thumbnail->delay.cancel.wait();
        } else {
            dispatcher->canceled.wait();
        }

        post(uiAbi, effect.event.get()); // raced admission after shutdown
        Check(WaitForSingleObject(returned.event.get(), holdMs) == WAIT_TIMEOUT,
              "unload returned while work was withheld");
        switch (scenario) {
        case Scenario::Media: session->delay.release.set(); break;
        case Scenario::Artwork: thumbnail->delay.release.set(); break;
        case Scenario::Ui:
            dispatcher->release.set();
            Check(PostMessageW(window, WM_APP, 0, reinterpret_cast<LPARAM>(dispatcher.get())), "post delayed UI delivery");
            break;
        case Scenario::CopiedEvent:
            session->copied(nullptr, nullptr);
            session->copied = nullptr;
            break;
        }
        // The mod owns the MTA lifetime needed by delayed provider completions.
        uninit_apartment();
    });

    // Unload on the UI STA itself. It must pump the withheld UI delivery and
    // artwork continuation. The independent GSMTC STA must also keep pumping.
    stop();
    returned.set();
    Check(drained(), "empty registry, released delegates and joined GSMTC thread");
    Check(!effect.signaled(), "late/queued UI work had no effect");
    if (scenario == Scenario::Media || scenario == Scenario::CopiedEvent)
        Check(session->delay.finished.signaled() && session->reads == 1, "media finished with no second read");
    if (scenario == Scenario::Artwork) Check(thumbnail->delay.finished.signaled(), "art provider finished");
    if (scenario == Scenario::Ui) Check(dispatcher->delivered.signaled(), "queued delegate delivered on UI STA");
    Check(FreeLibrary(dll), "free fixture");
    Check(!GetModuleHandleW(L"hot-unload-fixture.dll"), "fixture actually unmapped");
    controller.join();
}

// The dispatcher has entered the handler but has not returned an action to
// register yet. Shutdown must wait for the admission ticket in that window.
static void RunEnteredUi(wchar_t const* path) {
    HMODULE dll = LoadLibraryW(path);
    Check(dll != nullptr, "load running UI fixture");
    auto post = Export<void(*)(void*,HANDLE,HANDLE,HANDLE)>(dll, "PostRunningUi");
    auto drained = Export<bool(*)()>(dll, "Drained");
    Signal entered, release, finished, returned, stopping;
    std::thread ui([&] {
        init_apartment(apartment_type::single_threaded);
        {
            auto dispatcher = make_self<Dispatcher>();
            post(get_abi(dispatcher.as<ICoreDispatcher>()), entered.event.get(),
                 release.event.get(), finished.event.get());
        }
        uninit_apartment();
    });
    entered.wait();
    std::thread controller([&] {
        stopping.wait();
        Check(WaitForSingleObject(returned.event.get(), 100) == WAIT_TIMEOUT,
              "unload returned with a running UI callback");
        release.set();
    });
    Export<void(*)(HANDLE)>(dll, "StopRunningUi")(stopping.event.get());
    returned.set();
    Check(finished.signaled() && drained(), "running UI callback finished before unload returned");
    ui.join();
    controller.join();
    Check(FreeLibrary(dll) && !GetModuleHandleW(L"hot-unload-fixture.dll"), "unmap running UI fixture");
}

// Real desktop XAML, without a visible window or shell injection. Keep the
// widget alive deliberately so its destructor runs after the DLL is unmapped.
static void RunXaml(wchar_t const* path, bool unloadOnWorker) {
    using Windows::UI::Xaml::Controls::Grid;
    HMODULE dll = LoadLibraryW(path);
    Check(dll != nullptr, "load XAML fixture");
    auto attach = Export<HRESULT(*)(void*)>(dll, "AttachOfflineWidget");
    auto post = Export<void(*)(void*,HANDLE)>(dll, "PostUi");
    auto stop = Export<void(*)()>(dll, "StopFixture");
    auto drained = Export<bool(*)()>(dll, "Drained");
    Grid root, sibling;
    root.Children().Append(sibling);
    check_hresult(attach(get_abi(root)));
    Check(root.Children().Size() == 2, "real XAML widget inserted");
    auto replaced = root.Children().GetAt(1);
    root.Children().RemoveAt(1);
    check_hresult(attach(get_abi(root)));
    auto retained = root.Children().GetAt(1);
    Check(retained != replaced, "replacement widget bound");
    Signal effect;
    post(get_abi(root.Dispatcher()), effect.event.get());
    if (unloadOnWorker) {
        Signal done;
        std::thread worker([&] {
            init_apartment(apartment_type::multi_threaded);
            stop();
            done.set();
            uninit_apartment();
        });
        while (!done.signaled()) {
            HANDLE finished = done.event.get();
            if (MsgWaitForMultipleObjectsEx(1, &finished, 100, QS_ALLINPUT, MWMO_INPUTAVAILABLE)
                    == WAIT_OBJECT_0 + 1) {
                MSG msg;
                if (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
                    TranslateMessage(&msg);
                    DispatchMessageW(&msg);
                }
            }
        }
        worker.join();
    } else {
        stop();
        Check(!effect.signaled(), "real queued XAML job canceled on same-STA shutdown");
    }
    Check(root.Children().Size() == 1 && root.Children().GetAt(0) == sibling, "exact owned widget removed");
    Check(drained(), "retained XAML widget has no outstanding mod delegates");
    Check(FreeLibrary(dll) && !GetModuleHandleW(L"hot-unload-fixture.dll"), "unmap XAML fixture");
    retained = nullptr;
}

int wmain(int argc, wchar_t** argv) try {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    std::setvbuf(stderr, nullptr, _IONBF, 0);
    Check(argc == 2, "expected absolute fixture path");
    init_apartment(apartment_type::single_threaded);
    WNDCLASSW wc{};
    wc.lpfnWndProc = HostWindow;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"OfflineHotUnloadHost";
    Check(RegisterClassW(&wc) != 0, "register test window");
    HWND window = CreateWindowW(wc.lpszClassName,L"",0,0,0,0,0,HWND_MESSAGE,nullptr,wc.hInstance,nullptr);
    Check(window != nullptr, "create message-only window");
    {
        HMODULE dll = LoadLibraryW(argv[1]);
        Check(dll != nullptr, "load read order fixture");
        Check(Export<bool(*)()>(dll, "CheckTimeline")(), "timeline interpolation and bounds");
        std::puts("PASS timeline interpolation, seek, pause, rates, duration and bounds");
        std::puts("RUN reverse metadata completions");
        auto order = Export<bool(*)(void*, HANDLE)>(dll, "CheckReadOrder");
        auto session = make_self<Session>();
        session->newer.release.set();
        Check(order(get_abi(session.as<IGlobalSystemMediaTransportControlsSession>()),
                    session->delay.release.event.get()) && session->reads == 2, "reverse completion order");
        std::puts("RUN read order teardown");
        Export<void(*)()>(dll, "StopFixture")();
        Check(session->revoked.signaled() && Export<bool(*)()>(dll, "Drained")(), "read order teardown");
        Check(FreeLibrary(dll) && !GetModuleHandleW(L"hot-unload-fixture.dll"), "unmap read order fixture");
        std::puts("PASS stale subscription and reverse metadata completions (1 DLL unload)");
    }
    for (auto scenario : {Scenario::Media, Scenario::Artwork, Scenario::Ui, Scenario::CopiedEvent}) {
        for (int n=0; n<5; ++n) {
            std::printf("RUN %s %d/5\n", scenario == Scenario::Media ? "media" :
                scenario == Scenario::Artwork ? "artwork" : scenario == Scenario::Ui ? "UI" : "copied event", n+1);
            Run(argv[1], window, scenario, scenario == Scenario::Media && n==0 ? 5500 : 80);
        }
        std::printf("PASS %s (5 DLL unloads)\n",
            scenario == Scenario::Media ? "delayed media, including 5.5 seconds after cancellation" :
            scenario == Scenario::Artwork ? "artwork continuation on the unloading STA" :
            scenario == Scenario::Ui ? "late delivery of canceled dispatcher work" :
            "media event copy retained beyond revocation");
        std::fflush(stdout);
    }
    for (unsigned n = 0; n < 4; ++n) {
        std::printf("RUN running UI %u/4\n", n+1);
        RunEnteredUi(argv[1]);
    }
    std::puts("PASS already-running UI callback (4 DLL unloads)");
    {
        auto xaml = Windows::UI::Xaml::Hosting::WindowsXamlManager::InitializeForCurrentThread();
        for (unsigned n = 0; n < 4; ++n) {
            std::printf("RUN XAML %s %u/4\n", n % 2 ? "MTA" : "STA", n+1);
            RunXaml(argv[1], (n % 2) != 0);
        }
        std::puts("PASS XAML scrolling, captions, progress, artwork and retained widgets across STA and MTA unload (4 DLL unloads)");
        xaml.Close();
    }
    DestroyWindow(window);
    UnregisterClassW(wc.lpszClassName,wc.hInstance);
    uninit_apartment();
    return 0;
} catch (hresult_error const& e) {
    std::fwprintf(stderr,L"WinRT error %08x: %ls\n",unsigned(e.code().value),e.message().c_str());
    return 1;
}
