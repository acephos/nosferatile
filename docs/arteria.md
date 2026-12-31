# arteria: a drive drawn as a map

    build\arteria.exe [D:]

Shows one folder at a time, everything in it as large as the space it takes. Click a folder to open it, a
file to show it in the file manager; Ctrl+click shows a folder there too. Right click or Backspace goes
up, Tab to the next drive, F5 reads again, Esc closes. It asks for administrator rights if it lacks them.
It changes nothing on the drive. It remembers where its window was, under
`HKCU\Software\Nosferatile\Arteria`.

## Different from wiztree on purpose

- Names and sizes that don't fit end in three dots instead of being cut off.
- The colours are its own: by name for folders, by ending for files.

## Measured against wiztree 0.9.1

Medians, taking turns, after one warm-up: 5 rounds on C:, 3 on D: (those from before the languages and looks). `tools\bench-window.ps1` repeats this.

| | wiztree | arteria |
|---|---:|---:|
| Program size | 1,059,840 B | **110,080 B** |
| Window up | 29 ms | 18 ms |
| Map drawn, C: | 1,036 ms | 190 ms |
| Map drawn, D: | 2,823 ms (1,026 to 3,113) | 955 ms (944 to 1,191) |
| Private memory, C: | 75.4 MB | 10.3 MB |
| Private memory, D: | 28.9 MB | 8.2 MB |
| Processor time, C: | 438 ms | 78 ms |
| Processor time, D: | 531 ms | 125 ms |

Of the 190 ms, some 175 are the scan that `leech` does as well. The icon is 3 KB of the size.

`tools\leaks.ps1` has it read drives again and again: memory and handles stay level.

## Not tested

- The question for administrator rights itself: everything here ran with them. Without them, and with the
  question already refused, it says so.
- Moving between monitors with different scaling.
- A real drive that isn't NTFS. A build made to walk C: folder by folder works and stays responsive.

## A few lines that aren't Blood

`lib\visage\hinge.c` holds a few short C functions. Windows wants the address of the function that gets
a window's messages, and Blood 0.0.28 can export such a function but not say where it is. Dark menus come from two
functions of Windows that have a number but no name.
`tools\drop.ps1` adds the icon after the build, for the same kind of reason.
