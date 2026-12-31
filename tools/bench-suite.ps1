# Benchmarks the 12 new Nosferatile programs against their WinRust 0.9.1 baseline counterparts.
# GUI apps run on an isolated hidden desktop via build\medium.exe with fake APPDATA/ProgramData.
# CLI apps run read-only dry-run/audit flags via kernel GetProcessTimes / K32GetProcessMemoryInfo.
param([int]$Rounds = 3)
if (Get-Process VALORANT-Win64-Shipping, VALORANT -ErrorAction SilentlyContinue) { 'Valorant is running.'; exit 3 }
$root = Split-Path $PSScriptRoot
$b = "$root\build"; $base = "$root\baseline"
$h = "$b\suite-bench"; New-Item -ItemType Directory -Force "$h\WinRust", "$h\rtaskmgr" | Out-Null
[IO.File]::WriteAllText("$h\WinRust\lang.txt", 'en')

function Mid($v) { $s = @($v | Sort-Object); if ($s.Count -eq 0) { 0 } else { $s[[math]::Floor($s.Count / 2)] } }

Write-Host "=== 1. BINARY SIZES (ALL 20 PROGRAMS) ==="
$all20 = @(
    @('leech','rs-du'),
    @('arteria','wiztree'),
    @('bloodhound','rs'),
    @('familiar','rs-launcher'),
    @('bloodmoon','photoview'),
    @('crimson','rs-wallpaper'),
    @('sigil','rust-shortcuts'),
    @('revenant','reshell'),
    @('pulse','rtaskmgr'),
    @('chirurgeon','wintools'),
    @('humours','rust-settings'),
    @('philtre','oxid-settings'),
    @('heart','rs-shell'),
    @('vena','rust-explorer'),
    @('diadem','topbar'),
    @('banshee','view-bar-spotify'),
    @('siren','rusty-lyrics'),
    @('cautery','purge'),
    @('phlebotomy','debloat'),
    @('transfusion','winrust-dev-dl')
)
$totNew = 0L; $totOld = 0L
$rows = foreach ($p in $all20) {
    $na = (Get-Item "$b\$($p[0]).exe").Length
    $nb = (Get-Item "$base\$($p[1]).exe").Length
    $totNew += $na; $totOld += $nb
    [pscustomobject]@{
        nosferatile = $p[0]
        new_B = $na
        winrust = $p[1]
        old_B = $nb
        ratio = "{0:N1}x" -f ($nb / [double]$na)
    }
}
$rows | Format-Table -AutoSize | Out-String -Width 140
"TOTAL: Nosferatile = {0:N2} MB ({1:N0} B)  vs  WinRust = {2:N2} MB ({3:N0} B)  -> {4:N1}x smaller" -f ($totNew/1MB), $totNew, ($totOld/1MB), $totOld, ($totOld/[double]$totNew)

Write-Host "`n=== 2. CLI BENCHMARKS (DRY-RUN / AUDIT / HELP, $Rounds ROUNDS) ==="
& "$PSScriptRoot\bench.ps1" -Exe "$base\rs-shell.exe", "$b\heart.exe" -Arguments @('--dry-run') -Rounds $Rounds
& "$PSScriptRoot\bench.ps1" -Exe "$base\purge.exe", "$b\cautery.exe" -Arguments @() -Rounds $Rounds
& "$PSScriptRoot\bench.ps1" -Exe "$base\debloat.exe", "$b\phlebotomy.exe" -Arguments @('ntfs') -Rounds $Rounds
& "$PSScriptRoot\bench.ps1" -Exe "$base\winrust-dev-dl.exe", "$b\transfusion.exe" -Arguments @('--help') -Rounds $Rounds

Write-Host "`n=== 3. GUI BENCHMARKS (HIDDEN DESKTOP, $Rounds ROUNDS) ==="
$guiPairs = @(
    @('philtre', @(), 'oxid-settings', @()),
    @('chirurgeon', @('calc'), 'wintools', @('calc')),
    @('humours', @('about'), 'rust-settings', @('about')),
    @('vena', @('C:\Windows'), 'rust-explorer', @('C:\Windows')),
    @('diadem', @(), 'topbar', @()),
    @('banshee', @(), 'view-bar-spotify', @()),
    @('siren', @(), 'rusty-lyrics', @())
)
$guiOut = foreach ($g in $guiPairs) {
    $res = @{}
    foreach ($side in @(0, 2)) {
        $name = $g[$side]; $args0 = $g[$side+1]
        $exe = if ($side -eq 0) { "$b\$name.exe" } else { "$base\$name.exe" }
        $wins = @(); $mems = @(); $hnds = @(); $cpus = @()
        for ($r = 0; $r -le $Rounds; $r++) {
            $psi = New-Object Diagnostics.ProcessStartInfo "$b\medium.exe"
            $st = @('-asis', $exe) + $args0 + @('wait:1200', 'memory', 'work', 'close')
            $psi.Arguments = ($st | ForEach-Object { '"' + $_ + '"' }) -join ' '
            $psi.UseShellExecute = $false; $psi.CreateNoWindow = $true; $psi.RedirectStandardOutput = $true
            foreach ($v in 'ProgramData', 'APPDATA', 'LOCALAPPDATA') { $psi.EnvironmentVariables[$v] = $h }
            $p = [Diagnostics.Process]::Start($psi); $t = $p.StandardOutput.ReadToEnd(); $p.WaitForExit()
            if ($r -eq 0) { continue }
            $wm = [regex]::Match($t, 'window ([\d.]+)')
            $mm = [regex]::Match($t, 'memory (\d+) KB, handles (\d+)')
            $cm = [regex]::Match($t, 'work (\d+)')
            if ($wm.Success) { $wins += [double]$wm.Groups[1].Value }
            if ($mm.Success) { $mems += [int]$mm.Groups[1].Value; $hnds += [int]$mm.Groups[2].Value }
            if ($cm.Success) { $cpus += [int]$cm.Groups[1].Value }
        }
        $res[$name] = [pscustomobject]@{
            win_ms = [math]::Round((Mid $wins), 1)
            mem_MB = [math]::Round((Mid $mems) / 1024, 1)
            handles = Mid $hnds
            cpu_ms = Mid $cpus
        }
    }
    $n0 = $g[0]; $n1 = $g[2]
    [pscustomobject]@{
        pair = "$n0 vs $n1"
        new_win_ms = $res[$n0].win_ms; old_win_ms = $res[$n1].win_ms
        new_mem_MB = $res[$n0].mem_MB; old_mem_MB = $res[$n1].mem_MB
        new_cpu_ms = $res[$n0].cpu_ms; old_cpu_ms = $res[$n1].cpu_ms
        new_hnd = $res[$n0].handles;   old_hnd = $res[$n1].handles
    }
}
$guiOut | Format-Table -AutoSize | Out-String -Width 160
