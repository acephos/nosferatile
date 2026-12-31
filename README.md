# Nosferatile

Small, fast programs for Windows, written in [Blood](https://github.com/anomalyco/blood). A drive scanner that reads the
file table itself, a search whose service answers in 14 ms, a launcher that is on screen in 18 ms: each one is a single file, most of
them under 150 KB.

It is an experiment in how little a program can cost. Every program works on raw memory and calls Windows directly, without
the lists, text and printing of the standard library. What didn't measurably help was thrown out again.

## The programs

| Program | What it does | Size |
|---|---|---:|
| [leech](docs/leech.md) | shows what fills a drive, and cleans it | 133,120 B |
| [arteria](docs/arteria.md) | draws a drive as a map | 102,912 B |
| [bloodhound](docs/bloodhound.md) | finds files, by name or by what is in them | 145,408 B |
| [familiar](docs/familiar.md) | the launcher: apps, files, sums, commands and scripts | 588,800 B |
| [bloodmoon](docs/bloodmoon.md) | looks at pictures | 110,592 B |
| [crimson](docs/crimson.md) | plays videos as the wallpaper | 64,512 B |
| [sigil](docs/sigil.md) | every keyboard shortcut in one window | 136,192 B |
| [revenant](docs/revenant.md) | restarts the bar after a crash, and has a battery mode | 62,464 B |

Twelve more are planned. Next is `pulse`, a task manager.

## Measured

Against the Rust programs with the same job in WinRust 0.9.1, on a Ryzen 5 5600H.

| | | Rust | Nosferatile |
|---|---|---:|---:|
| leech | scan a drive with 144,000 entries | 985 ms | **179 ms** |
| | peak private memory | 76.0 MB | **5.6 MB** |
| arteria | map of that drive drawn | 1,036 ms | **190 ms** |
| | private memory | 75.4 MB | **10.3 MB** |
| bloodhound | search two drives, no hit | 30.5 ms | **14.3 ms** |
| | private memory of the service, same drive | 28.6 MB | **9.0 MB** |
| familiar | on screen after the key | 110.2 ms | **17.6 ms** |
| | rows after the first letter | 133.1 ms | **23.9 ms** |
| bloodmoon | first 24-megapixel photo seen | 123 ms | **97 ms** |
| | private memory, photo fitted | 190.1 MB | **7.7 MB** |
| crimson | physical memory at rest | 95.8 MB | **4.0 MB** |
| sigil | window up | 16.9 ms | **12.5 ms** |
| revenant | start and exit | 18.4 ms | **4.1 ms** |

Not everything got better. familiar holds 4.6 MB while it waits, against 4.4; sigil 4.3 MB while something moves, against
2.8; and what bloodhound learns about the insides of files takes 2.6 MB on disk, against 1.6. Each program's page has all of
its numbers, how they were taken, and what hasn't been tested.

## Where the speed comes from

- **Drives are read, not walked.** `leech`, `arteria` and `bloodhound` read NTFS's file table in large blocks, several at a
  time, and take it apart as it arrives. On C: the reading alone takes 156 of the 179 ms.
- **Memory grows in place.** Address space is set aside once and filled as needed, so nothing is copied when a list grows.
- **Names are compared sixteen letters at a time**, and a path is only worked out if the name could still make the page.
- **Its own engines.** `ichor` reads PDF, RTF and Office files, and `grimoire` compiles and runs scripts written in Rhai's
  language.
- **Nothing runs without need.** Services sleep until asked, and `sigil` gives back the memory it paints on
  a second after the last movement.

## Still to come

- arteria, bloodmoon: exchangeable window icons.
- leech: a folder walk with several threads.
- bloodhound: ReFS drives, and PDF files that are encrypted or packed in ways other than Flate.

## Building

There are no finished downloads yet; [docs/building.md](docs/building.md) tells how to build it. The programs need
Microsoft's Visual C++ runtime (`VCRUNTIME140.dll`) on the PC. `build.ps1` then checks, tests
and builds everything.

| Folder | |
|---|---|
| `apps` | the programs |
| `lib/marrow` | what they all share: the drive reader, and stand-ins for the costly parts of the standard library |
| `lib/visage` | what those with a window share |
| `lib/litany` | the languages and settings files |
| `lib/ichor` | talks to the search services and unpacks files |
| `lib/grimoire` | runs scripts |
| `lib/signet` | checks sums and signatures |
| `probes` | small programs for work on `ichor` and `grimoire` |
| `tools` | tests, measurements, and the steps after a build |

## Languages and settings

Nearly everything on screen comes in 15 languages. Czech and Korean, and part of the others, were translated by a machine and
nobody has checked them yet; `apps/*/litany.txt` holds them all, and corrections are welcome.

The programs work beside an installed WinRust: they use the same files for languages, looks and shortcuts.

## Names

Nosferatile is Nosferatu, the 1922 vampire, crossed with the tiles of Windows. Each program takes its name from blood, in
biology, myth or fantasy: `leech` finds what is draining a drive, `arteria` draws it as a tree of vessels, `revenant` brings
the bar back from the dead, `bloodhound` tracks things down, `familiar` is the spirit that fetches things for a witch.

## Credits

Inspired by [WinRust](https://github.com/HuhDept/WinRust) by Lemxy, whose programs set the list of features. It was built
with WinRust's source code at hand, and uses its texts, most of their translations and its colours under the MIT licence.
[NOTICE.md](NOTICE.md) has the details. Nosferatile is a separate project, not affiliated with WinRust or Blood.
