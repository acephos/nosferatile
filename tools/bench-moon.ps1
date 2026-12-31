# Races bloodmoon against the original photo viewer on photos of 24 megapixels, out of sight and by turns.
# Times run until the picture's own pixels are in the window, not until a title says so.
param([int]$Rounds = 9, [string]$Old = "$(Split-Path $PSScriptRoot)\baseline\photoview.exe", [string]$New = "$(Split-Path $PSScriptRoot)\build\bloodmoon.exe")
if (Get-Process VALORANT* -ErrorAction SilentlyContinue) { 'Valorant is running.'; exit 3 }
$ErrorActionPreference = 'Stop'
$build = "$(Split-Path $PSScriptRoot)\build"; $album = "$build\album"; $medium = "$build\medium.exe"
if (-not (Test-Path "$album\c.jpg")) {
    New-Item -ItemType Directory -Force $album | Out-Null
    Add-Type -AssemblyName System.Drawing
    foreach ($n in @('a', 'Red'), @('b', 'Lime'), @('c', 'Blue')) {
        $b = [Drawing.Bitmap]::FromFile("$build\pictures\01 large.jpg"); $g = [Drawing.Graphics]::FromImage($b)
        $g.FillRectangle((New-Object Drawing.SolidBrush ([Drawing.Color]::FromName($n[1]))), 0, 0, 6000, 400)
        $g.Dispose(); $b.Save("$album\$($n[0]).jpg", [Drawing.Imaging.ImageFormat]::Jpeg); $b.Dispose()
    }
}
$key = 'HKCU:\Software\Nosferatile\Bloodmoon'; $place = (Get-ItemProperty $key -ErrorAction SilentlyContinue).Place
$all = @{}
$steps = 'mark:632,20,FF0000', 'wait:1200', 'memory', 'key:39', 'mark:632,20,00FF00', 'key:39', 'mark:632,20,0000FF', 'wait:800', 'memory', 'key:49', 'wait:900', 'memory', 'work'
foreach ($round in 0..$Rounds) {
    foreach ($exe in $(if ($round % 2) { $Old, $New } else { $New, $Old })) {
        $out = & $medium -asis $exe "$album\a.jpg" @steps
        # The first round only warms up the disk's memory.
        if ($round -eq 0) { continue }
        $marks = @($out -match '^mark' | ForEach-Object { [double]($_ -split ' ')[1] }); $memory = @($out -match '^memory' | ForEach-Object { [double]($_ -split ' ')[1] })
        $work = @($out -match '^work' | ForEach-Object { [double]($_ -split ' ')[1] }); $window = @($out -match '^window' | ForEach-Object { [double]($_ -split ' ')[1] })
        if ($marks.Count -ne 3 -or $memory.Count -ne 3) { "round ${round}: $exe : $($out -join ' ; ')"; continue }
        if (-not $all[$exe]) { $all[$exe] = New-Object Collections.ArrayList }
        [void]$all[$exe].Add(@($window[0], $marks[0], $marks[1], $marks[2], ($memory[0] / 1024), ($memory[1] / 1024), ($memory[2] / 1024), $work[0]))
    }
}
if ($place) { Set-ItemProperty $key Place $place -Type Binary } else { Remove-ItemProperty $key Place -ErrorAction SilentlyContinue }
$what = 'window there, ms', 'first photo seen, ms', 'next photo, kept ready, ms', 'next photo at once, ms', 'private memory, first photo, MB', 'private memory, third photo, MB', 'private memory at 100 %, MB', 'processor time in all, ms'
"{0,-34}{1,12}{2,12}   (medians of $Rounds)" -f '', 'original', 'bloodmoon'
"{0,-34}{1,12:n0}{2,12:n0}" -f 'size, bytes', (Get-Item $Old).Length, (Get-Item $New).Length
for ($i = 0; $i -lt $what.Count; $i++) {
    $v = foreach ($exe in $Old, $New) { $s = @($all[$exe] | ForEach-Object { $_[$i] } | Sort-Object); $s[[int][math]::Floor($s.Count / 2)] }
    "{0,-34}{1,12:n1}{2,12:n1}" -f $what[$i], $v[0], $v[1]
}
