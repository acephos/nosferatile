# pulse: task manager

    build\pulse.exe [--tray]

Shows what runs, what it uses and what starts by itself, and ends it, slows it down or turns it off. `--tray` starts it beside
the clock, without a window. It comes in 15 languages. What it can't do yet is in the last section.

## Pages

1. **Processes:** programs with their processes, apart from what runs in the background: processor, memory, drives, network,
   graphics card, and what is odd about them. End one, a group, or one together with all it started; suspend, priority,
   processor cores, efficiency mode, run a new task, search, save the list as CSV.
2. **Performance:** processor (as one graph, per core, or small), memory, each drive, network adapter and graphics card. A
   graphics card can be hidden.
3. **App history:** what programs have used since pulse began to keep count.
4. **Startup:** the entries under `Run` in the registry, and turning them off and on.
5. **Users:** processes by who is signed in.
6. **Details:** every process with its numbers.
7. **Services:** start, stop, restart.
8. **What's slow:** what holds the PC up right now.
9. **Rules:** priority and cores for a program each time it starts, and what to do when one keeps the processor busy.
10. **Settings**
11. **Speed:** the groups `phlebotomy` can turn off, and back on.

Columns can be sorted, moved, made wider and hidden. Settings are in `%APPDATA%\rtaskmgr\settings.ini`, which an installed
WinRust uses too.

## Ending a process

- What is chosen stays chosen while the list sorts itself anew, so `Del` ends the row that was picked.
- Before anything ends, its start time is compared with the one on screen: Windows gives numbers of ended processes to
  new ones, and those are left alone.
- A group ends as a whole after a question that says how many processes it has, with "No" chosen beforehand.
- Processes that Windows can't do without are refused, by name and by Windows' own mark, and so are rules for them.

pulse doesn't reach into other programs, loads no driver, and is no debugger.

## How it works

- Counting has a thread of its own, so the window never waits. One count takes about 5 ms, most of it in Windows.
- The kernel's process list is read in one call and merged with the one before. Paths come from another single call, without
  opening any process.
- The graphics cards' use comes from Windows' performance counters, read directly: 89 µs, against 568 for asking the graphics
  driver.
- Only cells that show something new are drawn. That took the Processes page from 11.7 to 8.9 ms of processor time a second,
  and the picture is the same to the pixel; `tools\pieces.ps1` checks that.
- **Network per process** comes from the kernel's own record of TCP and UDP. Windows' newer source for it lost every event on
  the PC this was written on (Windows 11, build 26200), for every program that asked. It needs administrator rights.

## Measured

Against `rtaskmgr` from WinRust 0.9.1, on a Ryzen 5 5600H, out of sight, on settings of their own. Medians of 5 runs each in
turn, `tools\bench-pulse.ps1`; per second, `tools\bench-steady.ps1`, both at the same time, 5 to 8 seconds.

| | rtaskmgr | pulse |
|---|---:|---:|
| Size | 2,384,896 B | **351,744 B** |
| Window up | 36.5 ms | **26.6 ms** |
| Private memory after 4 s | 11.9 MB | **10.7 MB** |
| Handles | 591 | **301** |
| Processor time, first 4 s | 1,703 ms | **1,281 ms** |
| after that, a second, on Processes | 13.0 ms | **8.9 ms** |
| on Performance | 11.0 ms | **8.8 ms** |
| on Details | 17.2 ms | **14.4 ms** |
| on Settings | 9.4 ms | **5.0 ms** |

An early version, which did far less, was at 179,200 B, 21.3 ms, 7.4 MB, 143 handles and 78 ms for the first 4 seconds. The
languages make up some 66 KB of the size now. Nearly all of the processor time at the start goes into checking the signatures
of the files that run, on a thread that gives way to everything else.

`rtaskmgr` still does more, see below, so part of the difference comes from that.

## Tested

14 tests of its own, and 6 of `lib/hemogram`. All pages were looked at out of sight. Ending, suspending, priority, cores and
rules were tried on processes made for it, startup entries on one made for it, and the Speed page with a stand-in for
`phlebotomy`.

Not tried: starting and stopping a real service, clearing the memory cache, restarting Explorer, starting again as
administrator, the hint that appears under the pointer, high contrast, and a real desktop with several screens.

## Missing

- Startup: scheduled tasks, services and Store apps, and how much each entry slows the start.
- What's slow: how long Windows took to start.
- Performance: neural processors, DrivePool, a graph per NUMA node, a card's DirectX version and slot.
- Speed: profiles for games and work, further cards, and showing what is set already. The Defender group can't be turned off yet:
  pulse then says that nothing was changed.
- What only makes sense together with the bar, as long as `diadem` isn't finished.
- Processes of other accounts can only be ended as far as Windows allows without extra rights. Programs without an icon show none.
- The translations that weren't taken over were made by a machine, and nobody has checked them.
