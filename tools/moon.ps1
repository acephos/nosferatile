# Checks bloodmoon in real windows, out of sight and without touching the clipboard (see tools\medium): what it
# shows of every test picture, turned every way, animated, zoomed, dragged, dropped, copied and deleted.
param([string]$Exe = "$(Split-Path $PSScriptRoot)\build\bloodmoon.exe")
if (Get-Process VALORANT-Win64-Shipping, VALORANT -ErrorAction SilentlyContinue) { 'Valorant is running.'; exit 3 }
$ErrorActionPreference = 'Stop'
$build = "$(Split-Path $PSScriptRoot)\build"; $pictures = "$build\pictures"
if (-not (Test-Path "$pictures\21 moving.gif")) { & "$PSScriptRoot\pictures.ps1" | Out-Null }
$medium = "$build\medium.exe"
Remove-Item $medium -ErrorAction SilentlyContinue
Add-Type -TypeDefinition ([IO.File]::ReadAllText("$PSScriptRoot\medium\Medium.cs")) -ReferencedAssemblies System.Drawing -OutputAssembly $medium -OutputType ConsoleApplication
# Closing a window saves where it was; what was saved before comes back at the end.
$key = 'HKCU:\Software\Nosferatile\Bloodmoon'; $place = (Get-ItemProperty $key -ErrorAction SilentlyContinue).Place
# The usual look in English, whatever is set for WinRust on this PC.
$home2 = "$build\moon-home"; New-Item -ItemType Directory -Force "$home2\WinRust" | Out-Null
[IO.File]::WriteAllText("$home2\WinRust\lang.txt", 'en')
$env:ProgramData = $home2; $env:APPDATA = $home2; $env:LOCALAPPDATA = $home2
$script:right = 0; $script:wrong = 0
function Assert-That($what, $ok) { if ($ok) { $script:right++ } else { $script:wrong++; "WRONG: $what" } }
# Colours: close enough counts, as JPEG changes them a little.
function Test-Colour($seen, $want) { for ($i = 0; $i -lt 6; $i += 2) { if ([math]::Abs([Convert]::ToInt32($seen.Substring($i, 2), 16) - [Convert]::ToInt32($want.Substring($i, 2), 16)) -gt 24) { return $false } }; $true }
$sides = 'FF0000', '00FF00', '0000FF', 'FFFF00'; $back = '161618'

$runs = [ordered]@{}
function Start-Run($name, $picture, [string[]]$steps, [switch]$Station) {
    $i = New-Object Diagnostics.ProcessStartInfo $medium
    $i.Arguments = $(if ($Station) { '-station ' }) + ((@($Exe, $picture) + $steps | ForEach-Object { '"' + $_ + '"' }) -join ' ')
    $i.UseShellExecute = $false; $i.RedirectStandardOutput = $true; $i.CreateNoWindow = $true; $i.StandardOutputEncoding = [Text.Encoding]::UTF8
    $p = [Diagnostics.Process]::Start($i)
    $runs[$name] = [pscustomobject]@{ Process = $p; Text = $p.StandardOutput.ReadToEndAsync() }
}
function Get-Run($name) { $r = $runs[$name]; if (-not $r.Process.WaitForExit(40000)) { $r.Process.Kill(); "$name hangs" }; $r.Text.Result -split "`r?`n" | Where-Object { $_ } }

# The inside of a new window is 1264 x 761. A picture of 900 x 600 starts at 182, 80.
$edges = 'px:632,90,1072,300,632,670,192,400,20,20'
foreach ($n in '02 plain.png', '03 plain.bmp', '04 plain.tif', '05 plain.gif') { Start-Run $n "$pictures\$n" 'until:%', 'wait:100', 'inside', 'title', $edges }
$null = 1..8 | ForEach-Object { Start-Run "turn$_" "$pictures\1$_ turn.jpg" 'until:%', 'wait:100', 'title', $edges }
$results = @{}; foreach ($k in @($runs.Keys)) { $results[$k] = @(Get-Run $k) }
foreach ($k in $results.Keys) {
    $r = $results[$k]; $c = (@($r) -match '^px')[0] -split ' '
    Assert-That "$k : $($r -join ' ; ')" ($r -match '900x600  100 %' -and $r[-1] -eq 'exit 0')
    0..3 | ForEach-Object { Assert-That "$k side $_ is $($c[$_ + 1])" (Test-Colour $c[$_ + 1] $sides[$_]) }
    Assert-That "$k background $($c[5])" ($c[5] -eq $back)
}

