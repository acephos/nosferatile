# Lets the cleaner loose on made-up drives under build\graveyard and checks what is gone and what isn't.
# Works on nothing else: rehearsal.exe takes a folder in place of a drive.
param([switch]$Keep)
$root = Split-Path $PSScriptRoot
. "$root\env.ps1"
$ErrorActionPreference = 'Stop'
$build = "$root\build"
$exe = "$build\rehearsal.exe"
$run = "$build\graveyard\$(Get-Date -Format yyyyMMdd-HHmmss)"
$script:bad = 0; $script:good = 0
function Assert-That($ok, $what) { if ($ok) { $script:good++ } else { $script:bad++; Write-Output "  WRONG: $what" } }

# Sets when a file or folder was made, written and read, however long its path.
Add-Type -TypeDefinition @'
using System; using System.Runtime.InteropServices;
public static class Age {
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)] static extern IntPtr CreateFileW(string p, uint a, uint s, IntPtr x, uint c, uint f, IntPtr t);
    [DllImport("kernel32.dll", SetLastError = true)] static extern bool SetFileTime(IntPtr h, ref long a, ref long b, ref long c);
    [DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr h);
    public static void Set(string path, double days) {
        IntPtr h = CreateFileW(@"\\?\" + path, 0x100, 7, IntPtr.Zero, 3, 0x02200000, IntPtr.Zero);
        if (h == new IntPtr(-1)) throw new System.ComponentModel.Win32Exception();
        long t = DateTime.Now.AddDays(-days).ToFileTime(); bool ok = SetFileTime(h, ref t, ref t, ref t); CloseHandle(h);
        if (!ok) throw new System.ComponentModel.Win32Exception();
    }
}
'@
function New-Grave($path, $kb, $days) {
    [IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($path)) | Out-Null
    $f = [IO.File]::Create($path); $f.SetLength($kb * 1024L); $f.Close()
    [Age]::Set($path, $days)
}

