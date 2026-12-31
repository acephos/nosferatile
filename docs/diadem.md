# diadem: desktop topbar

    build\diadem.exe

Multi-monitor native desktop topbar with Start menu, pinned app shortcuts, open window pills with right-click window actions, live CPU / RAM / volume / battery / clock telemetry, and a Quick Settings & Calendar flyout with sound and brightness sliders. Comes in 15 languages and follows `visage.Flesh` and `WinRustStyleChanged`.

## What it does

- **Multi-monitor bars & AppBar work area:** Enumerates up to 4 displays (`EnumDisplayMonitors`), spawns a themed topbar along the top edge of each monitor, reserves the desktop work area via `SHAppBarMessage` (`ABM_NEW`/`ABM_QUERYPOS`/`ABM_SETPOS`/`ABM_REMOVE` on exit, disabled with `--no-appbar`), and filters window pills per monitor (`MonitorFromWindow`).
- **Start menu & pinned buttons:** `Start` popup launching `familiar`, `vena`, `pulse`, `humours`, `philtre`, `chirurgeon`, `arteria`, `banshee`, `siren`, and `Lock PC`; quick buttons for `Files`, `Pulse`, and `Prefs`.
- **Open window pills:** Enumerates visible top-level windows (excluding cloaked/tool windows), highlights the active foreground window, switches/restores on left-click, and opens Switch/Minimize/Maximize/Close on right-click.
- **Quick Settings & Calendar flyout:** Click the telemetry/clock area on the right to open the flyout with:
  - Live Core Audio **Volume slider** (0–100%) and **Mute** toggle (`IMMDeviceEnumerator` / `IAudioEndpointVolume`).
  - Live **Brightness slider** (20–100%, gamma ramp).
  - Full **Month Calendar** with `<` / `>` month navigation, Gregorian leap-year math, and today highlighted in the accent colour.
  - Quick buttons for `Pulse`, `Settings`, and `Lock PC`.

## Measured

Measured on a Ryzen 5 5600H via `build\medium.exe -asis` on isolated settings:

| Metric | Measured |
|---|---:|
| Binary size (`--opt s --lto full`, icon + 15 languages) | **109,568 B** |
| Bar window up | **14.9 ms** |
| Bar private memory (`Veil` hardware DDB) | **2.4 MB** (2,452 KB), 147 handles |
| Quick Settings & Calendar flyout up | **11.2 ms** (146 handles) |

## Tested

2 automated tests (`blood test apps\diadem`):
- Live window enumeration, multi-monitor enumeration, and live CPU/RAM telemetry (`hemogram`) without hooks or injection.
- Gregorian leap-year `days_in_month` (2024, 2000, 1900, 2026), Sakamoto `weekday_mon0` against known dates, and slider percentage clamping.

## Missing

- System tray notification area icon hosting (not possible without replacing Explorer's tray host).
- Some non-English translations were generated automatically and have not been human-reviewed.
