# familiar: comes when called, and fetches

    build\familiar.exe                  waits for its keys
    build\familiar.exe --autostart      has Windows start it when you sign in

Alt+Space or Win+S calls it, on the monitor with the pointer; Win+R calls it to run a command. All three can be changed in
WinRust's settings. While WinRust's bar runs, the ones with the Windows key are the bar's, as with the original.

It finds apps by any part of their name or its first letters, files on all drives with an index, and answers a few
things itself: sums (`7*(3+4)`), pages of Windows' settings, Control Panel, `kill <name>`, and `text:<words>` for what is
inside files. With nothing typed it shows what was opened lately. Letters typed with an English or a Russian keyboard
by mistake for the other are understood.

| Key | |
|---|---|
| Enter, Ctrl+Enter | open, show in its folder |
| Shift+Enter, right click | menu: administrator, copy the path, Start list, pin, rename, recycle bin, delete forever |
| Tab | closes a sum's brackets; in Run completes the selected line |
| Ctrl+Shift+Enter | in Run: as administrator |
| Ctrl+Shift+I | gives a drive an index that has none |

Search needs a service for each drive: bloodhound's, or else WinRust's own, which it can ask too. `text:` needs
bloodhound's. History, pins and the Start list are the same files WinRust has, so both can be used in turns.

**Delete forever + clean registry** first counts the files and looks through `HKCU\Software` and `HKLM\SOFTWARE` for what
points at them and at nothing else, and shows both. Only then can it be confirmed; Enter alone cancels. The registry is
left alone unless every file is gone and a copy of the entries was saved as a `.reg` file in
`%LOCALAPPDATA%\Nosferatile\registry-backups`. Links are removed, not followed. Windows' own folders are refused, also when
a link leads to them.

## Mods

The files in `%APPDATA%\WinRust\mods` that WinRust's launcher runs work here, too: `.txt` with commands, hotkeys and programs
to start, and `.rhai` scripts with everything WinRust's page about mods describes. `lib\grimoire` runs the scripts. They can't
start programs or reach files other than their own settings, memory and log, and get only what they ask for in their first
lines. A `.txt` mod can start any program. All ten mods in WinRust's store were run side by side in both launchers and showed
the same, apart from readings such as the processor's load. Of 715 small scripts, 686 gave the very same output as Rhai itself;
the others differ in line numbers, the names of unnamed functions, and details of errors that a script catches.

As with the original, **an administrator gets no mods**, because any program could write there. With Windows' User Account
Control switched off that is everybody who may administer the PC.

## The stores and the report

`mods` opens the store for mods, `apps` the one for programs, `issue` a form for a report. All three are windows of familiar
itself, in the look chosen in WinRust. The lists come from WinRust's place on GitHub, over HTTPS alone. A mod counts as checked
only if the list of sums carries the moderators' signature, and is refused when it has changed since. An app has to match its
approved entry in name, place and sum, must not be on the list of forbidden ones, and only then replaces the version before,
all at once. Paths in an archive that lead out of the app's folder are left out. A report opens in the browser with all that
was written; nothing is sent from here.

`tools\summon.ps1 -Part stores` tries all of it with a copy that asks a folder on this PC instead of GitHub
(`tools\summon\standin.ps1`); the real program has no switch for that.

## Different from rs-launcher on purpose

- The three windows look alike, and the one for reports can be closed with Esc, walked with Tab and sent with Ctrl+Enter.
- A mod's log is added to, not written anew each time. A mod that doesn't load says so once and doesn't keep the others.
- Text expansions listen to the keyboard without a hook, which guards of games look at.
- A registry entry that can't be put in the copy is not deleted, and one that has changed since it was shown stays.
- Every letter is searched for at once; the original waits a moment first. Whoever types faster than the search gets
  only the last answer.
- It opens with its rows already there, so it doesn't change its height right after.
- Letters are sharp on every monitor, whatever its scaling.
- It never ties its input to another window's to get in front. Vanguard and other guards of games look at such things.
- An app that a drive's index knows but Windows' list doesn't still opens; one that is gone isn't shown.

## Measured against rs-launcher 0.9.1

Medians of 7, taking turns, after one warm-up, out of sight, with the same Start menu. `tools\bench-familiar.ps1`
repeats this.

| | rs-launcher | familiar |
|---|---:|---:|
| Program size | 7,097,856 B | 588,800 B |
| Ready after its start | 15.4 ms | 12.7 ms |
| On screen after the key | 110.2 ms | 17.6 ms |
| Rows after the first letter | 133.1 ms | 23.9 ms |
| Private memory, waiting | 4.4 MB | **4.6 MB**, worse |
| Private memory, with rows | 12.0 MB | 9.6 MB |
| Private memory, sent away again | 12.0 MB | 8.2 MB |
| Processor time, whole run | 625 ms | 375 ms |
| Mod store on screen, median of 5 | 39.0 ms | 32.7 ms |
| Mod store with its list from GitHub | 247 ms | 104 ms |
| Private memory with that list | 10.9 MB | **11.0 MB**, worse |
| Private memory, store closed again | 10.9 MB | 8.3 MB |
| Looking through the registry, median of 3 | 14.3 s | 3.8 s |
| Processor time for that | 24.2 s | 13.4 s |

`--opt z` made it a tenth smaller, but slower (438 ms).

Before it had mods, stores and the report, familiar was 305,152 B.

The store is `tools\bench-familiar.ps1 -Store`; how long the list takes depends on the line to GitHub. The registry (330,000 keys here) is `tools\bench-familiar.ps1 -Doom`; nothing gets deleted. Four threads share it, and keys
whose longest name and value are too short for the path aren't read. More threads only wait for each other in Windows.

## Checked, and not

`tools\summon.ps1` calls it on a desktop out of sight, with made-up settings, histories and files, and goes through nearly
all of the above. Not tested: its keys while no other launcher has them, input methods for Chinese, Japanese and Korean, a
touch screen, several monitors with different scaling, giving a drive an index for real, starting something as administrator,
a mod that presses keys or moves windows for real, text expansions with a real keyboard, and installing a real app from the store.
