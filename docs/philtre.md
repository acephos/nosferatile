# philtre

Configurator for Oxid / Liquid Glass dock settings, appearance, typography, accent swatches, Start menu & clock preferences, per-monitor bar overrides, and maximized-app exceptions, with a live frosted-glass dock preview over the desktop wallpaper.

## What it does

- **Byte-for-byte compatible storage (`%ProgramData%\WinRust\`):**
  - `glass.txt` — all 24 settings (`liquid`, `tint`, `clarity`, `appearance`, `search`, `taskview`, `bell`, `fill`, `float`, `shelf`, `icon`, `dock`, `favorites`, `rows`, `dots`, `seconds`, `font`, `round`, `recent`, `links`, `store`, `look`, `mostused`, `kbd`) written atomically (`litany.inscribe`) in the exact order and format read by the bar, debounced `140 ms` and flushed on page/bar switch or window close, followed by a `WinRustStyleChanged` broadcast.
  - `colors.txt` — 8 macOS accent swatches (`Blue` removes `accent`, `Purple`/`Pink`/`Red`/`Orange`/`Yellow`/`Green`/`Graphite` write uppercase hex `RRGGBB` in slot 4 while preserving all other 7 custom color slots).
  - `glass-screens.txt` — `[monitor key]` sections with `own`, 5 `Parts` (`start`, `pins`, `tray`, `clock`, `widgets`), `hide` (`0`/`2`/`1`), and the 13 per-screen glass keys, preserving unrelated display sections.
  - `oxid-welcome.txt` — exact 1-byte `"1"` marker written once the welcome page is shown; `welcome_due()` triggers only when neither `oxid-welcome.txt` nor `glass.txt` exists.
  - `dock-apps.txt` & `dock-seen.txt` — lowercase trimmed executable names joined by `\n` (no trailing newline), with live add, remove, Up/Down reordering, custom `app.exe` text entry, 2-second `dock-seen.txt` background refresh, and quick-add chips.
  - `ui-font.txt` — detects custom UI font chosen in system settings (`Other` = `3`) and clears `ui-font.txt` when switching back to a built-in font (`Inter`, `Segoe UI Variable`, `Segoe UI`).
- **Four views:**
  - **Appearance:** Per-bar picker (`Main bar`, `Display 2`, `Display 3`), `Its own settings for this bar`, Material (`Liquid Glass`, `Appearance`, `Tint` & `Clarity` sliders, `Refresh` interval), 8 Accent swatches, and Font picker.
  - **Dock:** Per-bar `On this bar` parts + `Hide the bar`, `Dock size` / `Icon size` (`XS`..`XL` -> `34..47` / `24..38` px), `Roundness` slider, `Maximized apps` + `Dock over a full-screen app` (`Notch`, `Hides`, `Stays`), interactive `App list` (`dock-apps.txt`), and `On the dock` (`Search`, `Task View`, `Notifications`, `Show running apps`).
  - **Start & Clock:** `Quick access` (`Rows` 1–4, `Fill up with the apps you open most`), `On-screen keyboard button`, `Recent apps first` (`Off`, `4`, `6`, `8`), `Mod store`, `Side list` with all 22 `START_LINKS` checkboxes, and `Clock` (`Show seconds`).
  - **Welcome page (`--welcome` or first run):** Two-column onboarding page with the 5 key choices (`Appearance`, `Accent`, `Size` Small/Medium/Large, `Search`, `Maximized windows`), tips card, and `More settings` / `Done`.
- **Live frosted-glass dock preview:** Decodes the desktop wallpaper (`SPI_GETDESKWALLPAPER` or `%APPDATA%\Microsoft\Windows\Themes\TranscodedWallpaper`) asynchronously on a worker thread via WIC (`wall.c`, dynamically loading `ole32.dll` only when needed, compact `<= 480x120` single allocation), or falls back to Oxid's teal-to-amber gradient (`#2A7F8C` -> `#D07A2C`, also forced by `OXID_PLAIN=1`). Renders clarity-driven blur, tint/light-dark glass compositing, specular rim highlight, and the 6-tile dock layout live as controls change.
- **15 languages:** 104 texts packed from `apps/philtre/litany.txt` (English + `ru, ja, pt, zh, cs, es, de, fr, tr, tw, ko, uk, ar, pl`).

## Usage

```text
philtre.exe                  Open settings (or Welcome page on first run)
philtre.exe --welcome        Open on the Welcome page
philtre.exe --page 0..2      Open directly on Appearance (0), Dock (1), or Start & Clock (2)
philtre.exe --bar 0..2       Open targeting Main bar (0) or Display 2..3 (1..2)
philtre.exe --tall <px>      Set initial window height (300..1600)
```

## Measured numbers

Measured on this machine under `board\sync.ps1 lock` via `build\medium.exe -asis` (5 runs each, isolated `ProgramData`/`APPDATA`, icon + all 15 languages stamped). Replacing the persistent full-window `visage.Veil` DIB (`~3.8 MB` held for 1 s after every paint) with a 128 px banded software double-buffer freed immediately after `EndPaint` and dynamically loading `ole32.dll` cut active private RAM from `5.8 MB` plain / `6.8 MB` wallpaper to well below the `3.1 MB` original:

| Metric | Measured |
|---|---|
| Binary size (with icon + 15 languages) | 172 KB (171,520 B) |
| Active (`OXID_PLAIN=1` gradient) — time to window (median) | 14.9 ms (14.3–16.6 ms) |
| Active (`OXID_PLAIN=1` gradient) — private memory / handles | 2.0 MB (2,028 KB median; 1,996–3,008 KB) / 114 handles |
| Active (live WIC wallpaper) — time to window (median) | 14.5 ms (14.3–15.2 ms) |
| Active (live WIC wallpaper) — private memory / handles | 2.2 MB (2,288 KB median; 2,188–2,588 KB) / 130 handles |

## What's missing or different

- **Software banded glass preview vs GPU shader:** The dock preview uses a fast CPU box-blur and specular rim over the cover-cropped wallpaper rather than a Direct3D/Vulkan refraction shader (`rust-glass`), keeping startup near `15 ms` and memory around `2.0–2.2 MB` with zero GPU overhead.
- **Secondary display keys:** The bar picker currently offers `Main bar`, `Display 2`, and `Display 3` (`DISPLAY#2`, `DISPLAY#3`) rather than enumerating hardware `\\?\DISPLAY#...` PnP monitor device keys from `EnumDisplayDevicesW`; `glass-screens.txt` preserves any existing hardware-keyed sections untouched.
- **Headless `--shot <file.png>` flag:** Screenshots are captured through `build\medium.exe` rather than a built-in headless GPU renderer.
- **Translations outside original locales:** `ru`, `zh`, `es`, `tw`, `uk`, `ar`, `de`, `pl` (and `ja`, `pt`, `cs`, `fr`, `tr`, `ko` where present in the original) come from `oxid-settings` and `winrust-common`; the remaining added strings have not yet been reviewed by native speakers.
