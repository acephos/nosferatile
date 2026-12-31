# Has crimson play made-up videos on a made-up desktop out of sight. Nothing here touches the real wallpaper, desktop or
# settings. With -Measure it is compared with the original: processor time and memory, while playing and while resting.
param([switch]$Measure, [switch]$Retry, [string]$Video = 'two', [string]$Original = "$(Split-Path $PSScriptRoot)\baseline\rs-wallpaper.exe")
if (Get-Process VALORANT-Win64-Shipping, VALORANT -ErrorAction SilentlyContinue) { 'Valorant is running.'; exit 3 }
if (Get-Process rs-wallpaper, crimson -ErrorAction SilentlyContinue) { 'A video wallpaper is playing already.'; exit 3 }
$ErrorActionPreference = 'Stop'
$b = "$(Split-Path $PSScriptRoot)\build"; $v = "$b\rite"; $h = "$v\home"; $utf8 = New-Object Text.UTF8Encoding $false
$fine = 0; $faults = 0
function Assert-That($what, $ok) { if ($ok) { $script:fine++ } else { $script:faults++; "WRONG: $what" } }
New-Item -ItemType Directory -Force "$h\WinRust" | Out-Null
$source = [IO.File]::ReadAllText("$PSScriptRoot\rite\Rite.cs")
Add-Type -TypeDefinition $source -ReferencedAssemblies System.Drawing, System.Windows.Forms -OutputAssembly "$b\rite.exe" -OutputType ConsoleApplication

