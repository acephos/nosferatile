# Tries the settings the programs share with WinRust on made-up settings folders, out of sight: every language,
# several looks and own shortcuts. Puts pictures of the windows together in build\portraits\looks.png.
if (Get-Process VALORANT-Win64-Shipping, VALORANT -ErrorAction SilentlyContinue) { 'Valorant is running.'; exit 3 }
$ErrorActionPreference = 'Stop'
$b = "$(Split-Path $PSScriptRoot)\build"; $o = "$b\portraits"; $pictures = "$b\pictures"; $utf8 = New-Object Text.UTF8Encoding $false
$script:right = 0; $script:wrong = 0
function Assert-That($what, $ok) { if ($ok) { $script:right++ } else { $script:wrong++; "WRONG: $what" } }
function Start-One($name, $exe, $arguments, $files) {
    $h = "$b\looks\$name"; New-Item -ItemType Directory -Force "$h\WinRust" | Out-Null
    Get-ChildItem "$h\WinRust" -File | Remove-Item
    foreach ($k in $files.Keys) { [IO.File]::WriteAllText("$h\WinRust\$k.txt", $files[$k], $utf8) }
    $i = New-Object Diagnostics.ProcessStartInfo $exe
    $i.Arguments = ($arguments | ForEach-Object { '"' + $_ + '"' }) -join ' '
    $i.UseShellExecute = $false; $i.CreateNoWindow = $true; $i.RedirectStandardOutput = $true; $i.RedirectStandardError = $true
    $i.StandardOutputEncoding = $i.StandardErrorEncoding = [Text.Encoding]::UTF8
    foreach ($v in 'ProgramData', 'APPDATA', 'LOCALAPPDATA') { $i.EnvironmentVariables[$v] = $h }
    $p = [Diagnostics.Process]::Start($i)
    [pscustomobject]@{ Name = $name; Process = $p; Out = $p.StandardOutput.ReadToEndAsync(); Err = $p.StandardError.ReadToEndAsync() }
}
function Get-Text($r) { if (-not $r.Process.WaitForExit(30000)) { $r.Process.Kill(); "$($r.Name) hangs" }; ($r.Out.Result + $r.Err.Result) -replace "`r" }

# One line of leech's in every language, as its litany.txt has it.
$text = 'cannot open volume {0}: (run as administrator), error {1}'; $want = @{ en = $text }; $now = ''
foreach ($line in [IO.File]::ReadAllLines("$(Split-Path $PSScriptRoot)\apps\leech\litany.txt")) {
    if ($line -cmatch '^  ([a-z]{2}) (.*)$') { if ($now -eq $text) { $want[$Matches[1]] = $Matches[2] } } else { $now = $line }
}
$want['pt-BR'] = $want['pt']; $want['zh-CN'] = $want['zh']; $want['zh-TW'] = $want['tw']; $want.Remove('tw'); $want['it'] = $text
$runs = foreach ($c in $want.Keys) { Start-One "lang-$c" "$b\leech.exe" @('Q:') @{ lang = $c } }
foreach ($r in $runs) { $c = $r.Name.Substring(5); $t = (Get-Text $r).Trim(); Assert-That "$c says $t" ($t -eq $want[$c].Replace('{0}', 'Q').Replace('{1}', '2')) }

$runs = @(
    Start-One 'japanese' "$b\medium.exe" @("$b\bloodmoon.exe", '', 'wait:700', 'px:20,20', "shot:$o\look-japanese.png") @{ lang = 'ja'; style = 'dock' }
    Start-One 'arabic' "$b\medium.exe" @("$b\bloodmoon.exe", "$pictures\22 broken.jpg", 'wait:700', 'px:550,723', "shot:$o\look-arabic.png") @{ lang = 'ar'; style = 'sakura' }
    Start-One 'win98' "$b\medium.exe" @("$b\bloodmoon.exe", "$pictures\02 plain.png", 'until:%', 'wait:300', 'px:550,723', "shot:$o\look-win98.png") @{ lang = 'de'; style = 'win98' }
    Start-One 'light' "$b\medium.exe" @("$b\arteria.exe", 'D:', 'wait:4000', 'px:3,3', "shot:$o\look-light.png") @{ style = 'win11-light'; lang = 'ru' }
    # Backspace no longer goes up, R is the new F5, and a colour of one's own wins over the style's.
    Start-One 'own' "$b\medium.exe" @("$b\arteria.exe", 'D:', 'wait:4000', 'px:3,3', "shot:$o\look-own.png") @{ style = 'lagoon'; colors = 'bg=203040'; lang = 'zh-CN'; shortcuts = "wiztree.up=Ctrl+Up`nwiztree.refresh=R" }
    Start-One 'usual' "$b\medium.exe" @("$b\arteria.exe", 'D:', 'wait:4000', 'px:3,3', "shot:$o\look-usual.png") @{}
)
$back = @{}; foreach ($r in $runs) { $t = Get-Text $r; Assert-That "$($r.Name): $t" ($t -match 'exit 0' -and $t -match 'px (\w+)'); $back[$r.Name] = [regex]::Match($t, 'px (\w+)').Groups[1].Value }
"backgrounds: $(($back.Keys | ForEach-Object { "$_ $($back[$_])" }) -join ', ')"
Assert-That 'the usual background' ($back.usual -eq '161618'); Assert-That 'own colours' ($back.own -eq '203040')
# The picture viewer's canvas is always dark, as in the original; its bar follows the look.
Assert-That 'every look has its own' (@($back.Values | Select-Object -Unique).Count -eq 5 -and $back.japanese -eq '161618')
Add-Type -AssemblyName System.Drawing
$all = New-Object Drawing.Bitmap 1920, 780; $g = [Drawing.Graphics]::FromImage($all); $g.InterpolationMode = 'HighQualityBicubic'; $n = 0
foreach ($r in $runs) { $m = [Drawing.Image]::FromFile("$o\look-$($r.Name).png"); $g.DrawImage($m, ($n % 3) * 640, [math]::Floor($n / 3) * 390, 636, [int]($m.Height * 636 / $m.Width)); $m.Dispose(); $n++ }
$g.Dispose(); $all.Save("$o\looks.png"); $all.Dispose()
"$script:right right, $script:wrong wrong"
if ($script:wrong) { exit 1 }
