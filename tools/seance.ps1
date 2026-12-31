# Tries revenant on stand-ins: a made-up bar, taskbar and launchers, and pretend power plans and screen.
# Touches no real program or setting. Everything lives in build\seance. The two halves run side by side.
param([ValidateSet('', 'vigil', 'torpor')][string]$Part)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot
. "$root\env.ps1"
$src = "$root\build\seance-src"; $dir = "$root\build\seance"
if (-not $Part) {
New-Item -ItemType Directory -Force "$src\apps\revenant", "$src\lib\marrow", "$src\lib\litany", $dir | Out-Null
Copy-Item "$root\lib\litany\*.blood" "$src\lib\litany" -Exclude '*_tests.blood' -Force
Copy-Item "$root\lib\marrow\*.blood" "$src\lib\marrow" -Exclude '*_tests.blood' -Force
Copy-Item "$root\apps\revenant\*.blood" "$src\apps\revenant" -Exclude '*_tests.blood', 'names.blood' -Force
Copy-Item "$PSScriptRoot\seance\names.blood", "$PSScriptRoot\seance\effigy.c" "$src\apps\revenant" -Force
$utf8 = New-Object Text.UTF8Encoding $false
[IO.File]::WriteAllText("$src\workspace.blood", "Workspace { members: [`"lib/marrow`", `"lib/litany`", `"apps/revenant`"] }`n", $utf8)
# The pretend plans and screen replace powrprof and two calls of user32.
$p = [IO.File]::ReadAllText("$src\apps\revenant\package.blood")
$q = $p.Replace('"user32", "powrprof"', '"user32"').Replace('"-Wl,/SUBSYSTEM:WINDOWS", "-Wl,/DELAYLOAD:user32.dll", "-Wl,/DELAYLOAD:powrprof.dll"', '"-Wl,/SUBSYSTEM:WINDOWS"').Replace('windows: Link {', 'common: Link { c_sources: ["effigy.c"] }, windows: Link {')
if ($q -match 'powrprof' -or $q -notmatch 'effigy') { throw 'The package could not be changed for the seance.' }
[IO.File]::WriteAllText("$src\apps\revenant\package.blood", $q, $utf8)
Push-Location $src
try { blood --no-color build revenant.main -o "$dir\nf-revenant.exe" --opt s --lto full; if ($LASTEXITCODE) { throw 'build failed' } } finally { Pop-Location }
# Only these three calls may reach the real user32, and none the real powrprof. (The stand-ins' own names
# are in the program too, as exports.)
$imports = @(& "$root\toolchain\llvm\LLVM\bin\llvm-objdump.exe" -p "$dir\nf-revenant.exe")
$user32 = @(); $dll = ''
foreach ($line in $imports) {
    if ($line -match 'DLL Name: (\S+)') { $dll = $Matches[1] } elseif ($dll -eq 'USER32.dll' -and $line -match '^\s+\d+\s+(\w+)$') { $user32 += $Matches[1] }
}
if (($user32 -join ' ') -ne 'FindWindowW IsWindowVisible ShowWindow' -or $imports -match 'DLL Name: powrprof') { throw "The seance would reach the real settings ($user32); stopped." }
Remove-Item "$dir\nf-bar.exe" -ErrorAction SilentlyContinue
Add-Type -TypeDefinition ([IO.File]::ReadAllText("$PSScriptRoot\seance\Bar.cs")) -OutputAssembly "$dir\nf-bar.exe" -OutputType WindowsApplication
foreach ($n in 'nf-taskbar', 'nf-steam', 'nf-riot', 'nf-game') { Copy-Item "$dir\nf-bar.exe" "$dir\$n.exe" -Force }
# A name of its own, so that neither half ends the other's programs.
Copy-Item "$dir\nf-revenant.exe" "$dir\nf-torpor.exe" -Force
$halves = foreach ($h in 'vigil', 'torpor') { Start-Process powershell "-NoProfile -ExecutionPolicy Bypass -File `"$PSCommandPath`" -Part $h" -NoNewWindow -PassThru -RedirectStandardOutput "$dir\$h.txt" }
$null = $halves.Handle; $halves | Wait-Process
Get-Content "$dir\vigil.txt", "$dir\torpor.txt"
if ($halves | Where-Object { $_.ExitCode -ne 0 }) { exit 1 }
exit 0
}
Add-Type -Namespace Nf -Name Win -MemberDefinition '[DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern IntPtr FindWindowW(string c, string t); [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h); [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h, int how);'

$env:LOCALAPPDATA = "$dir\home-$Part"; $env:NF_EFFIGY = "$dir\effigy.bin"
# Not in the language chosen for WinRust.
$env:ProgramData = "$dir\home-$Part"
New-Item -ItemType Directory -Force $env:LOCALAPPDATA | Out-Null
$log = "$env:LOCALAPPDATA\Nosferatile\revenant.log"; $state = "$env:LOCALAPPDATA\Nosferatile\torpor.state"
$script:wrong = 0; $script:right = 0
function Assert-That($what, $ok) { if ($ok) { $script:right++ } else { $script:wrong++; "WRONG: $what" } }
function Stop-All { Get-Process $(if ($Part -eq 'vigil') { 'nf-revenant', 'nf-bar' } else { 'nf-torpor', 'nf-steam', 'nf-riot', 'nf-game' }) -ErrorAction SilentlyContinue | Stop-Process -Force; Start-Sleep -Milliseconds 100 }
function Start-Vigil($plan, $hidden) {
    Stop-All
    Remove-Item $log, "$dir\starts.txt", "$dir\restores.txt" -ErrorAction SilentlyContinue
    [IO.File]::WriteAllText("$dir\plan.txt", $plan)
    $null = [Nf.Win]::ShowWindow($script:tray, $(if ($hidden) { 0 } else { 8 }))
    Start-Process "$dir\nf-bar.exe"
    Start-Process "$dir\nf-revenant.exe" -PassThru
}
function Wait-Log($lines) { for ($i = 0; $i -lt 150; $i++) { if ((Test-Path $log) -and @(Get-Content $log).Count -ge $lines) { break }; Start-Sleep -Milliseconds 100 }; if (Test-Path $log) { @(Get-Content $log) } }
function Get-Count($name) { if (Test-Path "$dir\$name.txt") { (Get-Item "$dir\$name.txt").Length } else { 0 } }

if ($Part -eq 'vigil') {
$taskbar = Start-Process "$dir\nf-taskbar.exe" -PassThru
try {
    for ($i = 0; $i -lt 50 -and ($tray = [Nf.Win]::FindWindowW('NfTaskbar', $null)) -eq 0; $i++) { Start-Sleep -Milliseconds 100 }
    $script:tray = $tray; Assert-That 'stand-in taskbar is there' ($tray -ne 0)

    # The bar ends in an orderly way while the taskbar shows: nothing to do.
    $r = Start-Vigil '0 700 yes' $false; $l = Wait-Log 1
    Assert-That "orderly end: $l" ($l -match 'exit code 0: left closed$'); Assert-That 'orderly end: not restarted' ((Get-Count starts) -eq 1)
    Assert-That 'orderly end: no --restore' ((Get-Count restores) -eq 0); Assert-That 'keeps watching' (-not $r.HasExited)
    # A second one leaves at once.
    $two = Start-Process "$dir\nf-revenant.exe" -PassThru; Assert-That 'a second one leaves' ($two.WaitForExit(3000) -and -not $r.HasExited)

    # It ends and leaves the taskbar hidden: the bar's own --restore helps, or it doesn't.
    $r = Start-Vigil '0 700 yes' $true; $l = Wait-Log 1
    Assert-That "hidden, restore works: $l" ($l -match 'it brought the taskbar back$'); Assert-That 'taskbar visible' ([Nf.Win]::IsWindowVisible($tray))
    $r = Start-Vigil '0 700 no' $true; $l = Wait-Log 1
    Assert-That "hidden, restore fails: $l" ($l -match 'left closed, taskbar brought back$'); Assert-That 'taskbar visible again' ([Nf.Win]::IsWindowVisible($tray))

    # It crashes over and over: three new starts, then the taskbar.
    $r = Start-Vigil 'C0000005 900 yes' $true; $l = Wait-Log 4
    Assert-That "crashes: $($l.Count) lines" ($l.Count -eq 4)
    Assert-That "crash restarts: $($l[0..2] -join ' / ')" (@($l[0..2] -match 'exit code 3221225477 \(crashed\): started again directly$').Count -eq 3)
    Assert-That "gives up: $($l[3])" ($l[3] -match 'again and again\): left closed, and it brought'); Assert-That "started $(Get-Count starts) times" ((Get-Count starts) -eq 4)
    Start-Sleep -Milliseconds 1500; Assert-That 'stays given up' ((Get-Count starts) -eq 4)
    # A Rust panic counts as a crash.
    $r = Start-Vigil '65 700 yes' $true; $l = Wait-Log 1; Assert-That "panic: $l" (@($l)[0] -match 'exit code 101 \(crashed\): started again')

    # Someone else starts a new bar at once, as an update does: not a word.
    $r = Start-Vigil '0 700 yes' $true; $old = Get-Process nf-bar; $old.WaitForExit(); [IO.File]::WriteAllText("$dir\plan.txt", '0 60000 yes'); Start-Process "$dir\nf-bar.exe"
    Start-Sleep -Milliseconds 1500; Assert-That 'update: silent' (-not (Test-Path $log)); Assert-That 'update: taskbar left alone' (-not [Nf.Win]::IsWindowVisible($tray))
    # At logoff it goes too, without starting anything.
    $r = Start-Vigil '40010004 700 yes' $true; Assert-That 'logoff: leaves' ($r.WaitForExit(5000)); Assert-That 'logoff: silent' (-not (Test-Path $log))
    # No bar at first, one later.
    Stop-All; Remove-Item $log -ErrorAction SilentlyContinue; [IO.File]::WriteAllText("$dir\plan.txt", '0 700 yes'); $null = [Nf.Win]::ShowWindow($tray, 8)
    $r = Start-Process "$dir\nf-revenant.exe" -PassThru; Start-Sleep -Milliseconds 700; Start-Process "$dir\nf-bar.exe"; $l = Wait-Log 1; Assert-That "late bar: $l" ($l -match 'left closed$')
    Assert-That 'the log line starts with the time' ("$l" -match "^$(Get-Date -Format 'yyyy-MM-dd') \d\d:\d\d:\d\d the bar is gone")
} finally { Stop-All; Stop-Process $taskbar -Force -ErrorAction SilentlyContinue }
} else {
try {
    # The battery mode, on pretend plans. Layout: effigy.c.
    function Set-Effigy($names, $active, $rate, $fail) {
        $b = New-Object byte[] (20 + 8 * 108); $w = { param($at, $v) [BitConverter]::GetBytes([uint32]$v).CopyTo($b, $at) }
        & $w 0 $names.Count; & $w 4 $active; & $w 8 $rate; & $w 16 $fail
        for ($i = 0; $i -lt $names.Count; $i++) { ([Guid]$names[$i][0]).ToByteArray().CopyTo($b, 20 + 108 * $i); [Text.Encoding]::Unicode.GetBytes($names[$i][1]).CopyTo($b, 36 + 108 * $i) }
        [IO.File]::WriteAllBytes($env:NF_EFFIGY, $b)
    }
    function Get-Effigy {
        $b = [IO.File]::ReadAllBytes($env:NF_EFFIGY); $n = [BitConverter]::ToUInt32($b, 0)
        $plans = @(for ($i = 0; $i -lt $n; $i++) { [pscustomobject]@{ Name = [Text.Encoding]::Unicode.GetString($b, 36 + 108 * $i, 64).Split([char]0)[0]; Set = (0..6 | ForEach-Object { [BitConverter]::ToUInt32($b, 100 + 108 * $i + 4 * $_) }) -join ',' } })
        [pscustomobject]@{ Plans = $plans; Active = $plans[[BitConverter]::ToUInt32($b, 4)].Name; Rate = [BitConverter]::ToUInt32($b, 8) }
    }
    function Invoke-Saver($words) { $o = "$dir\out.txt"; $e = "$dir\err.txt"; $p = Start-Process "$dir\nf-torpor.exe" $words -PassThru -Wait -RedirectStandardOutput $o -RedirectStandardError $e; [pscustomobject]@{ Code = $p.ExitCode; Out = [IO.File]::ReadAllText($o); Err = [IO.File]::ReadAllText($e) } }
    $saver = @('a1841308-3541-4fab-bc81-f71556f20b4a', 'Power saver'); $balanced = @('381b4222-f694-41f0-9685-ff5bb260df2e', 'Balanced'); $own = @('a344c152-e8d1-47fd-8e96-94d0ae0956d7', 'Sapphire')
    Remove-Item $state -ErrorAction SilentlyContinue
    Set-Effigy @($balanced, $own, $saver) 1 300 0
    $before = [Convert]::ToBase64String([IO.File]::ReadAllBytes($env:NF_EFFIGY)); $x = Invoke-Saver 'saver off'
    Assert-That "off when never on: $($x.Out)" ($x.Code -eq 0 -and $x.Out -match 'off already' -and (Get-Effigy).Active -eq 'Sapphire')
    Start-Process "$dir\nf-steam.exe"; Start-Process "$dir\nf-riot.exe"; Start-Process "$dir\nf-game.exe"
    $x = Invoke-Saver 'saver on --dry'; $s = Get-Effigy
    Assert-That "dry run says it all: $($x.Out)" ($x.Out -match 'Power plan: Sapphire -> SuperSaver' -and $x.Out -match 'Screen: 300 -> 60 Hz' -and $x.Out -match 'Closing nf-steam' -and $x.Out -notmatch 'nf-riot')
    Assert-That 'dry run does nothing' ($s.Active -eq 'Sapphire' -and $s.Rate -eq 300 -and $s.Plans.Count -eq 3 -and -not (Test-Path $state) -and (Get-Process nf-steam))
    $x = Invoke-Saver 'saver on'; $s = Get-Effigy
    Assert-That "on: $($x.Out) $($s.Active) $($s.Rate)" ($x.Code -eq 0 -and $s.Active -eq 'SuperSaver' -and $s.Rate -eq 60 -and $s.Plans.Count -eq 4)
    Assert-That "settings $($s.Plans[3].Set)" ($s.Plans[3].Set -eq '40,0,0,60,20,600,6'); Assert-That 'other plans untouched' (-not ($s.Plans[0..2] | Where-Object { $_.Set -ne '0,0,0,0,0,0,0' }))
    Assert-That 'launcher closed, the running game''s kept' (-not (Get-Process nf-steam -ErrorAction SilentlyContinue) -and (Get-Process nf-riot))
    Get-Process nf-game | Stop-Process -Force; $x = Invoke-Saver 'saver on'; $s = Get-Effigy
    Assert-That 'on twice makes no second plan' ($s.Plans.Count -eq 4 -and $s.Active -eq 'SuperSaver'); Assert-That 'without the game its launcher goes' (-not (Get-Process nf-riot -ErrorAction SilentlyContinue))
    $x = Invoke-Saver 'saver off'; $s = Get-Effigy
    Assert-That "off: $($x.Out) $($s.Active) $($s.Rate)" ($x.Code -eq 0 -and $s.Active -eq 'Sapphire' -and $s.Rate -eq 300 -and -not (Test-Path $state))
    $null = Invoke-Saver 'saver on'; $s = Get-Effigy; Assert-That 'on again uses the same plan' ($s.Plans.Count -eq 4 -and $s.Active -eq 'SuperSaver')
    Remove-Item $state; $x = Invoke-Saver 'saver off'; Assert-That "off without memory: $($x.Out)" ((Get-Effigy).Active -eq 'Balanced')
    Set-Effigy @($balanced, $own, $saver) 1 300 1; $x = Invoke-Saver 'saver on'; $s = Get-Effigy
    Assert-That "refused: $($x.Out)" ($x.Code -eq 1 -and $x.Out -match 'failed, error 5' -and $s.Active -eq 'Sapphire' -and $s.Rate -eq 300)
    Remove-Item $state -ErrorAction SilentlyContinue; Set-Effigy @($balanced, $own, $saver) 1 144 0; $null = Invoke-Saver 'saver on'; $null = Invoke-Saver 'saver off'; Assert-That 'a screen that refuses the way back is reported, plan is back' ((Get-Effigy).Active -eq 'Sapphire')
    foreach ($words in 'saver', 'saver maybe', 'saver on --wet', 'nonsense') { $x = Invoke-Saver $words; Assert-That "usage for '$words'" ($x.Code -eq 2 -and $x.Err -match '^usage') }
} finally { Stop-All }
}
"${Part}: $script:right right, $script:wrong wrong"
if ($script:wrong) { exit 1 }
