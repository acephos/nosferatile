# heart

Desktop shell supervisor, StartupApproved-aware autostart runner, RunOnce executor, Store startup app auditor, and Vanguard-safe hotkey daemon.

    build\heart.exe [--dry-run | --overlay | --enable | --disable]

## What it does

- **No console window:** Linked with `SUBSYSTEM:WINDOWS` (attaches to a parent console only for CLI flags like `--dry-run`, `--enable`, and `--disable`).
- **Crash-safe bar supervision:** Starts `diadem.exe` (or `topbar.exe`) beside `heart.exe` and restarts it if it exits unexpectedly; after three crashes within ten minutes in shell mode, hands the session back to `explorer.exe`.
- **Explorer-compatible autostart:** In shell mode, runs `HKLM\...\Run`, `HKLM\...\WOW6432Node\...\Run`, `HKCU\...\Run`, both Startup folders, enabled Store/MSIX startup tasks (`AppModel\SystemAppData\*\*\State` with state 2 or 4), and `HKCU\...\RunOnce` (honoring `!` delete-after-run and `*` safe-mode prefixes), skipping items disabled in Task Manager (`StartupApproved`), missing executables, duplicates, and our own binaries.
- **Once per session:** Claims volatile session keys (`RunStuffHasBeenRun`, `StartupHasBeenRun`, `NosferatileRunOnceDone`) under `Explorer\SessionInfo\<SessionId>` so neither `heart` nor Explorer launches startup apps twice. Refuses to run autostart when elevated alongside a standard user token.
- **Vanguard-safe shell hotkeys:** Registers `Win+D` (Show Desktop toggle), `Win+E` (launches `vena.exe`, falling back to `explorer.exe`), and `Win+R` (launches `familiar.exe`) via standard `RegisterHotKey` with a 30-second retry timer until Explorer releases them. Zero global hooks, zero injection, zero drivers.
- **15 languages:** Embedded translations via `litany` (`en` + 14 languages).

## Measured (Windows 11, `--opt s --lto full`, icon + 15 languages)

| Metric | `heart.exe` |
| --- | --- |
| Binary size | **78,848 B** |
| `--dry-run` wall time (median of 5) | **1.4 ms** |
| Unit tests (`blood test apps\heart`) | **3/3 passed** |
| Translations (`tools\litany.ps1 -App heart -Check`) | **17 texts in 14 languages** |

## Scope & caveats

- Autostart, RunOnce, Store startup enumeration, hotkey retry state, command splitting, and `.lnk` LinkInfo parsing are verified by automated unit tests against isolated registry hives and temporary folders (`HKCU\Software\zz-nosferatile-heart`, cleaned up immediately).
- Never tested as the active Windows logon shell on this machine (per safety rules, `HKCU\...\Winlogon\Shell` is untouched during testing).
