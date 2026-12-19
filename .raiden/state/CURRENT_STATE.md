# Current State

Current facts only. Dated history is in `WORK_LOG.md`; releases are git tags.

## Release

- **v1.6.0**, released on GitHub on 2026-12-05. [Release notes and mod source](https://github.com/StarlightDaemon/Native-Taskbar-Media-Controller/releases/tag/v1.6.0)
- Source: the single file `native-taskbar-media-controller.wh.cpp` (D-6). `main` is the release branch.

## What the mod does (v1.6.0)

- Injects its widget into the taskbar's own XAML tree (`Grid#RootGrid` under `Taskbar.TaskbarFrame`); no overlay window (D-1).
- Shows title, artist and album art from any GSMTC media session. Tracks up to 10 sessions at once; a session-count chip cycles between them.
- Controls: play/pause, skip back and forward (dimmed when the source doesn't support them), double-click to minimize or restore the source app, middle-click to request a stop.
- Hover flyout: a Win32 popup on its own thread with full-width album art, title (font steps down from 13pt to 9pt to fit) and artist; follows the dark/light theme; optional transparency (D-2).
- The flyout shows shuffle, repeat-one and repeat-all when the player reports those modes as active.
- Audiobook mode: sessions over an hour, or over 15 minutes with `Chapter ` in the title, use chapter and author accessibility labels. Players handle skip requests. Nonstandard speed appears on the artist line.
- Display: marquee title, progress bar with timestamps and smooth interpolation, text crossfade, widget fade, Acrylic background only (D-3), adaptive text colour, fullscreen and auto-hide-taskbar hiding.
- Position setting: Right, Left or Center, with `OffsetX`. Right mode follows the tray width live.
- Hot unload cancels pending operations and waits for media and UI callbacks to finish. A provider that retains a callback can delay unload.

## Known limits

- Browser sources: Chromium shares one media session per browser process; Firefox provides no timeline; Libby (a Chrome web app) provides no cover art and no playback position.

## Scope

- **Will not be implemented:** the interactive seek bar SC-SP-1 (D-4) and display-only mode SC-0X-1 (D-5).
- **Next candidates, in order:** SC-HT-1 LRC lyrics overlay (a natural second tier for the flyout); SC-GR-1 FFT audio visualizer (needs a process-compatibility audit first).
- **Deferred:** SC-HT-5 per-app volume.
- **Parked idea:** a Chrome extension plus native-messaging companion that passes richer Media Session data (such as Libby chapters) to the mod. Revisit only once the core mod is stable.

## Open items

The local unreleased changes and their acceptance checklist are tracked in OL-18 through OL-24. The owner has deferred live acceptance of the flyout indicators (OL-15) and unload, artwork and settings changes (OL-17). See [Open Loops](OPEN_LOOPS.md#active).
