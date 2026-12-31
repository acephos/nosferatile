# bloodhound: finds files, by name or by what is in them

    build\bloodhound.exe [-d X] <words>             names with all the words in them, best first
    build\bloodhound.exe text:<words> [*.ext ...] [C:\folder]
    build\bloodhound.exe -d X --serve [--allow SID] keeps the index of a drive and answers
    build\bloodhound.exe -d X --bench <words>       measures
    build\bloodhound.exe --install [--dry]          a service for each drive, now and whenever Windows starts
    build\bloodhound.exe --uninstall [--dry]        takes them away again

`*` and `?` stand for anything, and then the word means the whole name. Quotes keep a space. `page:2` shows the next
200. With a service running for a drive it answers at once, and needs no administrator rights if `--allow` names the
user. Without any, it reads the drives itself, which takes administrator rights and 0.2 to 1 seconds.

`text:` looks inside text files, Word, Excel, PowerPoint and OpenDocument files, PDF and RTF, for the words exactly as
they stand, in any case. It takes the rest of the line as the folder, which is the user's own unless named, and shows
the newest 100. `%APPDATA%\WinRust\search-exclude.txt`, the same list the original has, keeps things out of all results.

`--install` needs administrator rights. It copies the program to `C:\Program Files\Nosferatile`, where only administrators
can change it, and adds one task per fixed NTFS or ReFS drive (`bloodhound-C` and so on) that runs it as the system. NTFS drives use the direct MFT fast path; ReFS and other non-NTFS volumes fall back to `track_walk`. Only whoever ran `--install`, or the user named with `--allow`, may ask besides administrators. A task that was turned off stays off. `--dry` shows all of it and changes nothing. The original's services are never touched.

## How it works

- All names lie one after the other in UTF-8, compared sixteen letters at a time. A bitmap leads from a place in the
  file table to its name. That is 7.7 MB for the 173,000 names on C:, second names of files included.
- The service sleeps. It takes in the drive's journal when somebody asks, or once a megabyte of it has gathered.
- A name's path is only worked out if the name could still make the page.
- For `text:` the service names the files, and the program reads them itself, with the rights of whoever asks. It
  remembers a sieve of each file: which runs of three letters it has. Next time most files needn't be opened. That is
  kept in `%LOCALAPPDATA%\Nosferatile`, a few KB for each file, sealed so that damage can't hide a file.
- PDF, RTF and Office files are read by Nosferatile itself, in `lib\ichor`. The original has Windows' own filters do
  PDF, RTF and old Office files, in a process for each file. Where Windows lacks those filters, as here, it finds
  nothing in them.

## Different from rs on purpose

- Shorter names come before longer ones, then shorter paths. The Start menu still comes first; Windows' own copies
  (WinSxS and the like), the recycle bin and `Windows.old` come last.
- The index is never saved; the service reads the drive again when it starts.
- 200 to a page also with `-d`, where the original shows 100. `page:` may stand anywhere.
- What `--bench` measures is told in English only.

## Measured against rs 0.9.1

From command to finished answer, C: and D: together, both with their services; medians of 25, taking turns.
`tools\bench-hound.ps1` repeats this.

| | rs | bloodhound |
|---|---:|---:|
| Program size | 1,313,792 B | **151,552 B** |
| No hit | 30.5 ms | 14.3 ms |
| `kernel32.dll` | 30.3 ms | 14.5 ms |
| `*.dll` | 26.3 ms | 16.6 ms |
| `e` (over 100,000 hits) | 35.9 ms | 21.1 ms |
| Private memory, service for C: | 28.6 MB | 9.0 MB |
| Private memory, service for D: | 18.6 MB | 7.0 MB |

Inside files; medians of 7, taking turns, files already in Windows' memory. "First" is with nothing learned yet.
`tools\bench-feast.ps1` repeats this.

| | rs, first | bloodhound, first | rs, again | bloodhound, again |
|---|---:|---:|---:|---:|
| Own folder, two words | 60 ms | 35 ms | 49 ms | 25 ms |
| WinRust's source, no hit | 58 ms | 37 ms | 38 ms | 25 ms |
| WinRust's source, 100 hits | 39 ms | 27 ms | 37 ms | 23 ms |
| `C:\Program Files` | 113 ms | **62 ms** | 82 ms | **31.5 ms** |

What it learned about `C:\Program Files` takes **1.28 MB** (`1,343,488 B`), where the original's takes **1.6 MB**. `lib\ichor` decodes PDF (`FlateDecode`, `ASCIIHexDecode`, `ASCII85Decode`, `RunLengthDecode`, and 2-stage filter chains, skipping encrypted `/Encrypt` PDFs cleanly), RTF, and Office files natively.

The search alone, on C:, as each program's own `--bench` tells it: `kernel32` 5.9 against 0.4 ms, `e` 9.0 against 6.8,
`*.dll` 2.8 against 2.2. The original's services had been running since logon, bloodhound's for seconds.

With the search inside files added, clang stopped putting memory reads in place, and all of this took two to three
times as long. `env.ps1` tells how that is undone, for 3.5 KB.

## Checked, and not

`tools\kennel.ps1` compares whole results with the original's for eleven questions on D:, and watches the service follow
files that are made, renamed, moved, linked and deleted, 21,000 at once with `-Flood`. It also sends callers that say
nothing, lie or leave early. `tools\feast.ps1` puts 32 questions about made-up files of every kind to both, twice, and
damages what was learned. `tools\gag.ps1` feeds the document readers spoiled files, millions of them. Unit tests also cover `track_walk` (non-NTFS / ReFS directory-tree indexing) and PDF stream filters / encrypted-PDF handling. Not tested: `--install` for real (Windows found its tasks valid without adding them), Office files from before 2007 apart from a few that came with Windows, `--allow` with a user who isn't an administrator, a live formatted ReFS volume, and a service running for days.
