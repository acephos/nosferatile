# The early programs

Seven programs that run but aren't finished. [pulse](pulse.md), [philtre](philtre.md), [siren](siren.md),
[banshee](banshee.md) and [cautery](cautery.md) are further along and have pages of their own.

What holds for all of them:

- They are in English only.
- Their windows were looked at out of sight, on made-up settings. A real keyboard and mouse, touch and several screens are
  untested.
- They do less than the programs they are measured against, so a faster start says little yet. `tools\bench-suite.ps1`
  takes the numbers; they will be published here when a program does the whole job.

None of them reaches into other programs or listens in on the keyboard, and none loads a driver.

## vena, 361,472 B

    build\vena.exe [folder]

Manages files, in tabs. It is in the middle of being rewritten, so expect faults.

Tried on made-up files, and working: details, lists and icons in three sizes, a details pane, quick look, menus, renaming, new
folders and files, copy, cut and paste, the Recycle Bin, deleting for good, packing and unpacking archives, and undo and redo.

Written but not tested yet: searching with `bloodhound`, looking into archives, small pictures, colour labels, renaming many
files at once, SHA-256 sums, dragging files, the view of the Recycle Bin, and the settings.

Known fault: undoing a copy can leave some of the copies behind.

Missing: icons on the desktop.

## heart, 62,464 B

    build\heart.exe [--dry-run | --overlay | --enable | --disable]

Starts the bar and starts it again after a crash; after three crashes in ten minutes it calls Explorer instead. As the
shell it also starts what belongs to a sign-in, in Explorer's order: the Run keys, the Startup folders and RunOnce, without what
Task Manager has turned off, what is no longer there, or what is listed twice.

- Nothing starts twice in one session, even if Explorer is started as well: both take the job by making the same key in the
  registry, which Windows lets only one of them make.
- RunOnce entries go before they run, or after a successful start if their name begins with `!`. In safe mode only those
  with `*` run, and nothing else starts.
- Run with an administrator's rights beside plain ones, it starts none of this: every program would get those rights.
- `--dry-run` lists all of it, with the reason for what would be left out, and starts nothing.

Tested with a made-up registry and folders, never as the real shell. Missing: its keys (Win+D, Win+E) and Store apps that
start at sign-in. It still opens a console window.

## diadem, 86,528 B

    build\diadem.exe

A bar with a start menu, buttons for programs and open windows, and a page with clock, battery, processor and memory.

Missing: a bar on every screen, sliders for sound and brightness, and a calendar.

## humours, 95,744 B

    build\humours.exe [display | sound | power | network | apps | personalization | about | --nightlight]

Settings: volume, night light and power plan can be changed; screens, network, installed programs and the PC are only shown.

Missing: resolution and refresh rate, Wi-Fi, Bluetooth, proxies, and removing programs.

## chirurgeon, 147,968 B

    build\chirurgeon.exe [calc | notepad [file] | regedit | disks | devices | events | notify <title> <text>]

A calculator with standard, scientific and programmer's modes, exact whole numbers, a unit converter and a history; a notepad;
and views of the registry, drives, devices and the newest events.

Missing: changing and searching the registry, keyboard shortcuts, tabs and line breaks in the notepad, and a player for sound and
video.

## phlebotomy, 85,504 B

    build\phlebotomy.exe [--status | --apply | --undo] [base | updaters | ntfs | dns | background | vbs]...

Turns off Windows services and settings, blocks advertising servers in the `hosts` file, and undoes all of it. Each
change is written down before it is made; a damaged record stops it, and a `hosts` file it can't read stays as it is.

Tested on made-up folders. No real service has been changed with it yet. Missing: scheduled tasks and exclusions in Defender; it
says so and changes nothing. `updaters` refuses unless something else keeps the programs up to date.

## transfusion, 50,688 B

    build\transfusion.exe --dev-download <run_id> <artifact_id>
    build\transfusion.exe --verify <file> <sha256>

Downloads test builds of Nosferatile from GitHub with the sign-in that git has stored, and checks sums. The download
itself hasn't been tried.
