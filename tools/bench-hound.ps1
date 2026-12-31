# Races bloodhound against the original finder, both with their services running for C: and D:. The original's are the
# installed ones; bloodhound's are started for this and ended again.
param([int]$Rounds = 25, [string]$Old = "$(Split-Path $PSScriptRoot)\baseline\rs.exe", [string]$New = "$(Split-Path $PSScriptRoot)\build\bloodhound.exe")
if (Get-Process VALORANT* -ErrorAction SilentlyContinue) { 'Valorant is running.'; exit 3 }
$ErrorActionPreference = 'Stop'
if (@(Get-CimInstance Win32_Process -Filter "Name='rs.exe'" | Where-Object { $_.CommandLine -match '--serve' }).Count -lt 2) { "The original's services aren't running."; exit 1 }
$dens = foreach ($d in 'C', 'D') { Start-Process $New "-d $d --serve" -PassThru -WindowStyle Hidden }
try {
    function Measure-Run($exe, $words) {
        $i = New-Object Diagnostics.ProcessStartInfo $exe, $words; $i.UseShellExecute = $false; $i.RedirectStandardOutput = $true; $i.CreateNoWindow = $true
        $clock = [Diagnostics.Stopwatch]::StartNew(); $p = [Diagnostics.Process]::Start($i); [void]$p.StandardOutput.ReadToEnd(); $p.WaitForExit(); $clock.Elapsed.TotalMilliseconds
    }
    # Waits until both have read their drives.
    foreach ($d in 'C', 'D') { [void](Measure-Run $New "-d $d zzqqxx") }; Start-Sleep -Milliseconds 500; foreach ($d in 'C', 'D') { [void](Measure-Run $New "-d $d zzqqxx") }
    "{0,-22}{1,12}{2,12}   (medians of $Rounds, ms)" -f 'question', 'original', 'bloodhound'
    foreach ($q in 'zzqqxx', 'kernel32.dll', 'notepad', '*.dll', 'e') {
        $a = @(); $b = @()
        foreach ($round in 0..$Rounds) { if ($round % 2) { $x = Measure-Run $Old $q; $y = Measure-Run $New $q } else { $y = Measure-Run $New $q; $x = Measure-Run $Old $q }; if ($round) { $a += $x; $b += $y } }
        "{0,-22}{1,12:n1}{2,12:n1}" -f $q, ($a | Sort-Object)[[int]($Rounds / 2)], ($b | Sort-Object)[[int]($Rounds / 2)]
    }
    foreach ($p in $dens) { $p.Refresh() }
    $rs = Get-CimInstance Win32_Process -Filter "Name='rs.exe'" | Where-Object { $_.CommandLine -match '--serve' } | Sort-Object CommandLine
    "{0,-22}{1,12:n1}{2,12:n1}" -f 'private memory C:, MB', ($rs[0].PrivatePageCount / 1MB), ($dens[0].PrivateMemorySize64 / 1MB)
    "{0,-22}{1,12:n1}{2,12:n1}" -f 'private memory D:, MB', ($rs[1].PrivatePageCount / 1MB), ($dens[1].PrivateMemorySize64 / 1MB)
    "{0,-22}{1,12:n0}{2,12:n0}" -f 'size, bytes', (Get-Item $Old).Length, (Get-Item $New).Length
} finally { $dens | Where-Object { -not $_.HasExited } | ForEach-Object { $_.Kill() } }
