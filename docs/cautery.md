# cautery

Bundled Windows Store-app, telemetry scheduled task, OneDrive, and Edge auditor and remover.

## Usage

```text
cautery [--apply | --ask] [--all] [--onedrive] [--edge]
```

- Default (no `--apply` / `--ask`): read-only audit of removable packages, kept everyday apps, and active telemetry tasks. Nothing is modified.
- `--apply`: permanently removes the listed packages, telemetry tasks, and (if requested) OneDrive/Edge. Requires administrator privileges. There is no undo; each removed item is appended to `%ProgramData%\winrust-purge\removed.txt`.
- `--ask`: prints the audit plan, prompts the user to type `YES` before removing anything, and waits for Enter before closing.
- `--all`: includes everyday apps (`IN_USE`, such as Outlook, Teams, OneNote, Phone Link, Media Player, Xbox) that otherwise stay.
- `--onedrive`: also checks for and (with `--apply`) uninstalls `OneDriveSetup.exe` from trusted `SysWOW64` / `System32`.
- `--edge`: also checks for and (with `--apply`) attempts to uninstall Microsoft Edge using the highest numeric version under trusted `Program Files (x86)\Microsoft\Edge\Application`.

## How it reads Windows

- **All-users installed AppX packages:** reads `HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\AppModel\StateRepository\Cache\PackageUser\Data` and `Package\Data` (`PackageType` 1 = Main, 2 = Framework; skips `PackageType` 4 = Resource, 8 = Bundle; excludes system/inbox non-removable entries where `(Flags2 & 0x1000) != 0`). Verified read-only against `Get-AppxPackage -AllUsers`: 67/67 packages match; 66/67 match `NonRemovable` directly on `(Flags2 & 0x1000)` (the single difference, `Microsoft.DesktopAppInstaller`, is unconditionally excluded by `PROTECTED`).
- **Provisioned packages for new users:** reads `HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\Appx\AppxAllUserStore\Applications`. Verified read-only against `Get-AppxProvisionedPackage -Online`: 22/22 packages match with zero differences.
- **Telemetry scheduled tasks:** checks the 9 telemetry task paths in `HKLM\SOFTWARE\Microsoft\Windows NT\CurrentVersion\Schedule\TaskCache\Tree` requiring `Index != 0`. Verified read-only against `schtasks.exe /Query /TN`: 24/24 tasks match with zero differences.
- **Trusted system paths:** resolves `Windows`, `Program Files (x86)`, and `ProgramData` via `GetWindowsDirectoryW` and `SHGetKnownFolderPath` rather than trusting environment variables.
- **Append-only removal log:** opens `%ProgramData%\winrust-purge\removed.txt` with `FILE_APPEND_DATA` (`0x0010_0004`) so successive runs append instead of overwriting earlier entries.

## Measured performance

Measured on Ryzen 5 5600H via `tools\bench.ps1` (medians of 5 rounds after warm-up, with `sync.ps1 lock`):

| Command | Size | Wall time | CPU cycles | Peak WS | Peak private |
|---|---:|---:|---:|---:|---:|
| `cautery.exe` (dry-run) | 86,528 B | **11.4 ms** | 15.5 M | 5.0 MB | **0.8 MB** |
| `cautery.exe --all` (dry-run) | 86,528 B | **11.4 ms** | 15.9 M | 5.0 MB | **0.8 MB** |

## Localization

Ships in 15 languages (`apps/cautery/litany.txt`, 25 strings checked by `tools\litany.ps1 -App cautery -Check`). English and 12 languages are drawn from WinRust's `purge`; Czech (`cs`), Korean (`ko`), and a few missing entries were machine-translated and have not been reviewed by native speakers.

## What is missing / untested

- `--apply`, `--ask`, `--onedrive`, and `--edge` destructive execution paths were not run against the host OS (tested via pure command-plan unit tests and append-log temp-file tests only).
- On Windows builds where `StateRepository\Cache` is unavailable or denied, `cautery` reports `cannot list apps (run as administrator)` rather than falling back to spawning PowerShell.
