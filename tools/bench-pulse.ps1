# Benchmarks pulse against WinRust's rtaskmgr 0.9.1 on a hidden desktop with isolated APPDATA.
param([int]$Rounds = 5)
if (Get-Process VALORANT-Win64-Shipping, VALORANT -ErrorAction SilentlyContinue) { 'Valorant is running.'; exit 3 }
$root = Split-Path $PSScriptRoot
$b = "$root\build"; $h = "$b\pulse-bench"
New-Item -ItemType Directory -Force "$h\WinRust", "$h\rtaskmgr" | Out-Null
[IO.File]::WriteAllText("$h\WinRust\lang.txt", 'en')
# Neither may ask whether to stay beside the clock.
[IO.File]::WriteAllText("$h\rtaskmgr\settings.ini", "to_tray=0`ntray_asked=1`n")
$exes = @("$root\baseline\rtaskmgr.exe", "$b\pulse.exe")
$steps = @('wait:2200', 'memory', 'work', 'wait:2200', 'memory', 'work', 'close')
$found = @{}
foreach ($round in 0..$Rounds) {
    foreach ($e in $exes) {
        $psi = New-Object Diagnostics.ProcessStartInfo "$b\medium.exe"
        $psi.Arguments = (@('-asis', $e, '') + $steps | ForEach-Object { '"' + $_ + '"' }) -join ' '
        $psi.UseShellExecute = $false; $psi.CreateNoWindow = $true; $psi.RedirectStandardOutput = $true
        foreach ($v in 'ProgramData', 'APPDATA', 'LOCALAPPDATA') { $psi.EnvironmentVariables[$v] = $h }
        $p = [Diagnostics.Process]::Start($psi); $t = $p.StandardOutput.ReadToEnd(); $p.WaitForExit()
        if ($round -eq 0) { continue }
        $m = [regex]::Matches($t, 'memory (\d+) KB, handles (\d+)')
        $w = [regex]::Matches($t, 'work (\d+)')
        $win = [regex]::Match($t, 'window ([\d.]+)')
        if ($m.Count -lt 2 -or $w.Count -lt 2) { continue }
        if (-not $found[$e]) { $found[$e] = @() }
        $found[$e] += [pscustomobject]@{
            window = if ($win.Success) { [double]$win.Groups[1].Value } else { 0.0 }
            mem1_kb = [int]$m[0].Groups[1].Value
            mem2_kb = [int]$m[1].Groups[1].Value
            handles = [int]$m[1].Groups[2].Value
            cpu_ms = [int]$w[1].Groups[1].Value
            late_ms = [int]$w[1].Groups[1].Value - [int]$w[0].Groups[1].Value
        }
    }
}
function Mid($v) { $s = @($v | Sort-Object); $s[[math]::Floor($s.Count / 2)] }
$exes | ForEach-Object {
    $r = $found[$_]
    [pscustomobject]@{
        program = Split-Path $_ -Leaf
        bytes = (Get-Item $_).Length
        window_ms = [math]::Round((Mid $r.window), 1)
        mem_MB = [math]::Round((Mid $r.mem2_kb) / 1024, 1)
        handles = Mid $r.handles
        cpu_ms_4s = Mid $r.cpu_ms
        cpu_ms_last_2s = Mid $r.late_ms
    }
} | Format-Table -AutoSize | Out-String -Width 200
