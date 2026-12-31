# Races bloodhound's search inside files against the original's, both with services for C: and D:. What each learns goes
# to a folder made for this. "first" is with nothing learned yet, "again" with everything; Windows has the files in
# memory either way, after one round that doesn't count.
param([int]$Rounds = 7, [string]$Old = "$(Split-Path $PSScriptRoot)\baseline\rs.exe", [string]$New = "$(Split-Path $PSScriptRoot)\build\bloodhound.exe")
if (Get-Process VALORANT* -ErrorAction SilentlyContinue) { 'Valorant is running.'; exit 3 }
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot; $box = "$root\build\feast-bench"; if (Test-Path $box) { Remove-Item -Recurse -Force $box }; $home1 = "$box\new"; $home2 = "$box\old"
$dens = foreach ($d in 'C', 'D') { Start-Process $New "-d $d --serve" -PassThru -WindowStyle Hidden }
function Measure-Run($exe, $q, $data) {
    $i = New-Object Diagnostics.ProcessStartInfo $exe, $q; $i.UseShellExecute = $false; $i.RedirectStandardOutput = $true; $i.CreateNoWindow = $true; $i.EnvironmentVariables['LOCALAPPDATA'] = $data
    $clock = [Diagnostics.Stopwatch]::StartNew(); $p = [Diagnostics.Process]::Start($i); $script:text = $p.StandardOutput.ReadToEnd(); $p.WaitForExit(); $ms = $clock.Elapsed.TotalMilliseconds
    $script:peak = $p.PeakWorkingSet64 / 1MB; $script:hits = @($script:text -split "`n" | Where-Object { $_.Trim() }).Count; $ms
}
function Clear-Learned { foreach ($h in $home1, $home2) { if (Test-Path $h) { Remove-Item -Recurse -Force $h }; New-Item -ItemType Directory $h | Out-Null } }
function Mid($v) { ($v | Sort-Object)[[int][math]::Floor($v.Count / 2)] }
try {
    foreach ($d in 'C', 'D') { [void](Measure-Run $New "-d $d zzqqxx" $home1) }; Start-Sleep -Milliseconds 700
    "{0,-46}{1,9}{2,11}{3,9}{4,11}{5,12}" -f 'question', 'rs first', 'ours first', 'rs again', 'ours again', 'hits rs/ours'
    foreach ($q in 'text:zzqqxxyy', 'text:the function', "text:zzqqxxyy $root-winrust", "text:borrow $root-winrust", 'text:needle C:\Program Files') {
        $t = @(), @(), @(), @(); $n1 = $n2 = 0
        foreach ($round in 0..$Rounds) {
            Clear-Learned
            if ($round % 2) { $a = Measure-Run $Old $q $home2; $n1 = $hits; $b = Measure-Run $New $q $home1; $n2 = $hits } else { $b = Measure-Run $New $q $home1; $n2 = $hits; $a = Measure-Run $Old $q $home2; $n1 = $hits }
            if ($round % 2) { $c = Measure-Run $Old $q $home2; $d = Measure-Run $New $q $home1 } else { $d = Measure-Run $New $q $home1; $c = Measure-Run $Old $q $home2 }
            if ($round) { $t[0] += $a; $t[1] += $b; $t[2] += $c; $t[3] += $d }
        }
        "{0,-46}{1,9:n0}{2,11:n0}{3,9:n0}{4,11:n0}{5,12}" -f $q, (Mid $t[0]), (Mid $t[1]), (Mid $t[2]), (Mid $t[3]), "$n1/$n2"
    }
    "learned, MB: rs {0:n1}, ours {1:n1}" -f ((Get-ChildItem $home2 -Recurse -File | Measure-Object Length -Sum).Sum / 1MB), ((Get-ChildItem $home1 -Recurse -File | Measure-Object Length -Sum).Sum / 1MB)
} finally { $dens | Where-Object { -not $_.HasExited } | ForEach-Object { $_.Kill() }; if (Test-Path $box) { Remove-Item -Recurse -Force $box } }
