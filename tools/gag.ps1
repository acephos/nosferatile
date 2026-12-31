# Feeds the document readers spoiled files, several at a time, for as long as asked. They must come back from each.
param([int]$Seconds = 45, [int]$Seed = (Get-Random -Maximum 100000), [int]$Jobs = 6)
if (Get-Process VALORANT* -ErrorAction SilentlyContinue) { 'Valorant is running.'; exit 3 }
# Built the way bloodhound is, as it is bloodhound that has to survive this.
. "$(Split-Path $PSScriptRoot)\env.ps1"; Push-Location (Split-Path $PSScriptRoot); try { Set-Inlining 68; blood --no-color build taster.main -o build\taster.exe --opt s --lto full; if ($LASTEXITCODE) { exit 1 } } finally { Set-Inlining 0; Pop-Location }
$root = Split-Path $PSScriptRoot; $dir = "$root\build\gag"; $u8 = New-Object Text.UTF8Encoding $false
if (Test-Path $dir) { Remove-Item -Recurse -Force $dir }; New-Item -ItemType Directory $dir | Out-Null
Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem
& "$PSScriptRoot\vellum.ps1" -To $dir
# Without its packing: spoiled bytes then reach the reader itself, and not just the unpacker.
$text = [IO.File]::ReadAllText("$PSScriptRoot\vellum.ps1").Replace(' -Packed', '').Replace("'packed.pdf'", "'open.pdf'").Replace("'coded.pdf'", "'opencoded.pdf'").Replace("'plain.pdf'", "'plain.pdf'")
[IO.File]::WriteAllText("$dir\open.ps1", $text); & "$dir\open.ps1" -To $dir
[IO.File]::WriteAllText("$dir\a.rtf", '{\rtf1\ansi\ansicpg1252\deff0{\fonttbl{\f0\fcharset0 Arial;}{\f1\fcharset204 Other;}}{\*\generator x;}\uc1 plain caf\''e9 {\f1 \''c3\''ee} \u1075?\u-3913? \{b\} tab\tab one\par two{\pict\bin4 0102} end}', $u8)
foreach ($n in 'docx', 'xlsx', 'odt') {
    $part = @{ docx = 'word/document.xml', ('<w:p><w:r><w:t>Nee</w:t></w:r><w:t>dle &amp; caf&#233;</w:t></w:p>' * 30); xlsx = 'xl/worksheets/sheet1.xml', ('<c r="A1" t="inlineStr"><is><t>In</t><rPh sb="0"><t>x</t></rPh></is></c>' * 30); odt = 'content.xml', ('<text:p>a<text:s text:c="3"/>b<text:tab/></text:p>' * 30) }[$n]
    foreach ($level in 'Optimal', 'NoCompression') { $z = [IO.Compression.ZipFile]::Open("$dir\$level.$n", 'Create'); $s = $z.CreateEntry($part[0], $level).Open(); $b = $u8.GetBytes($part[1]); $s.Write($b, 0, $b.Length); $s.Dispose(); $z.Dispose() }
}
$files = @(Get-ChildItem $dir -File | Where-Object Extension -ne '.ps1'); $end = (Get-Date).AddSeconds($Seconds); $slice = [math]::Max(4, $Seconds * $Jobs / $files.Count)
$todo = New-Object Collections.Queue; $files | ForEach-Object { $todo.Enqueue($_) }; $live = @(); $bad = 0
while ($todo.Count -or $live.Count) {
    while ($todo.Count -and $live.Count -lt $Jobs) { $f = $todo.Dequeue(); $p = Start-Process "$root\build\taster.exe" "`"$($f.FullName)`" 100000000 $Seed" -PassThru -WindowStyle Hidden -RedirectStandardOutput "$dir\$($f.Name).log"; [void]$p.Handle; $live += [pscustomobject]@{ P = $p; F = $f; T = Get-Date; Last = ''; Moved = Get-Date } }
    Start-Sleep -Milliseconds 250
    $live = @(foreach ($l in $live) {
        $last = Get-Content "$dir\$($l.F.Name).log" -Tail 1; if ($last -ne $l.Last) { $l.Last = $last; $l.Moved = Get-Date }
        if ($l.P.HasExited) { $bad++; "BROKE: $($l.F.Name), seed $Seed, after round $last, exit $('{0:X8}' -f $l.P.ExitCode)" | Out-Host }
        elseif (((Get-Date) - $l.T).TotalSeconds -gt $slice) { $slow = ((Get-Date) - $l.Moved).TotalSeconds; $l.P.Kill(); $l.P.WaitForExit(); if ($slow -gt 12) { $bad++ }; "$(if ($slow -gt 12) { 'STUCK' } else { 'fine' }): $($l.F.Name), $last rounds" | Out-Host }
        else { $l } })
}
"seed $Seed, $bad bad"
if (-not $bad) { Remove-Item -Recurse -Force $dir } else { exit 1 }
