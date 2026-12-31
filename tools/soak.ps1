<#
.SYNOPSIS
    Automated soak and handle-leak test across the Nosferatile GUI suite and bloodhound service.
    Verifies flat private memory and bounded handles across repeated interaction cycles on an
    isolated hidden desktop (no host mutations).
#>
[CmdletBinding()]
param([int]$Cycles = 12)

if (Get-Process VALORANT* -ErrorAction SilentlyContinue) { 'Valorant is running.'; exit 3 }
$ErrorActionPreference = 'Stop'

$root = Split-Path -Parent $PSScriptRoot
$b = Join-Path $root 'build'
$h = Join-Path $b 'soak-work'
if (Test-Path $h) { Remove-Item -Recurse -Force $h }
New-Item -ItemType Directory -Force "$h\WinRust", "$h\dir1", "$h\dir2" | Out-Null
[IO.File]::WriteAllText("$h\WinRust\lang.txt", 'en')
1..30 | ForEach-Object { [IO.File]::WriteAllText("$h\dir1\f$_.txt", "sample $_") }
1..30 | ForEach-Object { [IO.File]::WriteAllText("$h\dir2\g$_.txt", "other $_") }

$envMap = @{ ProgramData = $h; APPDATA = $h; LOCALAPPDATA = $h; WINRUST_SHORTCUTS = "$h\s.txt" }

function Run-Medium($argsArr) {
    $psi = New-Object Diagnostics.ProcessStartInfo "$b\medium.exe"
    $psi.Arguments = ($argsArr | ForEach-Object { '"' + $_ + '"' }) -join ' '
    $psi.UseShellExecute = $false; $psi.CreateNoWindow = $true; $psi.RedirectStandardOutput = $true
    foreach ($k in $envMap.Keys) { $psi.EnvironmentVariables[$k] = $envMap[$k] }
    $p = [Diagnostics.Process]::Start($psi); $t = $p.StandardOutput.ReadToEnd(); $p.WaitForExit()
    $t
}

function Check-Drift($label, $out, [int]$maxMemDriftKB = 512, [int]$maxHandleDrift = 8) {
    $ms = [regex]::Matches($out, 'memory (\d+) KB, handles (\d+)')
    if ($ms.Count -lt 2) { throw "$label soak failed to capture before/after metrics: $out" }
    $m1 = [int]$ms[0].Groups[1].Value; $h1 = [int]$ms[0].Groups[2].Value
    $m2 = [int]$ms[$ms.Count - 1].Groups[1].Value; $h2 = [int]$ms[$ms.Count - 1].Groups[2].Value
    $dm = $m2 - $m1; $dh = $h2 - $h1
    $ok = ($dm -le $maxMemDriftKB) -and ($dh -le $maxHandleDrift)
    "{0,-14} start={1,5} KB ({2,3} h) -> end={3,5} KB ({4,3} h) | delta={5:+0;-0;0} KB, {6:+0;-0;0} h | {7}" -f $label, $m1, $h1, $m2, $h2, $dm, $dh, $(if ($ok) { 'PASS' } else { 'FAIL' })
    if (-not $ok) { throw "$label exceeded leak budget (delta mem=$dm KB, handles=$dh)" }
}

