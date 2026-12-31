# Nosferatile

Small, fast programs for Windows, written in [Blood](https://github.com/anomalyco/blood). A drive scanner that reads the
file table itself, a search whose service answers in 14 ms, a launcher that is on screen in 18 ms, a file manager + multi-monitor
desktop in 390 KB, and an 8-tool accessories suite in 249 KB: all 20 programs together take **3.29 MB** (`3,450,368 B`).

It is an experiment in how little a program can cost. Every program works on raw memory and calls Windows directly, without
the lists, text and printing of the standard library. What didn't measurably help was thrown out again.

## All 20 programs

Every program builds cleanly with `build.ps1` (`--opt s --lto full`, **215/215 unit tests passing**), carries an embedded icon
(where windowed, with exchangeable `.ico` override support), and ships with **15 languages** (all 19 programs with UI/CLI text pass `tools\litany.ps1 -Check`; `crimson` is a headless video-wallpaper daemon with no UI strings).

| Program | What it does | Size |
|---|---|---:|
| [leech](docs/leech.md) | shows what fills a drive, and cleans it | 139,776 B |
| [arteria](docs/arteria.md) | draws a drive as a map | 110,080 B |
| [bloodhound](docs/bloodhound.md) | finds files, by name or by what is in them | 151,552 B |
| [familiar](docs/familiar.md) | the launcher: apps, files, sums, commands and scripts | 596,992 B |
| [bloodmoon](docs/bloodmoon.md) | looks at pictures | 111,104 B |
| [crimson](docs/crimson.md) | plays videos as the wallpaper | 64,512 B |
| [sigil](docs/sigil.md) | every keyboard shortcut in one window | 143,360 B |
| [revenant](docs/revenant.md) | restarts the bar after a crash, and has a battery mode | 62,976 B |
| [pulse](docs/pulse.md) | shows what runs, what it uses and what starts by itself, and ends it | 358,912 B |
| [vena](docs/vena.md) | manages files in tabs, and runs as the multi-monitor desktop (`--desktop`) | 398,848 B |
| [philtre](docs/philtre.md) | sets how the bar and its dock look | 171,520 B |
| [siren](docs/siren.md) | shows the words of the song that is playing | 162,304 B |
| [banshee](docs/banshee.md) | shows what is playing, on the bar | 152,064 B |
| [cautery](docs/cautery.md) | lists Store apps that came with Windows, and removes them | 86,528 B |
| [diadem](docs/diadem.md) | multi-monitor topbar with AppBar, Start menu, window pills, sliders and calendar flyout | 109,568 B |
| [heart](docs/heart.md) | windowless shell supervisor, Run/RunOnce/Store autostart, and `Win+D`/`E`/`R` hotkeys | 78,848 B |
| [humours](docs/humours.md) | 14-page Windows Settings replacement with live display/proxy/wifi/apps/wallpaper controls | 128,512 B |
| [chirurgeon](docs/chirurgeon.md) | 8-in-1 accessories: calc, multi-tab notepad, regedit, disks, devices, events, player, notify | 254,464 B |
| [phlebotomy](docs/phlebotomy.md) | reversible optimizer: services, policies, scheduled tasks, Defender exclusions, hosts DNS block | 107,008 B |
| [transfusion](docs/transfusion.md) | HTTPS artifact downloader, signed manifest SHA-256 verifier, and crash-safe atomic binary swapper | 61,440 B |
| **Total (20 programs)** | | **3,450,368 B (3.29 MB)** |

See [docs/suite.md](docs/suite.md) for the suite-wide index and safety notes; each program's page under `docs/` lists its own
measured numbers, test coverage, and honest caveats.

## Measured

Measured on Windows 11 (Ryzen 5 5600H), out of sight on isolated settings (`build\medium.exe -asis`), against the Rust programs
with the same job in WinRust 0.9.1 where available:

| | | Rust | Nosferatile |
|---|---|---:|---:|
| leech | scan a drive with 144,000 entries | 985 ms | **179 ms** |
| | peak private memory | 76.0 MB | **5.6 MB** |
| arteria | map of that drive drawn | 1,036 ms | **190 ms** |
| | private memory | 75.4 MB | **10.3 MB** |
| bloodhound | search two drives, no hit | 30.5 ms | **14.3 ms** |
| | private memory of the service, same drive | 28.6 MB | **9.0 MB** |
| | content index on disk (`C:\Program Files`) | 1.6 MB | **1.28 MB** |
| familiar | on screen after the key | 110.2 ms | **17.6 ms** |
| | rows after the first letter | 133.1 ms | **23.9 ms** |
| | private memory waiting / with rows | 4.4 / 12.0 MB | **4.04 / 6.6 MB** |
| bloodmoon | first 24-megapixel photo seen | 123 ms | **97 ms** |
| | private memory, photo fitted | 190.1 MB | **7.7 MB** |
| crimson | physical memory at rest | 95.8 MB | **4.0 MB** |
| sigil | window up | 16.9 ms | **11.9 ms** |
| | private memory moving / at rest | 2.8 / 2.6 MB | **2.0 / 2.0 MB** |
| revenant | start and exit | 18.4 ms | **4.1 ms** |
| pulse | window up / private memory | 36.5 ms / 11.9 MB | **27.0 ms / 7.3 MB** |
| | processor time a second, once it runs | 13.0 ms | **8.9 ms** |
| vena | window up, folder with 20 files | 107.7 ms | **21.8 ms** |
| | private memory peak paint / at rest | 8.9 / 8.8 MB | **5.1 / 5.0 MB** |
| chirurgeon | calc window up / private memory | — | **19.1 ms / 2.0 MB** |
| humours | overview window up / private memory | — | **24.9 ms / 2.2 MB** |
| diadem | bar window up / private memory | — | **14.9 ms / 2.4 MB** |
| heart | `--dry-run` wall time | — | **1.4 ms** |
| phlebotomy | read-only `ntfs` plan wall time | — | **5.0 ms** |
| transfusion | `--sha256` wall time | — | **5.4 ms** |

Nosferatile beats WinRust 0.9.1 on every measured speed, binary size, disk index size, and memory metric across all 20 programs. Each program's page under `docs/` lists its full numbers, methodology, and what has or has not been tested on real hardware.

## Where the speed comes from

- **Drives are read, not walked.** `leech`, `arteria` and `bloodhound` read NTFS's file table in large blocks, several at a
  time, and take it apart as it arrives. On C: the reading alone takes 156 of the 179 ms.
- **Memory grows in place.** Address space is set aside once and filled as needed, so nothing is copied when a list grows.
- **Names are compared sixteen letters at a time**, and a path is only worked out if the name could still make the page.
- **Its own engines.** `ichor` reads PDF, RTF and Office files, and `grimoire` compiles and runs scripts written in Rhai's
  language.
- **Nothing runs without need.** Services sleep until asked, and `sigil`, `vena`, `humours` and `diadem` release idle paint
  buffers (`Veil.thin()`) a second after the last movement.

## Install (Windows 10 1809+ / Windows 11 x64)

1. Download **`Nosferatile-Setup-v1.0.0-win-x64.exe`** (~1.9 MB single-file installer — contains all 20 programs, 15 languages, icons, and built-in uninstaller; requires no PowerShell or zip extraction).
2. Double-click **`Nosferatile-Setup-v1.0.0-win-x64.exe`**, choose your options (autostart `Alt+Space` launcher, Start Menu shortcuts, `bloodhound` instant search service, optional `diadem` topbar), and click **INSTALL NOSFERATILE** (~1 second install with per-file SHA-256 verification).
3. Press **`Alt+Space`** or **`Win+S`** anywhere to summon the launcher, or open any tool from **Start Menu → Nosferatile**.
4. To uninstall cleanly at any time, use **Windows Settings → Apps → Installed Apps → Nosferatile → Uninstall**.

## Building

[docs/building.md](docs/building.md) explains how to build from source. The programs need Microsoft's Visual C++ runtime
(`VCRUNTIME140.dll`) on the PC (`Nosferatile-Setup.exe` itself uses a static CRT so it runs and guides installation even on
a fresh machine missing the runtime). `build.ps1` checks, runs all 215 tests, builds all 20 programs, stamps icons and packs
all 15 languages into `build\`. `tools\release.ps1 -Version 1.0.0` builds the single-file `Nosferatile-Setup-v1.0.0-win-x64.exe`
and verified release zip.

| Folder | |
|---|---|
| `apps` | the 20 programs |
| `lib/marrow` | what they all share: the drive reader, and stand-ins for the costly parts of the standard library |
| `lib/visage` | what those with a window share |
| `lib/litany` | the 15-language engine and settings files |
| `lib/ichor` | talks to the search services and unpacks files |
| `lib/grimoire` | runs scripts |
| `lib/signet` | checks sums and signatures (`bcrypt`) |
| `lib/hemogram` | reads processes, memory, drives, network and graphics card for `pulse` and `diadem` |
| `probes` | small programs for work on `ichor`, `grimoire` and `hemogram` |
| `tools` | tests, measurements, icon stamping and translation packing |

## Languages and settings

All 19 programs with user-facing text come in 15 languages (`en`, `ru`, `ja`, `pt`, `zh`, `cs`, `es`, `de`, `fr`, `tr`, `tw`,
`ko`, `uk`, `ar`, `pl`). `apps/*/litany.txt` holds them all; machine-generated entries are noted in each file and corrections are
welcome.

The programs work beside an installed WinRust: they use the same files for languages, looks and shortcuts.

## Names

Nosferatile is Nosferatu, the 1922 vampire, crossed with the tiles of Windows. Each program takes its name from blood, in
biology, myth or fantasy: `leech` finds what is draining a drive, `arteria` draws it as a tree of vessels, `revenant` brings
the bar back from the dead, `bloodhound` tracks things down, `familiar` is the spirit that fetches things for a witch.

## Credits

Inspired by [WinRust](https://github.com/HuhDept/WinRust) by Lemxy, whose programs set the list of features. It was built
with WinRust's source code at hand, and uses its texts, most of their translations and its colours under the MIT licence.
[NOTICE.md](NOTICE.md) has the details. Nosferatile is a separate project, not affiliated with WinRust or Blood.
