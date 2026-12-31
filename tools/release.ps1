<#
.SYNOPSIS
    Builds, optionally Authenticode-signs, verifies via transfusion, and packages all 20 Nosferatile
    programs into a distributable release archive with winrust-manifest 1 + SHA256SUMS.txt.
.EXAMPLE
    .\tools\release.ps1 -Version 1.0.0
    .\tools\release.ps1 -Version 1.0.0 -SkipBuild -CertThumbprint <THUMBPRINT>
#>
[CmdletBinding()]
param(
    [string]$Version = '1.0.0',
    [switch]$SkipBuild,
    [string]$CertThumbprint = '',
    [string]$TimestampUrl = 'http://timestamp.digicert.com'
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
Push-Location $root
try {
    if (Get-Process VALORANT* -ErrorAction SilentlyContinue) { throw 'Valorant is running; aborting release build.' }

    if (-not $SkipBuild) {
        & "$root\build.ps1"
        if ($LASTEXITCODE -ne 0) { throw "build.ps1 failed with exit $LASTEXITCODE" }
    }

    $apps = Get-ChildItem "$root\apps" -Directory | Sort-Object Name
    if ($apps.Count -ne 20) { throw "Expected 20 apps, found $($apps.Count)" }

    $stage = Join-Path $root "release\v$Version"
    $binDir = Join-Path $stage 'bin'
    if (Test-Path $stage) { Remove-Item -Recurse -Force $stage }
    New-Item -ItemType Directory -Force -Path $binDir | Out-Null

    foreach ($a in $apps) {
        $src = Join-Path $root "build\$($a.Name).exe"
        if (-not (Test-Path $src)) { throw "Missing built binary: $src" }
        Copy-Item -Path $src -Destination (Join-Path $binDir "$($a.Name).exe") -Force
    }

    # Optional Authenticode signing of all 20 binaries
    if ($CertThumbprint) {
        $signtool = Get-Command signtool.exe -ErrorAction SilentlyContinue
        if (-not $signtool) { throw 'signtool.exe not found in PATH for -CertThumbprint signing.' }
        foreach ($a in $apps) {
            $exe = Join-Path $binDir "$($a.Name).exe"
            & $signtool.Source sign /fd SHA256 /tr $TimestampUrl /td SHA256 /sha1 $CertThumbprint $exe
            if ($LASTEXITCODE -ne 0) { throw "Authenticode signing failed for $exe" }
        }
    }

    # Generate transfusion-compatible `winrust-manifest 1` and SHA256SUMS.txt
    $manifestLines = New-Object Collections.Generic.List[string]
    $sumLines = New-Object Collections.Generic.List[string]
    $manifestLines.Add('winrust-manifest 1')
    $manifestLines.Add("version v$Version")
    $totalBytes = 0L
    foreach ($a in $apps) {
        $exe = Join-Path $binDir "$($a.Name).exe"
        $hash = (Get-FileHash -Path $exe -Algorithm SHA256).Hash.ToLowerInvariant()
        $manifestLines.Add("$hash $($a.Name).exe")
        $sumLines.Add("$hash  bin/$($a.Name).exe")
        $totalBytes += (Get-Item $exe).Length
    }

    $manifestPath = Join-Path $stage 'manifest.txt'
    $sumsPath = Join-Path $stage 'SHA256SUMS.txt'
    [IO.File]::WriteAllText($manifestPath, ($manifestLines -join "`n") + "`n", (New-Object Text.UTF8Encoding $false))
    [IO.File]::WriteAllText($sumsPath, ($sumLines -join "`n") + "`n", (New-Object Text.UTF8Encoding $false))

    # Self-verify all 20 binaries using our own transfusion.exe!
    $transfusion = Join-Path $binDir 'transfusion.exe'
    $verifyOut = & $transfusion --verify-manifest $manifestPath $binDir
    if ($LASTEXITCODE -ne 0) { throw "transfusion --verify-manifest FAILED (exit $LASTEXITCODE): $verifyOut" }

    # Bundle installer, uninstaller, WiX spec, NOTICE, README
    Copy-Item "$root\installer\install.ps1"   (Join-Path $stage 'install.ps1') -Force
    Copy-Item "$root\installer\uninstall.ps1" (Join-Path $stage 'uninstall.ps1') -Force
    Copy-Item "$root\NOTICE.md"               (Join-Path $stage 'NOTICE.md') -Force
    Copy-Item "$root\README.md"               (Join-Path $stage 'README.md') -Force

    # Pack release zip
    $zipPath = Join-Path $root "release\nosferatile-v$Version-win-x64.zip"
    if (Test-Path $zipPath) { Remove-Item -Force $zipPath }
    Compress-Archive -Path "$stage\*" -DestinationPath $zipPath -CompressionLevel Optimal
    $zipHash = (Get-FileHash -Path $zipPath -Algorithm SHA256).Hash.ToLowerInvariant()
    [IO.File]::WriteAllText("$zipPath.sha256", "$zipHash  $(Split-Path -Leaf $zipPath)`n", (New-Object Text.UTF8Encoding $false))

    # Build single-file double-clickable bloody GUI installer (static CRT /MT, zero PowerShell/VCRT dependency)
    . "$root\env.ps1"
    $packExe = Join-Path $root 'build\pack.exe'
    $setupExe = Join-Path $root "release\Nosferatile-Setup-v$Version-win-x64.exe"
    & clang.exe -Os -D_CRT_SECURE_NO_WARNINGS -DUNICODE -D_UNICODE "$root\installer\pack.c" -o $packExe -lcabinet -lbcrypt
    if ($LASTEXITCODE -ne 0) { throw "Failed to compile installer/pack.c" }
    & clang.exe -Os -D_CRT_SECURE_NO_WARNINGS -DUNICODE -D_UNICODE -D_MT -Xclang --dependent-lib=libcmt "$root\installer\setup.c" -o $setupExe `
        -luser32 -lgdi32 -lshell32 -lole32 -ladvapi32 -lcabinet -lbcrypt -luuid `
        "-Wl,/SUBSYSTEM:WINDOWS,/NODEFAULTLIB:msvcrt.lib,/OPT:REF,/OPT:ICF"
    if ($LASTEXITCODE -ne 0) { throw "Failed to compile installer/setup.c" }
    & "$root\tools\drop.ps1" -Exe $setupExe

    # Stage manifest.txt and NOTICE.md into a flat bundle folder alongside all 20 EXEs and pack with LZMS
    $packDir = Join-Path $stage 'pack-src'
    New-Item -ItemType Directory -Force -Path $packDir | Out-Null
    $packList = New-Object Collections.Generic.List[string]
    foreach ($a in $apps) {
        $fn = "$($a.Name).exe"
        Copy-Item (Join-Path $binDir $fn) (Join-Path $packDir $fn) -Force
        $packList.Add($fn)
    }
    Copy-Item $manifestPath (Join-Path $packDir 'manifest.txt') -Force; $packList.Add('manifest.txt')
    Copy-Item "$root\NOTICE.md" (Join-Path $packDir 'NOTICE.md') -Force; $packList.Add('NOTICE.md')
    & $packExe $setupExe $packDir @packList
    if ($LASTEXITCODE -ne 0) { throw "Failed to pack LZMS payload into $setupExe" }
    Remove-Item -Recurse -Force $packDir

    if ($CertThumbprint) {
        & $signtool.Source sign /fd SHA256 /tr $TimestampUrl /td SHA256 /sha1 $CertThumbprint $setupExe
        if ($LASTEXITCODE -ne 0) { throw "Authenticode signing failed for $setupExe" }
    }
    $setupHash = (Get-FileHash -Path $setupExe -Algorithm SHA256).Hash.ToLowerInvariant()
    [IO.File]::WriteAllText("$setupExe.sha256", "$setupHash  $(Split-Path -Leaf $setupExe)`n", (New-Object Text.UTF8Encoding $false))

    Write-Host "=== RELEASE PACKAGE VERIFIED ==="
    Write-Host ("Version:     v{0}" -f $Version)
    Write-Host ("Binaries:    {0} programs ({1:n0} B / {2:n2} MB)" -f $apps.Count, $totalBytes, ($totalBytes / 1MB))
    Write-Host ("Manifest:    {0} (transfusion --verify-manifest OK)" -f $manifestPath)
    Write-Host ("Setup EXE:   {0} ({1:n0} B / {2:n2} MB)" -f $setupExe, (Get-Item $setupExe).Length, ((Get-Item $setupExe).Length / 1MB))
    Write-Host ("Setup SHA256:{0}" -f $setupHash)
    Write-Host ("Archive:     {0} ({1:n0} B)" -f $zipPath, (Get-Item $zipPath).Length)
    Write-Host ("Zip SHA256:  {0}" -f $zipHash)
} finally {
    Pop-Location
}
