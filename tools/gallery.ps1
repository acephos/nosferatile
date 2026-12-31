# Pictures a program's window through several series of steps side by side, and prints the titles it went through.
# Each series: name, argument, steps (see portrait.ps1), all separated by '|', the steps by spaces.
param([string]$Exe, [string[]]$Series, [int]$Wait = 1000)
$out = "$(Split-Path $PSScriptRoot)\build\portraits"
New-Item -ItemType Directory -Force $out | Out-Null
$runs = foreach ($s in $Series) {
    $name, $argument, $steps = $s -split '\|'
    $list = (@($steps -split ' ' | Where-Object { $_ }) | ForEach-Object { "'$_'" }) -join ','
    $command = "& '$PSScriptRoot\portrait.ps1' -Exe '$Exe' -Out '$out\$name' -Wait $Wait"
    if ($argument) { $command += " -Arguments '`"$argument`"'" }
    if ($list) { $command += " -Steps $list" }
    $code = [Convert]::ToBase64String([Text.Encoding]::Unicode.GetBytes($command))
    $p = Start-Process powershell "-NoProfile -ExecutionPolicy Bypass -EncodedCommand $code" -NoNewWindow -PassThru -RedirectStandardOutput "$out\$name.txt" -RedirectStandardError "$out\$name.err"
    [pscustomobject]@{ Name = $name; Process = $p }
}
$runs.Process | Wait-Process
foreach ($r in $runs) {
    "== $($r.Name)"
    Get-Content "$out\$($r.Name).txt" | ForEach-Object { $_ -replace [regex]::Escape("$out\") -replace 'title: \S+ \|' -replace '; windows: 1$' }
}
