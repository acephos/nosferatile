<#
.SYNOPSIS
    Installs the 20-program Nosferatile suite with integrity verification, VC++ runtime check,
    Start Menu shortcuts, and Add/Remove Programs registration.
.EXAMPLE
    .\install.ps1
    .\install.ps1 -PerUser
    .\install.ps1 -InstallDir "C:\Tools\Nosferatile" -NoShortcuts
#>
[CmdletBinding()]
param(
    [string]$Version = '1.0.0',
    [string]$SourceDir = '',
    [string]$InstallDir = '',
    [switch]$PerUser,
    [switch]$NoShortcuts,
    [switch]$InstallSearchService,
    [string]$RegistryRoot = ''
)

$ErrorActionPreference = 'Stop'

# 1. Architecture & OS pre-flight
if (-not [Environment]::Is64BitOperatingSystem) {
    throw 'Nosferatile requires 64-bit (x64) Windows 10 1809+ or Windows 11.'
}
$osBuild = [Environment]::OSVersion.Version.Build
if ($osBuild -lt 17763) {
    throw "Windows build $osBuild is unsupported. Nosferatile requires Windows 10 1809 (build 17763) or later."
}

# 2. Check Visual C++ Runtime (VCRUNTIME140.dll)
$vcDll = Join-Path $env:SystemRoot 'System32\vcruntime140.dll'
if (-not (Test-Path $vcDll)) {
    Write-Warning 'vcruntime140.dll was not found in System32.'
    Write-Warning 'Install the Microsoft Visual C++ 2015-2022 Redistributable (x64): https://aka.ms/vs/17/release/vc_redist.x64.exe'
    throw 'Missing required Visual C++ x64 Runtime (vcruntime140.dll).'
}

# 3. Resolve source and destination paths
if (-not $SourceDir) {
    $here = Split-Path -Parent $MyInvocation.MyCommand.Path
    if (Test-Path (Join-Path $here 'bin\vena.exe')) {
        $SourceDir = Join-Path $here 'bin'
    } elseif (Test-Path (Join-Path $here '..\build\vena.exe')) {
        $SourceDir = (Resolve-Path (Join-Path $here '..\build')).Path
    } else {
        throw 'Cannot locate Nosferatile binaries. Pass -SourceDir explicitly.'
    }
}

$isAdmin = ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)
if (-not $InstallDir) {
    if ($PerUser -or -not $isAdmin) {
        $PerUser = $true
        $InstallDir = Join-Path $env:LOCALAPPDATA 'Programs\Nosferatile'
    } else {
        $InstallDir = Join-Path $env:ProgramFiles 'Nosferatile'
    }
}

$apps = @(
    'arteria.exe', 'banshee.exe', 'bloodhound.exe', 'bloodmoon.exe', 'cautery.exe',
    'chirurgeon.exe', 'crimson.exe', 'diadem.exe', 'familiar.exe', 'heart.exe',
    'humours.exe', 'leech.exe', 'philtre.exe', 'phlebotomy.exe', 'pulse.exe',
    'revenant.exe', 'sigil.exe', 'siren.exe', 'transfusion.exe', 'vena.exe'
)

# 4. Verify manifest integrity via transfusion.exe if manifest.txt is present
$manifestPath = Join-Path (Split-Path -Parent $SourceDir) 'manifest.txt'
$transfusion = Join-Path $SourceDir 'transfusion.exe'
if ((Test-Path $manifestPath) -and (Test-Path $transfusion)) {
    Write-Host "Verifying package integrity via transfusion.exe..."
    & $transfusion --verify-manifest $manifestPath $SourceDir | Out-Null
    if ($LASTEXITCODE -ne 0) {
        throw "Package integrity verification failed (transfusion exit $LASTEXITCODE). Aborting install."
    }
}

# 5. Stage & copy binaries atomically
New-Item -ItemType Directory -Force -Path $InstallDir | Out-Null
$totalBytes = 0L
foreach ($exe in $apps) {
    $src = Join-Path $SourceDir $exe
    if (-not (Test-Path $src)) { throw "Missing binary in package: $src" }
    $dst = Join-Path $InstallDir $exe
    $tmp = "$dst.installing"
    Copy-Item -Path $src -Destination $tmp -Force
    Move-Item -Path $tmp -Destination $dst -Force
    $totalBytes += (Get-Item $dst).Length
}

