# siren

Synced song lyrics anchored onto the horizontal bar as one or two lines, with smooth slide-in/out and line-roll animations, a click-through hover card, a themed right-click menu, and a standalone settings window.

## What it does

- **Bar overlay:** Anchors onto WinRust's `topbar` (and `topbar_second` on other monitors), or falls back to Windows' `Shell_TrayWnd` / `Shell_SecondaryTrayWnd`. Places text at the `right` side (beside the tray, shifting smoothly left around `View Bar Spotify`) or at the `left` end. Raises just above the bar so full-screen windows and Start menus cover it as they cover the bar.
- **Animations:** Slides in and out with draw-back and staggered second-line timing (`800 ms`), rolls smoothly between lines (`400 ms`), and gently sways `♪` during instrumental gaps. Respects Windows Animation Effects (`SPI_GETCLIENTAREAANIMATION`), snapping immediately when animations are turned off.
- **Media & lyrics:** Follows Spotify and Mystify sessions through Windows SMTC (`GetSessions`, preferring an actively playing session). Debounces quick skips (`400 ms`), retries offline lookups every `30 s`, caches `.lrc` files under `%APPDATA%\WinRust\lyrics\`, supports multi-timestamp LRC lines and instrumental `♪` gaps, and handles pause auto-hide and "no lyrics" / "offline" states.
- **Hover card, menu, and settings:** Resting the mouse on the strip opens a click-through card (`WS_EX_TRANSPARENT`) showing title, artist, and smoothly scrolled/faded lyrics around the current line. Right-clicking opens a themed menu with submenus; left-clicking performs `nothing`, opens `spotify:`, or toggles play/pause. `--settings` opens a standalone keyboard-accessible settings window (Tab/Up/Down/Space/Enter/Esc, 100 % and 150 % DPI, small-screen auto-scale, light/dark themes and `WinRustStyleChanged` live updates).
- **15 languages:** English, Russian, Japanese, Portuguese, Simplified Chinese, Czech, Spanish, German, French, Turkish, Traditional Chinese, Korean, Ukrainian, Arabic (machine-translated, unreviewed), and Polish, packed into the binary from `apps/siren/litany.txt`.

## Privacy — what is sent to LRCLIB

Nothing is sent until `show = on` is set in the settings file and a track stays on Spotify or Mystify for at least 400 ms.

When fetching lyrics, `siren` sends HTTPS `GET` requests to `https://lrclib.net/api/get` with:

- `artist_name` (the track's artist from SMTC, and if multiple artists separated by `, ` return no match, a second lookup with only the first artist)
- `track_name` (the track's title from SMTC)
- `duration` (the track's rounded length in seconds, on the first pass; omitted on the fallback pass, then verified within ±10 s against the response's `duration`)
- User-Agent header: `Nosferatile-Siren/0.1.0`

No user identifiers, tokens, or listening history are sent. Fetched `.lrc` files are cached locally under `%APPDATA%\WinRust\lyrics\`.

## Usage

```text
siren.exe                 Run the bar overlay (exits immediately if show = off)
siren.exe --show on       Enable lyrics in the settings file and start the overlay
siren.exe --show off      Disable lyrics in the settings file (running instance slides out and exits)
siren.exe --settings      Open the settings window
siren.exe <file.lrc>      Preview a local .lrc file on the bar strip
```

Settings live in `%APPDATA%\WinRust\mods\settings\rusty-lyrics.ini` and take effect immediately when saved (comments and user-added keys are preserved; atomic write via temp-and-replace):

| Key | Default | Values |
|---|---|---|
| `show` | `off` | `on`, `off` |
| `side` | `right` | `right`, `left` |
| `hide` | `60` | seconds of pause before hiding (`0` = never) |
| `hide_no_lyrics` | `off` | `on`, `off` |
| `monitors` | `primary` | `primary`, `all`, `others` |
| `card` | `on` | `on`, `off` |
| `click` | `nothing` | `nothing`, `spotify`, `pause` |
| `size` | `100` | `60`..`200` (percent) |
| `width` | `360` | `200`..`600` (logical pixels) |
| `lines` | `2` | `1`, `2` |
| `offset` | `0` | `-10000`..`10000` (milliseconds; positive = earlier) |

## Measured numbers

Measured on this machine under `board\sync.ps1 lock` via `build\medium.exe -asis` (5 runs each, isolated `APPDATA`/`ProgramData`, all 15 languages stamped):

| Metric | Measured |
|---|---|
| Binary size (with icon + 15 languages) | 162 KB |
| `--settings` window time to first visible window (median) | 13.0 ms (12.8–17.7 ms) |
| `--settings` private memory / handles | 2.0 MB (2,052 KB) / 125 handles |
| Active bar strip time to first visible window (median) | 16.5 ms (16.0–17.1 ms) |
| Active bar strip private memory / handles | 1.8 MB (1,888 KB) / 99 handles |

## What's missing or different

- **Synchronous LRCLIB lookup on track change:** Unlike the original's background worker thread, `fetch_lyrics` currently runs synchronously on the 300 ms SMTC poll tick when a new uncached song stays past 400 ms; cached songs and local `.lrc` playback do not hit the network. Moving the HTTP lookup to a worker thread would prevent any animation hitch on slow connections.
- **Native GDI grayscale text vs DirectWrite:** Text masks are rasterized via `DrawTextW` (`ANTIALIASED_QUALITY`) into a 32-bit DIB rather than DirectWrite; glyph metrics and fallback fonts are close but can differ slightly for complex scripts.
- **Arabic (`ar`) translations** were translated automatically and have not been reviewed by a native speaker.
- **Real Spotify + `topbar` live session:** Tested with unit tests and isolated `.lrc` / `medium.exe` runs; live multi-monitor `topbar_second` + Spotify end-to-end playback was not run on the host desktop.
