<#
.SYNOPSIS
    Cleanly uninstalls Nosferatile binaries, Start Menu shortcuts, optional search services,
    and Add/Remove Programs metadata. Preserves user preferences unless -PurgeSettings is set.
#>
[CmdletBinding()]
param(
    [string]$InstallDir = '',
    [string]$RegistryRoot = '',
    [switch]$PerUser,
    [switch]$SkipProcessStop,
    [switch]$PurgeSettings
)

$ErrorActionPreference = 'Stop'

if (-not $InstallDir) {
    $here = Split-Path -Parent $MyInvocation.MyCommand.Path
    $InstallDir = if (Test-Path (Join-Path $here 'vena.exe')) { $here } elseif ($PerUser) { Join-Path $env:LOCALAPPDATA 'Programs\Nosferatile' } else { Join-Path $env:ProgramFiles 'Nosferatile' }
}

if (-not $RegistryRoot) {
    $RegistryRoot = if ($PerUser -or $InstallDir.StartsWith($env:LOCALAPPDATA, [StringComparison]::OrdinalIgnoreCase)) {
        'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\Nosferatile'
    } else {
        'HKLM:\Software\Microsoft\Windows\CurrentVersion\Uninstall\Nosferatile'
    }
}

$names = @(
    'arteria', 'banshee', 'bloodhound', 'bloodmoon', 'cautery',
    'chirurgeon', 'crimson', 'diadem', 'familiar', 'heart',
    'humours', 'leech', 'philtre', 'phlebotomy', 'pulse',
    'revenant', 'sigil', 'siren', 'transfusion', 'vena'
)

# 1. Remove bloodhound scheduled tasks if installed from this path
$bh = Join-Path $InstallDir 'bloodhound.exe'
$isAdmin = ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)
if ($isAdmin -and (Test-Path $bh) -and -not $SkipProcessStop) {
    try { & $bh --uninstall | Out-Null } catch {}
}

# 2. Stop running instances from InstallDir
if (-not $SkipProcessStop) {
    foreach ($p in (Get-Process -ErrorAction SilentlyContinue | Where-Object { $names -contains $_.ProcessName })) {
        try {
            if ($p.Path -and $p.Path.StartsWith($InstallDir, [StringComparison]::OrdinalIgnoreCase)) {
                $p.CloseMainWindow() | Out-Null
                if (-not $p.WaitForExit(1500)) { $p.Kill() }
            }
        } catch {}
    }
}

# 3. Remove Start Menu shortcuts
foreach ($menuRoot in @(
    (Join-Path $env:APPDATA 'Microsoft\Windows\Start Menu\Programs\Nosferatile'),
    (Join-Path $env:ProgramData 'Microsoft\Windows\Start Menu\Programs\Nosferatile')
)) {
    if ((Test-Path $menuRoot) -and -not $SkipProcessStop) {
        try { Remove-Item -Recurse -Force $menuRoot } catch {}
    }
}

# 4. Remove Add/Remove Programs key
if (Test-Path $RegistryRoot) {
    Remove-Item -Path $RegistryRoot -Recurse -Force
}

# 5. Remove installed binaries
if (Test-Path $InstallDir) {
    foreach ($n in $names) {
        $f = Join-Path $InstallDir "$n.exe"
        if (Test-Path $f) { Remove-Item -Force $f }
    }
    foreach ($extra in 'NOTICE.md', 'uninstall.ps1') {
        $f = Join-Path $InstallDir $extra
        if (Test-Path $f) { Remove-Item -Force $f }
    }
    if ((Get-ChildItem -Force $InstallDir | Measure-Object).Count -eq 0) {
        Remove-Item -Force $InstallDir
    }
}

# 6. Optional settings purge
if ($PurgeSettings) {
    $localDir = Join-Path $env:LOCALAPPDATA 'Nosferatile'
    if (Test-Path $localDir) { Remove-Item -Recurse -Force $localDir }
}

Write-Host "Uninstalled Nosferatile from $InstallDir"
