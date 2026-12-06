# Native Taskbar Media Controller

> A [Windhawk](https://windhawk.net) mod that injects a native media controller directly into the Windows 11 taskbar.

**Current release: v1.5.0**

Native Taskbar Media Controller remains available as a standalone Windhawk mod for people who just want media controls in the Windows 11 taskbar. Development has slowed while another project takes priority.

The unreleased candidate built successfully for x64 Windows. In 28 offline DLL unloads, delayed media, artwork, and UI callbacks finished or were canceled before the test DLL unloaded. The candidate’s behavior in the live Windows 11 taskbar, including its shuffle and repeat indicators, still awaits testing in Explorer with Windhawk. [Candidate and verification details](https://github.com/StarlightDaemon/Native-Taskbar-Media-Controller/blob/73eb5af3736b0d23b9943f0dfbaf66e5e5742640/.raiden/state/WORK_LOG.md#2026-12-05-combined-safety-and-flyout-candidate)

Inserts the widget directly into the taskbar's own XAML tree (`Grid#RootGrid` under `Taskbar.TaskbarFrame`). No separate window, no `SetLayeredWindowAttributes`, no GDI painting loop. The widget inherits correct z-ordering, auto-hide handling, and DPI scaling from the taskbar itself.

## Features

- **Now playing** — title and artist from any GSMTC-compatible source: Spotify, YouTube Music, Windows Media Player, browsers, audiobook apps, and anything else that registers a media session
- **Playback controls** — play/pause toggle, skip-next, and skip-back; skip buttons are always shown but dimmed when not supported by the source
- **Hover flyout** — hovering over the widget shows an expanded panel with full-width album art, title, and artist; follows the system dark/light theme
- **Multi-session** — when multiple media apps are active simultaneously, a session count chip appears in the top-right corner; tap it to cycle through sessions
- **Audiobook mode** — sessions longer than one hour (or with chapter keywords) are treated as audiobooks: skip buttons navigate chapters and playback speed is shown next to the title

<details>
<summary>More features</summary>

Also includes: scrolling marquee title, inline album art, track progress bar with position/duration timestamp, smooth progress interpolation between SMTC ticks, text crossfade on track changes, widget fade animations, acrylic frosted-glass background, adaptive text color, fullscreen auto-hide, live repositioning as tray icons change (Right mode only), double-click to focus the source app, and middle-click to stop the session.

</details>

## Compatibility

Works with any app that registers a Windows GSMTC session. Native apps get full support; browser sessions have protocol-level limitations that apply regardless of which browser is used.

| Source | Timeline | Notes |
|---|---|---|
| **Native apps** — Spotify, Apple Music, Amazon Music, Tidal, Deezer, VLC, Windows Media Player, MusicBee, foobar2000, and most other media players | ✓ | Full support — title, artist, album art, and playback controls |
| **Chromium browsers** — Chrome, Edge, Brave, Opera, Vivaldi, Arc, Thorium | — | One SMTC session per browser process; all open tabs share it |
| **Firefox** | — | Full title and artist; no timeline data (Mozilla bug 1689538) |
| **Libby** | — | Runs as a Chrome extension; the mod substitutes an embedded icon since Libby does not expose cover art via SMTC |
| **Audiobookshelf** | ✓ | Chapter navigation active for sessions over one hour, or when the title contains the word "Chapter" |
| **Audible Cloud Player** | — | Browser session via Chromium; treated the same as any other browser tab |

## Requirements

- Windows 11 (22H2 or later recommended)
- [Windhawk](https://windhawk.net) mod loader

## Installation

1. Install [Windhawk](https://windhawk.net) if you haven't already
2. In the Windhawk app, click **Find mods** and search for **Native Taskbar Media Controller**, or load the `.wh.cpp` source file directly via **Develop** → **Load mod from file**
3. Click **Install** (or compile in dev mode) — the panel appears without an Explorer restart

<details>
<summary>Settings</summary>

| Setting | Default | Description |
|---|---|---|
| Widget position | Right | Where the widget appears on the taskbar. Options: Right (next to clock and tray), Left (taskbar far left), Center (middle of taskbar) |
| Widget width (px) | 300 | Width of the media panel |
| Widget height (px) | 40 | Height — should be slightly less than your taskbar height |
| Font size | 11 | Font size for title and artist text |
| Position offset (px) | 8 | Fine-tune placement. Right: gap from the system tray. Left: gap from the left edge. Center: nudge from center (positive shifts right) |
| Hide when fullscreen | true | Collapses the panel when a fullscreen or presentation state is detected |
| Show track progress bar and timestamp | true | Enables the slim progress bar and position/duration display; hidden automatically when the source doesn't expose timeline data |
| Adaptive text color | true | Follows the Windows light/dark theme for text and button colors |
| Scrolling title | true | Enables the marquee ticker for titles that overflow the widget width |
| Flyout transparency | false | On: hover flyout is slightly transparent (92% opaque). Off: flyout uses a solid background matching the system theme |

</details>

## Roadmap

### Under consideration

- **Synchronized LRC lyrics** — fetch and display time-synced lyrics alongside the now-playing info (SC-HT-1)
- **FFT audio visualizer** — real-time frequency spectrum rendered inside the panel (SC-GR-1)

For the full feature analysis across 11 community forks see the [fork synthesis report](docs/fork-reports/synthesis-2026-05-19.md).

### Maybe later

- **Per-app volume control** (SC-HT-5) — deferred; no implementation plan yet. Revisit if the core feature set stabilises at v1.x.
- **Shuffle / repeat status** (SC-HT-3) — deferred; low priority relative to current roadmap. Revisit alongside SC-HT-5.

<details>
<summary>Acknowledgements</summary>

This mod was built by studying the following community forks of the original [Taskbar Music Lounge](https://github.com/ramensoftware/windhawk-mods/blob/53d96781b3215f0a082908a2539cafe178e8895a/mods/taskbar-music-lounge.wh.cpp) by Hashah2311 (author's GitHub account no longer exists; link points to the preserved source in the Windhawk community mods repo). Design ideas and implementation patterns from each fork informed the architecture and roadmap.

| Author | Fork |
|---|---|
| Hashah2311 | Original Taskbar Music Lounge (baseline) |
| Messij | taskbar-music-lounge-multiple |
| memeri121 | taskbar-spotify-widget |
| Chaython & Hashah2311 | taskbar-music-lounge (joint fork) |
| Uiisland | taskbar-music-lounge-fork-v4-merged-adaptive |
| kevinoe | taskbar-media-widget |
| Cinabutts | taskbar-music-lounge-pro |
| 0xjio | taskbar-media-beacon |
| HibritTofas | taskbar-media-bar |
| GR0UD | taskbar-media-player |

The XAML injection scaffold pattern is adapted from [bbmaster123's tb-video-injector](https://github.com/bbmaster123/FWFU).

</details>

## License

MIT — see [LICENSE](LICENSE).
