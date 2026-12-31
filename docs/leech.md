# leech: what fills a drive, and what it can do without

Reads an NTFS drive's file table directly, so it needs administrator rights. Other drives are walked
folder by folder.

    build\leech.exe D: [--top N] [--depth N] [--logical] [--json]

    build\leech.exe D: --clean                    lists what could go; deletes nothing
    build\leech.exe D: --clean --apply            the first two groups: temporary files and caches
    build\leech.exe D: --clean --apply --safe     only the first group
    build\leech.exe D: --clean --apply --all      everything listed
    build\leech.exe D: --clean --ask              asks what to clean
    build\leech.exe [D:] --restore | --purge | --purge-old

Old installers and large forgotten videos aren't deleted but moved to `X:\.leech-coffin` for 30 days.
`--restore` brings them back, `--purge` frees the space now, `--purge-old` only what is over 30 days old.
`coffin-X.tsv` and `leech-X.log`, beside the program, list what was put aside and what was cleaned.

The cleaner never touches a file that anything has open, and never follows a link out of a folder. In Temp and the
internet cache, what is newer than two days stays. It only empties the recycle bin of whoever runs it.

## Different from rs-du on purpose

- Some files the original lists by their short alias (`APPXDE~3.DLL`) appear under their real name.
- `target` folders also need Cargo's own marker in them, and `node_modules` a lock file beside it. So a
  folder that merely has the name, or an app that ships its own packages, is safe.
- Steam's web cache: only its cache folders, not the cookies beside them.
- Large files in OneDrive, Dropbox and the like stay: moving them would delete them in the cloud.
- `--ask`: anything unclear, such as a number that isn't on the list, does nothing at all.
- The folder walk counts files that Windows compressed; the original's documentation says it shows them as 0.

## Not tested

- The folder walk on a drive that really isn't NTFS: this PC has none. Walking C: and D: instead agrees
  with their file tables, apart from folders Windows protects and files with several names.
- Cleaning old Windows components (DISM), halving the hibernation file, and a real `Windows.old`: all would change this PC.

`tools\rehearse.ps1` runs the cleaner on made-up drives and checks what is gone and what isn't.

## Measured against rs-du 0.9.1

Medians on a Ryzen 5 5600H, taking turns, after one warm-up. `tools\bench.ps1` repeats this.

| | rs-du | leech |
|---|---:|---:|
| Program size | 758,784 B | **139,776 B** |
| Scan C: (NVMe, 1,055,000 slots, 144,000 used) | 985 ms | 179 ms |
| Scan D: (hard disk, 168,000 slots, nearly all used) | 1,022 ms | 931 ms |
| List what could be cleaned, C: | 1,856 ms | 267 ms |
| List what could be cleaned, D: | 878 ms | 820 ms |
| Peak private memory, C: | 76.0 MB | 5.6 MB |
| Peak private memory, D: | 34.7 MB | 3.3 MB |
| Processor cycles, C: | 846 M | 129 M |
| Start and exit (bad option) | 16.9 ms | 11.7 ms |
| Private memory just to start | 1.2 MB | 0.7 MB |

Of the size, 25 KB are the other languages. Before them, the shared settings and the sorted list it was 99,328 B.

The non-NTFS folder walk (`marrow.roam`) distributes top-level subdirectories across up to 4 worker threads with lock-free per-thread buffers merged into `Clot` (unit-tested on multi-folder trees).
`leech` needs Microsoft's Visual C++ runtime (`VCRUNTIME140.dll`) on the PC. The original doesn't.

## Why it can't go much faster

- C: the same reads with no processing at all take about 156 ms, and starting any program about 11 ms.
- D: the disk delivers about 187 MB/s, and the table is 163 MB: about 870 ms.
- A Blood program that does nothing is 33,280 B and uses 0.7 MB.

Going below that means not reading the table: keeping a snapshot and asking NTFS's change journal what
is new. That isn't written.

## What helped and what didn't

| Tried | Result | Kept |
|---|---|---|
| No library lists, text or printing | 136,704 B to 71,680 B | yes |
| No text copies, no check per byte read | 71,680 B to 49,664 B | yes |
| Adding the cleaner and the folder walk | 51,200 B to 96,768 B, scan speed unchanged | yes |
| Closing everything after a reading | 2 KB larger, same speed; without it a window that stays open leaks | yes |
| `--opt s` | 1.5 KB larger than `z`, 45% less processor time | yes |
| `--lto full` | smaller, same speed | yes |
| Memory that grows in place | nothing copied, no doubling | yes |
| Loading the used-slot map only when it pays | saves about four seeks on a full hard disk | yes |
| 256 KB blocks, 8 in flight | smaller settings cost 1 to 6 ms on C: | yes |
| Languages packed as LZMS instead | 5 KB smaller for leech, nothing for the others, and one more of Windows' libraries to load | no |
| 32 reads in flight, other gap sizes | no faster | no |
| `--opt 2`, `--opt 3` | 30 to 40 KB larger, 1 ms faster at most | no |
| `BLOOD_CPU=native`, `--pgo` | larger, no measurable gain | no |
| Linking the exported code by hand | 512 B smaller at best | no |
| Keeping helpers out of line, marking the cleaner cold | no smaller | no |
