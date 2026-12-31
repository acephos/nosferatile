# Nosferatile

Small, fast programs for Windows, written in [Blood](https://github.com/anomalyco/blood). A drive scanner that reads the
file table itself, a search whose service answers in 14 ms, a launcher that is on screen in 18 ms: each one is a single file, and
most are under 150 KB.

It is an experiment in how little a program can cost. Every program works on raw memory and calls Windows directly, without
the lists, text and printing of the standard library. What didn't measurably help was thrown out again.

## The programs

Eight are finished:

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

Six more are nearly there. pulse, vena, philtre, siren, banshee and cautery have 15 languages, tests and measurements, and their
pages say what they can't do yet. The last four have only been tried on made-up settings, and still need a thorough second look.

The other six are early versions. They are in English only, do less than they are meant to, and have had less testing. [docs/suite.md](docs/suite.md) says what is missing in each.

| Program | What it does so far | Size |
|---|---|---:|
| [pulse](docs/pulse.md) | shows what runs, what it uses and what starts by itself, and ends it | 351,744 B |
| [vena](docs/vena.md) | manages files, in tabs | 399,872 B |
| [philtre](docs/philtre.md) | sets how the bar and its dock look | 171,520 B |
| [siren](docs/siren.md) | shows the words of the song that is playing | 162,304 B |
| [banshee](docs/banshee.md) | shows what is playing, on the bar | 152,576 B |
| [cautery](docs/cautery.md) | lists Store apps that came with Windows, and removes them | 86,528 B |
| diadem | a bar with open windows and a start menu | 86,528 B |
| heart | keeps the bar running and starts what belongs to a sign-in | 62,464 B |
| humours | sound, power, night light and facts about the PC | 95,744 B |
| chirurgeon | calculator and unit converter, notepad, and lists of drives, devices and events | 147,968 B |
| phlebotomy | turns off Windows services nobody asked for, and back on | 85,504 B |
| transfusion | downloads test builds and checks them | 50,688 B |

## Measured

The finished ones, pulse and vena, against the Rust programs with the same job in WinRust 0.9.1, on a Ryzen 5 5600H.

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
| pulse | window up | 36.5 ms | **26.6 ms** |
| | processor time a second, once it runs | 13.0 ms | **8.9 ms** |
| vena | window up, folder with 20 files | 107.7 ms | **23.0 ms** |
| | private memory at rest | 8.8 MB | **5.5 MB** |

Not everything got better. familiar holds 4.6 MB while it waits, against 4.4; sigil 4.3 MB while something moves, against
2.8; vena 9.4 MB just after drawing, against 8.9; and what bloodhound learns about the insides of files takes 2.6 MB on disk,
against 1.6. Each program's page has all of
its numbers, how they were taken, and what hasn't been tested.

## Where the speed comes from

- **Drives are read, not walked.** `leech`, `arteria` and `bloodhound` read NTFS's file table in large blocks, several at a
  time, and take it apart as it arrives. On C: the reading alone takes 156 of the 179 ms.
- **Memory grows in place.** Address space is set aside once and filled as needed, so nothing is copied when a list grows.
- **Names are compared sixteen letters at a time**, and a path is only worked out if the name could still make the page.
- **Its own engines.** `ichor` reads PDF, RTF and Office files, and `grimoire` compiles and runs scripts written in Rhai's
  language.
- **Nothing runs without need.** Services sleep until asked, and `sigil` and `vena` give back the memory they
  paint on a second after the last movement.

## Still to come

- pulse and vena: what their pages list as missing, above all the desktop with its icons and wallpaper.
- philtre, siren, banshee and cautery: what their pages list as missing, and tests with real players and screens.
- The six early programs: the rest of what they are meant to do, 15 languages, and measurements worth publishing.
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
| `lib/hemogram` | reads processes, memory, drives, network and graphics card for `pulse` |
| `probes` | small programs for work on `ichor`, `grimoire` and `hemogram` |
| `tools` | tests, measurements, and the steps after a build |

## Languages and settings

Nearly everything the finished programs and the six after them show comes in 15 languages. Czech and Korean, and part of the others, were translated by a machine and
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
