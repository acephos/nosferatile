# Sigil next to the original, out of sight: how long until the window shows, and
# what it holds after being scrolled, searched and painted many times. One at a time, in turn, middle of all rounds.
param([string[]]$Exe = @("$(Split-Path $PSScriptRoot)\baseline\rust-shortcuts.exe", "$(Split-Path $PSScriptRoot)\build\sigil.exe"), [int]$Rounds = 7)
if (Get-Process VALORANT-Win64-Shipping, VALORANT -ErrorAction SilentlyContinue) { 'Valorant is running.'; exit 3 }
$b = "$(Split-Path $PSScriptRoot)\build"; $h = "$b\etch\bench"; New-Item -ItemType Directory -Force "$h\WinRust" | Out-Null
[IO.File]::WriteAllText("$h\WinRust\lang.txt", 'en')
$work = 1..12 | ForEach-Object { 'wheel:-1200,500,300'; 'key:35'; 'key:36'; 'type:ctrl'; 'wait:10'; 'key:27' }
$steps = @('wait:1500', 'memory', 'work') + $work + @('wait:1500', 'memory') + $work + @('wait:1500', 'memory', 'work', 'key:27', 'close')
$found = @{}
foreach ($round in 0..$Rounds) { foreach ($e in $Exe) {
    $i = New-Object Diagnostics.ProcessStartInfo "$b\medium.exe"
    $i.Arguments = (@("-kind:$(if ($e -match 'sigil') { 'Sigil' } else { 'WinRustShortcuts' })", $e, '--all') + $steps | ForEach-Object { '"' + $_ + '"' }) -join ' '
    $i.UseShellExecute = $false; $i.CreateNoWindow = $true; $i.RedirectStandardOutput = $true
    foreach ($v in 'ProgramData', 'APPDATA', 'LOCALAPPDATA') { $i.EnvironmentVariables[$v] = $h }; $i.EnvironmentVariables['WINRUST_SHORTCUTS'] = "$h\s.txt"
    $p = [Diagnostics.Process]::Start($i); $t = $p.StandardOutput.ReadToEnd(); $p.WaitForExit()
    if ($round -eq 0) { continue }
    $m = [regex]::Matches($t, 'memory (\d+) KB, handles (\d+)'); $w = [regex]::Matches($t, 'work (\d+)')
    if (-not $found[$e]) { $found[$e] = @() }
    $found[$e] += [pscustomobject]@{ window = [double][regex]::Match($t, 'window ([\d.]+)').Groups[1].Value; first = [int]$m[0].Groups[1].Value; mid = [int]$m[1].Groups[1].Value; last = [int]$m[2].Groups[1].Value; h1 = [int]$m[1].Groups[2].Value; h2 = [int]$m[2].Groups[2].Value; start = [int]$w[0].Groups[1].Value; all = [int]$w[1].Groups[1].Value }
} }
function Middle($v) { $s = @($v | Sort-Object); $s[[math]::Floor($s.Count / 2)] }
$Exe | ForEach-Object { $r = $found[$_]; [pscustomobject]@{ program = Split-Path $_ -Leaf; bytes = (Get-Item $_).Length; window_ms = Middle $r.window; private_KB = Middle $r.first; worked_KB = Middle $r.mid; more_KB = Middle $r.last; handles = "$(Middle $r.h1) $(Middle $r.h2)"; start_cpu_ms = Middle $r.start; cpu_ms = Middle $r.all } } | Format-Table -AutoSize | Out-String -Width 200