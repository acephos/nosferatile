# Suite overview

All 20 Nosferatile programs have dedicated pages under `docs/`, automated unit tests (**215/215 passing**), embedded icons
(plus exchangeable `.ico` override loading from `<exe_dir>\<name>.ico` or `%ProgramData%\WinRust\icons\<name>.ico` via `visage.app_icon`), and 15-language packs (all 19 apps with user-facing text pass `tools\litany.ps1 -Check`; `crimson` has no UI text).

None of the 20 programs injects into other processes, installs global keyboard/mouse hooks, attaches debuggers, or loads kernel
drivers.

## The six programs completed in the final pass

| Program | Page | Size | Key metric | Tests | Languages |
|---|---|---:|---|---:|---|
| `chirurgeon` | [docs/chirurgeon.md](chirurgeon.md) | 254,464 B | 19.1 ms calc / 2.0 MB | 13/13 | 96 texts × 14 langs |
| `humours` | [docs/humours.md](humours.md) | 128,512 B | 24.9 ms up / 2.2 MB | 3/3 | 17 texts × 14 langs |
| `diadem` | [docs/diadem.md](diadem.md) | 109,568 B | 14.9 ms bar / 2.4 MB | 2/2 | 24 texts × 14 langs |
| `heart` | [docs/heart.md](heart.md) | 78,848 B | 1.4 ms `--dry-run` | 3/3 | 17 texts × 14 langs |
| `phlebotomy` | [docs/phlebotomy.md](phlebotomy.md) | 107,008 B | 5.0 ms `ntfs` plan | 5/5 | 15 texts × 14 langs |
| `transfusion` | [docs/transfusion.md](transfusion.md) | 61,440 B | 5.4 ms `--sha256` | 2/2 | 12 texts × 14 langs |

In addition, `vena` ([docs/vena.md](vena.md), **398,848 B**, 17/17 tests) integrates `lair.blood` as `vena --desktop`,
rendering a multi-monitor native desktop with async WIC wallpaper decoding, real shell icons, draggable icon group fences, configurable slideshow, right-click context menu, clean shortcut labels, and persistent drag-to-cell coordinates.

## Safety & testing boundary

- Every GUI program was exercised out of sight via `build\medium.exe -asis` on an isolated hidden desktop and visually inspected.
- Registry, filesystem, and undo-journal mutation tests run strictly against isolated `HKCU\Software\zz-nosferatile-*` keys and
  temporary directories under `%TEMP%`, cleaned up immediately.
- Host-wide destructive operations (live service/task/Defender/`hosts` edits, active logon shell replacement, display mode
  switching, Wi-Fi password reads, disk partitioning) are never executed against the host machine during testing.