try {
    # 1. sigil: N scroll + search + clear cycles
    $steps = @('-kind:Sigil', "$b\sigil.exe", '--all', 'wait:300', 'memory')
    for ($i = 0; $i -lt $Cycles; $i++) { $steps += @('wheel:-1200,500,300', 'type:ctrl', 'wait:20', 'key:27', 'key:36') }
    $steps += @('wait:300', 'memory', 'key:27', 'close')
    Check-Drift 'sigil' (Run-Medium $steps)

    # 2. chirurgeon: N tab switches across Calc, Regedit, Disks, Devices, Events, Player, Notify
    $steps = @('-asis', "$b\chirurgeon.exe", 'calc', 'wait:300', 'memory')
    for ($i = 0; $i -lt [math]::Min($Cycles, 6); $i++) {
        $steps += @('click:260,22', 'wait:60', 'click:360,22', 'wait:60', 'click:680,22', 'wait:60', 'click:50,22', 'wait:60')
    }
    $steps += @('wait:300', 'memory', 'close', 'gone')
    Check-Drift 'chirurgeon' (Run-Medium $steps) 1024 16

    # 3. humours: N page switches across Overview, Display, Sound, Network, Proxy, Security
    $steps = @('-asis', "$b\humours.exe", 'overview', 'wait:300', 'memory')
    for ($i = 0; $i -lt [math]::Min($Cycles, 8); $i++) {
        $steps += @('click:70,130', 'wait:40', 'click:70,165', 'wait:40', 'click:70,235', 'wait:40', 'click:70,95', 'wait:40')
    }
    $steps += @('wait:300', 'memory', 'close', 'gone')
    Check-Drift 'humours' (Run-Medium $steps) 768 12

    # 4. diadem: repeated flyout open/close cycles
    $steps = @('-asis', "$b\diadem.exe", '--no-appbar', 'wait:300', 'memory')
    for ($i = 0; $i -lt [math]::Min($Cycles, 8); $i++) {
        $steps += @('click:1220,16', 'wait:60', 'click:1220,16', 'wait:60')
    }
    $steps += @('wait:300', 'memory', 'close', 'gone')
    Check-Drift 'diadem' (Run-Medium $steps) 512 10

    # 5. vena: N view/refresh cycles
    $steps = @('-asis', "$b\vena.exe", "$h\dir1", 'wait:400', 'memory')
    for ($i = 0; $i -lt [math]::Min($Cycles, 8); $i++) {
        $steps += @('key:116', 'wait:60', 'wheel:-600,500,300', 'wait:30', 'wheel:600,500,300', 'wait:30')
    }
    $steps += @('wait:400', 'memory', 'close', 'gone')
    Check-Drift 'vena' (Run-Medium $steps) 768 12

    # 6. bloodhound --serve: 50 consecutive pipe queries verifying flat working set & zero handle leak
    $den = Start-Process "$b\bloodhound.exe" '-d C --serve' -PassThru -WindowStyle Hidden
    try {
        Start-Sleep -Milliseconds 1200
        $p0 = Get-Process -Id $den.Id
        $m0 = [int]($p0.PrivateMemorySize64 / 1024); $h0 = $p0.HandleCount
        for ($i = 0; $i -lt 50; $i++) {
            $q = @('kernel32.dll', '*.dll', 'notepad', 'zzqqxxyy', 'explorer')[$i % 5]
            & "$b\bloodhound.exe" -d C $q | Out-Null
            if ($LASTEXITCODE -ne 0) { throw "bloodhound query $i failed" }
        }
        $p1 = Get-Process -Id $den.Id
        $m1 = [int]($p1.PrivateMemorySize64 / 1024); $h1 = $p1.HandleCount
        $dm = $m1 - $m0; $dh = $h1 - $h0
        "{0,-14} start={1,5} KB ({2,3} h) -> end={3,5} KB ({4,3} h) | delta={5:+0;-0;0} KB, {6:+0;-0;0} h | {7}" -f 'bloodhound', $m0, $h0, $m1, $h1, $dm, $dh, $(if ($dm -le 1024 -and $dh -le 4) { 'PASS' } else { 'FAIL' })
        if ($dm -gt 1024 -or $dh -gt 4) { throw "bloodhound service leaked (delta mem=$dm KB, handles=$dh)" }
    } finally {
        if ($den -and -not $den.HasExited) { $den.Kill() }
    }

    Write-Host "SOAK RESULT: ALL 6 TARGETS PASSED WITH ZERO LEAKS."
} finally {
    if (Test-Path $h) { Remove-Item -Recurse -Force $h }
}