# Name, size in KB, age in days, and which group should take it: safe, regrow, call, bury or never.
$me = 'Users\me'; $l = "$me\AppData\Local"; $a = "$me\AppData\Roaming"; $brave = "$l\BraveSoftware\Brave-Browser\User Data"
$odd = "$([char]0x6587)$([char]0x5B57) $([char]0xD83E)$([char]0xDDDB)"
$things = @(
    @("$l\Temp\a.tmp", 2048, 3, 'safe'), @("$l\Temp\deep\er\b.tmp", 64, 3, 'safe'), @("$l\Temp\readonly.tmp", 64, 3, 'safe'),
    @("$l\Temp\$odd.tmp", 64, 3, 'safe'), @("$l\Temp\empty.tmp", 0, 3, 'safe'),
    @('Users\you\AppData\Local\Temp\c.tmp', 64, 3, 'safe'), @('Windows\Temp\d.tmp', 64, 3, 'safe'),
    # Something may still need what is new there: an unsaved attachment, half an unpacked archive.
    @("$l\Temp\fresh.tmp", 2048, 0, 'never'), @("$l\Temp\attachment\yesterday.docx", 64, 1, 'never'), @("$l\Temp\attachment\old.docx", 64, 3, 'safe'),
    @("$l\Temp\unpacking\old.dll", 64, 400, 'safe'), @("$l\Microsoft\Windows\INetCache\IE\fresh.htm", 64, 1, 'never'),
    @("$l\Temporary\kept.txt", 2048, 0, 'never'), @("$l\kept.txt", 2048, 0, 'never'), @('Windows\kept.dll', 2048, 0, 'never'),
    @("$l\CrashDumps\app.dmp", 2048, 0, 'safe'), @('Windows\MEMORY.DMP', 2048, 0, 'safe'), @('Windows\Minidump\1.dmp', 64, 0, 'safe'),
    @("$l\Microsoft\Windows\INetCache\IE\x.htm", 2048, 3, 'safe'), @('Windows\SoftwareDistribution\Download\u.cab', 2048, 0, 'safe'),
    @('Windows\SoftwareDistribution\DataStore\kept.edb', 2048, 0, 'never'),
    @("$brave\Default\Cache\Cache_Data\f_1", 2048, 0, 'regrow'), @("$brave\Default\Code Cache\js\1", 64, 0, 'regrow'),
    @("$brave\Profile 1\Service Worker\CacheStorage\1", 64, 0, 'regrow'), @("$brave\Default\Login Data", 2048, 0, 'never'),
    @("$brave\Default\History", 2048, 0, 'never'), @("$brave\Default\Service Worker\Database\kept", 64, 0, 'never'),
    @("$l\Mozilla\Firefox\Profiles\x.default\cache2\entries\1", 2048, 0, 'regrow'), @("$a\Mozilla\Firefox\Profiles\x.default\logins.json", 2048, 0, 'never'),
    @("$a\discord\Cache\1", 2048, 0, 'regrow'), @("$a\discord\Local Storage\kept", 2048, 0, 'never'),
    @("$a\Telegram Desktop\tdata\user_data\cache\1", 1024, 0, 'regrow'), @("$a\Telegram Desktop\tdata\user_data#2\media_cache\1", 1024, 0, 'regrow'),
    @("$a\Telegram Desktop\tdata\key_datas", 64, 0, 'never'),
    @("$l\NVIDIA\DXCache\1.nvph", 2048, 0, 'regrow'), @("$l\Steam\htmlcache\Default\Cache\1", 2048, 0, 'regrow'), @("$l\Steam\htmlcache\Default\Cookies", 64, 0, 'never'),
    @("$me\.cargo\registry\cache\x\a.crate", 2048, 0, 'regrow'), @("$me\.cargo\bin\cargo.exe", 2048, 0, 'never'), @("$me\.cargo\credentials.toml", 1, 0, 'never'),
    @('code\old-rust\Cargo.toml', 1, 90, 'never'), @('code\old-rust\src\main.rs', 1, 90, 'never'),
    @('code\old-rust\target\CACHEDIR.TAG', 1, 90, 'regrow'), @('code\old-rust\target\debug\x.exe', 2048, 90, 'regrow'),
    @('code\new-rust\Cargo.toml', 1, 90, 'never'), @('code\new-rust\target\CACHEDIR.TAG', 1, 90, 'never'), @('code\new-rust\target\debug\x.exe', 2048, 1, 'never'),
    @('code\not-cargo\Cargo.toml', 1, 90, 'never'), @('code\not-cargo\target\thesis.docx', 2048, 90, 'never'), @('code\target\photos.zip', 2048, 90, 'never'),
    @('code\old-node\package.json', 1, 90, 'never'), @('code\old-node\package-lock.json', 1, 90, 'never'),
    @('code\old-node\node_modules\p\i.js', 2048, 90, 'call'), @('code\old-node\node_modules\p\node_modules\q\i.js', 64, 90, 'call'),
    @('code\used-rust\Cargo.toml', 1, 90, 'never'), @('code\used-rust\target\CACHEDIR.TAG', 1, 90, 'never'), @('code\used-rust\target\debug\x.exe', 2048, 90, 'never'),
    @('code\no-lock\package.json', 1, 90, 'never'), @('code\no-lock\node_modules\p\i.js', 2048, 90, 'never'),
    @('Program Files\App\package.json', 1, 90, 'never'), @('Program Files\App\yarn.lock', 1, 90, 'never'), @('Program Files\App\node_modules\p\i.js', 2048, 90, 'never'),
    @("$l\Programs\App\package.json", 1, 90, 'never'), @("$l\Programs\App\yarn.lock", 1, 90, 'never'), @("$l\Programs\App\node_modules\p\i.js", 2048, 90, 'never'),
    @('$Recycle.Bin\S-1-5-21-1\$R1.txt', 2048, 0, 'call'), @('Windows.old\Windows\System32\x.dll', 2048, 90, 'call'),
    @('Downloads\setup.exe', 2048, 120, 'bury'), @('Downloads\old.ZIP', 64, 120, 'bury'), @("$me\Downloads\other.msi", 64, 120, 'bury'),
    @('Downloads\new.exe', 2048, 5, 'never'), @('Downloads\taxes.pdf', 2048, 400, 'never'), @('Downloads\game\setup.exe', 2048, 400, 'never'),
    @("$me\Videos\holiday.mkv", 1100000, 400, 'bury'), @("$me\Videos\recent.mkv", 1100000, 20, 'never'), @("$me\Videos\small.mkv", 2048, 400, 'never'),
    @("$me\OneDrive\cloud.mkv", 1100000, 400, 'never'), @('Games\data.iso', 1100000, 400, 'never')
)
$groups = @('safe', 'regrow', 'call', 'bury')
# Folders older than they are. In used-rust somebody added a file to a folder just now, and took it away again.
$aged = 'code\old-rust\target', 'code\old-rust\target\debug', 'code\old-node\node_modules', 'code\old-node\node_modules\p',
    'code\old-node\node_modules\p\node_modules', 'code\old-node\node_modules\p\node_modules\q', 'code\used-rust\target', "$l\Temp\deep\er", "$l\Temp\deep", "$l\Temp\attachment",
    'code\no-lock\node_modules', 'code\no-lock\node_modules\p', 'code\not-cargo\target', 'Program Files\App\node_modules',
    'Program Files\App\node_modules\p', "$l\Programs\App\node_modules", "$l\Programs\App\node_modules\p"

