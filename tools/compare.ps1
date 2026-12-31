# Compares leech.exe with the original rs-du.exe on real drives. Read-only; needs administrator rights.
# The original runs before and after ours, so files that change meanwhile are told apart from faults.
param([string]$New = "$PSScriptRoot\..\build\leech.exe", [string]$Old = "$PSScriptRoot\..\baseline\rs-du.exe", [int]$Top = 3000)
if (Get-Process VALORANT-Win64-Shipping, VALORANT -ErrorAction SilentlyContinue) { 'Valorant is running: not scanning.'; exit 3 }
$work = {
    param($New, $Old, $Top, $Drive, $Mode)
    [Console]::OutputEncoding = [Text.Encoding]::UTF8
    Add-Type -AssemblyName System.Web.Extensions
    $js = New-Object Web.Script.Serialization.JavaScriptSerializer; $js.MaxJsonLength = [int]::MaxValue
    $a = @($Drive, '--json', '--top', $Top, '--depth', '4') + @($Mode | Where-Object { $_ })
    $r = foreach ($exe in $Old, $New, $Old) { , $js.DeserializeObject(((& $exe @a 2>$null) -join '')) }
    foreach ($k in 'folders', 'files') {
        $m = foreach ($j in $r) { $h = @{}; foreach ($x in $j[$k]) { $h[$x.path] = $x.bytes }; , $h }
        $o, $n, $o2 = $m
        $c = @{ same = 0; changing = 0 }; $bad = @()
        # At the end of a full list, equal sizes may be cut off differently; that is not a fault.
        $floor = if ($o.Count -ge $Top) { ($o.Values | Measure-Object -Minimum).Minimum } else { -1 }
        foreach ($p in @($o.Keys) + @($n.Keys | Where-Object { -not $o.ContainsKey($_) })) {
            if ($n[$p] -eq $o[$p] -or ($null -ne $n[$p] -and $n[$p] -eq $o2[$p])) { $c.same++ }
            elseif ($o[$p] -ne $o2[$p]) { $c.changing++ }
            elseif ([math]::Max([long]$o[$p], [long]$n[$p]) -le $floor) { $c.same++ }
            else { $bad += "    $p original=$($o[$p]) new=$($n[$p])" }
        }
        # The original lists some files under their short alias (NAME~1.DLL); we give the real name.
        $gone = @($bad | Where-Object { $_ -match '^    (.*\\)[^\\]*~\d[^\\]*original=(\d+) new=$' } | ForEach-Object { [void]($_ -match '^    (.*\\)[^\\]*original=(\d+) new=$'); "$($Matches[1])|$($Matches[2])" })
        $renamed = @($bad | Where-Object { ($_ -match '^    (.*\\)[^\\]*original=(\d+) new=$' -or $_ -match '^    (.*\\)[^\\]*original= new=(\d+)$') -and $gone -contains "$($Matches[1])|$($Matches[2])" })
        $bad = @($bad | Where-Object { $renamed -notcontains $_ })
        "$Drive $Mode $k original=$($o.Count) new=$($n.Count) same=$($c.same) changing=$($c.changing) better-name=$($renamed.Count / 2) FAULTS=$($bad.Count)"
        $bad | Select-Object -First 8
    }
}
$jobs = foreach ($d in 'D:', 'C:') { foreach ($m in '', '--logical') { Start-Job $work -ArgumentList (Resolve-Path $New).Path, (Resolve-Path $Old).Path, $Top, $d, $m } }
$jobs | Wait-Job | Receive-Job
$jobs | Remove-Job