$runs = [ordered]@{}
# Turned by hand: 600 x 900, shown at 507 x 761 from 378. Each quarter turn moves every side on by one.
$tall = 'px:632,10,875,380,632,750,388,380'
Start-Run 'rotate' "$pictures\02 plain.png" 'until:%', 'key:82', 'until:600x900', 'wait:100', 'title', $tall, 'key:82', 'until:900x600', 'wait:100', $edges, 'key:82', 'until:600x900', 'wait:100', $tall, 'key:82', 'until:900x600', 'wait:100', $edges
Start-Run 'clear' "$pictures\06 clear.png" 'until:%', 'wait:2300', 'px:532,380,732,380,340,190,632,730'
Start-Run 'moving' "$pictures\21 moving.gif" 'until:%', 'film:4500,540,310,582,355,682,405'
Start-Run 'large' "$pictures\01 large.jpg" 'until:19 %', 'wait:200', 'px:632,10,1190,300,632,752,70,300', 'memory', 'key:49', 'until:100 %', 'wait:700', 'memory', 'px:5,5,1200,700', 'drag:300,300,1200,700', 'drag:300,300,1200,700', 'drag:300,300,1200,700', 'drag:300,300,1200,700', 'drag:300,300,1200,700', 'wait:300', 'px:632,10,10,400', 'wheel:-120,600,300', 'until:87 %', 'title', 'key:70', 'until:19 %', 'wait:500', 'memory', 'px:632,10,1190,300,632,752,70,300'
Start-Run 'browse' "$pictures\02 plain.png" 'until:%', 'title', 'key:39', 'until:03', 'key:37', 'until:02', 'key:35', 'until:23.*%', 'title', 'key:39', 'wait:300', 'title', 'key:36', 'until:01.*%', 'title', 'key:37', 'wait:300', 'title', 'key:34', 'until:02', 'key:33', 'until:01', 'key:32', 'until:02', 'key:8', 'until:01.*%', 'title', 'click:698,723', 'until:02.*%', 'title', 'click:566,723', 'until:01.*%', 'title', 'click:610,723', 'until:4000x6000', 'title'
Start-Run 'broken' "$pictures\22 broken.jpg" 'wait:500', 'title', "shot:$build\portraits\moon-broken.png", 'key:82', 'cmd:1', 'key:39', 'until:%', 'title'
Start-Run 'empty' '' 'wait:400', 'title', 'key:39', 'key:46', 'cmd:1', 'cmd:8', "drop:$pictures\04 plain.tif", 'until:04.*%', 'wait:100', 'title', $edges
Start-Run 'folder' $pictures 'until:%', 'title'
Start-Run 'missing' "$pictures\no such file.png" 'wait:500', 'title', "shot:$build\portraits\moon-missing.png"
Start-Run -Station 'copy' "$pictures\16 turn.jpg" 'until:%', 'cmd:1', 'wait:700', 'clip', 'key:82', 'until:600x900', 'cmd:1', 'wait:700', 'clip'
Start-Run 'full' "$pictures\02 plain.png" 'until:%', 'inside', 'key:122', 'wait:300', 'inside', 'key:27', 'wait:300', 'inside', 'key:27', 'gone'
Start-Run 'zoom' "$pictures\02 plain.png" 'until:%', 'double:300,200', 'wheel:120,632,380', 'until:115 %', 'wait:100', 'title', 'px:632,50', 'wheel:120,632,380', 'wheel:120,632,380', 'wheel:120,632,380', 'wheel:120,632,380', 'wheel:120,632,380', 'wheel:120,632,380', 'wheel:120,632,380', 'wheel:120,632,380', 'wheel:120,632,380', 'wheel:120,632,380', 'until:4\d\d %', 'wait:200', 'title', 'size:700,500', 'wait:300', 'inside', 'key:48', 'until:76 %', 'wait:300', 'title', 'px:342,20'
$r = @{}; foreach ($k in @($runs.Keys)) { $r[$k] = @(Get-Run $k); Assert-That "$k ends well: $($r[$k] -join ' ; ')" ($r[$k][-1] -eq 'exit 0' -and -not ($r[$k] -match 'never became|had to be|unknown')) }
$pixels = { param($k, $n) , @((@($r[$k]) -match '^px')[$n] -split ' ' | Select-Object -Skip 1) }
for ($t = 0; $t -lt 4; $t++) { $c = & $pixels 'rotate' $t; for ($s = 0; $s -lt 4; $s++) { Assert-That "after $($t + 1) turns side $s is $($c[$s])" (Test-Colour $c[$s] $sides[($s + 3 - $t) % 4]) } }
$c = & $pixels 'clear' 0; Assert-That "see-through: $c" ((Test-Colour $c[0] '8B0B0C') -and (Test-Colour $c[1] '00FF00') -and $c[2] -eq $back); Assert-That "the bar goes away: $($c[3])" ($c[3] -eq $back)
$looks = (@($r['moving']) -match '^film')[0].Substring(5) -split '/ ' | ForEach-Object { $q = $_.Trim() -split ' '; $(if (Test-Colour $q[1] 'FF9900') { 'O' } else { '-' }) + $(if (Test-Colour $q[2] '00FF00') { 'L' } else { '-' }) }
$looks = @($looks); Assert-That "animation: $looks" ($looks.Count -ge 6 -and -not ($looks -contains 'OL'))
for ($i = 1; $i -lt $looks.Count; $i++) { Assert-That "frame after $($looks[$i - 1]) is $($looks[$i])" (@{ '--' = 'O-'; 'O-' = '-L'; '-L' = '--' }[$looks[$i - 1]] -eq $looks[$i]) }
0, 3 | ForEach-Object { $c = & $pixels 'large' $_; for ($s = 0; $s -lt 4; $s++) { Assert-That "large side $s is $($c[$s])" (Test-Colour $c[$s] $sides[$s]) } }
$c = & $pixels 'large' 2; Assert-That "dragged to the corner: $c" ((Test-Colour $c[0] 'FF0000') -and (Test-Colour $c[1] 'FFFF00'))
Assert-That "one step out: $($r['large'])" ($r['large'] -match 'title.*  87 %')
"memory with 24 megapixels, fitted, at 100 %, fitted again: $((@($r['large']) -match '^memory') -join ' | ')"
$t = @($r['browse']) -match '^title'; Assert-That "browse: $($t -join ' ; ')" ($t[0] -match '02 plain.png  \(2/18\)' -and $t[1] -match "23 $([char]0x5B57)$([char]0xE9) long name.png  \(18/18\)  40x30" -and $t[2] -eq $t[1] -and $t[3] -match '01 large.jpg  \(1/18\)' -and $t[4] -eq $t[3] -and $t[5] -match '^title 01' -and $t[6] -match '^title 02' -and $t[7] -match '^title 01' -and $t[8] -match '4000x6000')
Assert-That "broken: $($r['broken'])" ($r['broken'][0] -match '22 broken.jpg  \(17/18\)  - Blood' -and $r['broken'][1] -match '23 .*40x30')
Assert-That "empty: $($r['empty'])" ($r['empty'][0] -eq 'title Bloodmoon' -and $r['empty'][1] -match '04 plain.tif  \(4/18\)'); $c = & $pixels 'empty' 0; Assert-That "dropped: $c" (Test-Colour $c[0] 'FF0000')
Assert-That "folder: $($r['folder'])" ($r['folder'][0] -match '01 large.jpg  \(1/18\)')
Assert-That "missing: $($r['missing'])" ($r['missing'][0] -eq 'title no such file.png  (1/1)  - Bloodmoon')
$p = @(@($r['copy']) -match '^clipboard picture'); Assert-That "copied: $p" ($p.Count -eq 2 -and $p[0] -match '^clipboard picture 900x600 24' -and $p[1] -match '600x900 24'); Assert-That 'copied as a file' ((@($r['copy']) -match '^clipboard file')[0] -eq "clipboard file $pictures\16 turn.jpg")
if ($p.Count -eq 2) { 0, 1 | ForEach-Object { $k = $_; $c = $p[$k] -split ' ' | Select-Object -Skip 4; for ($s = 0; $s -lt 4; $s++) { Assert-That "copy $k side $s is $($c[$s])" (Test-Colour $c[$s] $sides[($s + 4 - $k) % 4]) } } }
$i = @($r['full']) -match '^inside'; Assert-That "full screen: $($i -join ' ; ')" ($i[0] -eq 'inside 1264x761' -and $i[1] -ne $i[0] -and $i[2] -eq $i[0] -and $r['full'] -contains 'gone')
$c = & $pixels 'zoom' 0; Assert-That "zoomed: $c" (Test-Colour $c[0] 'FF0000'); $c = & $pixels 'zoom' 1; Assert-That "small window: $c" (Test-Colour $c[0] 'FF0000')

# Deleting: one of three pictures in a folder of its own. It lands in the recycle bin.
$bin = "$build\pictures-to-delete"; New-Item -ItemType Directory -Force $bin | Out-Null
'a', 'b', 'c' | ForEach-Object { Copy-Item "$pictures\07 tiny.png" "$bin\nosferatile-test-$_.png" -Force }
$runs = [ordered]@{}; Start-Run 'delete' "$bin\nosferatile-test-b.png" 'until:%', 'key:46', 'wait:1500', 'windows', 'title'
$d = Get-Run 'delete'; Assert-That "delete: $($d -join ' ; ')" (-not (Test-Path "$bin\nosferatile-test-b.png") -and (Test-Path "$bin\nosferatile-test-a.png") -and ($d -match 'title nosferatile-test-c.png  \(2/2\)'))
if ($place) { Set-ItemProperty $key Place $place -Type Binary } else { Remove-ItemProperty $key Place -ErrorAction SilentlyContinue }
"$script:right right, $script:wrong wrong"
if ($script:wrong) { exit 1 }
