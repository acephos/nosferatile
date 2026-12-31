# Checks bloodhound's search inside files: a folder with every kind of file, made for this, and the same questions put
# to the original. Both keep what they learn in folders of their own, so nothing of the user's changes.
param([string]$Exe = "$(Split-Path $PSScriptRoot)\build\bloodhound.exe", [string]$Old = "$(Split-Path $PSScriptRoot)\baseline\rs.exe", [string[]]$Also = @())
if (Get-Process VALORANT* -ErrorAction SilentlyContinue) { 'Valorant is running.'; exit 3 }
$ErrorActionPreference = 'Stop'
[Console]::OutputEncoding = [Text.Encoding]::UTF8
Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem
$script:right = 0; $script:wrong = 0
function Assert-That($what, $ok) { if ($ok) { $script:right++ } else { $script:wrong++; "WRONG: $what" } }
$root = Split-Path $PSScriptRoot
$dir = "$root\build\feast"; $mine = "$root\build\feast-mine"; $theirs = "$root\build\feast-theirs"
foreach ($d in $dir, $mine, $theirs) { if (Test-Path $d) { Remove-Item -Recurse -Force $d }; New-Item -ItemType Directory $d | Out-Null }
$real = $env:LOCALAPPDATA; $roam = $env:APPDATA
function Ask([string]$exe, [string]$home1, [string]$q) { $env:LOCALAPPDATA = $home1; try { , @(& $exe $q 2>$null | Where-Object { $_ }) } finally { $env:LOCALAPPDATA = $real } }
function New-Zip([string]$path, $parts, $level = 'Optimal') {
    $z = [IO.Compression.ZipFile]::Open($path, 'Create')
    foreach ($p in $parts.GetEnumerator()) { $s = $z.CreateEntry($p.Key, $level).Open(); $b = [Text.Encoding]::UTF8.GetBytes($p.Value); $s.Write($b, 0, $b.Length); $s.Dispose() }
    $z.Dispose()
}
$u8 = New-Object Text.UTF8Encoding $false
$god = -join [char[]](0x413, 0x43E, 0x434, 0x43E, 0x432, 0x43E, 0x439); $e = [string][char]0xE9; $BIGE = [string][char]0xC9
[IO.File]::WriteAllText("$dir\plain.txt", "one Needle in a haystack`r`nCAF$BIGE $god", $u8)
[IO.File]::WriteAllText("$dir\wide.txt", "one Needle in a haystack`r`nCAF$BIGE $god", [Text.Encoding]::Unicode)
[IO.File]::WriteAllText("$dir\big-end.txt", "one Needle in a haystack`r`nCAF$BIGE $god", [Text.Encoding]::BigEndianUnicode)
[IO.File]::WriteAllText("$dir\old.txt", "one Needle, caf$e", [Text.Encoding]::GetEncoding(1252))
[IO.File]::WriteAllText("$dir\russian.txt", "$god", [Text.Encoding]::GetEncoding(1251))
[IO.File]::WriteAllBytes("$dir\binary.txt", [byte[]](@(77, 90, 0) + $u8.GetBytes('one Needle')))
[IO.File]::WriteAllText("$dir\short.txt", 'ab', $u8); [IO.File]::WriteAllText("$dir\empty.txt", '', $u8)
[IO.File]::WriteAllText("$dir\other.xyz", 'one Needle', $u8)
$rnd = New-Object Random 7; $sb = New-Object Text.StringBuilder; 1..200000 | ForEach-Object { [void]$sb.Append([char](97 + $rnd.Next(26))); if ($_ % 9 -eq 0) { [void]$sb.Append(' ') } }
[IO.File]::WriteAllText("$dir\long.log", $sb.ToString() + ' lastwords', $u8)
[IO.File]::WriteAllText("$dir\fake.rtf", "Needle`n", $u8); [IO.File]::WriteAllText("$dir\real.rtf", '{\rtf1\ansi one \b Nee\b0 dle in rtf\par}', $u8)
$fs = [IO.File]::Create("$dir\huge.log"); $fs.Write($u8.GetBytes('one Needle'), 0, 10); $fs.SetLength(17MB); $fs.Dispose()
New-Zip "$dir\a.docx" ([ordered]@{ 'word/document.xml' = "<w:p><w:r><w:t>Nee</w:t></w:r><w:r><w:t>dle &amp; caf&#233; &#x1F600; $god</w:t></w:r></w:p><w:p><w:t>next</w:t></w:p>"; 'word/styles.xml' = '<x>stylish</x>' })
New-Zip "$dir\stored.docm" ([ordered]@{ 'word/document.xml' = '<w:p><w:t>Needle stored</w:t></w:p>' }) 'NoCompression'
New-Zip "$dir\a.pptx" ([ordered]@{ 'ppt/slides/slide1.xml' = '<a:p><a:t>Needle</a:t></a:p>'; 'ppt/slides/slide12.xml' = '<a:p><a:t>twelve</a:t></a:p>' })
New-Zip "$dir\a.xlsx" ([ordered]@{ 'xl/worksheets/sheet1.xml' = '<worksheet><c r="A1" t="inlineStr"><is><t>InCell</t></is></c><c r="B1" t="inlineStr"><is><r><t>Rich</t></r><r><t>&amp;Text</t></r><rPh sb="0" eb="1"><t>phonetic</t></rPh></is></c><c t="s"><v>12345</v></c><c><f>FORMULAONLY()</f></c></worksheet>'; 'xl/sharedStrings.xml' = '<sst><si><t>Shared Needle</t></si><si><t>second</t></si></sst>' })
New-Zip "$dir\a.odt" ([ordered]@{ 'content.xml' = '<office:text><text:p>Nee<text:span>dle</text:span> two<text:s text:c="3"/>three</text:p><text:p>tab<text:tab/>stop</text:p></office:text>' })
New-Zip "$dir\long.docx" ([ordered]@{ 'word/document.xml' = "<w:p><w:t>$($sb.ToString()) deepdown</w:t></w:p>" })
[IO.File]::WriteAllText("$dir\broken.docx", "PK$([char]3)$([char]4) nothing", $u8)
foreach ($d in '.git', 'node_modules', 'sub folder') { New-Item -ItemType Directory "$dir\$d" | Out-Null; [IO.File]::WriteAllText("$dir\$d\in.txt", 'one Needle', $u8) }
# A PDF by hand: one page, one line.
$objects = '<</Type/Catalog/Pages 2 0 R>>', '<</Type/Pages/Kids[3 0 R]/Count 1>>', '<</Type/Page/Parent 2 0 R/MediaBox[0 0 300 100]/Contents 4 0 R/Resources<</Font<</F1 5 0 R>>>>>>', "<</Length 47>>stream`nBT /F1 18 Tf 10 50 Td (Needle in a pdf) Tj ET  `nendstream", '<</Type/Font/Subtype/Type1/BaseFont/Helvetica>>'
$p = "%PDF-1.4`n"; $at = @(); for ($i = 0; $i -lt 5; $i++) { $at += $p.Length; $p += "$($i + 1) 0 obj$($objects[$i])endobj`n" }
$x = $p.Length; $p += "xref`n0 6`n0000000000 65535 f `n" + (($at | ForEach-Object { '{0:0000000000} 00000 n ' -f $_ }) -join "`n") + "`ntrailer<</Size 6/Root 1 0 R>>`nstartxref`n$x`n%%EOF"
& "$PSScriptRoot\vellum.ps1" -To "$dir\sub folder"
[IO.File]::WriteAllText("$dir\sub folder\hard.rtf", '{\rtf1\ansi\ansicpg1252\deff0{\fonttbl{\f0\fcharset0 Arial;}{\f1\fcharset204 Hiddenfont;}}{\*\generator Hiddengen;}{\info{\title Hiddentitle}}\uc1 plainrtf caf\''e9 {\f1 \''c3\''ee\''e4} \u1075?\u1086?\u1076? \{brace\} tab\tab bed one\par two{\pict\wmetafile8 0102hiddenpict} endrtf}', $u8)
[IO.File]::WriteAllText("$dir\a.pdf", $p, [Text.Encoding]::ASCII); [IO.File]::WriteAllText("$dir\broken.pdf", "%PDF-1.4`nNeedle", $u8)
# Newest first; two of the same moment go by name.
$t = (Get-Date).AddDays(-30); Get-ChildItem $dir -File | Sort-Object Name | ForEach-Object { $t = $t.AddMinutes(7); $_.LastWriteTime = $t }
(Get-Item "$dir\old.txt").LastWriteTime = (Get-Item "$dir\wide.txt").LastWriteTime
Start-Sleep -Milliseconds 700

