# crimson: videos as the wallpaper

`crimson` plays what WinRust's settings write to `%APPDATA%\WinRust\wallpaper.txt`: one video for all screens or each its
own, its volume and speed, whole or cut to fill the screen. It follows that file twice a second, rests while a window
fills the screen or a game is played, lets the same video be heard only once, and ends when nothing is chosen.

The playing is done by Windows' own media engine, as in the original: a video codec isn't something to write again. The
player's window goes behind the desktop's icons in one of three ways, depending on Windows. Nothing is put into Explorer:
the window belongs to `crimson` and only has Explorer's as its parent, and what happens there is listened to from outside.

## Different from rs-wallpaper on purpose

- It plays on Explorer's desktop of Windows 11 24H2 and later. The original 0.9.1 showed nothing there in the test: such
  a window needs a program that says it knows Windows 8 or later, and its file has no such note. On the desktop of
  WinRust's own file manager both play.
- After ten seconds without anything to see it gives its physical memory back. The video goes on where it was.
- The graphics driver works without threads of its own, which cost more than all the rest.
- It lists the screens when Windows says they changed and every half minute, not twice a second. And it puts its windows
  back in order when any program moved them, not only Explorer.

## Measured against rs-wallpaper 0.9.1

`tools\rite.ps1 -Measure -Video loud`: a 720p video with sound, muted, on a 2560x1440 screen, out of sight, two runs each. Windows' own
player makes up nearly all of it. Cycles are used here because Windows' processor times are too coarse for this.

| | rs-wallpaper | crimson |
|---|---:|---:|
| Size of the file | 276,992 B | 64,512 B |
| Million cycles to start | 1,351 and 1,360 | 1,254 and 1,242 |
| Million cycles for 5 s of playing | 999 and 882 | 455 and 435 |
| Million cycles for 5 s of resting | 24 and 25 | 14 and 14 |
| Private memory while playing | 98.4 and 97.2 MB | 96.6 and 96.7 MB |
| Private memory at rest | 97.6 and 96.3 MB | 95.5 and 95.6 MB |
| Physical memory at rest | 95.8 and 95.9 MB | 4.0 and 3.7 MB |
| Threads while playing | 49 and 51 | 45 and 45 |

The private memory is all but the same: it is the media engine's and the graphics driver's.

## Checked, and not

`tools\rite.ps1` makes videos of plain colours and a desktop out of sight that behaves like Explorer's of three Windows
versions, and looks at what is on it: loops, changed settings, bars and cuts, a screen's own video, resting and going on, icons and a
whole desktop made anew, a second start. With `-Retry` a file that is missing at first. The unit tests of the original are carried over.

Not tested: Explorer's real desktop, which would have changed the wallpaper of this PC, sound that is really heard, several
screens at once, a graphics card that is reset, two graphics cards, and videos on a network drive.

## A few lines that aren't Blood

`crossing.c` tells Windows where six of the functions are, which Blood 0.0.28 can't. They are all written in Blood.