# Copy uninstaller & license notice alongside binaries
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
foreach ($extra in 'uninstall.ps1', 'NOTICE.md') {
    $p = Join-Path $here $extra
    if (-not (Test-Path $p)) { $p = Join-Path (Split-Path -Parent $here) $extra }
    if (Test-Path $p) { Copy-Item -Path $p -Destination (Join-Path $InstallDir $extra) -Force }
}

# 6. Register Add/Remove Programs uninstall metadata
if (-not $RegistryRoot) {
    $RegistryRoot = if ($PerUser) { 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\Nosferatile' } else { 'HKLM:\Software\Microsoft\Windows\CurrentVersion\Uninstall\Nosferatile' }
}
New-Item -Path $RegistryRoot -Force | Out-Null
$uninstallScript = Join-Path $InstallDir 'uninstall.ps1'
$uninstallCmd = "powershell.exe -NoProfile -ExecutionPolicy Bypass -File `"$uninstallScript`" -InstallDir `"$InstallDir`" -RegistryRoot `"$RegistryRoot`""
Set-ItemProperty -Path $RegistryRoot -Name 'DisplayName' -Value 'Nosferatile'
Set-ItemProperty -Path $RegistryRoot -Name 'DisplayVersion' -Value $Version
Set-ItemProperty -Path $RegistryRoot -Name 'Publisher' -Value 'Nosferatile'
Set-ItemProperty -Path $RegistryRoot -Name 'InstallLocation' -Value $InstallDir
Set-ItemProperty -Path $RegistryRoot -Name 'DisplayIcon' -Value (Join-Path $InstallDir 'vena.exe')
Set-ItemProperty -Path $RegistryRoot -Name 'EstimatedSize' -Type DWord -Value ([int][Math]::Ceiling($totalBytes / 1024.0))
Set-ItemProperty -Path $RegistryRoot -Name 'NoModify' -Type DWord -Value 1
Set-ItemProperty -Path $RegistryRoot -Name 'NoRepair' -Type DWord -Value 1
Set-ItemProperty -Path $RegistryRoot -Name 'UninstallString' -Value $uninstallCmd

# 7. Create Start Menu shortcuts
if (-not $NoShortcuts) {
    $menuRoot = if ($PerUser) {
        Join-Path $env:APPDATA 'Microsoft\Windows\Start Menu\Programs\Nosferatile'
    } else {
        Join-Path $env:ProgramData 'Microsoft\Windows\Start Menu\Programs\Nosferatile'
    }
    New-Item -ItemType Directory -Force -Path $menuRoot | Out-Null
    $wsh = New-Object -ComObject WScript.Shell
    $shortcuts = @{
        'Nosferatile Launcher (familiar)'      = 'familiar.exe'
        'Nosferatile File Manager (vena)'      = 'vena.exe'
        'Nosferatile Task Manager (pulse)'     = 'pulse.exe'
        'Nosferatile Settings (humours)'       = 'humours.exe'
        'Nosferatile Accessories (chirurgeon)' = 'chirurgeon.exe'
        'Nosferatile Disk Map (arteria)'       = 'arteria.exe'
        'Nosferatile Shortcuts (sigil)'        = 'sigil.exe'
        'Nosferatile Style (philtre)'          = 'philtre.exe'
        'Nosferatile Topbar (diadem)'          = 'diadem.exe'
    }
    foreach ($name in $shortcuts.Keys) {
        $lnk = $wsh.CreateShortcut((Join-Path $menuRoot "$name.lnk"))
        $lnk.TargetPath = Join-Path $InstallDir $shortcuts[$name]
        $lnk.WorkingDirectory = $InstallDir
        $lnk.Save()
    }
}

# 8. Optional elevated bloodhound indexing service setup
if ($InstallSearchService) {
    if (-not $isAdmin) {
        Write-Warning 'Skipping -InstallSearchService: administrator rights are required.'
    } else {
        & (Join-Path $InstallDir 'bloodhound.exe') --install
    }
}

Write-Host ("Installed Nosferatile v{0} ({1} programs, {2:n2} MB) to {3}" -f $Version, $apps.Count, ($totalBytes / 1MB), $InstallDir)
