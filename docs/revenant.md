# revenant: brings the bar back, and a battery mode

    build\revenant.exe                        keeps watch over the bar (what WinRust starts at logon)
    build\revenant.exe saver on [--dry]       battery mode; --dry only says what it would do
    build\revenant.exe saver off [--dry]

**Watching.** It sleeps until `topbar.exe` ends. After a crash it starts the bar again, by the bar's scheduled
task or else directly, at most three times in ten minutes. If the bar was closed, or keeps crashing, it makes
sure that Windows' own taskbar isn't left hidden. The log is `%LOCALAPPDATA%\Nosferatile\revenant.log`.
It uses the same lock as reshell, so the two never both keep watch.

**Battery mode.** A power plan named SuperSaver (on battery: at most 40% of the processor, no boost, brightness
20%, screen off after a minute, asleep after ten), 60 Hz, and game launchers and Discord closed.

## Different from reshell on purpose

- `saver off` goes back to the plan from before. The original goes to Balanced, whatever was active.
- `saver off` without the battery mode being on does nothing.
- Riot's client stays open while VALORANT or League of Legends runs.
- `--dry` is new.
- It asks Windows directly. The original starts `powercfg` and `taskkill`.
- No console window of its own.

The original's documentation speaks of hotkeys for switching desktops. The program itself has no keyboard hook;
topbar does that now.

## Measured against reshell 0.9.1

| | reshell | revenant |
|---|---:|---:|
| Program size | 396,800 B | 62,464 B |
| Start and exit (bad option), median of 25 | 18.4 ms | 4.1 ms |
| Private memory while watching | 5,872 KB | 920 KB |
| Working set while watching | 9,996 KB | 152 KB |

The memory of reshell is that of the installed one, running since logon; that of revenant was taken after five
seconds, in the build with made-up names. Working set is that small because revenant hands its memory back before
it goes to sleep. The icon is 3 KB of the size.

## Not tested

`tools\seance.ps1` tries everything on a made-up bar, taskbar and launchers, and on pretend power plans and a pretend
screen. Not tried, because each would change this PC: `saver on` for real, the real bar crashing, and restarting it
through its scheduled task. How reshell itself decides when to restart was worked out from its messages, not seen.