# A service of our own, unless one runs; without it every question reads the whole drive, which is checked once below.
$den = $null; $letter = $dir.Substring(0, 1)
if (-not (Test-Path "\\.\pipe\bloodhound-$letter")) { $den = Start-Process $Exe "-d $letter --serve" -PassThru -WindowStyle Hidden; Start-Sleep 2; if ($den.HasExited) { throw 'the service ended' } }
try {
$questions = @('needle', 'NEEDLE', 'one needle in', "caf$e", "CAF$BIGE", $god, $god.ToUpper(), 'dle & caf', '&#233;', 'next', 'stylish', 'needle stored', 'twelve', 'incell', 'rich&text', 'phonetic', '12345', 'formulaonly', 'shared needle', 'second', 'two   three', 'tab stop', 'deepdown', 'lastwords', 'ab', 'a', 'zzqqxxyy', 'pdf', 'in rtf', 'needle *.txt', 'needle *.txt *.docx', 'needle *.xyz')
$filtered = '(\.pdf|real\.rtf|hard\.rtf)$'
foreach ($round in 1..2) { foreach ($q in $questions) {
    $a = Ask $Exe $mine "text:$q $dir"; $b = Ask $Old $theirs "text:$q $dir"
    # What the original finds as well, in the same order, except what it is known to do differently.
    # This Windows may lack the filters the original needs for these two.
    $a = @($a | Where-Object { $_ -notmatch $filtered }); $b = @($b | Where-Object { $_ -notmatch $filtered })
    Assert-That "round $round '$q': $(($a | Split-Path -Leaf) -join ',') | original: $(($b | Split-Path -Leaf) -join ',')" (($a -join '|') -ceq ($b -join '|'))
} }
$n = Ask $Exe $mine "text:needle $dir"; "needle is in: $(($n | Split-Path -Leaf) -join ', ')"
Assert-That 'the pdf is read' ($n -contains "$dir\a.pdf"); Assert-That 'the rtf is read' ($n -contains "$dir\real.rtf")
Assert-That 'too large, binary, wrong ending, .git' (-not ($n -match 'huge|binary|xyz|\\\.git|node_modules')); Assert-That 'folders below' ($n -contains "$dir\sub folder\in.txt")
Assert-That 'a folder with a space' ((Ask $Exe $mine "text:needle $dir\sub folder\") -join '|' -eq "$dir\sub folder\in.txt")
Assert-That 'no such folder' ((Ask $Exe $mine "text:needle $dir\nowhere").Count -eq 0)

# Text that only our own readers get at, each in one file, and what must not be taken for text.
$sub = "$dir\sub folder"; $cyr = -join [char[]](0x433, 0x43E, 0x434)
foreach ($t in @('first line second', 'plain.pdf'), @('kerned words apart', 'plain.pdf'), @("octal caf$e", 'plain.pdf'), @('nested (brackets) here', 'plain.pdf'), @('hexed', 'plain.pdf'), @('hyphenated', 'plain.pdf'), @('after picture', 'plain.pdf'),
    @("two byte $cyr", 'coded.pdf'), @('office final', 'coded.pdf'), @('ranged', 'coded.pdf'), @('packed in objects', 'packed.pdf'), @('inside a form', 'packed.pdf'), @('many contents joined', 'packed.pdf'), @("r${e}sum$e named", 'packed.pdf'),
    @("plainrtf caf$e $cyr $cyr {brace} tab", 'hard.rtf'), @('endrtf', 'hard.rtf')) {
    $a = Ask $Exe $mine "text:$($t[0]) $sub"; Assert-That "'$($t[0])' is in: $(($a | Split-Path -Leaf) -join ',')" (($a -join '|') -eq "$sub\$($t[1])")
}
foreach ($t in 'hiddenfont', 'hiddentitle', 'hiddengen', 'hiddenpict', 'notdrawn', 'inlinejunk') { Assert-That "'$t' stays out" ((Ask $Exe $mine "text:$t $sub").Count -eq 0) }

# What was learned must never hide a file that changed, even with the same size and time.
$f = "$dir\plain.txt"; $when = (Get-Item $f).LastWriteTime
Assert-That 'before' ((Ask $Exe $mine "text:orange $dir").Count -eq 0)
[IO.File]::WriteAllText($f, 'orange'); Assert-That 'changed' ((Ask $Exe $mine "text:orange $dir") -join '|' -eq $f)
[IO.File]::WriteAllText($f, 'banana'); (Get-Item $f).LastWriteTime = $when; Assert-That 'changed, time put back' ((Ask $Exe $mine "text:banana $dir") -join '|' -eq $f)
[IO.File]::WriteAllText("$dir\next.txt", 'cherry'); (Get-Item "$dir\next.txt").LastWriteTime = $when; Start-Sleep -Milliseconds 100; [void](Ask $Exe $mine "text:x $dir")
Remove-Item $f; Rename-Item "$dir\next.txt" 'plain.txt'; Assert-That 'replaced' ((Ask $Exe $mine "text:cherry $dir") -join '|' -eq $f)
$s = New-Object IO.FileStream $f, 'Open', 'Write', 'ReadWrite'; $w = $u8.GetBytes('melons'); $s.Write($w, 0, 6); $s.Flush()
Assert-That 'while it is still open' ((Ask $Exe $mine "text:melons $dir") -join '|' -eq $f); $s.Dispose()
$s = New-Object IO.FileStream "$dir\old.txt", 'Open', 'ReadWrite', 'None'; Assert-That 'locked files are passed over' (-not ((Ask $Exe $mine "text:needle, $dir") -match 'old')); $s.Dispose()

# What was learned survives damage: cut short, or full of rubbish.
$book = Get-ChildItem "$mine\Nosferatile" -Filter ichor-* | Select-Object -First 1; Assert-That 'one book' (@(Get-ChildItem "$mine\Nosferatile").Count -eq 1)
$want = (Ask $Exe $mine "text:needle $dir") -join '|'; $bytes = [IO.File]::ReadAllBytes($book.FullName)
foreach ($cut in 0, 7, 40, 100, [int]($bytes.Length / 2), ($bytes.Length - 1)) { $part = New-Object byte[] $cut; [Array]::Copy($bytes, $part, $cut); [IO.File]::WriteAllBytes($book.FullName, $part); Assert-That "book cut to $cut" ((Ask $Exe $mine "text:needle $dir") -join '|' -eq $want) }
$bad = [byte[]]$bytes.Clone(); for ($i = 8; $i -lt 32; $i++) { $bad[$i] = 255 }; [IO.File]::WriteAllBytes($book.FullName, $bad); Assert-That 'rubbish in the book' ((Ask $Exe $mine "text:needle $dir") -join '|' -eq $want)

# Holes in the middle, as a crash would leave them, and single wrong bytes: no file may be missed, and none twice.
$rnd = New-Object Random 11
foreach ($round in 1..12) { $bad = [byte[]]$bytes.Clone(); if ($round % 2) { $a = $rnd.Next(32, $bad.Length - 5000); [Array]::Clear($bad, $a, 4096) } else { 1..400 | ForEach-Object { $bad[$rnd.Next(32, $bad.Length)] = $rnd.Next(256) } }
    [IO.File]::WriteAllBytes($book.FullName, $bad); Assert-That "a hole in the book, round $round" ((Ask $Exe $mine "text:needle $dir") -join '|' -eq $want); Assert-That "after it, round $round" ((Ask $Exe $mine "text:needle $dir") -join '|' -eq $want) }

# More than a page: the newest hundred, in order.
New-Item -ItemType Directory "$dir\many" | Out-Null; 1..130 | ForEach-Object { $g = "$dir\many\{0:000}.txt" -f $_; [IO.File]::WriteAllText($g, "plenty $_"); (Get-Item $g).LastWriteTime = (Get-Date).AddMinutes(-$_) }
$a = Ask $Exe $mine "text:plenty $dir"; Assert-That "a hundred: $($a.Count)" ($a.Count -eq 100 -and $a[0] -like '*\001.txt' -and $a[99] -like '*\100.txt')

# The user's own list of what to leave out, here one made up.
$env:APPDATA = $mine; New-Item -ItemType Directory "$mine\WinRust" | Out-Null
try { foreach ($rule in @('sub folder', 1), @("$dir\sub folder", 1), @("$($dir.ToUpper())/SUB FOLDER", 1), @('feast\sub folder', 1), @('sub folder\in.txt', 1), @('# sub folder', 0), @('folder', 0), @('sub folder\other', 0), @('C:', 0), @('D:\sub folder', 0), @('D:', 2)) {
    [IO.File]::WriteAllText("$mine\WinRust\search-exclude.txt", "# made up`r`n`r`n$($rule[0])`r`n", (New-Object Text.UTF8Encoding $true))
    $a = @((Ask $Exe $mine "text:needle $dir") | Where-Object { $_ -notmatch $filtered }); $b = @((Ask $Old $theirs "text:needle $dir") | Where-Object { $_ -notmatch $filtered }); Assert-That "rule '$($rule[0])' inside files: $($a.Count) against $($b.Count)" (($a -join '|') -eq ($b -join '|') -and (($a -contains "$dir\sub folder\in.txt") -eq ($rule[1] -eq 0)))
    $a = @(& $Exe -d D in.txt); $b = @(& $Old -d D in.txt); Assert-That "rule '$($rule[0])' by name: $($a.Count) against $($b.Count)" (@(Compare-Object @($a + 'x') @($b + 'x')).Count -eq 0)
} } finally { $env:APPDATA = $roam }

foreach ($q in $Also) { $a = Ask $Exe $mine $q; $b = Ask $Old $theirs $q; Assert-That "'$q': $($a.Count) against $($b.Count) $((Compare-Object @($a + 'x') @($b + 'x') | Select-Object -First 6 | ForEach-Object { "$($_.SideIndicator)$($_.InputObject)" }) -join ' ; ')" (($a -join '|') -eq ($b -join '|')) }
$with = (Ask $Exe $mine "text:needle $dir") -join '|'
} finally { if ($den) { if ($den.HasExited) { Assert-That 'the service lived' $false } else { $den.Kill(); $den.WaitForExit() } } }
if ($den) { Assert-That 'the same without a service' ((Ask $Exe $mine "text:needle $dir") -join '|' -eq $with) }
foreach ($d in $dir, $mine, $theirs) { Remove-Item -Recurse -Force $d }
"$script:right right, $script:wrong wrong"
if ($script:wrong) { exit 1 }
