# chirurgeon: Windows accessories

    build\chirurgeon.exe [calc | notepad [file] | regedit | disks | devices | events | player [file] | notify [<title> <text> [--open <target>]]]

Eight desktop tools in a single binary: calculator, multi-tab notepad, registry editor, disk & partition map viewer, device manager, event log viewer, media player, and notification toast / history centre. Comes in 15 languages and follows the active theme, colours, font, and light/dark mode (`visage.Flesh` and `WinRustStyleChanged`).

## What it does

- **Calculator (`calc`):**
  - Standard, Scientific (11 functions, `DEG`/`RAD`, `pi`, `e`, `!`), Programmer (live `HEX`, `DEC`, `OCT`, `BIN`, `A..F` hex auto-prefix, bitwise `and`/`or`/`xor`/`~`/`<<`/`>>`), and Unit Converter across all 12 categories (Length, Mass, Data, Speed, Area, Temperature, Volume, Time, Energy, Power, Pressure, Angle).
  - Exact 128-bit/64-bit whole numbers (`2^53+1`, `2^64-1`, `-2^63`, `20!`), `MC`/`MR`/`M+`/`M-` with overflow protection, history panel with click-to-recall/copy/clear, full keyboard shortcuts (`Ctrl+1..4`, `Ctrl+C`, `Ctrl+L`, `Tab`, `F9`, `Esc`), and last-mode persistence in `%LOCALAPPDATA%\WinRust\calc-mode.txt`.
- **Notepad (`notepad [file]`):**
  - Multi-tab plain-text `RICHEDIT50W` editor preserving file encodings (`UTF-8`, `UTF-8 BOM`, `UTF-16 LE`, `UTF-16 BE`, `ANSI`) and line endings (`CRLF`, `LF`, `CR`).
  - Inline themed Find (`Ctrl+F`), Replace (`Ctrl+H`, Next/Replace/All/Match Case preserving caret), Go To Line (`Ctrl+G`), Word Wrap toggle (persisted), Font picker (`ChooseFontW`, persisted), Zoom (`Ctrl++`/`Ctrl+-`/`Ctrl+0`), `F5` date/time, and clickable status bar.
  - Atomic save (`temp -> FlushFileBuffers -> ReplaceFileW`), external file-change conflict check (Reload / Save As / Cancel), session save & restore with unsaved text, reopen closed tabs (`Ctrl+Shift+T`), and dark-safe printing (`PrintDlgW` / `EM_FORMATRANGE`).
- **Events (`events`):**
  - Loads `wevtapi.dll` dynamically (`EvtQuery`, `EvtNext`, `EvtRender`, `EvtOpenPublisherMetadata`, `EvtFormatMessage`) for real publisher-formatted event text across `Application`, `System`, `Security`, and saved `.evtx` files, with level filters (`All`, `Error`, `Warn`, `Info`), detail pane, and `Copy`.
- **Devices (`devices`):**
  - Enumerates present PnP devices (`SetupDi` + `cfgmgr32`) with class, manufacturer, status, instance ID, and driver details (`ProviderName`, `DriverVersion`, ISO `DriverDate`) from `HKLM\SYSTEM\CurrentControlSet\Control\Class\...`.
  - Protects 12 critical device classes (`usb`, `system`, `computer`, `diskdrive`, `display`, `keyboard`, `mouse`, `hidclass`, `hdc`, `scsiadapter`, `volume`, `processor`) behind a tested guard; `Toggle` enables/disables non-protected devices via `SetupDiCallClassInstaller(DIF_PROPERTYCHANGE)`.
- **Registry (`regedit`):**
  - Browses `HKCU`, `HKLM`, `HKCR`, `HKU`, formats all 6 value types (`REG_SZ`, `REG_EXPAND_SZ`, `REG_MULTI_SZ`, `REG_DWORD`, `REG_QWORD`, `REG_BINARY`), views real Windows DACL permissions (`GetNamedSecurityInfoW` + `LookupAccountSidW`), supports address parsing, recursive search, `Ctrl`-click multi-row selection, and `Del` value deletion with mandatory `.reg` v5.00 backup.
- **Disks (`disks`):**
  - Read-only physical disk and GPT/MBR partition probe (`IOCTL_DISK_GET_DRIVE_LAYOUT_EX`, `IOCTL_STORAGE_QUERY_PROPERTY`, `IOCTL_VOLUME_GET_VOLUME_DISK_EXTENTS` — needs no administrator rights) with a proportional visual Partition Map.
- **Player (`player [file]`):**
  - Loads `mfplay.dll` dynamically on first use (`IMFPMediaPlayer`) for audio/video playback with playlist (`.m3u`/`.m3u8`), sidecar `.srt` subtitle parser & live overlay pill, borderless fullscreen (`Full` / `F` / `F11` / `Esc`), seek bar, volume, and mute.
- **Notifications (`notify`):**
  - `notify <title> <text> [--open <target>]` records to `%LOCALAPPDATA%\WinRust\notifications.tsv` and shows a corner toast card; `notify` alone opens the day-grouped Notification Centre (`Today`, `Yesterday`, `DD.MM.YYYY`).

## Measured

5 runs each on a Ryzen 5 5600H via `build\medium.exe -asis` on isolated settings:

| Metric | Measured |
|---|---:|
| Binary size (`--opt s --lto full`, icon + 15 languages) | **254,464 B** |
| Calculator window up (`calc`) | **19.1 ms** |
| Calculator private memory (`Veil` hardware DDB) | **2.0 MB** (2,004 KB), 114 handles |
| Notepad window up (`notepad-demo`, 2 tabs + `Msftedit.dll`) | **41.9 ms** (4.7 MB, 166 handles) |
| Registry window up (`regedit`) | **15.7 ms** (2.0 MB) |
| Player window up (`player`, `mfplay.dll` not loaded until Play) | **18.6 ms** |
| Events window up (`events`, live `wevtapi` Application query) | **54.7 ms** |
| Devices window up (`devices`, live `SetupDi` + Driver registry) | **98.5 ms** (2.3 MB) |

## Tested

13 automated tests (`blood test apps\chirurgeon`):
- Exact 64-bit & 128-bit calculator math (`2^53+1`, `2^64-1`, `-2^63`, `20!`, `abs(-(2^100+1))-2^100`), live 4-base formatting, precedence, DEG/RAD trig, percent, fractional mod, all 12 unit converter categories + overflow safety, sign toggle, hex auto-prefix, memory overflow, and history.
- Notepad encoding & line-ending round-trips (UTF-8, UTF-8 BOM, UTF-16 LE/BE, ANSI; CRLF/LF/CR), find/replace with caret tracking, go-to-line, font DPI scaling, session restore with unsaved text, closed-tabs stack, dark-mode printing to memory DIB, and explicit **write-safety tests** (simulated partial write / disk full, simulated crash mid-write before `ReplaceFileW`, exclusively locked target file, and external modification conflict detection).
- `.srt` subtitle timestamp parsing & multiline cue lookup, M3U playlist parsing, notification TSV + day grouping, live `wevtapi` publisher query, `SetupDi` device + driver enumeration and 12-class guard plan, physical disk + partition map probe, and full 6-type registry write/read/DACL/search/`.reg`-backup/delete cycle under an isolated `HKCU\Software\zz-nosferatile-chir-test` key (removed after test).

## Notes

- **Disks:** Formatting, resizing, creating, or deleting partitions is intentionally not built (read-only map and facts only).
- **System replacement (`redirect.rs`):** Replacing Windows' own Notepad/Calc/Regedit is intentionally not built.
- Some non-English translations were generated automatically and have not been human-reviewed.
