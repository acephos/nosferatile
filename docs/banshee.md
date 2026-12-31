# banshee

Bar-anchored now-playing media pill on up to four monitors, with adaptive room shrinking, album-art accent colors, marquee scrolling, interactive progress seeking, per-player volume, three visual styles, a hover preview card, and a themed right-click settings menu.

## What it does

- **Bar overlay & adaptive sizing:** Anchors onto WinRust's `topbar` / `topbar_second` (floating above centered Oxid docks) or falls back to Windows' `Shell_TrayWnd` / `Shell_SecondaryTrayWnd` across up to 4 monitors (`all`, `primary`, `others`). Scans bar columns to measure free room (ignoring background gradients and `rusty-lyrics` strips) and smoothly shrinks from `Full` (cover + title/artist + progress + equalizer/controls) -> shorter text -> `Compact` (cover + equalizer) -> `Disc` (cover only). Hides automatically during borderless fullscreen apps and after the configured silence timeout (`10 s`, `30 s`, `1 min`, or `0` = never while player stays open, `30 s` once closed).
- **Three looks:**
  - **Bar (`padrao`):** Matches the bar's theme colors, corners (`flesh.square`), and hover fill.
  - **Glass (`glass`):** Frosted capsule with subtle border and a rotating rainbow ring (`60 deg/s` while playing) around circular album art.
  - **Compact (`compacto`):** Stays collapsed to cover + equalizer waves when idle and smoothly expands to full controls on hover.
- **Album art, color extraction & marquee:** Decodes SMTC thumbnails via Windows Imaging Component (WIC Fant scaler), center-crops to square, extracts the dominant vivid accent via a 24-hue histogram, and adjusts contrast for light or dark backgrounds (`color_readable`). Long track titles and artists glide smoothly on hover (`30 DIP/s` with `0.9 s` holds).
- **Playback controls, seeking & per-player volume:** Clicking the bottom progress bar seeks via SMTC (`TryChangePlaybackPositionAsync`, with a 3-second stale-timeline guard). Scrolling the mouse wheel over the pill adjusts only the active player's WASAPI `ISimpleAudioVolume` session (5 % per notch, 1 % fine steps; never touches system master volume) with a `1.3 s` `"Volume XX%"` / `"No audio"` toast. Dragging horizontally saves per-monitor bar offsets (`posicao`..`posicao4`). Supports `Ctrl+Alt+S` show/hide toggle and opt-in volume hotkeys.
- **Hover preview card & right-click menu:** Resting on the pill (`450 ms`) opens a `280x150` DIP card with `96x96` cover art, 2-line wrapped title, artist, album, elapsed/total clock, and 5 interactive buttons (`Shuffle`, `Previous`, `Play/Pause`, `Next`, `Repeat` cycling `Off -> All -> One -> Off`). Right-clicking opens a square themed menu with `Hide when idle for` and `Show on` submenus, mouse + full keyboard navigation (`Up`/`Down`/`Left`/`Right`/`Enter`/`Space`/`Esc`), and live `.ini` persistence.
- **Multi-player SMTC priority:** Enumerates all SMTC sessions (`GetSessions`) and chooses the winner in exact priority order after applying the `Other players` filter: (1) Spotify playing, (2) last-followed player playing, (3) first other playing player, (4) last-followed player paused, (5) Spotify paused, (6) none. Routes all transport/seek/shuffle/repeat commands to the followed session and wipes stale track metadata/cover immediately on player switch.
- **15 languages:** English, Russian, Japanese, Portuguese (from the original), Simplified Chinese, Czech, Spanish, German, French, Turkish, Traditional Chinese, Korean, Ukrainian, Arabic, and Polish, packed into the binary from `apps/banshee/litany.txt`.

## Usage

```text
banshee.exe          Run the bar media widget (single instance)
banshee.exe off      Close the running instance cleanly
```

Settings live in `%LOCALAPPDATA%\WinRust\spotify-widget\settings.ini` (atomic write, compatible keys):

| Key | Default | Values |
|---|---|---|
| `estilo` | `padrao` | `padrao`, `glass` |
| `cor` | `capa` | `capa` (album art), `barra` (bar accent) |
| `previa` | `sim` | `sim`, `nao` |
| `compacto` | `nao` | `sim`, `nao` |
| `outros` | `sim` | `sim`, `nao` |
| `atalhos` | `sim` | `sim`, `nao` |
| `sumir` | `30` | seconds of silence before hiding (`0` = never while player open) |
| `monitores` | `todos` | `todos`, `principal`, `outros` |
| `posicao`..`posicao4` | auto | horizontal pixel offset per monitor (`1`..`4`) |
| `hotkey_toggle` | `Ctrl+Alt+S` | modifier + key |
| `hotkey_volume_up` | *(unset)* | opt-in modifier + key |
| `hotkey_volume_down` | *(unset)* | opt-in modifier + key |

## Measured numbers

Measured on this machine under `board\sync.ps1 lock` via `build\medium.exe -asis` (5 runs each, isolated `APPDATA`/`LOCALAPPDATA`/`ProgramData`, icon + all 15 languages stamped):

| Metric | Measured |
|---|---|
| Binary size (with icon + 15 languages) | 152 KB (152,064 B) |
| Bar look pill — time to visible window (median) | 19.0 ms (18.7–19.4 ms) |
| Bar look pill — private memory / handles | 2.2 MB (2,216 KB) / 102 handles |
| Glass look pill — time to visible window (median) | 18.8 ms (18.4–19.7 ms) |
| Glass look pill — private memory / handles | 2.2 MB (2,212 KB) / 102 handles |
| Hover preview card — time to visible window (median) | 20.4 ms (19.1–25.0 ms) |
| Hover preview card — private memory / handles | 2.5 MB (2,552 KB) / 102 handles |

## What's missing or intentionally omitted

- **3D desktop backdrop (`backdrop.rs`, `gpu.rs`, `scene.rs`, `clip.rs`, `mirror.rs`, `customize.rs`):** Intentionally omitted as not worth its cost. In the original it spans ~157 KB across 8 files (more than double the entire bar widget), spawns a separate Direct3D 11 / DirectComposition GPU process with HLSL shaders, scrapes Spotify's localized MiniPlayer across 74 languages via UI Automation while moving it off-screen, queries Apple's iTunes Search API for music-video previews, and only activates under WinRust's custom desktop shell (`FindWindowW("Progman", "rs-desktop")`) — it cannot even turn on under standard Windows Explorer. Omitting it keeps `banshee.exe` at 152 KB and ~2.2 MB RAM with zero network traffic.
- **Translations outside English & Portuguese:** `ru`, `ja`, `zh`, `cs`, `es`, `de`, `fr`, `tr`, `tw`, `ko`, `uk`, `ar`, and `pl` were translated for this suite and have not yet been reviewed by native speakers.
- **Live host multi-player + multi-monitor desktop test:** Verified through unit tests (compiled C `smtc_pick_session`, WIC `smtc_decode_cover`, WASAPI session safety, layout/menu/card tests) and isolated `medium.exe` runs; live 4-monitor `topbar_second` + Spotify playback was not run on the host desktop.