# Windows makes the videos: a second of each colour.
function New-Videos {
    Add-Type -AssemblyName System.Runtime.WindowsRuntime
    $null = [Windows.Media.Editing.MediaComposition, Windows.Media.Editing, ContentType = WindowsRuntime]; $null = [Windows.Storage.StorageFolder, Windows.Storage, ContentType = WindowsRuntime]
    $null = [Windows.Media.Editing.BackgroundAudioTrack, Windows.Media.Editing, ContentType = WindowsRuntime]; $null = [Windows.Media.MediaProperties.MediaEncodingProfile, Windows.Media.MediaProperties, ContentType = WindowsRuntime]; $null = [Windows.Media.Transcoding.TranscodeFailureReason, Windows.Media, ContentType = WindowsRuntime]
    $tasks = [WindowsRuntimeSystemExtensions].GetMethods() | Where-Object { $_.Name -eq 'AsTask' -and $_.GetParameters().Count -eq 1 }
    function Wait-For($what, $kind, [type[]]$types) { $m = ($tasks | Where-Object { $_.GetParameters()[0].ParameterType.Name -eq $kind })[0].MakeGenericMethod($types); $t = $m.Invoke($null, @($what)); [void]$t.Wait(-1); $t.Result }
    $folder = Wait-For ([Windows.Storage.StorageFolder]::GetFolderFromPathAsync($v)) 'IAsyncOperation`1' ([Windows.Storage.StorageFolder])
    $add = [Collections.Generic.ICollection[Windows.Media.Editing.MediaClip]].GetMethod('Add'); $make = [Windows.Media.Editing.MediaClip].GetMethod('CreateFromColor'); $paint = $make.GetParameters()[0].ParameterType
    foreach ($x in @('one', 1280, 720, @(@(200, 20, 30), @(20, 160, 60))), @('two', 1920, 1080, @(@(30, 60, 220), @(230, 200, 20), @(120, 20, 160))), @('square', 640, 640, @(, @(200, 100, 20))), @('loud', 1280, 720, @(@(200, 20, 30), @(20, 160, 60), @(30, 60, 220)))) {
        if (Test-Path "$v\$($x[0]).mp4") { continue }
        $all = New-Object Windows.Media.Editing.MediaComposition
        foreach ($k in $x[3]) { $c = [Activator]::CreateInstance($paint); $c.A = 255; $c.R = $k[0]; $c.G = $k[1]; $c.B = $k[2]; [void]$add.Invoke($all.Clips, @($make.Invoke($null, @($c, [TimeSpan]::FromSeconds(1))))) }
        if ($x[0] -eq 'loud') { $f = Wait-For ([Windows.Storage.StorageFile]::GetFileFromPathAsync("$env:windir\Media\Alarm01.wav")) 'IAsyncOperation`1' ([Windows.Storage.StorageFile]); $t = Wait-For ([Windows.Media.Editing.BackgroundAudioTrack]::CreateFromFileAsync($f)) 'IAsyncOperation`1' ([Windows.Media.Editing.BackgroundAudioTrack]); [void][Collections.Generic.ICollection[Windows.Media.Editing.BackgroundAudioTrack]].GetMethod('Add').Invoke($all.BackgroundAudioTracks, @($t)) }
        $how = [Windows.Media.MediaProperties.MediaEncodingProfile]::CreateMp4([Windows.Media.MediaProperties.VideoEncodingQuality]::HD720p); $how.Video.Width = $x[1]; $how.Video.Height = $x[2]
        $file = Wait-For ($folder.CreateFileAsync("$($x[0]).mp4", [Windows.Storage.CreationCollisionOption]::ReplaceExisting)) 'IAsyncOperation`1' ([Windows.Storage.StorageFile])
        $null = Wait-For ($all.RenderToFileAsync($file, [Windows.Media.Editing.MediaTrimmingPreference]::Fast, $how)) 'IAsyncOperationWithProgress`2' ([Windows.Media.Transcoding.TranscodeFailureReason], [double])
    }
}
New-Videos
# What the settings can say, as files that a step copies over the one in use.
$screen = (& "$b\rite.exe" screens | Select-Object -First 1) -split "`t"
function Set-Wish($name, $video, $more = '') { [IO.File]::WriteAllText("$v\$name.txt", "volume=0`nspeed=100`nfit=0`npause=1`nvideo=$video`n$more", $utf8) }
Set-Wish 'one' "$v\one.mp4"; Set-Wish 'two' "$v\two.mp4"; Set-Wish 'loud' "$v\loud.mp4"; Set-Wish 'none' ''; Set-Wish 'lost' "$v\later.mp4"; Set-Wish 'crop' "$v\square.mp4"; Set-Wish 'fit' "$v\square.mp4" "fit=1`n"
Set-Wish 'own' "$v\one.mp4" "monitor=$($screen[0].ToUpper())`t$v\square.mp4`n"; Set-Wish 'off-here' "$v\one.mp4" "monitor=$($screen[0])`t`n"; Set-Wish 'restless' "$v\one.mp4" "pause=0`n"
$env:APPDATA = $h; $env:ProgramData = $h; $wish = "$h\WinRust\wallpaper.txt"; $profile_ = "$h\WinRust\profile.txt"
[IO.File]::WriteAllText("$v\game.txt", "game`r`nmore", $utf8)
function Invoke-Rite($mode, $first, $steps, $exe = "$b\crimson.exe") { Remove-Item $profile_ -ErrorAction SilentlyContinue; Copy-Item "$v\$first.txt" $wish; (& "$b\rite.exe" $mode $exe @steps) -join "`n" }
function To($name) { "file:$v\$name.txt,$wish" }
$red = 'D7271D'; $green = '0A8D3A'

