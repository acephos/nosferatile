# phlebotomy

Reversible Windows optimizer and debloater across all seven groups (`base`, `updaters`, `defender`, `ntfs`, `dns`, `background`, `vbs`) with direct SCM/Registry APIs, scheduled tasks, Defender exclusions, hosts ad/tracker blocking, crash-safe append-only undo journals, and 15 languages.

    build\phlebotomy.exe [--status | --apply | --undo] [base | updaters | defender | ntfs | dns | background | vbs]...

## What it does

- **Dry-run plan by default:** Running without `--apply` or `--undo` inspects services, registry policies, scheduled tasks, and candidate Defender paths without changing anything.
- **All 7 groups:**
  - `base`: 12 telemetry services (distinguishing `delayed-auto` from `auto` and ignoring kernel drivers), 23 privacy/bloat registry policies (leaving non-DWORD values untouched), and 9 Windows telemetry scheduled-task prefixes.
  - `updaters`: Registers a hardened weekly `\WinRust\Update apps` task (resolving `winget.exe` from the installed Store package, never user-writable `PATH`) before disabling 9 third-party updater services and 14 updater scheduled-task prefixes (browsers stay untouched; refuses if `winget` is absent).
  - `defender`: Auto-detects existing build caches (`.cargo`, `.rustup`, `.nuget\packages`, `.gradle\caches`, `.m2\repository`, `npm-cache`, `pip\cache`, `Yarn\Cache`, `pnpm\store`), Epic Games, and Steam libraries (parsing `HKCU\Software\Valve\Steam\SteamPath` + `libraryfolders.vdf`), plus `cargo.exe`/`rustc.exe`, adding only missing exclusions via `Add-MpPreference` and rolling back on error.
  - `ntfs`: `NtfsDisableLastAccessUpdate` and `NtfsDisable8dot3NameCreation`.
  - `background`: Store background apps, Delivery Optimization, Startup delay, and Defender scan CPU priority.
  - `vbs`: Opt-in VBS/HVCI toggles.
  - `dns`: Appends an ad/tracker `0.0.0.0` blocklist to `hosts` (excluding all Microsoft domains), preserving non-UTF-8 bytes, read-only attributes, and user lines byte-for-byte on undo.
- **Atomic undo journals:** Every original state is flushed to `%ProgramData%\winrust-debloat\undo*.txt` *before* the change is applied; failed writes truncate the journal entry; exclusive file locking prevents overlapping runs; a damaged/torn journal refuses to run; and `--undo` validates every line against a strict allowlist before replaying in reverse order.
- **15 languages:** Embedded translations via `litany` (`en` + 14 languages).

## Measured (Windows 11, `--opt s --lto full`, 15 languages)

| Metric | `phlebotomy.exe` |
| --- | --- |
| Binary size | **107,008 B** |
| Read-only plan (`phlebotomy ntfs`, median of 5) | **5.0 ms** |
| Unit tests (`blood test apps\phlebotomy`) | **5/5 passed** |
| Translations (`tools\litany.ps1 -App phlebotomy -Check`) | **15 texts in 14 languages** |

## Scope & caveats

- Journal append/rollback/locking, allowlist validation, hosts byte-for-byte round-trip, `delayed-auto` detection, scheduled-task CSV/XML parsing, Steam `libraryfolders.vdf` parsing, and PowerShell single-quote escaping are verified by automated tests against isolated temp files and volatile HKCU test values.
- Live `--apply` against real host services, scheduled tasks, Defender preferences, or `hosts` is intentionally not executed during automated testing on this machine.
