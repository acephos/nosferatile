# bloodmoon: looks at pictures

    build\bloodmoon.exe [picture or folder]

Shows a picture and leads through the others in its folder, in the file manager's order. A file or folder can be
dropped on it too.

| Key or mouse | |
|---|---|
| Right, Space, Page down / Left, Backspace, Page up | next / previous picture |
| Home, End | first, last picture |
| Wheel, + and - | zoom, the wheel at the pointer |
| 0 or F, 1, double click | fit, 100 %, either |
| Drag, Up, Down | move around |
| R | turn clockwise, on screen only |
| F5, F11 | slide show, full screen |
| Ctrl+C | copy, as a picture and as a file |
| Ctrl+P | print |
| Delete | into the recycle bin |
| Right click | menu, with "Open file location" and "Set as desktop background" |
| Esc | leaves the slide show or full screen, else closes |

It reads what Windows has decoders for: JPEG, PNG, BMP, GIF (animated too), TIFF, and WebP, HEIC and AVIF where
those extensions are installed. It remembers where its window was, under `HKCU\Software\Nosferatile\Bloodmoon`.
Setting a background writes `%LOCALAPPDATA%\Nosferatile\background.bmp`.

## Different from photoview on purpose

- It decodes a photo at the size of the window, and whole only when zoomed in to 100 % or more.
- Esc closes the window when there is nothing else to leave.
- Errors say in words what is wrong.

## Measured against photoview 0.9.1

Three JPEG photos of 24 megapixels in a window of 1280 x 800; medians of 9 rounds, taking turns, after one warm-up.
Times run until the picture's own pixels are in the window. `tools\bench-moon.ps1` repeats this.

| | photoview | bloodmoon |
|---|---:|---:|
| Program size | 1,093,632 B | **111,104 B** |
| Window up | 20 ms | 16 ms |
| First photo seen | 123 ms | 97 ms |
| Next photo, after a pause | 24 ms | 12 ms |
| Next photo, at once | 78 ms | 63 ms |
| Private memory, photo fitted | 190.1 MB | 7.7 MB |
| Private memory at 100 % | 193.8 MB | 71.3 MB |
| Processor time, whole run | 750 ms | 328 ms |

Nearly all of the 71.3 MB is the photo itself: 24 million pixels of three bytes.

## Checked, and not

`tools\moon.ps1` runs it on a desktop out of sight and compares colours: every format, all eight ways a camera can be
held, transparency, animation, zoom, dragging, dropping, copying and deleting. Every run leaves one tiny test picture
in the recycle bin. `tools\press.ps1` checks the file written for a background.

Not tested:

- Printing. This PC's Windows has no print service. The button brings up Windows' own message about it.
- Actually changing the desktop background, and pictures in WebP, HEIC and AVIF.
- Moving between monitors with different scaling, and a slide show running for long.
