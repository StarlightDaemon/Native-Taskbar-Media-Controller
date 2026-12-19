# Native Taskbar Media Controller

> A [Windhawk](https://windhawk.net) mod that injects a native media controller directly into the Windows 11 taskbar.

**Current release:** [v1.6.0](https://github.com/StarlightDaemon/Native-Taskbar-Media-Controller/releases/tag/v1.6.0)

Native Taskbar Media Controller remains available as a standalone Windhawk mod for people who just want media controls in the Windows 11 taskbar. Development has slowed while another project takes priority.

The x64 release passed 28 offline DLL unload tests covering delayed media, artwork, and UI callbacks. Testing in the live Windows 11 taskbar with Windhawk is still pending, including the shuffle and repeat indicators.

## Features

- **Now playing** — title and artist from any GSMTC-compatible source: Spotify, YouTube Music, Windows Media Player, browsers, audiobook apps, and anything else that registers a media session
- **Playback controls** — play/pause toggle, skip-next, and skip-back; skip buttons are always shown but dimmed when not supported by the source
- **Hover flyout** — hovering over the widget shows an expanded panel with album art, title, and artist; follows the system dark/light theme. Small shuffle and repeat icons appear on the artist line when the source reports them as on
- **Multi-session** — when multiple media apps are active simultaneously, a session count chip appears in the top-right corner; tap it to cycle through sessions
- **Audiobook mode** — screen readers announce chapter controls and author for sessions longer than an hour, or longer than 15 minutes with `Chapter ` in the title. The player decides what previous and next do. A reported playback speed other than 1× appears on the artist line.

## Controls

| Gesture | Result |
|---|---|
| Click play or pause | Toggle playback in the selected player |
| Click previous or next | Ask the player to skip. Dimmed buttons indicate unavailable commands. |
| Click the session count | Cycle through active players |
| Hover | Show artwork, title, artist and any active shuffle or repeat modes |
| Double-click the widget | Minimize or restore the source app |
| Middle-click the widget | Ask the player to stop playback |

<details>
<summary>Display features</summary>

The widget sits inside the taskbar’s own XAML tree and inherits its stacking order, auto-hide behavior and DPI scaling. The hover flyout uses a separate Win32 window.

Long titles can scroll. When a player reports a timeline, the widget shows elapsed time, duration and interpolated progress. The panel also supports text crossfades, widget fades, acrylic background, adaptive text color and fullscreen hiding. In Right mode it follows changes in tray width.

</details>

## Compatibility

The widget uses the media information and controls each app shares with Windows. The table describes typical behavior. Browser sessions may lack a timeline or share one set of controls across tabs.

| Source | Timeline | Notes |
|---|---|---|
| **Native apps** — Spotify, Apple Music, Amazon Music, Tidal, Deezer, VLC, Windows Media Player, MusicBee, foobar2000, and most other media players | ✓ | Title, artist, artwork and playback controls depend on the player |
| **Chromium browsers** — Chrome, Edge, Brave, Opera, Vivaldi, Arc, Thorium | — | One SMTC session per browser process; all open tabs share it |
| **Firefox** | — | Full title and artist; no timeline data (Mozilla bug 1689538) |
| **Libby** | — | Runs as a Chrome extension; the mod substitutes an embedded icon since Libby does not expose cover art via SMTC |
| **Audiobookshelf** | ✓ | The player determines whether previous and next move between chapters. |
| **Audible Cloud Player** | — | Browser session via Chromium; treated the same as any other browser tab |

## Requirements

- Windows 11 on x64 (22H2 or later recommended)
- [Windhawk](https://windhawk.net) mod loader

## Installation

1. Install [Windhawk](https://windhawk.net) if you haven't already
2. In Windhawk, select **Find mods** and search for **Native Taskbar Media Controller**. For a specific release, download the `.wh.cpp` asset from the [release page](https://github.com/StarlightDaemon/Native-Taskbar-Media-Controller/releases/tag/v1.6.0) and select **Develop** → **Load mod from file**.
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

## Verification and rollback

On a Windows x64 development machine with PowerShell 7 and the Windhawk compiler installed, run `pwsh -File tests/verify-hot-unload.ps1` from the repository root. The runner builds the production DLL and loads a separate test fixture in an isolated process. It leaves Explorer and the installed mod unchanged.

Before testing a different build, record the current settings and keep the last working source. To revert, disable the test build and return to the previous version in Windhawk. Use only one copy at a time.

## Roadmap

### Under consideration

- **Synchronized LRC lyrics** — fetch and display time-synced lyrics alongside the now-playing info (SC-HT-1)
- **FFT audio visualizer** — real-time frequency spectrum rendered inside the panel (SC-GR-1)

For the full feature analysis across 11 community forks see the [fork synthesis report](docs/fork-reports/synthesis-2026-05-19.md).

### Maybe later

- **Per-app volume control** (SC-HT-5) — deferred; no implementation plan yet. Revisit if the core feature set stabilises at v1.x.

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
