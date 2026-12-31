# pulse draws only the cells that changed. Compares such a picture with one drawn from scratch, with counting paused between
# the two, so that every pixel has to be the same.
if (Get-Process VALORANT-Win64-Shipping, VALORANT -ErrorAction SilentlyContinue) { 'Valorant is running.'; exit 3 }
$root = Split-Path $PSScriptRoot
Add-Type -ReferencedAssemblies System.Drawing 'using System.Drawing; public static class Pieces { public static int Apart(string a, string b) { using (var x = new Bitmap(a)) using (var y = new Bitmap(b)) { if (x.Size != y.Size) return -1; int n = 0; for (int j = 0; j < x.Height; j++) for (int i = 0; i < x.Width; i++) if (x.GetPixel(i, j) != y.GetPixel(i, j)) n++; return n; } } }'
$wrong = 0
foreach ($c in @(@(0, ''), @(0, 'wheel:700,400,-5'), @(5, 'wheel:700,400,-5'), @(4, ''), @(6, ''), @(1, ''))) {
    $h = "$root\build\verify\pieces-$(Get-Random)"
    New-Item -ItemType Directory -Force "$h\WinRust", "$h\rtaskmgr" | Out-Null
    [IO.File]::WriteAllText("$h\WinRust\lang.txt", 'en')
    [IO.File]::WriteAllText("$h\rtaskmgr\settings.ini", "view=$($c[0])`nspeed=3`nto_tray=0`ntray_asked=1`n")
    # Three counts by hand change some of the cells; another size has everything drawn.
    $steps = @('size:1200,800', 'wait:2600', 'move:60,640', $c[1], 'key:116', 'wait:700', 'key:116', 'wait:700', 'key:116', 'wait:700', "shot:$h\a.png", 'size:1201,800', 'wait:300', 'size:1200,800', 'wait:400', "shot:$h\b.png", 'close') | Where-Object { $_ }
    $psi = New-Object Diagnostics.ProcessStartInfo "$root\build\medium.exe"
    $psi.Arguments = (@('-asis', "$root\build\pulse.exe", '') + $steps | ForEach-Object { '"' + $_ + '"' }) -join ' '
    $psi.UseShellExecute = $false; $psi.CreateNoWindow = $true; $psi.RedirectStandardOutput = $true
    foreach ($v in 'ProgramData', 'APPDATA', 'LOCALAPPDATA') { $psi.EnvironmentVariables[$v] = $h }
    $p = [Diagnostics.Process]::Start($psi); $null = $p.StandardOutput.ReadToEnd(); $p.WaitForExit()
    $n = if ((Test-Path "$h\a.png") -and (Test-Path "$h\b.png")) { [Pieces]::Apart("$h\a.png", "$h\b.png") } else { -1 }
    if ($n -ne 0) { $wrong++ }
    "page $($c[0]) $($c[1]): $(if ($n -eq 0) { 'the same' } elseif ($n -lt 0) { 'no pictures' } else { "$n pixels differ, see $h" })"
}
exit $wrong