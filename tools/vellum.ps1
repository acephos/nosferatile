# Writes PDF files that use what real ones use: kerning, escapes, tables of letters, packed objects, forms.
param([Parameter(Mandatory)][string]$To)
$latin = [Text.Encoding]::GetEncoding(28591)
function Pack([string]$s) {
    $m = New-Object IO.MemoryStream; $m.WriteByte(0x78); $m.WriteByte(0x9C)
    $z = New-Object IO.Compression.DeflateStream $m, ([IO.Compression.CompressionMode]::Compress), $true
    $b = $latin.GetBytes($s); $z.Write($b, 0, $b.Length); $z.Dispose(); $m.Write([byte[]](1, 2, 3, 4), 0, 4); $latin.GetString($m.ToArray())
}
function Stream([string]$dict, [string]$s, [switch]$Packed) { if ($Packed) { $s = Pack $s; $dict += '/Filter/FlateDecode' }; "<<$dict/Length $($s.Length)>>stream`r`n$s`r`nendstream" }
function Save([string]$name, $objects) {
    $p = "%PDF-1.5`n"; foreach ($o in $objects.GetEnumerator()) { $p += "$($o.Key) 0 obj`n$($o.Value)`nendobj`n" }
    [IO.File]::WriteAllBytes("$To\$name", $latin.GetBytes($p + "trailer<</Root 1 0 R>>`n%%EOF"))
}
$top = [ordered]@{ '1' = '<</Type/Catalog/Pages 2 0 R>>'; '2' = '<</Type/Pages/Kids[3 0 R]/Count 1/Resources<</Font<</F1 5 0 R>>>>>>' }
$drawn = @'
BT /F1 12 Tf 1 0 0 1 10 90 Tm (First line)Tj 0 -14 Td (second) Tj T* [(Ker)20(ned)-300(wor)-20(ds)-278( apart)]TJ
T* (octal caf\351) Tj T* (nested (brackets) \
here) ' T* <686578 6564> Tj T* (hyphen-) Tj 0 -14 Td (ated) Tj ET
q BI /W 1 /H 1 /BPC 8 ID (inlinejunk) Tj EI Q % (notdrawn) Tj
BT (after picture) Tj ET
'@
Save 'plain.pdf' ($top + [ordered]@{ '3' = '<< /Type /Page /Parent 2 0 R /Contents 4 0 R >> % notdrawn'; '4' = Stream '' $drawn; '5' = '<</Type/Font/Subtype/Type1/BaseFont/Helvetica/Encoding/WinAnsiEncoding>>' })
$map = @'
/CIDInit /ProcSet findresource begin begincmap 1 begincodespacerange <0000> <FFFF> endcodespacerange
3 beginbfchar <0001> <0433> <0002> <043E> <0003> <0434> endbfchar 1 beginbfchar <0004> <006600660069> endbfchar
2 beginbfrange <0010> <0029> <0061> <0030> <0031> [<0020> <FB01>] endbfrange endcmap
'@
function Code([string]$s) { '<' + (-join ($s.ToCharArray() | ForEach-Object { $k = ' 12345'.IndexOf($_); if ($k -ge 0) { ('0030', '0001', '0002', '0003', '0004', '0031')[$k] } else { '{0:X4}' -f ([int]$_ - 97 + 16) } })) + '>' }
Save 'coded.pdf' ($top + [ordered]@{ '3' = '<</Type/Page/Parent 2 0 R/Contents 4 0 R>>'; '4' = Stream '' "BT /F1 9 Tf $(Code 'two byte 123') Tj 0 -9 Td $(Code 'o4ce 5nal') Tj 0 -9 Td $(Code 'ranged') Tj ET" -Packed
    '5' = '<</Type/Font/Subtype/Type0/BaseFont/X/Encoding/Identity-H/ToUnicode 6 0 R>>'; '6' = Stream '' $map -Packed })
$inner = '<</Type/Pages/Kids[3 0 R]/Count 1>>', '<</Type/Page/Parent 2 0 R/Contents[4 0 R 8 0 R]/Resources<</Font<</F1 5 0 R/F2 9 0 R>>/XObject<</X1 7 0 R>>>>>>', '<</Type/Font/Subtype/Type1/BaseFont/Helvetica>>', '<</Type/Font/Subtype/Type1/Encoding<</Differences[1/r/eacute/s/u 5/m]>>>>'
$list = ''; $body = ''; $k = 0; foreach ($n in 2, 3, 5, 9) { $list += "$n $($body.Length) "; $body += $inner[$k++] + ' ' }
Save 'packed.pdf' ([ordered]@{ '1' = '<</Type/Catalog/Pages 2 0 R>>'; '6' = Stream "/Type/ObjStm/N 4/First $($list.Length)" ($list + $body) -Packed
    '4' = Stream '' 'BT /F1 9 Tf (packed in objects) Tj ET /X1 Do BT /F1 9 Tf 0 -9 Td (many contents) Tj' -Packed
    '8' = Stream '' '0 -9 Td (joined) Tj T* /F2 9 Tf <0102030405 02> Tj /F1 9 Tf ( named) Tj ET' -Packed
    '7' = Stream '/Type/XObject/Subtype/Form/BBox[0 0 9 9]' 'BT /F1 9 Tf 0 -9 Td (inside a form) Tj ET' -Packed })