function New-Graveyard($name) {
    $g = "$run\$name\drive"; $dear = "$run\$name\precious"
    foreach ($t in $things) { New-Grave "$g\$($t[0])" $t[1] $t[2] }
    [IO.File]::SetAttributes("$g\$l\Temp\readonly.tmp", 'ReadOnly')
    foreach ($p in $aged) { [Age]::Set("$g\$p", 90) }
    # Traps: links that lead out of the places that get emptied.
    New-Grave "$dear\diary.txt" 2048 0
    New-Grave "$dear\AppData\Local\Temp\kept.txt" 2048 0
    [IO.Directory]::CreateDirectory("$g\Users\linked\AppData") | Out-Null
    cmd /c "mklink /J `"$g\$l\Temp\trap`" `"$dear`"" | Out-Null
    cmd /c "mklink /J `"$g\Users\All Users`" `"$dear`"" | Out-Null
    cmd /c "mklink /J `"$g\Users\linked\AppData\Local`" `"$dear\AppData\Local`"" | Out-Null
    cmd /c "mklink `"$g\$l\Temp\trap.txt`" `"$dear\diary.txt`"" | Out-Null
    # A path longer than the 260 characters old programs can take.
    $long = "\\?\$g\$l\Temp"
    foreach ($i in 1..6) { $long += '\' + ('x' * 60); cmd /c "mkdir `"$long`"" }
    cmd /c "echo x>`"$long\far.tmp`""
    [Age]::Set("$long\far.tmp".Substring(4), 3)
    foreach ($i in 1..6) { [Age]::Set($long.Substring(4), 3); $long = $long.Substring(0, $long.LastIndexOf('\')) }
    $g
}

# Everything there or gone as it should be, given which groups were cleaned.
function Assert-Grave($name, $g, $cleaned) {
    foreach ($t in $things) {
        $there = [IO.File]::Exists("$g\$($t[0])")
        Assert-That ($there -eq ($cleaned -notcontains $t[3])) "${name}: $($t[0]) is $(if ($there) { 'still there' } else { 'gone' })"
    }
    $name = if (Test-Path "$run\$name") { $name } else { 'preview' }
    Assert-That ([IO.File]::Exists("$run\$name\precious\diary.txt") -and [IO.File]::Exists("$run\$name\precious\AppData\Local\Temp\kept.txt")) "${name}: something behind a link is gone"
    Assert-That ([IO.Directory]::Exists("$g\$l\Temp")) "${name}: the Temp folder itself is gone"
}
function Invoke-Leech($g, $options, $answer) {
    $ErrorActionPreference = 'Continue'
    $out = if ($null -ne $answer) { cmd /c "echo($answer| `"$exe`" `"$g`" $options 2>&1" } else { cmd /c "`"$exe`" `"$g`" $options 2>&1 <nul" }
    $script:code = $LASTEXITCODE; $script:text = $out -join "`n"
}
function Test-Any($path) { [IO.File]::Exists($path) -or [IO.Directory]::Exists($path) }

$watch = [Diagnostics.Stopwatch]::StartNew()
'preview'; $g = New-Graveyard 'preview'
Invoke-Leech $g '--clean'; $text; Assert-Grave 'preview' $g @(); Assert-That ($code -eq 0) "exit code $code"
Assert-That (-not (Test-Any "$run\preview\leech-C.log")) 'a preview wrote a log'
'wrong or unclear answers'
foreach ($x in 'n', ',', '99', '1 x', '0', 'a1b', 'abort', 'a a', '-1', '1a', '1 99', 'yes') { Invoke-Leech $g '--clean --ask' $x; Assert-Grave "answer $x" $g @(); if ($bad) { exit 1 } }
Invoke-Leech $g '--clean --ask'; Assert-Grave 'preview' $g @()
'wrong options'
foreach ($x in '--apply', '--clean --apply --ask', '--clean --safe', '--clean --apply --safe --all', '--clean --restore', '--purge --restore', '--clean --aply') {
    Invoke-Leech $g $x; Assert-That ($code -eq 2) "$x gave $code"; Assert-Grave 'preview' $g @()
}

'safe'; $g = New-Graveyard 'safe'
Invoke-Leech $g '--clean --apply --safe'; Assert-Grave 'safe' $g @('safe'); Assert-That ($code -eq 0) "exit code $code"
Assert-That (-not [IO.Directory]::Exists("$g\$l\Temp\$('x' * 60)")) 'the long path is still there'
Assert-That (-not [IO.Directory]::Exists("$g\$l\Temp\deep")) 'an emptied old folder is still there'
Assert-That ([IO.Directory]::Exists("$g\$l\Temp\unpacking")) 'a new folder is gone'
Assert-That ([IO.File]::ReadAllText("$run\safe\leech-C.log").Contains('Temp\deep\er\b.tmp')) 'the log misses a file'

'open files'; $g = New-Graveyard 'open'
$h1 = [IO.File]::Open("$g\$l\Temp\deep\er\b.tmp", 'Open', 'Read', 'None')
$h2 = [IO.File]::Open("$g\$l\Temp\a.tmp", 'Open', 'Read', 'ReadWrite, Delete')
Invoke-Leech $g '--clean --apply --safe'; $h1.Close(); $h2.Close()
Assert-That ([IO.File]::Exists("$g\$l\Temp\deep\er\b.tmp") -and [IO.File]::Exists("$g\$l\Temp\a.tmp")) 'an open file was deleted'
Assert-That (-not [IO.File]::Exists("$g\$l\Temp\readonly.tmp")) 'an open file stopped the rest'
Assert-That ($text -match 'partially left +2\.1 MB \(in use by a program or no rights\): Temporary files') "message: $(($text -split 'Freed')[0].Split("`n")[-9..-1] -join '|')"

'apply'; $g = New-Graveyard 'apply'
Invoke-Leech $g '--clean --apply'; $text; Assert-Grave 'apply' $g @('safe', 'regrow')
Assert-That (-not (Test-Any "$g\code\old-rust\target")) 'an emptied build folder is still there'

'all, then restore'; $g = New-Graveyard 'all'; $coffin = "$g\.leech-coffin"; $list = "$run\all\coffin-C.tsv"
Invoke-Leech $g '--clean --apply --all'; $text; Assert-Grave 'all' $g $groups
Assert-That (-not (Test-Any "$g\Windows.old") -and -not (Test-Any "$g\code\old-node\node_modules")) 'Windows.old or an emptied node_modules is still there'
Invoke-Leech $g '--purge-old'; Assert-That (@([IO.Directory]::GetFiles($coffin)).Count -eq 4) 'fresh graves were purged'
New-Grave "$g\Downloads\setup.exe" 1 0
[IO.File]::Move("$g\$me\Videos\recent.mkv", "$g\recent.mkv"); [IO.File]::Move("$g\$me\Videos\small.mkv", "$g\small.mkv"); [IO.Directory]::Delete("$g\$me\Videos")
Invoke-Leech $g '--restore'; $text; Assert-That ($code -eq 1) "exit code $code"
Assert-That ((New-Object IO.FileInfo "$g\Downloads\setup.exe").Length -eq 1024) 'restoring overwrote a newer file'
Assert-That ([IO.File]::Exists("$g\$me\Videos\holiday.mkv") -and [IO.File]::Exists("$g\Downloads\old.ZIP") -and [IO.File]::Exists("$g\$me\Downloads\other.msi")) 'a file did not come back'
[IO.File]::Delete("$g\Downloads\setup.exe"); Invoke-Leech $g '--restore'
Assert-That ($code -eq 0 -and (New-Object IO.FileInfo "$g\Downloads\setup.exe").Length -eq 2048KB) 'the second restore failed'
Assert-That (-not (Test-Any $coffin) -and -not (Test-Any $list)) 'an empty coffin was left'

'purge'; Invoke-Leech $g '--clean --apply --all'
$lines = [IO.File]::ReadAllLines($list, [Text.Encoding]::Unicode); Assert-That ($lines.Count -eq 4) "$($lines.Count) lines on the list"
# Age one grave by 31 days: its number is its date.
$id = $lines[0].Split("`t")[0]; $older = [string]([int64]$id - 31 * 864000000000)
[IO.File]::Move("$coffin\$id", "$coffin\$older"); $lines[0] = $lines[0].Replace($id, $older)
[IO.File]::WriteAllLines($list, $lines, [Text.Encoding]::Unicode)
Invoke-Leech $g '--purge-old'; Assert-That (-not (Test-Any "$coffin\$older") -and @([IO.Directory]::GetFiles($coffin)).Count -eq 3) 'purge-old took the wrong ones'
Invoke-Leech $g '--purge'; Assert-That (-not (Test-Any $coffin)) 'purge left something'
Invoke-Leech $g '--purge'; Assert-That ($text -match 'Nothing') 'an empty purge said nothing'

'ask'; $g = New-Graveyard 'ask'; Invoke-Leech $g '--clean --ask' '1'
Assert-Grave 'ask' $g @('safe', 'regrow')
# Largest first within each group.
$order = [regex]::Matches(($text -split 'You can free')[0], '(?m)^ +\d+\. +([\d.]+) MB') | ForEach-Object { [double]$_.Groups[1].Value }
$heads = [regex]::Matches($text, '(?m)^(SAFE|CAN BE|YOUR)').Count
$drops = 0; for ($i = 1; $i -lt $order.Count; $i++) { if ($order[$i] -gt $order[$i - 1]) { $drops++ } }
Assert-That ($heads -eq 3 -and $order.Count -ge 12 -and $drops -le 2) "order: $order"
# Numbers come on top of the first two groups, and take only what they name.
$g = New-Graveyard 'ask2'; Invoke-Leech $g '--clean'
$n = foreach ($x in 'Recycle Bin', 'holiday\.mkv') { [regex]::Match($text, "(?m)^ +(\d+)\. .*$x").Groups[1].Value }
Invoke-Leech $g '--clean --ask' ($n -join ' , ')
Assert-That ($n[0] -and $n[1] -and -not (Test-Any "$g\`$Recycle.Bin\S-1-5-21-1\`$R1.txt") -and -not (Test-Any "$g\$me\Videos\holiday.mkv")) "picking $n did not take them"
Assert-That (-not (Test-Any "$g\$l\Temp\a.tmp") -and -not (Test-Any "$g\$l\NVIDIA\DXCache\1.nvph")) "picking $n left the safe ones"
Assert-That ((Test-Any "$g\Windows.old\Windows\System32\x.dll") -and (Test-Any "$g\Downloads\setup.exe") -and (Test-Any "$g\code\old-node\node_modules\p\i.js")) "picking $n took more than that"
$g = New-Graveyard 'ask3'; Invoke-Leech $g '--clean --ask' ''; Assert-Grave 'ask3' $g @('safe', 'regrow')
Invoke-Leech $g '--clean --ask' 'a'; Assert-Grave 'ask3' $g $groups

"$good right, $bad wrong, $([int]$watch.Elapsed.TotalSeconds) s"
# rd takes links away without going through them. Only what this run made.
if (-not $Keep) { cmd /c "rd /s /q `"\\?\$run`"" }
if ($bad) { exit 1 }
