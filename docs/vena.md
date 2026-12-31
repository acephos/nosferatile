# vena: file manager

    build\vena.exe [folder or file] [--new-window] [--select path] [--preview file] [--bin]

Manages files, in tabs. `--select` opens the folder with the file chosen, `--preview` also shows what is in it, `--bin` opens the
Recycle Bin. Explorer's own `/select,path` works too. It comes in 15 languages. What it can't do yet is in the last section.

## What it does

- **Views:** details, list, and icons in four sizes. Columns can be sorted, moved, made wider or fitted; `Ctrl` and the wheel
  change the size. Groups by date or type, per folder or for all.
- **Places:** Home, This PC, drives, network, recent files, the Recycle Bin with what was deleted when and from where, and ZIP
  archives, which open like folders.
- **Left pane:** Quick access, favourites with colour labels, drives and how full they are.
- **Details pane** with a picture and the facts, and **quick look** with `Space`: pictures, texts, and what Windows has a
  preview picture for.
- **Files:** copy, cut, paste, drag, rename, delete to the Recycle Bin or for good, shortcuts, new files from Windows' own
  templates, new file types, and undo and redo. Many files can be renamed at once, by number or by find and replace, with a
  look at the new names first.
- **Archives:** packs and unpacks ZIP; other kinds are unpacked by Windows' own `tar`.
- **Search** in the folder, the drive or everywhere, answered by `bloodhound` if it runs, and by looking through the folders if not.
- **More:** SHA-256 sums compared with the clipboard, folder sizes, terminals of one's own, a list of places to go to, full screen,
  and Windows' own menu when it is wanted.

The keys can be changed in the shortcuts file, for instance with `sigil`. They start out as in Explorer, and `Ctrl+H` shows
hidden files, `Ctrl+M` switches the view, `Ctrl+Shift+C` copies the path.

Settings are in `%APPDATA%\rust-explorer` and `%APPDATA%\WinRust`, which an installed WinRust uses too.

## Files are safe first

- Windows itself copies, moves and deletes, with its own questions about files that are there already.
- Undo puts back exactly what was done, newest first. After a copy it removes only what the copy made: a folder that was there
  before stays, with everything in it.
- Deleting for good always asks first.
- What comes out of a downloaded archive is marked as downloaded too, so Windows still warns about it, and nothing in it can land
  outside the folder.
- Files opened from inside an archive lie in `%TEMP%\nosferatile-vena`. After a day they are cleared away, except those that were
  changed.

vena doesn't reach into other programs. It never sets itself up as Windows' file manager: folders open in Explorer as before.

## How it works

- **A folder is read in one go**, in large pieces, straight into a table of its own. Names are kept once, and what the list is
  sorted by is worked out once for each name.
- **Only what is on screen is drawn**, and only what is on screen gets its picture, on a thread of its own.
- **Slow work has threads of its own:** reading folders, sizes, sums, pictures, archives and searches. A drive that doesn't answer
  doesn't hold up the window.
- **The picture it draws on is given back** a second after the last change. That takes 3.8 of 9.4 MB away, and the next movement
  makes a new one.

## Measured

Against `rust-explorer` from WinRust 0.9.1, on a Ryzen 5 5600H, out of sight, on settings of their own. Medians of 3 runs each in
turn, `tools\bench-vena.ps1`.

| | rust-explorer | vena |
|---|---:|---:|
| Size | 5,687,808 B | **399,872 B** |
| Window up, folder with 20 files | 107.7 ms | **23.0 ms** |
| Window up, `System32` | 157.0 ms | **26.8 ms** |
| Private memory at rest, 20 files | 8.8 MB | **5.5 MB** |
| Private memory at rest, `System32` | 9.3 MB | **5.8 MB** |
| Private memory just after drawing, 20 files | **8.9 MB** | 9.4 MB |
| Handles, 20 files | 541 | **235** |
| Processor time in the first 2.2 s, 20 files | 250 ms | **78 ms** |

The first picture has all names, dates and sizes. The files' icons follow within 60 ms; `rust-explorer` already has them in its first
picture, which comes later. vena's window was the larger one, 1180 × 740 against 1000 × 660.

`rust-explorer` can also be the desktop itself, which vena can't yet. Part of the difference in size comes from that.

In 60 changes of folder and view, 30 new tabs and 40 menus, memory grew by 0.3 MB at the start and then stayed as it was. The number
of handles didn't change.

## Tested

13 tests of its own. Sixteen kinds of work on files were tried on made-up ones, each in a new folder, and the outcome compared:
renaming, new files and folders, copying, moving, merging folders, the Recycle Bin, deleting for good, packing, unpacking, and undoing
these. So were the mark on unpacked files and the clearing of `%TEMP%`. The views, menus, cards, search, a light look, ten of the languages and 150 % size were looked at out of sight.

Not tried: dragging with a real mouse, touch, several screens, network drives, phones and cameras, files that are only online,
sharing, Pin to Start, a picture as the wallpaper, new file types, emptying the Recycle Bin, and more than one archive at a time.

## Missing

- The desktop: icons, groups of icons, wallpaper and slide show.
- The list of pinned folders on the taskbar button, and taking over what is pinned in Explorer at the first start.
- A progress window of its own; copying shows Windows' one.
- Scrolling that glides, and an own list of programs to share with.
- Turning off the small arrow on shortcuts.
- Several archives are unpacked one after another, not at once.
- The translations that weren't taken over were made by a machine, and nobody has checked them.
