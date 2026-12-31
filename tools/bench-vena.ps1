# Measures vena against WinRust's rust-explorer 0.9.1 on a hidden desktop, in turn, on settings of their own: a folder with
# 20 files, and System32, which is only read. The first round warms up and doesn't count.
param([int]$Rounds = 5, [int]$Wait = 2200)
if (Get-Process VALORANT-Win64-Shipping, VALORANT -ErrorAction SilentlyContinue) { 'Valorant is running.'; exit 3 }
$root = Split-Path $PSScriptRoot
$b = "$root\build"; $h = "$b\vena-bench"
New-Item -ItemType Directory -Force "$h\WinRust", "$h\few" | Out-Null
[IO.File]::WriteAllText("$h\WinRust\lang.txt", 'en')
1..20 | ForEach-Object { [IO.File]::WriteAllText("$h\few\file $_.txt", 'x') }
$exes = "$root\baseline\rust-explorer.exe", "$b\vena.exe"
$places = @{ few = "$h\few"; system32 = "$env:SystemRoot\System32" }
$found = @{}
foreach ($round in 0..$Rounds) {
    foreach ($place in 'few', 'system32') {
        foreach ($e in $exes) {
            $i = New-Object Diagnostics.ProcessStartInfo "$b\medium.exe"
            $i.Arguments = "-asis `"$e`" `"$($places[$place])`" wait:$Wait memory work close gone"
            $i.UseShellExecute = $false; $i.CreateNoWindow = $true; $i.RedirectStandardOutput = $true
            foreach ($v in 'ProgramData', 'APPDATA', 'LOCALAPPDATA') { $i.EnvironmentVariables[$v] = $h }
            $q = [Diagnostics.Process]::Start($i); $t = $q.StandardOutput.ReadToEnd(); $q.WaitForExit()
            if ($round -eq 0) { continue }
            if ($t -notmatch '(?s)window ([\d.]+).*memory (\d+) KB, handles (\d+).*work (\d+)') { "no numbers: $t"; continue }
            $key = "$place|$(Split-Path $e -Leaf)"
            if (-not $found[$key]) { $found[$key] = @() }
            $found[$key] += , @([double]$Matches[1], [double]$Matches[2], [double]$Matches[3], [double]$Matches[4])
        }
    }
}
function Mid($rows, $n) { $s = @($rows | ForEach-Object { $_[$n] } | Sort-Object); $s[[math]::Floor($s.Count / 2)] }
$found.Keys | Sort-Object | ForEach-Object {
    $r = $found[$_]; $w = @($r | ForEach-Object { $_[0] } | Sort-Object)
    [pscustomobject]@{
        place = $_.Split('|')[0]; program = $_.Split('|')[1]; runs = $r.Count
        window_ms = Mid $r 0; fastest = $w[0]; slowest = $w[-1]
        memory_MB = [math]::Round((Mid $r 1) / 1024, 1); handles = Mid $r 2; processor_ms = Mid $r 3
    }
} | Format-Table -AutoSize | Out-String -Width 200
$exes | ForEach-Object { "$(Split-Path $_ -Leaf) $((Get-Item $_).Length) bytes" }
