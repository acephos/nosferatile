# sigil: every shortcut in one window

`sigil` lists all 94 shortcuts of WinRust's programs, those not yet rewritten included, and changes them. Click a row
and press the keys; "+Win" stands in for the Windows key, which Windows would act on itself. Right click offers the
same, "Disable" and "Reset to default". Typing searches by name, program or keys (`ctrl+t`). `sigil topbar` opens on one
program (or `rust-search`, `rust-explorer`, `rtaskmgr-win32`, `photoview`, `wiztree`), and `sigil --all` also shows
programs that aren't installed. A second start only turns the page of the window that is open already.

What you choose is kept in WinRust's own `%APPDATA%\WinRust\shortcuts.txt`, as nothing but the changes, so both programs
can be used in turn. Before each change it reads the file again, behind the same lock as the original: two of them
saving at the same time lose nothing.

## Different from rust-shortcuts on purpose

- It finds the rewritten programs too, in `Program Files\Nosferatile`.
- A second after the last movement it gives back the memory it paints on, half of all it holds. The caret of the search
  blinks without anything else being painted.

## Measured against rust-shortcuts 0.9.1

`tools\bench-sigil.ps1`, medians of 7, out of sight. "Worked" is after 12 rounds of scrolling, searching and jumping about.

| | rust-shortcuts | sigil |
|---|---:|---:|
| Program size | 736,768 B | **143,360 B** |
| Window up | 16.9 ms | **11.9 ms** |
| Private memory at rest | 2.6 MB | **2.0 MB** |
| Private memory while moving | 2.8 MB | **2.0 MB** |
| Processor time, whole run | 422 ms | **219 ms** |

`visage.Veil` backs the window with a hardware-compatible GDI bitmap (`CreateCompatibleBitmap`) and blends anti-aliased rounded corners via a tiny reusable corner strip, eliminating the full-window CPU DIB overhead.

## Checked, and not

`tools\etch.ps1` gives both programs the same clicks and keys in 29 ways and compares the files they leave behind: no
difference. It also has five of them, of both kinds, save into one file at once. The unit tests of the original are
carried over.

Not tested: a real keyboard and mouse, touch, input methods, screens with different scales, and high contrast.
