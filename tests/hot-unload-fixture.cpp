// Built only for the offline host. Windhawk's editing stubs isolate lifecycle
// code from the engine. The host never calls the mod's initialization hook.
#include "../native-taskbar-media-controller.wh.cpp"

static bool CheckTimeline() {
    if (NormalizeTimeline(10'000, 50'000, 30'000) != PlaybackTimeline{2, 4} ||
        NormalizeTimeline(-10'000, 20'000, -20'000) != PlaybackTimeline{0, 3} ||
        NormalizeTimeline(0, 20'000, 30'000) != PlaybackTimeline{2, 2} ||
        NormalizeTimeline(1, 0, 0) != PlaybackTimeline{} ||
        NormalizeTimeline(INT64_MIN, INT64_MAX, 0).durationMs != INT64_MAX / 5000) return false;

    MediaState m;
    m.isPlaying = true;
    ApplyTimeline(m, {10000, 30000}, 100);
    if (DisplayPosition(m, 600) != 10500 || ApplyTimeline(m, m.timeline, 800) ||
        DisplayPosition(m, 1600) != 11500) return false;
    m.playbackRate = 1.5;
    ApplyTimeline(m, {4000, 30000}, 2000);
    if (DisplayPosition(m, 3000) != 5500 || DisplayPosition(m, 50000) != 30000) return false;
    m.playbackRate = -2;
    if (DisplayPosition(m, 5000) != 0) return false;
    m.isPlaying = false;
    if (DisplayPosition(m, 9000) != 4000) return false;
    m.title = L"Chapter 1";
    ApplyTimeline(m, {4000, 900000}, 10000);
    if (m.isAudiobook || !ApplyTimeline(m, {4000, 900001}, 11000) || !m.isAudiobook) return false;
    m.title = L"Music";
    ApplyTimeline(m, {0, 3600000}, 12000);
    if (m.isAudiobook) return false;
    ApplyTimeline(m, {0, 3600001}, 13000);
    return m.isAudiobook && FormatMs(3600001) == L"1:00:00";
}

struct OfflineSessions {
    GlobalSystemMediaTransportControlsSession session;
    bool fail = false;
    uint32_t Size() const { return fail ? 2 : 1; }
    auto GetAt(uint32_t index) const {
        if (index != 0) throw hresult_changed_state();
        return session;
    }
};

extern "C" __declspec(dllexport) bool StartMedia(void* sessionAbi, HANDLE started) {
    GlobalSystemMediaTransportControlsSession session{nullptr};
    copy_from_abi(session, sessionAbi);
    if (ReplaceSessions(OfflineSessions{session}, ++g_EnumerationRequest) != 1) return false;
    auto token = g_MediaStates[0].propsChangedToken;
    if (!token.value || ReplaceSessions(OfflineSessions{session, true}, ++g_EnumerationRequest) != -1 ||
        g_MediaStateCount != 1 || g_MediaStates[0].generation != 1 ||
        g_MediaStates[0].propsChangedToken.value != token.value) return false;
    g_WorkerStop = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    g_GsmtcThread = CreateThread(nullptr, 0, [](LPVOID ready) -> DWORD {
        init_apartment(apartment_type::single_threaded);
        UpdateOneSessionAsync(0, 1);
        SetEvent(ready);
        while (DispatchWorkerMessage()) {}
        DrainMediaApartment();
        uninit_apartment();
        return 0;
    }, started, 0, nullptr);
    return g_GsmtcThread != nullptr;
}

extern "C" __declspec(dllexport) bool CheckReadOrder(void* sessionAbi, HANDLE release) {
    GlobalSystemMediaTransportControlsSession session{nullptr};
    copy_from_abi(session, sessionAbi);
    if (ReplaceSessions(OfflineSessions{session}, ++g_EnumerationRequest) != 1) return false;
    if (!CheckTimeline()) return false;
    UpdateOneSessionAsync(0, 0); // old subscription must not initiate a read
    auto first = UpdateOneSessionAsync(0, 1);
    auto second = UpdateOneSessionAsync(0, 1);
    PumpUntil([&] { return second.Status() != AsyncStatus::Started; });
    if (second.Status() != AsyncStatus::Completed || first.Status() != AsyncStatus::Started) return false;
    // A late, empty response must not clear newer metadata.
    g_MediaStates[0].title = L"new";
    SetEvent(release);
    PumpUntil([&] { return first.Status() != AsyncStatus::Started; });
    const bool keptNewer = first.Status() == AsyncStatus::Completed && g_MediaStates[0].title == L"new";
    // This case runs on the host STA without the production media worker.
    RemoveMediaSubscriptions();
    return keptNewer;
}

extern "C" __declspec(dllexport) void StartArt(void* streamAbi) {
    IRandomAccessStreamReference ref{nullptr};
    copy_from_abi(ref, streamAbi);
    LoadArtworkAsync({}, ref);
}

extern "C" __declspec(dllexport) void PostUi(void* dispatcherAbi, HANDLE effect) {
    CoreDispatcher dispatcher{nullptr};
    copy_from_abi(dispatcher, dispatcherAbi);
    QueueUi(dispatcher, CoreDispatcherPriority::Low, [effect] { SetEvent(effect); });
}

extern "C" __declspec(dllexport) void PostRunningUi(void* dispatcherAbi, HANDLE entered,
                                                    HANDLE release, HANDLE finished) {
    CoreDispatcher dispatcher{nullptr};
    copy_from_abi(dispatcher, dispatcherAbi);
    QueueUi(dispatcher, CoreDispatcherPriority::Normal, [=] {
        SetEvent(entered);
        WaitForSingleObject(release, INFINITE);
        SetEvent(finished);
    });
}

extern "C" __declspec(dllexport) HRESULT AttachOfflineWidget(void* rootAbi) {
    try {
        Grid root{nullptr};
        copy_from_abi(root, rootAbi);
        InjectWidgetInto(root);
        auto ui = CurrentWidget();
        auto widget = ui->widget.get();
        StartProgressTimer(ui, widget);
        return S_OK;
    } catch (...) { return to_hresult(); }
}

extern "C" __declspec(dllexport) void StopFixture() {
    Wh_ModBeforeUninit();
    Wh_ModUninit();
}

extern "C" __declspec(dllexport) void StopRunningUi(HANDLE stopping) {
    Wh_ModBeforeUninit();
    SetEvent(stopping);
    Wh_ModUninit();
}

extern "C" __declspec(dllexport) bool Drained() {
    std::scoped_lock lock(g_PendingMutex, g_WidgetMutex);
    return g_PendingOperations.empty() && !g_DispatchJobs && !winrt::get_module_lock() &&
           !g_GsmtcThread && !g_WorkerStop && !g_CallbackMta && !g_FlyoutArtHBitmap &&
           !g_CurrentWidget && g_Widgets.empty() && !g_MediaStateCount;
}