if ($Measure) {
    foreach ($exe in $Original, "$b\crimson.exe", $Original, "$b\crimson.exe") {
        $t = Invoke-Rite 'worker' $Video @('wait:3000', 'memory', 'work', 'wait:5000', 'work', 'memory', 'large', 'wait:1500', 'work', 'wait:5000', 'work', 'wait:5500', 'memory') $exe
        $w = [regex]::Matches($t, 'cycles (\d+)') | ForEach-Object { [int]$_.Groups[1].Value }; $m = [regex]::Matches($t, 'memory (\d+) KB, set (\d+) KB, handles (\d+), threads (\d+)') | ForEach-Object { "$([math]::Round([int]$_.Groups[1].Value / 1024, 1)) MB, in use $([math]::Round([int]$_.Groups[2].Value / 1024, 1)) MB, $($_.Groups[4].Value) threads" }
        "$(Split-Path $exe -Leaf): start $($w[0]), 5 s of playing $($w[1] - $w[0]), 5 s of resting $($w[3] - $w[2]) million cycles; $($m -join ' | ')"
    }
    exit 0
}
if ($Retry) {
    Remove-Item "$v\later.mp4" -ErrorAction SilentlyContinue
    $t = Invoke-Rite 'worker' 'lost' @('wait:2000', 'tree', "file:$v\one.mp4,$v\later.mp4", 'wait:29500', 'tree', 'film:0,2200,400,300')
    Remove-Item "$v\later.mp4"
    Assert-That "a video that comes back: $t" ($t -match "(?s)player unseen.*player 0.*film.*$green")
    "$fine right, $faults wrong"; exit $faults
}
# Every kind of desktop, and in the right place there.
foreach ($mode in 'worker', 'raised', 'old') {
    $t = Invoke-Rite $mode 'one' @('wait:1300', 'tree', 'film:0,2300,400,300', 'shuffle', 'wait:700', 'tree', 'icons', 'wait:900', 'tree', 'host', 'wait:2000', 'tree', 'film:0,1500,400,300')
    $films = [regex]::Matches($t, 'film (.*)') | ForEach-Object { $_.Groups[1].Value }; $trees = [regex]::Matches($t, 'tree (.*)') | ForEach-Object { $_.Groups[1].Value }
    Assert-That "$mode plays round and round: $t" ($films[0] -match $red -and $films[0] -match $green)
    Assert-That "$mode comes back on a new desktop: $t" ($films[1] -match "$red|$green" -and $trees[3] -match 'player')
    $size = $screen[1] -replace '^\S+ '; Assert-That "$mode fills the screen: $t" ($trees[0] -match "player \S+ $size")
    if ($mode -eq 'raised') { Assert-That "below the icons: $t" (@($trees | Where-Object { $_ -match '^SHELLDLL_DefView [^/]*/ player' }).Count -eq 4) }
}
# Another video, bars, a part cut off, a screen of its own, and then nothing any more.
$t = Invoke-Rite 'worker' 'two' @('wait:1500', 'film:0,3200,400,300', (To 'crop'), 'wait:1800', 'px:0,20,400,1200,400', (To 'fit'), 'wait:900', 'px:0,20,400,1200,400', (To 'one'), 'wait:1500', 'film:0,200,20,300', (To 'own'), 'wait:1500', 'px:0,20,400', 'again', (To 'off-here'), 'wait:900', 'tree', (To 'none'), 'gone')
$px = [regex]::Matches($t, 'px (.*)') | ForEach-Object { $_.Groups[1].Value }; $films = [regex]::Matches($t, 'film (.*)') | ForEach-Object { $_.Groups[1].Value }
Assert-That "three colours: $t" (@($films[0] -split ' ' | Select-Object -Unique).Count -ge 3)
$c = ($px[0] -split ' ')[0]
Assert-That "cut to fill: $t" ($px[0] -eq "$c $c" -and $c -ne '000000'); Assert-That "with bars: $t" ($px[1] -eq "000000 $c")
Assert-That "another video: $t" ($films[1] -match "$red|$green"); Assert-That "a screen's own video: $t" ($px[2] -eq $c)
Assert-That "only once: $t" ($t -match 'gave way'); Assert-That "none on this screen: $t" ($t -match '(?m)^tree\s*$'); Assert-That "ends when nothing is chosen: $t" ($t -match "gone\nexit 0")
# Rests while it can't be seen or a game is played, unless it isn't to.
$t = Invoke-Rite 'worker' 'one' @('wait:1500', 'large', 'wait:900', 'film:0,2300,400,300', 'small', 'wait:700', 'film:0,2300,400,300', "file:$v\game.txt,$profile_", 'wait:800', 'film:0,2300,400,300', (To 'restless'), 'wait:800', 'film:0,2300,400,300')
$films = @([regex]::Matches($t, 'film (.*)') | ForEach-Object { @($_.Groups[1].Value.Trim() -split ' ').Count })
Assert-That "covered: $t" ($films[0] -eq 1); Assert-That "goes on: $t" ($films[1] -gt 1); Assert-That "a game: $t" ($films[2] -eq 1); Assert-That "never rests: $t" ($films[3] -gt 1)
"$fine right, $faults wrong"; exit $faults
