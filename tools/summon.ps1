# Calls the launcher on a desktop out of sight, with settings, histories and files made up for it, and has it do
# everything it can do. Nothing here touches the real settings or the real clipboard. Only one small made-up file
# goes to the Recycle Bin, and it is taken out of there again.
param([string]$Part)
if (Get-Process VALORANT-Win64-Shipping, VALORANT -ErrorAction SilentlyContinue) { 'Valorant is running.'; exit 3 }
$ErrorActionPreference = 'Stop'
$b = "$(Split-Path $PSScriptRoot)\build"; $o = "$b\portraits"; $utf8 = New-Object Text.UTF8Encoding $false
$script:right = 0; $script:wrong = 0
function Assert-That($what, $ok) { if ($ok) { $script:right++ } else { $script:wrong++; "WRONG: $what" } }
if (-not $Part) {
    Add-Type -TypeDefinition ([IO.File]::ReadAllText("$PSScriptRoot\medium\Medium.cs")) -ReferencedAssemblies System.Drawing -OutputAssembly "$b\medium.exe" -OutputType ConsoleApplication
    New-Item -ItemType Directory -Force $o, "$b\summon" | Out-Null
    # They have nothing to do with each other: all at once.
    $parts = foreach ($n in 'rows', 'words', 'run', 'doom', 'looks', 'mods', 'stores') {
        $i = New-Object Diagnostics.ProcessStartInfo 'powershell', "-NoProfile -ExecutionPolicy Bypass -File `"$PSCommandPath`" -Part $n"
        $i.UseShellExecute = $false; $i.CreateNoWindow = $true; $i.RedirectStandardOutput = $true; $i.RedirectStandardError = $true
        $p = [Diagnostics.Process]::Start($i); [pscustomobject]@{ Name = $n; Process = $p; Out = $p.StandardOutput.ReadToEndAsync(); Err = $p.StandardError.ReadToEndAsync() }
    }
    $bad = 0; foreach ($p in $parts) { $p.Process.WaitForExit(); if ($p.Process.ExitCode) { $bad++ }; "$($p.Name): $(($p.Out.Result + $p.Err.Result).Trim())" }
    exit $bad
}
$quiet = "search.open=none`nsearch.win_s=none`nsearch.run=none`n"
# A home of its own for each run: WinRust's settings, and things with marks they leave when they are opened.
function New-Home($name, $files = @{}) {
    $h = "$b\summon\$name"; if (Test-Path $h) { Remove-Item -Recurse -Force $h }
    New-Item -ItemType Directory -Force "$h\WinRust", "$h\things" | Out-Null
    if (-not $files.shortcuts) { $files.shortcuts = $quiet }; if (-not $files.lang) { $files.lang = 'en' }
    foreach ($k in $files.Keys) { [IO.File]::WriteAllText("$h\WinRust\$k$(if ($k -notmatch '\.') { '.txt' })", $files[$k], $utf8) }
    foreach ($n in 'alpha', 'beta', 'gamma') { [IO.File]::WriteAllText("$h\things\$n.cmd", "@echo $n %* > `"$h\$n.mark`"`r`n") }
    $h
}
function Set-Past($h, $names) { $n = 1700000000; [IO.File]::WriteAllText("$h\WinRust\search-history.tsv", (($names | ForEach-Object { "$(($n--))`t$h\things\$_`n" }) -join ''), $utf8) }
function Get-Lines($path) { if (Test-Path $path) { , @([IO.File]::ReadAllLines($path) | Where-Object { $_ }) } else { , @() } }
$script:exe = "$b\familiar.exe"
function Start-It($h, $steps, [switch]$Station, [switch]$Lowly) {
    $i = New-Object Diagnostics.ProcessStartInfo "$b\medium.exe"
    $i.Arguments = (@('-kind:familiar') + $(if ($Lowly) { '-lowly' }) + $(if ($Station) { '-station' }) + @($script:exe, '-') + $steps | Where-Object { $_ } | ForEach-Object { '"' + $_ + '"' }) -join ' '
    $i.UseShellExecute = $false; $i.CreateNoWindow = $true; $i.RedirectStandardOutput = $true; $i.StandardOutputEncoding = [Text.Encoding]::UTF8; $i.WorkingDirectory = $h
    foreach ($v in 'ProgramData', 'APPDATA', 'LOCALAPPDATA') { $i.EnvironmentVariables[$v] = $h }
    $i.EnvironmentVariables['PUBLIC'] = "$h\guarded"
    $p = [Diagnostics.Process]::Start($i); [pscustomobject]@{ Process = $p; Out = $p.StandardOutput.ReadToEndAsync() }
}
function Get-Text($r) { if (-not $r.Process.WaitForExit(60000)) { $r.Process.Kill(); 'hangs' }; $r.Out.Result -replace "`r" }
function Invoke-It($h, $steps, [switch]$Station, [switch]$Lowly) { Get-Text (Start-It $h $steps -Station:$Station -Lowly:$Lowly) }
$call = 'send:786,1,0'; $callRun = 'send:786,2,0'
function Row($n) { 72 + 52 * $n + 26 }

if ($Part -eq 'rows') {
# Comes and goes.
$h = New-Home 'plain'
$t = Invoke-It $h @('seen', $call, 'wait:400', 'seen', 'place', $call, 'wait:400', 'seen', $callRun, 'wait:400', 'seen', 'key:27', 'wait:400', 'seen')
Assert-That "comes and goes: $t" ($t -match '(?s)unseen\nseen\nplace \S+ 680x64\nunseen\nseen\nunseen\nexit 0')

# What was opened lately; one of them is gone.
$h = New-Home 'recent'; Set-Past $h 'alpha.cmd', 'missing.cmd', 'beta.cmd'
$t = Invoke-It $h @($call, 'wait:600', 'place', "shot:$o\summon-recent.png", 'key:40', 'key:13', 'wait:900', 'seen')
Assert-That "two rows: $t" ($t -match "680x$(72 + 2 * 52 + 34)\nunseen")
Assert-That 'the second was opened' ((Test-Path "$h\beta.mark") -and -not (Test-Path "$h\alpha.mark"))
$past = Get-Lines "$h\WinRust\search-history.tsv"; Assert-That "and is first now: $past" ($past[0] -like '*beta.cmd' -and $past[1] -like '*alpha.cmd')

# A click opens too, but not on the way out.
$h = New-Home 'click'; Set-Past $h 'alpha.cmd', 'beta.cmd'
$t = Invoke-It $h @($call, 'wait:500', "click:200,$(Row 1)", "click:200,$(Row 0)", 'wait:900', 'seen')
Assert-That "a click: $t" ((Test-Path "$h\beta.mark") -and -not (Test-Path "$h\alpha.mark") -and $t -match 'unseen')

# The menu: a new name.
$h = New-Home 'rename'; Set-Past $h 'alpha.cmd', 'beta.cmd'
$t = Invoke-It $h @($call, 'wait:500', "right:300,$(Row 0)", 'wait:300', 'place', "shot:$o\summon-menu.png", 'key:38', 'key:38', 'key:38', 'key:13', 'wait:200', "shot:$o\summon-rename.png", 'type:delta.cmd', 'key:13', 'wait:400', "shot:$o\summon-renamed.png", 'key:13', 'wait:900')
Assert-That "renamed: $t" ((Test-Path "$h\things\delta.cmd") -and -not (Test-Path "$h\things\alpha.cmd"))
Assert-That 'and opened under its new name' (Test-Path "$h\alpha.mark")
$past = Get-Lines "$h\WinRust\search-history.tsv"; Assert-That "remembered: $past" ($past.Count -eq 2 -and $past[0] -like '*delta.cmd')
# Esc leaves the name as it was; a name that is taken is refused.
$h = New-Home 'unnamed'; Set-Past $h 'alpha.cmd', 'beta.cmd'
$t = Invoke-It $h @($call, 'wait:500', "right:300,$(Row 0)", 'key:38', 'key:38', 'key:38', 'key:13', 'type:x', 'key:27', 'wait:100', 'seen', "right:300,$(Row 0)", 'key:38', 'key:38', 'key:38', 'key:13', 'type:beta.cmd', 'key:13', 'wait:500', 'windows')
Assert-That "refused: $t" ((Test-Path "$h\things\alpha.cmd") -and $t -match '(?m)^seen' -and $t -match '#32770\|WinRust Search')

# Pins and the Start list.
$h = New-Home 'pins'; Set-Past $h 'alpha.cmd', 'beta.cmd'
$null = Invoke-It $h @($call, 'wait:500', "right:300,$(Row 1)", 'key:38', 'key:38', 'key:38', 'key:38', 'key:13', 'wait:300', "right:300,$(Row 0)", 'key:40', 'key:40', 'key:40', 'key:40', 'key:13', 'wait:300')
$pins = Get-Lines "$h\WinRust\search-pins.txt"; $start = Get-Lines "$h\topbar-start.txt"
Assert-That "pinned: $pins" ($pins.Count -eq 1 -and $pins[0] -like '*beta.cmd'); Assert-That "in Start: $start" ($start.Count -eq 1 -and $start[0] -like '*alpha.cmd')

}
if ($Part -eq 'words') {
# Copies a path, and an answer; on a station with a clipboard of its own.
$h = New-Home 'copy'; Set-Past $h 'alpha.cmd'
$t = Invoke-It $h @($call, 'wait:500', "right:300,$(Row 0)", 'key:40', 'key:40', 'key:40', 'key:13', 'wait:200', 'text', 'type:2+2*(3', 'wait:300', 'key:9', 'wait:300', 'key:13', 'wait:400', 'text', 'seen') -Station
Assert-That "a path: $t" ($t.Contains("`"$h\things\alpha.cmd`"")); Assert-That "a sum: $t" ($t -match '(?m)^text 8\|$')
# Select, copy, cut, paste, whole words.
$t = Invoke-It $h @($call, 'wait:300', 'type:one two', 'hold:17', 'key:65', 'key:67', 'free:17', 'wait:100', 'text', 'key:35', 'hold:17', 'key:86', 'key:8', 'free:17', 'hold:16', 'key:36', 'free:16', 'hold:17', 'key:88', 'free:17', 'wait:100', 'text') -Station
Assert-That "clipboard keys: $t" ($t -match '(?s)text one two\|.*text one twoone \|')
$t = Invoke-It $h @($call, 'wait:300', 'type:7*6', 'wait:300', 'hold:16', "click:200,$(Row 0)", 'free:16', 'wait:300', 'text') -Station
Assert-That "the whole sum: $t" ($t -match 'text 7\*6=42\|')

}
if ($Part -eq 'run') {
# Run: what is typed, its history, and nothing that isn't there.
$h = New-Home 'run'
$t = Invoke-It $h @($callRun, 'wait:400', 'type:cmd /c echo ran > ran.mark', 'wait:300', "shot:$o\summon-run.png", 'key:13', 'wait:900', 'seen', $callRun, 'wait:400', 'place', "shot:$o\summon-ran.png")
Assert-That "Run: $t" ((Get-ChildItem $h -Recurse -Filter ran.mark) -or (Test-Path "$env:USERPROFILE\ran.mark"))
if (Test-Path "$env:USERPROFILE\ran.mark") { Remove-Item "$env:USERPROFILE\ran.mark" }
$ran = Get-Lines "$h\WinRust\run-history.txt"; Assert-That "remembered: $ran" ($ran.Count -eq 1 -and $ran[0] -eq 'cmd /c echo ran > ran.mark')
$t = Invoke-It $h @($callRun, 'wait:400', 'type:nosuchthing', 'key:13', 'wait:700', 'windows'); Assert-That "nothing there: $t" ($t -match '#32770')
# Tab goes into folders.
$t = Invoke-It $h @($callRun, 'wait:400', "type:$h\thi", 'wait:400', 'key:40', 'key:9', 'wait:500', 'place', "shot:$o\summon-folder.png"); Assert-That "Tab: $t" ($t -match "680x$(72 + 4 * 52 + 34)")

}
if ($Part -eq 'words') {
# Names, on the drives of this PC, and the last searches above the field.
$h = New-Home 'names'
$t = Invoke-It $h @($call, 'wait:400', 'type:kernel32.dll', 'wait:400', 'place', "shot:$o\summon-names.png", 'key:27', 'wait:300', $call, 'wait:500', 'place', 'type:zzqqxxnothing', 'wait:300', 'place', "shot:$o\summon-nothing.png", 'click:80,20', 'wait:300', "shot:$o\summon-past.png", 'place')
Assert-That "names: $t" ($t -match "(?s)680x(\d+)\n.*680x$(108 + 52 + 8)\n.*680x(\d{3})" -and [int]$Matches[1] -gt 200)
# Inside files, for which there has to be a service of ours.
$hound = Start-Process "$b\bloodhound.exe" -ArgumentList '-d D --serve' -WindowStyle Hidden -PassThru
for ($i = 0; $i -lt 100 -and -not (Get-ChildItem \\.\pipe\ | Where-Object Name -like 'bloodhound-*'); $i++) { Start-Sleep -Milliseconds 100 }
[IO.File]::WriteAllText("$h\things\poem.txt", "the crimson zzbloodmoonzz rises`n")
$t = Invoke-It $h @($call, 'wait:300', "type:text:crimson zzbloodmoonzz $h", 'wait:2500', "shot:$o\summon-text.png", 'place'); Assert-That "inside: $t" ($t -match "680x$(72 + 52 + 34)")
if (-not $hound.HasExited) { $hound.Kill() }

# Ends a program by its name.
Copy-Item "$env:SystemRoot\System32\PING.EXE" "$h\zzvictim.exe" -Force
$victim = Start-Process "$h\zzvictim.exe" -ArgumentList '-n 60 127.0.0.1' -WindowStyle Hidden -PassThru
$t = Invoke-It $h @($call, 'wait:300', 'type:kill zzvictim', 'wait:400', "shot:$o\summon-kill.png", 'key:13', 'wait:500'); Assert-That "ended: $t" ($victim.WaitForExit(2000))
if (-not $victim.HasExited) { $victim.Kill() }

}
if ($Part -eq 'run') {
# To the Recycle Bin, and out of it for good.
$h = New-Home 'bin'; $odd = "zz$([Guid]::NewGuid().ToString('N')).cmd"; Copy-Item "$h\things\gamma.cmd" "$h\things\$odd"; Set-Past $h $odd, 'alpha.cmd'
$t = Invoke-It $h @($call, 'wait:500', "right:300,$(Row 0)", 'key:38', 'key:38', 'key:13', 'wait:1500', 'seen', 'windows')
Assert-That "binned: $t" (-not (Test-Path "$h\things\$odd"))
$past = Get-Lines "$h\WinRust\search-history.tsv"; Assert-That "forgotten: $past" ($past.Count -eq 1)
$sid = [Security.Principal.WindowsIdentity]::GetCurrent().User.Value; $bin = "$((Get-Item $h).PSDrive.Root)`$RECYCLE.BIN\$sid"
$slip = Get-ChildItem -LiteralPath $bin -Filter '$I*' -Force | Where-Object { [Text.Encoding]::Unicode.GetString([IO.File]::ReadAllBytes($_.FullName)).Contains($odd) }
Assert-That 'it is in the Recycle Bin' (@($slip).Count -eq 1)
foreach ($s in $slip) { Remove-Item -LiteralPath "$bin\$($s.Name.Replace('$I', '$R'))", $s.FullName -Force }

}
if ($Part -eq 'doom') {
# Deletes forever: a made-up folder, and what points at it in a made-up part of the registry.
$zz = "zz-nosferatile-$([Guid]::NewGuid().ToString('N'))"; $key = "HKCU:\Software\$zz"
function New-Victim($h) {
    New-Item -ItemType Directory -Force "$h\things\app\deep\er", "$h\kept" | Out-Null
    foreach ($n in 'a.exe', 'deep\b.txt', 'deep\er\c.txt') { [IO.File]::WriteAllText("$h\things\app\$n", 'x' * 1000) }
    (Get-Item "$h\things\app\deep\b.txt").IsReadOnly = $true
    [IO.File]::WriteAllText("$h\kept\d.txt", 'stays'); New-Item -ItemType Junction -Path "$h\things\app\way" -Target "$h\kept" | Out-Null
    New-Item -Force "$key\Run", "$key\Uninstall\Prod\Sub" | Out-Null
    New-ItemProperty "$key\Run" 'victim' -Value "`"$h\things\app\a.exe`" /s" -Force | Out-Null; New-ItemProperty "$key\Run" 'other' -Value "$h\things\apple\a.exe" -Force | Out-Null
    New-ItemProperty "$key\Uninstall\Prod" 'InstallLocation' -Value "$h\things\app" -Force | Out-Null; New-ItemProperty "$key\Uninstall\Prod\Sub" 'Size' -Value 5 -Force | Out-Null
}
function Test-Traces { (Get-Item "$key\Run").GetValue('victim'), (Test-Path "$key\Uninstall\Prod\Sub") }
$ask = @($call, 'wait:500', "right:300,$(Row 0)", 'key:38', 'key:13', 'mark:583,316,F87171', 'wait:100')
try {
    $h = New-Home 'doom'; Set-Past $h 'app', 'alpha.cmd'; New-Victim $h
    # Enter without choosing cancels.
    $t = Invoke-It $h ($ask + "shot:$o\summon-doom.png" + 'place' + 'key:13' + 'wait:400' + 'place')
    Assert-That "asks and cancels: $t" ($t -match "(?s)680x372\n.*680x$(72 + 2 * 52 + 34)\n" -and (Test-Path "$h\things\app\deep\er\c.txt") -and (Test-Traces)[0])
    $t = Invoke-It $h ($ask + 'key:39' + "shot:$o\summon-doom-hot.png" + 'key:13' + 'wait:2500' + "shot:$o\summon-doomed.png" + 'key:27' + 'wait:400' + 'place')
    Assert-That 'all of it is gone' (-not (Test-Path "$h\things\app")); Assert-That 'but not what a link led to' ((Get-Content "$h\kept\d.txt") -eq 'stays')
    Assert-That "its row too: $t" ($t -match "680x$(72 + 52 + 34)\n"); $past = Get-Lines "$h\WinRust\search-history.tsv"; Assert-That "and its place in the history: $past" ($past.Count -eq 1)
    $l = Test-Traces; Assert-That "the traces are gone: $l" (-not $l[0] -and -not $l[1]); Assert-That 'the look-alike stays' ((Get-Item "$key\Run").GetValue('other') -like '*apple*')
    # The copy brings them back.
    $reg = @(Get-ChildItem "$h\Nosferatile\registry-backups\*.reg"); Assert-That "a copy: $reg" ($reg.Count -eq 1 -and $reg[0].Name -match '^\d{4}-\d\d-\d\d \d\d-\d\d-\d\d  app\.reg$')
    if ($reg.Count) { $p = Start-Process reg.exe -ArgumentList "import `"$($reg[0].FullName)`"" -WindowStyle Hidden -PassThru -Wait }
    $l = Test-Traces; Assert-That "and back: $l" ($l[0] -eq "`"$h\things\app\a.exe`" /s" -and $l[1] -and (Get-Item "$key\Uninstall\Prod\Sub").GetValue('Size') -eq 5 -and (Get-Item "$key\Uninstall\Prod").GetValue('InstallLocation') -eq "$h\things\app")

    # A file that is in use stays, and then so does everything in the registry.
    $h = New-Home 'doom-held'; Set-Past $h 'app'; New-Victim $h; $hold = [IO.File]::Open("$h\things\app\deep\er\c.txt", 'Open', 'Read', 'None')
    try { $t = Invoke-It $h ($ask + 'click:580,334' + 'wait:2000' + "shot:$o\summon-undead.png") } finally { $hold.Close() }
    Assert-That 'the rest is gone' (-not (Test-Path "$h\things\app\a.exe") -and (Test-Path "$h\things\app\deep\er\c.txt") -and -not (Test-Path "$h\things\app\way") -and (Test-Path "$h\kept\d.txt"))
    $l = Test-Traces; Assert-That "the registry was left alone: $l" ($l[0] -and $l[1] -and -not (Test-Path "$h\Nosferatile"))

    # A guarded folder is guarded behind a link, too. Everybody's folder is a made-up one here.
    $h = New-Home 'doom-guard'; New-Item -ItemType Directory "$h\guarded" | Out-Null; [IO.File]::WriteAllText("$h\guarded\e.txt", 'stays'); New-Item -ItemType Junction -Path "$h\things\way" -Target $h | Out-Null
    [IO.File]::WriteAllText("$h\WinRust\search-history.tsv", "1`t$h\guarded`n", $utf8); $t = Invoke-It $h ($ask[0..4] + 'wait:600' + 'windows'); Assert-That "guarded: $t" ($t -match '#32770' -and (Test-Path "$h\guarded\e.txt"))
    [IO.File]::WriteAllText("$h\WinRust\search-history.tsv", "1`t$h\things\way\guarded`n", $utf8); $t = Invoke-It $h ($ask[0..4] + 'wait:600' + 'windows' + 'wait:300'); Assert-That "guarded behind a link: $t" ($t -match '#32770' -and (Test-Path "$h\guarded\e.txt"))
} finally {
    if (Test-Path $key) { Remove-Item -Recurse -Force $key }
    # Links first: whatever empties these folders later must not go through them.
    foreach ($l in 'doom\things\app\way', 'doom-held\things\app\way', 'doom-guard\things\way') { if (Test-Path "$b\summon\$l") { [IO.Directory]::Delete("$b\summon\$l") } }
}

}
if ($Part -eq 'mods') {
# Mods: an administrator gets none, so these runs have fewer rights. No file is called zqblood: Enter never opens a real one.
function New-Haunt($name, $mods) { $h = New-Home $name; New-Item -ItemType Directory "$h\WinRust\mods" | Out-Null; foreach ($k in $mods.Keys) { [IO.File]::WriteAllText("$h\WinRust\mods\$k", $mods[$k], $utf8) }; $h }
function Get-Text1($path) { if (Test-Path $path) { [IO.File]::ReadAllText($path).Trim() } }
function Get-Log($h, $n) { (Get-Lines "$h\WinRust\mods\logs\$n.log") -replace '^\[\d+\] ' }
$moon = [IO.File]::ReadAllText("$PSScriptRoot\summon\moon.rhai")
$at = (Get-Date).AddSeconds(4); $h = New-Haunt 'haunt' @{ 'moon.rhai' = $moon.Replace('SOON', $at.ToString('HH:mm')) }
[IO.File]::WriteAllText("$h\WinRust\mods\words.txt", "# not a line`r`nCommand Zqtext moon = `"$h\things\alpha.cmd`" 1`r`nstartup x = `"$h\things\gamma.cmd`"`r`nhotkey Ctrl+Alt+Shift+F23 = `"$h\things\beta.cmd`"`r`nhotkey nonsense = x`r`n", $utf8)
$t = Invoke-It $h @('wait:1200', $call, 'wait:500', 'type:zqblood', 'wait:900', 'place', "shot:$o\summon-mods.png", 'key:13', 'wait:500', 'seen', 'rap:786,100,0', 'rap:786,102,0', 'copy:spilt', 'wait:900', $call, 'wait:300', 'type:zqblood moon', 'wait:500', 'key:13', 'wait:500', $call, 'wait:300', 'type:zqtext moon', 'wait:500', 'key:13', 'wait:700', 'text', 'raise:Coffin', 'wait:300', 'memory') -Station -Lowly
$l = Get-Log $h 'moon'; $all = $l -join '|'; $o1 = [string][char]1; $o31 = [string][char]31
Assert-That "read once: $all" ($l[0] -eq 'read 0' -and @($l -eq 'read 0').Count -eq 1)
Assert-That "on time, once: $all" (@($l -eq 'on time').Count -eq 1)
Assert-That "every second: $all" (@($l -eq 'tick').Count -ge 4)
Assert-That "comes and goes: $all" ($all -match 'opened.*closed.*opened.*closed')
Assert-That "commands: $all" ($all -match 'chosen 1.*chosen 2')
Assert-That "a hotkey and a copy: $all" ($all -match 'pressed.*copied spilt')
Assert-That "remembers: $t" ([IO.File]::ReadAllText("$h\WinRust\mods\data\moon.txt") -match 'runs = 2')
$w = Get-Lines "$h\WinRust\widgets.txt"
Assert-That "widgets: $w" ($w.Count -eq 3 -and $w[0] -match '^Moon \d+$' -and $w[1] -ceq "${o1}g1,3,100${o31}t34 %${o31}b72+${o31}isun${o31}r0" -and $w[2] -eq [string][char]0x26A0)
Assert-That "text mods: startup, command, hotkey" ((Get-Text1 "$h\gamma.mark") -eq 'gamma' -and (Get-Text1 "$h\alpha.mark") -eq 'alpha 1' -and (Get-Text1 "$h\beta.mark") -eq 'beta')
Assert-That "the box that nobody pressed: $t" ($t -match 'unseen\n.*' -and $t -notmatch 'trap')

# Rows of a mod for a search, in front of the files; one may not open a program. A window that opens is told of.
# Only a station of its own has a clipboard of its own: nothing may be copied without one.
$rows = "// permissions: windows
" + 'search(|q| if q == "zqblood" { [#{ title: "Row one", subtitle: "under it", copy: "xyz" }, #{ title: "no", open: "C:\\Windows\\notepad.exe" }, "plain row", ()] }); on("window_opened", |w| print("window " + w.title + " of " + w.app)); on("window_focused", |w| print("front " + w.title));'
$ha = New-Haunt 'haunt-rows' @{ 'rows.rhai' = $rows }; $a = Start-It $ha @('wait:900', $call, 'wait:400', 'type:zqblood', 'wait:900', "shot:$o\summon-mod-rows.png", 'raise:Coffin', 'wait:500') -Lowly
$hs = New-Haunt 'haunt-copy' @{ 'rows.rhai' = $rows }; $s = Start-It $hs @('wait:900', $call, 'wait:400', 'type:zqblood', 'wait:900', 'key:40', 'key:13', 'wait:300', 'text') -Lowly -Station
# Broken mods say so once each, and the good one still runs. A failing command says so, too.
$hb = New-Haunt 'haunt-broken' @{ 'broken.rhai' = 'let x = ;'; 'late.rhai' = "print(1);`nlet z = 1 / 0;"; 'good.rhai' = 'widget("w", 5, || "fine"); command("Zqblood fail", || { throw "oops"; });' }; [IO.File]::WriteAllBytes("$hb\WinRust\mods\latin.rhai", [byte[]](112, 34, 0xE9, 34))
$c = Start-It $hb @('wait:1200', 'windows', $call, 'wait:500', 'windows', 'type:zqblood fail', 'wait:700', 'key:13', 'wait:600', 'windows') -Lowly
# A mod that changes is read again, one that goes takes its widget along, and the timer of one that stays goes on.
$hc = New-Haunt 'haunt-change' @{ 'a.rhai' = 'print("a one"); every(2, || print("a tick")); widget("w", 60, || "a");'; 'b.rhai' = 'print("b one"); widget("w", 60, || "b");' }
$d = Start-It $hc @('wait:1000', $call, 'wait:1600', 'key:27', 'wait:300', $call, 'wait:900', 'key:27', 'memory') -Lowly
Start-Sleep -Milliseconds 1900; $first = Get-Lines "$hc\WinRust\widgets.txt"; [IO.File]::WriteAllText("$hc\WinRust\mods\b.rhai", 'print("b two"); widget("w", 60, || "b two");', $utf8); [IO.File]::WriteAllText("$hc\WinRust\mods\c.rhai", 'widget("w", 60, || "c");', $utf8)
# An administrator runs none of it: anybody can write there.
$he = New-Haunt 'haunt-lofty' @{ 'a.rhai' = 'print("a one"); widget("w", 60, || "a");' }; $e = Start-It $he @('wait:900', $call, 'wait:500')
$a = Get-Text $a; $l = (Get-Log $ha 'rows') -join '|'; Assert-That "windows: $l / $a" ($l -match 'window Coffin of medium')
$s = Get-Text $s; Assert-That "the second row copies: $s" ($s -match 'text plain row\|')
$c = Get-Text $c; Assert-That "broken ones: $c" ($c -match "windows #32770\S* Search( / #32770\S* Search){2}\nwindows familiar[^\n]*\n" -and ([regex]::Matches(($c -split "`n" | Where-Object { $_ -match '^windows' })[-1], '#32770').Count -eq 4) -and (Get-Lines "$hb\WinRust\widgets.txt")[0] -eq 'fine' -and (Get-Log $hb 'late') -eq '1')
$d = Get-Text $d; $l = Get-Log $hc 'a'; $w = Get-Lines "$hc\WinRust\widgets.txt"; Assert-That "changes: $first / $w / $l / $d" ("$first" -eq 'a b' -and "$w" -eq 'a b two c' -and @($l -eq 'a one').Count -eq 1 -and @($l -eq 'a tick').Count -ge 1 -and (Get-Log $hc 'b')[-1] -eq 'b two')
$e = Get-Text $e; Assert-That "nothing for an administrator: $e" (-not (Test-Path "$he\WinRust\widgets.txt") -and -not (Test-Path "$he\WinRust\mods\logs"))
}
if ($Part -eq 'stores') {
# The stores, with a folder on this PC in place of GitHub: WinRust's own list of mods, signed as it is, and some made-up ones.
& "$PSScriptRoot\summon\standin.ps1"; $script:exe = "$b\standin\familiar.exe"
$from = "$(Split-Path $PSScriptRoot)-winrust"; $s = "$b\summon\stall"; if (Test-Path $s) { Remove-Item -Recurse -Force $s }
New-Item -ItemType Directory -Force "$s\store", "$s\empty" | Out-Null; Copy-Item -Recurse "$from\mods" "$s\mods"
$url = 'http://127.0.0.1:48123'; $c = 'c' * 40; $other = 'd' * 40
[IO.File]::AppendAllText("$s\mods\index.txt", "`nzqlines.txt | A zq text mod | Three lines that run things | nobody`nzqbroken.rhai | B zq broken | Can't be read | nobody`nzqabsent.txt | C zq absent | Isn't there | nobody`nzqasks.rhai | D zq asks | Wants the clipboard | nobody`n", $utf8)
[IO.File]::AppendAllText("$s\mods\resource-monitor.rhai", "`n// changed since", $utf8)
[IO.File]::WriteAllText("$s\mods\zqbroken.rhai", 'let x = ;', $utf8)
[IO.File]::WriteAllText("$s\mods\zqasks.rhai", "// name: Asks`n// author: nobody`n// description: wants much`n// permissions: clipboard, net:api.example.com`nwidget(`"w`", 60, || `"asked`");`n", $utf8)
# Apps: one in an archive, one that isn't what was approved, one that is forbidden, one without a page.
Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem; Add-Type -TypeDefinition ([IO.File]::ReadAllText("$PSScriptRoot\summon\Stall.cs"))
New-Item -ItemType Directory -Force "$b\summon\pet\in" | Out-Null; [IO.File]::WriteAllText("$b\summon\pet\pet.exe", 'not a program'); [IO.File]::WriteAllText("$b\summon\pet\in\word.txt", 'hello'); [IO.Compression.ZipFile]::CreateFromDirectory("$b\summon\pet", "$s\pet.zip")
$sum = (Get-FileHash "$s\pet.zip" -Algorithm SHA256).Hash.ToLower(); $lie = 'a' * 64
function New-App($repo, $commit, $sum) { New-Item -ItemType Directory -Force "$s\github\zq\$repo\$commit" | Out-Null; [IO.File]::WriteAllText("$s\github\zq\$repo\$commit\winrust.toml", "name = `"$repo`"`ndescription = `"d`"`ncategory = `"Apps`"`nversion = `"1`"`nicon = `"i.png`"`nsha256 = `"$sum`"`ndownload = `"$url/pet.zip`"`nscreenshots = [`"1.png`"]`nvideo = `"$url/v`"`npermissions = [`"files`", `"network`"]`n", $utf8) }
New-App 'pet' $c $sum; New-App 'fake' $c $lie; New-App 'bad' $other $sum
[IO.File]::WriteAllText("$s\store\index.txt", "pet.zip | $c | $sum | Pet | Apps | zq | zq/pet`npet.zip | $c | $lie | Fake | Apps | zq | zq/fake`npet.zip | $other | $sum | Bad | Apps | zq | zq/bad`npet.zip | $c | $sum | Pageless | Apps | zq | zq/none`n", $utf8)
[IO.File]::WriteAllText("$s\store\deny.txt", "# commit sha256`n$other $sum`n", $utf8)
[Stall]::Open(48123, "$s\empty")
# Only words that no program of this PC is called: Enter opens the first row, whatever it is.
function Open-Store($word, $kind) { $call, 'wait:300', "type:$word", 'wait:500', 'key:13', "turn:familiar_$kind", 'wait:500' }
# Types into the search field, empty or not; the first card's button in the two stores.
$find = { param($w) 'send:258,27,0', 'wait:60', "type:$w", 'wait:100' }; $first = { param($w) "type:$w", 'wait:100' }; $press = 'click:380,317'; $pressApp = 'click:301,218'
$ask = { param($kind, $say, $b) 'turn:#32770', $say, "cmd:$b", 'turn:', "turn:familiar_$kind", 'wait:100' }

# No web, and then there is; a mod of one's own, twice; those added by hand.
$ho = New-Home 'store-off'; $r = Start-It $ho (@('wait:300') + (Open-Store 'mods' 'store') + @("shot:$o\summon-store-off.png", 'wait:1200', 'click:470,330', 'wait:500', 'click:500,665', 'wait:500', 'click:500,665', 'wait:500', 'click:460,148', 'wait:200', "shot:$o\summon-store-own.png")) -Lowly
Start-Sleep -Milliseconds 2700; [Stall]::Root = $s

# From the list to the folder: the text mod's words, then it runs what it wants to have run at once.
$h1 = New-Home 'store'; [IO.File]::WriteAllText("$s\mods\zqlines.txt", "hotkey Ctrl+Alt+Shift+F23 = `"$h1\things\alpha.cmd`"`ncommand Zqtext = `"$h1\things\beta.cmd`"`nstartup x = `"$h1\things\gamma.cmd`"`n", $utf8)
$r1 = Start-It $h1 (@('wait:300') + (Open-Store 'mods' 'store') + @('title', 'inside', "shot:$o\summon-store.png") + (& $first 'zq text') + @("shot:$o\summon-store-found.png", $press) + (& $ask 'store' 'words' 6) + @('wait:700', "shot:$o\summon-store-has.png", $press) + (& $ask 'store' 'words' 7) + (& $find 'agent') + $press + (& $ask 'store' 'words' 6) + @('wait:600', "shot:$o\summon-store-tools.png", 'click:290,317', 'wait:500', 'close', 'wait:200', 'turn:', 'windows', 'memory')) -Lowly
# What is refused, and what a script wants.
$h2 = New-Home 'store-no'
$r2 = Start-It $h2 (@('wait:300') + (Open-Store 'mods' 'store') + (& $first 'resource') + $press + (& $ask 'store' 'words' 2) + (& $find 'zq broken') + $press + (& $ask 'store' 'words' 2) + (& $find 'zq absent') + $press + (& $ask 'store' 'words' 2) + (& $find 'zq asks') + $press + (& $ask 'store' 'words' 7) + @('click:270,665', 'wait:600')) -Lowly
# Apps.
$h3 = New-Home 'apps'
$r3 = Start-It $h3 (@('wait:300') + (Open-Store 'apps' 'apps') + @('title', 'inside', "shot:$o\summon-apps.png") + (& $first 'Pet') + $pressApp + (& $ask 'apps' 'words' 6) + @('wait:900', "shot:$o\summon-apps-has.png") + (& $find 'Fake') + $pressApp + (& $ask 'apps' 'title' 6) + @('wait:600', "shot:$o\summon-apps-fake.png") + (& $find 'Bad') + $pressApp + (& $ask 'apps' 'title' 6) + @('wait:600', "shot:$o\summon-apps-bad.png") + (& $find 'Pageless') + @($pressApp, 'wait:500', "shot:$o\summon-apps-none.png", 'windows'))
$h4 = New-Home 'apps-gone'; New-Item -ItemType Directory "$h4\WinRust\store\Pet\in" | Out-Null; [IO.File]::WriteAllText("$h4\WinRust\store\Pet\winrust.toml", 'x'); [IO.File]::WriteAllText("$h4\WinRust\store\Pet\in\word.txt", 'x')
$r4 = Start-It $h4 (@('wait:300') + (Open-Store 'apps' 'apps') + (& $first 'Pet') + $pressApp + (& $ask 'apps' 'words' 6) + @('wait:400', 'click:100,525', 'wait:400'))
# Reports: one with all fields, one that isn't public.
$h5 = New-Home 'issue'
$r5 = Start-It $h5 (@('wait:300') + (Open-Store 'issue' 'issue') + @('title', 'inside', 'click:199,78', 'turn:Edit#0', 'type:A zq title & more', 'turn:', 'turn:familiar_issue', 'turn:Edit#1', 'type:Line one', 'type:. Two', 'turn:', 'turn:familiar_issue', 'wait:100', "shot:$o\summon-issue.png", 'words', 'click:97,399', 'wait:500', 'turn:', 'windows'))
$h6 = New-Home 'issue-secret'; $r6 = Start-It $h6 (@('wait:300') + (Open-Store 'issue' 'issue') + @('click:439,78', 'click:97,399', 'wait:500'))
# Opened and closed many times the windows leave nothing behind.
$h7 = New-Home 'stores-often'; $once = @($call, 'wait:60', 'type:mods', 'wait:300', 'key:13', 'turn:familiar_store', 'wait:100', 'wheel:-240,400,400', 'wait:40', 'close', 'wait:100', 'turn:', $call, 'wait:60', 'type:issue', 'wait:300', 'key:13', 'turn:familiar_issue', 'wait:60', 'close', 'wait:80', 'turn:'); $many = @(1..5 | ForEach-Object { $once })
$r7 = Start-It $h7 (@('wait:300') + $once + $once + 'wait:500' + 'memory' + $many + 'wait:500' + 'memory' + $many + 'wait:500' + 'memory')

$t = Get-Text $r
Assert-That "two of one's own: $t" ((Test-Path "$ho\WinRust\mods\my-mod.rhai") -and (Test-Path "$ho\WinRust\mods\my-mod-2.rhai") -and ([IO.File]::ReadAllText("$ho\WinRust\mods\my-mod.rhai") -match 'say\(`Copied \$\{now\(\)\}`\)') -and (Get-Lines "$ho\noted.txt").Count -eq 2)
Assert-That "no trouble: $t" ($t -notmatch 'trap|no familiar')
$t = Get-Text $r1
Assert-That "the mod store: $t" ($t -match "title WinRust mod store\ninside 940x700\n")
Assert-That "asks before a text mod: $t" ($t -match 'words .*Install the mod zqlines\.txt\?\^\^\u26A0 Not checked by a moderator[^\n]*\^\^It runs, with your normal rights:\^hotkey:  [^\n]*alpha\.cmd"\^command: Zqtext  \u2192  [^\n]*beta\.cmd"\^at logon: x  \u2192  [^\n]*gamma\.cmd"')
Assert-That 'the text mod is there' ((Test-Path "$h1\WinRust\mods\zqlines.txt") -and (Get-Content "$h1\WinRust\mods\zqlines.txt" -Raw) -eq (Get-Content "$s\mods\zqlines.txt" -Raw))
Assert-That 'and ran at once' (Test-Path "$h1\gamma.mark"); Assert-That 'and nothing else' (-not (Test-Path "$h1\alpha.mark") -and -not (Test-Path "$h1\beta.mark"))
Assert-That "asks before removing: $t" ($t -match 'words .*Remove the mod zqlines\.txt\?')
Assert-That "a checked script: $t" ($t -match 'words .*Install the mod agent-status\.rhai\?\^\^\u2713 Checked by a WinRust moderator\^\^Agent status\^Author: Tejas-MD\^')
Assert-That 'the script is there' ((Get-FileHash "$h1\WinRust\mods\agent-status.rhai").Hash -eq 'BDCFE2152D1036BCC7E5D3B8413D9A1C6460FBDD79590764D56E566B6574CA2E')
Assert-That "its log opens: $(Get-Lines "$h1\noted.txt")" ((Get-Lines "$h1\noted.txt") -like '*mods\logs\agent-status.log*')
Assert-That "comes and goes: $t" ($t -match 'windows \nmemory'); [regex]::Matches($t, 'memory .*').Value
$t = Get-Text $r2
Assert-That "changed since: $t" ($t -match 'The mod resource-monitor\.rhai changed after the moderator checked it'); Assert-That "broken: $t" ($t -match 'The mod zqbroken\.rhai has an error:'); Assert-That "absent: $t" ($t -match 'Could not download the mod zqabsent\.txt')
Assert-That "what a script wants: $t" ($t -match 'Asks\^Author: nobody\^wants much\^\^Asks for:\^\u2022 [^\^]+\^\u2022 [^\^]*api\.example\.com[^\^]*\^\^Script mods run')
Assert-That 'nothing was installed' (-not (Get-ChildItem "$h2\WinRust\mods" -File -ErrorAction SilentlyContinue)); $v = [string](Get-Lines "$h2\visited.txt"); Assert-That "a page: $v" ($v -eq 'https://github.com/HuhDept/WinRust/blob/main/mods/README.md')
$t = Get-Text $r3
Assert-That "the app store: $t" ($t -match "title WinRust app store\ninside 760x560\nwords .*Install Pet\?\^\^Claimed permissions: files, network\^\^`"Reviewed`" is not a safety guarantee" -and [regex]::Matches($t, 'title WinRust app store\n').Count -eq 3)
Assert-That 'the app is there' ((Get-Lines "$h3\WinRust\store\Pet\in\word.txt") -eq 'hello' -and (Test-Path "$h3\WinRust\store\Pet\pet.exe") -and (Test-Path "$h3\WinRust\store\Pet\winrust.toml"))
Assert-That 'the others are not' (@(Get-ChildItem "$h3\WinRust\store").Count -eq 1); Assert-That "no box for the last: $t" ($t -match 'windows familiar_apps\|WinRust app store\n')
$t = Get-Text $r4
Assert-That "removed: $t" ($t -match 'Remove Pet\?\^\^This only deletes the program''s folder:\^\S:\\[^\^]*\\store\\Pet\^\^If the program' -and -not (Test-Path "$h4\WinRust\store\Pet"))
$v = [string](Get-Lines "$h4\visited.txt"); Assert-That "about the app store: $v" ($v -match 'issues/new\?title=Issue\+from\+WinRust\+app\+store&')
$t = Get-Text $r5; $v = [string](Get-Lines "$h5\visited.txt")
Assert-That "a report: $v / $t" ($t -match "title Report an issue\ninside 520x460\n" -and $t -match 'windows \n' -and $v -match 'issues/new\?title=A\+zq\+title\+%26\+more&' -and $v -match 'Line\+one\.\+Two')
$null = Get-Text $r6; $v = [string](Get-Lines "$h6\visited.txt"); Assert-That "a secret one: $v" ($v -eq 'https://github.com/HuhDept/WinRust/security/advisories/new')
$t = Get-Text $r7
# Windows loads things of its own once, at any time; what is lost with each window grows in both stretches of ten windows.
$m = [regex]::Matches($t, 'memory (\d+) KB, handles (\d+)'); $k = @($m | ForEach-Object { [int]$_.Groups[1].Value }); $g = @($m | ForEach-Object { [int]$_.Groups[2].Value })
Assert-That "leaves nothing: $t" ($m.Count -eq 3 -and $k[2] -lt $k[0] + 1500 -and ($g[1] -lt $g[0] + 8 -or $g[2] -lt $g[1] + 8)); [regex]::Matches($t, 'memory .*').Value
}
if ($Part -eq 'looks') {
# Languages, looks and shortcuts of one's own.
$looks = @(@('ru', 'dock'), @('ar', 'sakura'), @('ja', 'win11-light'), @('de', 'win98'))
foreach ($l in $looks) { $h = New-Home "look-$($l[0])" @{ lang = $l[0]; style = $l[1] }; $null = Invoke-It $h @($call, 'wait:300', 'type:notepad', 'wait:500', "right:380,$(Row 0)", 'wait:300', "shot:$o\summon-$($l[0]).png") }
$h = New-Home 'keys' @{ shortcuts = "$($quiet)search.down=Ctrl+N`nsearch.menu=F9`n" }; Set-Past $h 'alpha.cmd', 'beta.cmd'
$t = Invoke-It $h @($call, 'wait:500', 'hold:17', 'key:78', 'free:17', 'key:120', 'wait:100', 'key:13', 'wait:900'); Assert-That "own keys: $t" (Test-Path "$h\beta.mark")

# Drives without an index: this PC has none, so the window is told of two that aren't there.
$h = New-Home 'lacks'
$t = Invoke-It $h @($call, 'wait:900', 'type:zzqqxxnothing', 'wait:300', 'place', 'send:32773,50331648,0', 'wait:300', 'place', "shot:$o\summon-lacks.png")
Assert-That "notice: $t" ($t -match "(?s)680x$(72 + 52 + 8)\n.*680x$(72 + 52 + 8 + 42)")

# Called and sent away many times it takes no more than at first.
$h = New-Home 'often'; $once = @($call, 'wait:60', 'type:exe', 'wait:60', 'key:27', 'wait:30'); $many = @(1..15 | ForEach-Object { $once })
$t = Invoke-It $h (@($call, 'wait:1500') + $many + 'wait:500' + 'memory' + $many + $many + $many + 'wait:500' + 'memory')
$m = [regex]::Matches($t, 'memory (\d+) KB, handles (\d+)'); Assert-That "stays small: $t" ($m.Count -eq 2 -and [int]$m[1].Groups[1].Value -lt [int]$m[0].Groups[1].Value + 1500 -and [int]$m[1].Groups[2].Value -lt [int]$m[0].Groups[2].Value + 20)
[regex]::Matches($t, 'memory .*').Value
}
"$script:right right, $script:wrong wrong"
if ($script:wrong) { exit 1 }
