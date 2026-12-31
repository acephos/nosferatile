# Changes shortcuts in sigil in every way there is, on a desktop out of sight and in a made-up file. When the original is
# there, it gets the same keys and clicks, and both must leave the same file behind. Nothing here touches the real
# shortcuts, and what runs has a clipboard of its own.
param([string]$Original = "$(Split-Path $PSScriptRoot)\baseline\rust-shortcuts.exe")
if (Get-Process VALORANT-Win64-Shipping, VALORANT -ErrorAction SilentlyContinue) { 'Valorant is running.'; exit 3 }
$ErrorActionPreference = 'Stop'
$b = "$(Split-Path $PSScriptRoot)\build"; $utf8 = New-Object Text.UTF8Encoding $false
$fine = 0; $faults = 0
function Start-One($exe, $kind, $name, $file, $arg, $steps, $shared) {
    $h = "$b\etch\$name-$kind"; if (Test-Path $h) { Remove-Item -Recurse -Force $h }
    New-Item -ItemType Directory -Force "$h\WinRust" | Out-Null
    [IO.File]::WriteAllText("$h\WinRust\lang.txt", 'en', $utf8)
    if ($file) { [IO.File]::WriteAllText("$h\s.txt", $file, $utf8) }
    $i = New-Object Diagnostics.ProcessStartInfo "$b\medium.exe"
    $i.Arguments = (@("-kind:$kind", '-station', $exe, $arg) + $steps | Where-Object { $_ } | ForEach-Object { '"' + $_ + '"' }) -join ' '
    $i.UseShellExecute = $false; $i.CreateNoWindow = $true; $i.RedirectStandardOutput = $true; $i.WorkingDirectory = $h
    foreach ($v in 'ProgramData', 'APPDATA', 'LOCALAPPDATA') { $i.EnvironmentVariables[$v] = $h }
    $i.EnvironmentVariables['WINRUST_SHORTCUTS'] = "$h\s.txt"
    if ($shared) { $i.EnvironmentVariables['WINRUST_SHORTCUTS'] = $shared }
    $p = [Diagnostics.Process]::Start($i); [pscustomobject]@{ Process = $p; Out = $p.StandardOutput.ReadToEndAsync(); File = "$h\s.txt" }
}
function Get-One($r) {
    if (-not $r.Process.WaitForExit(60000)) { $r.Process.Kill(); return 'hangs' }
    if ($r.Out.Result -notmatch 'exit 0') { return "ends badly: $($r.Out.Result)" }
    if (Test-Path $r.File) { [IO.File]::ReadAllText($r.File) } else { '(none)' }
}
# Each: a name, the file before, what the program is started with, the steps, and the file after.
$undo = 'key:27', 'key:27', 'key:27', 'close'
$cases = @(
    @('new', '', '--all', @('click:500,288', 'wait:80', 'hold:17', 'key:89', 'free:17', 'wait:100'), "search.up = Ctrl+Y`n"),
    @('clash', '', '--all', @('click:500,288', 'wait:80', 'hold:17', 'key:74', 'free:17', 'wait:100'), '(none)'),
    @('plain', '', '--all', @('click:500,288', 'wait:80', 'key:120', 'wait:100'), "search.up = F9`n"),
    @('needs', '', '--all', @('click:500,126', 'wait:80', 'key:89', 'wait:100', 'hold:18', 'key:120', 'free:18', 'wait:100'), "search.open = Alt+F9`n"),
    @('win', '', '--all', @('click:500,126', 'wait:80', 'click:725,133', 'wait:80', 'key:120', 'wait:100'), "search.open = Win+F9`n"),
    @('off', '', '--all', @('click:500,126', 'wait:80', 'click:790,133', 'wait:100'), "search.open = none`n"),
    @('cancel', '', '--all', @('click:500,126', 'wait:80', 'click:865,133', 'wait:80', 'hold:18', 'key:120', 'free:18', 'wait:100'), '(none)'),
    @('escape', '', '--all', @('click:500,126', 'wait:80', 'key:27', 'wait:80', 'hold:18', 'key:120', 'free:18', 'wait:100'), '(none)'),
    @('undo', "search.run = none`nsearch.up = F9`n", '--all', @('click:882,241', 'wait:100'), "search.up = F9`n"),
    @('last', "search.run = none`n", '--all', @('click:882,241', 'wait:100'), '(none)'),
    @('once', "search.run = none`nwiztree.up = F9`n", '--all', @('click:820,31', 'wait:100'), "search.run = none`nwiztree.up = F9`n"),
    @('all', "search.run = none`nwiztree.up = F9`n", '--all', @('click:820,31', 'wait:80', 'click:820,31', 'wait:100'), '(none)'),
    @('page', "search.run = none`nwiztree.up = F9`n", 'wiztree', @('click:820,31', 'wait:80', 'click:820,31', 'wait:100'), "search.run = none`n"),
    @('disarm', "search.run = none`n", 'rust-search', @('click:820,31', 'wait:80', 'click:100,80', 'wait:80', 'click:820,31', 'wait:100'), "search.run = none`n"),
    @('typed', '', '--all', @('type:close tab', 'wait:100', 'key:40', 'key:13', 'wait:80', 'key:119', 'wait:100'), "explorer.close_tab = F8`n"),
    @('last-row', '', '--all', @('key:35', 'key:35', 'key:13', 'wait:80', 'key:119', 'wait:100'), "wiztree.next_drive = F8`n"),
    @('menu', '', '--all', @('right:500,288', 'wait:150', 'key:40', 'key:40', 'key:13', 'wait:150'), "search.up = none`n"),
    @('menu-back', "search.up = none`nsearch.run = none`n", '--all', @('right:500,288', 'wait:150', 'key:38', 'key:13', 'wait:150'), "search.run = none`n"),
    @('menu-key', '', 'wiztree', @('key:40', 'send:123,0,-1', 'wait:150', 'key:40', 'key:40', 'key:13', 'wait:150'), "wiztree.up = none`n"),
    @('pages', '', '--all', @('hold:17', 'hold:16', 'key:9', 'free:16', 'free:17', 'wait:80', 'click:500,96', 'wait:80', 'key:119', 'wait:100'), "wiztree.up = F8`n"),
    @('printed', '', 'wiztree', @('click:500,96', 'wait:80', 'hold:18', 'hold:17', 'send:257,44,0', 'free:17', 'free:18', 'wait:100'), "wiztree.up = Ctrl+Alt+PrtSc`n"),
    @('held', '', 'wiztree', @('click:500,96', 'wait:80', 'send:256,119,1073741825', 'wait:100'), '(none)'),
    @('wheel', '', '--all', @('wheel:-120,500,300', 'wheel:-120,500,300', 'wait:100', 'click:500,126', 'wait:80', 'key:119', 'wait:100'), $null),
    @('others', "# mine`nbogus = 3`nsearch.up = F9`nsearch.down = F9`n", '--all', @('click:500,126', 'wait:80', 'click:790,133', 'wait:100'), $null),
    @('paste', '', '--all', @('copy:  Close tab', 'hold:17', 'key:86', 'free:17', 'wait:100', 'key:40', 'key:13', 'wait:80', 'key:119', 'wait:100'), "explorer.close_tab = F8`n"),
    @('clears', '', '--all', @('type:close tab', 'key:27', 'wait:80', 'click:500,288', 'wait:80', 'key:119', 'wait:100'), "search.up = F8`n"),
    @('leaves', '', '--all', @('click:500,288', 'wait:80', 'send:6,0,0', 'wait:80', 'key:119', 'wait:100'), '(none)'),
    # The second start only turns the page of the first.
    @('twice', '', '--all', @('type:tab', 'again:WizTree', 'wait:150', 'click:500,96', 'wait:80', 'key:119', 'wait:100'), "wiztree.up = F8`n"),
    @('twice-all', '', 'wiztree', @('again:--all', 'wait:150', 'click:500,126', 'wait:80', 'key:119', 'wait:100'), "wiztree.refresh = F8`n")
)
$runs = foreach ($c in $cases) {
    $steps = @('wait:400') + $c[3] + $undo
    [pscustomobject]@{ Case = $c; Mine = Start-One "$b\sigil.exe" 'Sigil' $c[0] $c[1] $c[2] $steps; Theirs = $(if (Test-Path $Original) { Start-One $Original 'WinRustShortcuts' $c[0] $c[1] $c[2] $steps }) }
}
foreach ($r in $runs) {
    $mine = Get-One $r.Mine; $after = $r.Case[4]
    if ($null -ne $after -and $mine -cne $after) { $faults++; "WRONG: $($r.Case[0]): $mine" } else { $fine++ }
    if ($r.Theirs) { $other = Get-One $r.Theirs; if ($mine -cne $other) { $faults++; "UNLIKE: $($r.Case[0]): $mine / $other" } else { $fine++ } }
}
# What is no text stays as it is.
$r = Start-One "$b\sigil.exe" 'Sigil' 'odd' "`0" '--all' @('wait:700', 'click:500,126', 'wait:80', 'click:790,133', 'wait:150', 'key:27')
$odd = [byte[]](0xFF, 0xFE, 65, 0); [IO.File]::WriteAllBytes($r.File, $odd); $null = Get-One $r
if ((Compare-Object ([IO.File]::ReadAllBytes($r.File)) $odd)) { $faults++; 'WRONG: a broken file was changed' } else { $fine++ }
# Several at once, of both kinds, in one file: nobody undoes what another did.
$one = "$b\etch\shared.txt"; Remove-Item $one -ErrorAction SilentlyContinue
$names = 'search.up', 'search.down', 'search.menu', 'search.copy_path', 'search.index'; $keys = 112, 113, 117, 118, 119
$runs = foreach ($n in 0..4) { Start-One $(if ($n % 2 -and (Test-Path $Original)) { $Original } else { "$b\sigil.exe" }) $(if ($n % 2 -and (Test-Path $Original)) { 'WinRustShortcuts' } else { 'Sigil' }) "many$n" '' '--all' @('wait:500', "click:500,$(288 + 54 * $n)", 'wait:50', "key:$($keys[$n])", 'wait:200', 'close') $one }
foreach ($r in $runs) { $null = $r.Process.WaitForExit(30000) }
$all = [IO.File]::ReadAllLines($one); if ($all.Count -eq 5) { $fine++ } else { $faults++; "WRONG: many at once: $all" }
"$fine right, $faults wrong"; exit $faults
