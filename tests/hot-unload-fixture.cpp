// Built only for the offline host. Windhawk's editing stubs isolate lifecycle
// code from the engine. The host never calls the mod's initialization hook.
#include "../native-taskbar-media-controller.wh.cpp"

extern "C" __declspec(dllexport) void StartMedia(void* sessionAbi, HANDLE started) {
    GlobalSystemMediaTransportControlsSession session{nullptr};
    copy_from_abi(session, sessionAbi);
    g_MediaStates[0].session = session;
    g_MediaStateCount = 1;
    g_WorkerStop = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    g_GsmtcThread = CreateThread(nullptr, 0, [](LPVOID ready) -> DWORD {
        init_apartment(apartment_type::single_threaded);
        auto& state = g_MediaStates[0];
        state.propsChangedToken = state.session.MediaPropertiesChanged(
            [](auto&&, auto&&) { UpdateOneSessionAsync(0); });
        UpdateOneSessionAsync(0);
        SetEvent(ready);
        while (DispatchWorkerMessage()) {}
        DrainMediaApartment();
        uninit_apartment();
        return 0;
    }, started, 0, nullptr);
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

extern "C" __declspec(dllexport) bool Drained() {
    std::lock_guard lock(g_PendingMutex);
    return g_PendingOperations.empty() && !g_DispatchJobs && !winrt::get_module_lock() &&
           !g_GsmtcThread;
}
