# How much processor time a second programs take once they run, in cycles: Windows' own clock only counts in steps of 15.6 ms.
# bench-steady.ps1 [-Exes a.exe,b.exe] [-Set "view=1"] [-Secs 12]
param([string[]]$Exes = @("$(Split-Path $PSScriptRoot)\baseline\rtaskmgr.exe", "$(Split-Path $PSScriptRoot)\build\pulse.exe"), [string]$Set = "view=0", [int]$Secs = 12)
if (Get-Process VALORANT-Win64-Shipping, VALORANT -ErrorAction SilentlyContinue) { 'Valorant is running.'; exit 3 }
$root = Split-Path $PSScriptRoot
if (-not ('Cyc' -as [type])) { Add-Type 'using System; using System.Runtime.InteropServices; public static class Cyc { [DllImport("kernel32.dll")] public static extern bool QueryProcessCycleTime(IntPtr h, out ulong c); public static ulong Of(System.Diagnostics.Process p) { ulong c; QueryProcessCycleTime(p.Handle, out c); return c; } }' }
$mhz = (Get-ItemProperty 'HKLM:\HARDWARE\DESCRIPTION\System\CentralProcessor\0').'~MHz'
$runs = foreach ($e in $Exes) {
    $h = "$root\build\verify\cycles-$(Get-Random)"; New-Item -ItemType Directory -Force "$h\WinRust","$h\rtaskmgr" | Out-Null; [IO.File]::WriteAllText("$h\WinRust\lang.txt",'en'); [IO.File]::WriteAllText("$h\rtaskmgr\settings.ini", "$Set`nto_tray=0`ntray_asked=1`n")
    $psi = New-Object Diagnostics.ProcessStartInfo "$root\build\medium.exe"; $psi.Arguments = "-asis `"$e`" `"`" wait:$(($Secs + 6) * 1000) close"; $psi.UseShellExecute = $false; $psi.CreateNoWindow = $true; $psi.RedirectStandardOutput = $true
    foreach ($v in 'ProgramData','APPDATA','LOCALAPPDATA') { $psi.EnvironmentVariables[$v] = $h }
    [pscustomobject]@{ exe = $e; med = [Diagnostics.Process]::Start($psi) }
}
Start-Sleep 5
$ps = foreach ($r in $runs) { Get-Process ([IO.Path]::GetFileNameWithoutExtension($r.exe)) | ? Path -eq $r.exe | select -First 1 }
$a = $ps | % { [Cyc]::Of($_) }; Start-Sleep $Secs; $b = $ps | % { [Cyc]::Of($_) }
for ($i = 0; $i -lt @($ps).Count; $i++) { "{0,-14} {1,-20} start {2,5:0} ms, then {3:0.00} ms a second" -f @($ps)[$i].Name, $Set.Replace("`n",' '), (@($a)[$i] / $mhz / 1000), ((@($b)[$i] - @($a)[$i]) / $mhz / 1000 / $Secs) }
$runs | % { $_.med.WaitForExit(8000) | Out-Null }