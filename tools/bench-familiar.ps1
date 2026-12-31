# Races familiar against the original launcher, out of sight and by turns, each with a home of its own that has the
# real Start menu in it. The original is the installed one; it only reads WinRust's settings, and a second one of it
# leaves the work in the background to the first. Its folder has links to the real Start menu in it: never delete that
# folder with everything in it.
# With -Doom it races how long both look through the registry before they ask whether to delete a made-up folder.
# With -Store it races how long the mod store takes to open and to have GitHub's list, and what it costs in memory.
param([switch]$Doom, [switch]$Store, [int]$Rounds = 7, [string]$Old = 'C:\Program Files\rs-search\rs-launcher.exe', [string]$New = "$(Split-Path $PSScriptRoot)\build\familiar.exe")
if (Get-Process VALORANT* -ErrorAction SilentlyContinue) { 'Valorant is running.'; exit 3 }
$ErrorActionPreference = 'Stop'
$b = "$(Split-Path $PSScriptRoot)\build"; $medium = "$b\medium.exe"; $h = "$b\race"
New-Item -ItemType Directory -Force "$h\WinRust", "$h\all\Microsoft\Windows", "$h\own\Microsoft\Windows", "$h\local" | Out-Null
$links = @{ "$h\all\Microsoft\Windows\Start Menu" = "$env:ProgramData\Microsoft\Windows\Start Menu"; "$h\own\Microsoft\Windows\Start Menu" = "$env:APPDATA\Microsoft\Windows\Start Menu" }
foreach ($k in $links.Keys) { if (-not (Test-Path $k)) { New-Item -ItemType Junction -Path $k -Target $links[$k] | Out-Null } }
[IO.File]::WriteAllText("$h\keys.txt", "search.open=none`nsearch.win_s=none`nsearch.run=none`n")
$was = @{}; foreach ($v in 'ProgramData', 'APPDATA', 'LOCALAPPDATA', 'WINRUST_SHORTCUTS') { $was[$v] = [Environment]::GetEnvironmentVariable($v) }
$env:ProgramData = "$h\all"; $env:APPDATA = "$h\own"; $env:LOCALAPPDATA = "$h\local"; $env:WINRUST_SHORTCUTS = "$h\keys.txt"
$steps = 'wait:900', 'memory', 'send:786,1,0', 'mark:300,40,161618', 'wait:300', 'send:258,110,0', 'mark:13,98,0A84FF', 'wait:400', 'type:otepad', 'wait:500', 'memory', 'key:27', 'wait:400', 'memory', 'work', 'wait:1500', 'work'
$all = @{}
if ($Doom) {
    New-Item -ItemType Directory -Force "$h\things\app" | Out-Null
    foreach ($v in 'ProgramData', 'APPDATA', 'LOCALAPPDATA') { [Environment]::SetEnvironmentVariable($v, "$h\doom") }
    New-Item -ItemType Directory -Force "$h\doom\WinRust" | Out-Null; [IO.File]::WriteAllText("$h\doom\WinRust\search-history.tsv", "1700000000`t$h\things\app`n")
    try {
        foreach ($round in 1..3) { foreach ($exe in $Old, $New) { "{0,-14} {1}" -f (Split-Path -Leaf $exe), ((& $medium "-kind:$(if ($exe -eq $Old) { 'rs_launcher' } else { 'familiar' })" $exe '-' 'wait:900' 'send:786,1,0' 'wait:400' 'right:300,98' 'key:38' 'key:13' "mark:583,$(if ($exe -eq $Old) { 317 } else { 316 }),F87171" 'work' 'memory') -join ' ; ') } }
    } finally { foreach ($v in $was.Keys) { [Environment]::SetEnvironmentVariable($v, $was[$v]) } }
    return
}
if ($Store) {
    # The list comes from the web, so the time until it is there says more about the line than about the program.
    $what = 'window there, ms', 'list there, ms', 'private memory before, MB', 'private memory with it, MB', 'private memory after, MB', 'processor time in all, ms'
    try {
        foreach ($round in 0..5) { foreach ($exe in $(if ($round % 2) { $Old, $New } else { $New, $Old })) {
            $old1 = $exe -eq $Old
            $out = & $medium "-kind:$(if ($old1) { 'rs_launcher' } else { 'familiar' })" $exe '-' 'wait:900' 'memory' 'send:786,1,0' 'wait:300' 'type:mods' 'wait:700' 'key:13' "turn:$(if ($old1) { 'rs_store' } else { 'familiar_store' })" 'mark:50,148,0A84FF' 'mark:330,317,0A84FF' 'wait:500' 'memory' 'close' 'wait:700' 'turn:' 'memory' 'work'
            if ($round -eq 0) { continue }
            $n = @($out | Where-Object { $_ -match '^(memory|mark|work) ' } | ForEach-Object { [double](($_ -split ' ')[1]) })
            if ($n.Count -ne 6) { "round ${round}: $exe : $($out -join ' ; ')"; continue }
            if (-not $all[$exe]) { $all[$exe] = New-Object Collections.ArrayList }
            [void]$all[$exe].Add(@($n[1], $n[2], ($n[0] / 1024), ($n[3] / 1024), ($n[4] / 1024), $n[5]))
        } }
    } finally { foreach ($v in $was.Keys) { [Environment]::SetEnvironmentVariable($v, $was[$v]) } }
    "{0,-36}{1,12}{2,12}   (medians of 5)" -f '', 'original', 'familiar'
    for ($i = 0; $i -lt $what.Count; $i++) { $v = foreach ($exe in $Old, $New) { $s = @($all[$exe] | ForEach-Object { $_[$i] } | Sort-Object); $s[[int][math]::Floor($s.Count / 2)] }; "{0,-36}{1,12:n1}{2,12:n1}" -f $what[$i], $v[0], $v[1] }
    return
}
try {
    foreach ($round in 0..$Rounds) {
        foreach ($exe in $(if ($round % 2) { $Old, $New } else { $New, $Old })) {
            $out = & $medium "-kind:$(if ($exe -eq $Old) { 'rs_launcher' } else { 'familiar' })" $exe '-' @steps
            # The first round only warms up the disk's memory.
            if ($round -eq 0) { continue }
            $n = @($out | Where-Object { $_ -match '^(window|memory|mark|work) ' } | ForEach-Object { [double](($_ -split ' ')[1]) })
            if ($n.Count -ne 8) { "round ${round}: $exe : $($out -join ' ; ')"; continue }
            if (-not $all[$exe]) { $all[$exe] = New-Object Collections.ArrayList }
            [void]$all[$exe].Add(@($n[0], $n[2], $n[3], ($n[1] / 1024), ($n[4] / 1024), ($n[5] / 1024), $n[6], ($n[7] - $n[6])))
        }
    }
} finally { foreach ($v in $was.Keys) { [Environment]::SetEnvironmentVariable($v, $was[$v]) } }
$what = 'window there, ms', 'shown after the key, ms', 'rows after the first letter, ms', 'private memory, waiting, MB', 'private memory, with rows, MB', 'private memory, sent away, MB', 'processor time in all, ms', 'processor time in 1.5 s hidden, ms'
"{0,-36}{1,12}{2,12}   (medians of $Rounds)" -f '', 'original', 'familiar'
"{0,-36}{1,12:n0}{2,12:n0}" -f 'size, bytes', (Get-Item $Old).Length, (Get-Item $New).Length
for ($i = 0; $i -lt $what.Count; $i++) {
    $v = foreach ($exe in $Old, $New) { $s = @($all[$exe] | ForEach-Object { $_[$i] } | Sort-Object); $s[[int][math]::Floor($s.Count / 2)] }
    "{0,-36}{1,12:n1}{2,12:n1}" -f $what[$i], $v[0], $v[1]
}
