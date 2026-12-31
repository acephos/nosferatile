# Makes the test pictures for bloodmoon in build\pictures: every format this PC can write, all eight EXIF
# orientations, transparency, an animation, a large photo, a broken file and an odd name.
Add-Type -AssemblyName System.Drawing
$out = "$(Split-Path $PSScriptRoot)\build\pictures"
New-Item -ItemType Directory -Force $out | Out-Null
$jpeg = [Drawing.Imaging.ImageCodecInfo]::GetImageEncoders() | Where-Object MimeType -eq 'image/jpeg'
$quality = New-Object Drawing.Imaging.EncoderParameters 1
$quality.Param[0] = New-Object Drawing.Imaging.EncoderParameter ([Drawing.Imaging.Encoder]::Quality), 90L
# An F in a frame with a different colour on every side, so that any wrong turn or mirroring shows.
function New-Picture($w, $h, $text) {
    $b = New-Object Drawing.Bitmap $w, $h, ([Drawing.Imaging.PixelFormat]::Format24bppRgb)
    $g = [Drawing.Graphics]::FromImage($b); $u = [math]::Min($w, $h) / 20
    $r = New-Object Drawing.Rectangle 0, 0, $w, $h
    $g.FillRectangle((New-Object Drawing.Drawing2D.LinearGradientBrush $r, ([Drawing.Color]::FromArgb(40, 60, 90)), ([Drawing.Color]::FromArgb(230, 190, 150)), 30), $r)
    $g.FillRectangle([Drawing.Brushes]::Red, 0, 0, $w, $u); $g.FillRectangle([Drawing.Brushes]::Lime, $w - $u, 0, $u, $h)
    $g.FillRectangle([Drawing.Brushes]::Blue, 0, $h - $u, $w, $u); $g.FillRectangle([Drawing.Brushes]::Yellow, 0, 0, $u, $h)
    $g.DrawString("F $text", (New-Object Drawing.Font 'Segoe UI', ($u * 5), ([Drawing.GraphicsUnit]::Pixel)), [Drawing.Brushes]::White, ($u * 2), ($u * 3))
    $g.Dispose(); $b
}
$p = New-Picture 900 600 'png'; $p.Save("$out\02 plain.png", [Drawing.Imaging.ImageFormat]::Png); $p.Save("$out\03 plain.bmp", [Drawing.Imaging.ImageFormat]::Bmp)
$p.Save("$out\04 plain.tif", [Drawing.Imaging.ImageFormat]::Tiff); $p.Save("$out\05 plain.gif", [Drawing.Imaging.ImageFormat]::Gif); $p.Dispose()
$a = New-Object Drawing.Bitmap 600, 400, ([Drawing.Imaging.PixelFormat]::Format32bppArgb); $g = [Drawing.Graphics]::FromImage($a); $g.SmoothingMode = 'AntiAlias'
$g.FillEllipse((New-Object Drawing.SolidBrush ([Drawing.Color]::FromArgb(128, 255, 0, 0))), 50, 50, 300, 300); $g.FillEllipse([Drawing.Brushes]::Lime, 300, 100, 200, 200); $g.Dispose(); $a.Save("$out\06 clear.png"); $a.Dispose()
$s = New-Picture 40 30 'x'; $s.Save("$out\07 tiny.png"); $s.Dispose()
# A photo of 24 megapixels with noise in it, so that it takes as long to decode as a real one.
$l = New-Picture 6000 4000 'large'; $d = $l.LockBits((New-Object Drawing.Rectangle 0, 0, 6000, 4000), 'ReadWrite', 'Format24bppRgb')
$px = New-Object byte[] ($d.Stride * 4000); [Runtime.InteropServices.Marshal]::Copy($d.Scan0, $px, 0, $px.Length)
Add-Type -TypeDefinition 'public static class Grain { public static void Add(byte[] p) { uint s = 1; for (int i = 0; i < p.Length; i++) { s = s * 1664525 + 1013904223; int v = p[i] + (int)(s >> 28) - 8; p[i] = (byte)(v < 0 ? 0 : v > 255 ? 255 : v); } } }'
[Grain]::Add($px); [Runtime.InteropServices.Marshal]::Copy($px, 0, $d.Scan0, $px.Length); $l.UnlockBits($d); $l.Save("$out\01 large.jpg", $jpeg, $quality); $l.Dispose()
# The orientation tag, put into a real file by hand: an APP1 segment right after the start marker.
for ($o = 1; $o -le 8; $o++) {
    # What the camera stores so that the viewer, having applied the tag, shows a picture of 900 x 600 upright.
    $b = New-Picture 900 600 "turn $o"
    $b.RotateFlip(@('', 'RotateNoneFlipNone', 'RotateNoneFlipX', 'Rotate180FlipNone', 'RotateNoneFlipY', 'Rotate90FlipX', 'Rotate270FlipNone', 'Rotate270FlipX', 'Rotate90FlipNone')[$o])
    $m = New-Object IO.MemoryStream; $b.Save($m, $jpeg, $quality); $j = $m.ToArray(); $b.Dispose()
    [byte[]]$exif = 0xFF, 0xE1, 0, 34, 0x45, 0x78, 0x69, 0x66, 0, 0, 0x4D, 0x4D, 0, 42, 0, 0, 0, 8, 0, 1, 1, 0x12, 0, 3, 0, 0, 0, 1, 0, $o, 0, 0, 0, 0, 0, 0
    [IO.File]::WriteAllBytes("$out\1$o turn.jpg", [byte[]]($j[0..1] + $exif + $j[2..($j.Length - 1)]))
}
# An animation: three frames, the second and third only a part of the picture, with different waits.
function Get-Gif($w, $h, $colour) { $b = New-Object Drawing.Bitmap $w, $h; $g = [Drawing.Graphics]::FromImage($b); $g.Clear($colour); $g.Dispose(); $m = New-Object IO.MemoryStream; $b.Save($m, [Drawing.Imaging.ImageFormat]::Gif); $m.ToArray() }
$frames = @(@(200, 150, 0, 0, 'Navy', 50, 1), @(60, 60, 20, 20, 'Orange', 30, 2), @(60, 60, 120, 70, 'Lime', 80, 1))
$gif = New-Object IO.MemoryStream; [byte[]]$head = 0x47, 0x49, 0x46, 0x38, 0x39, 0x61, 200, 0, 150, 0, 0x70, 0, 0; $gif.Write($head, 0, 13)
[byte[]]$loop = @(0x21, 0xFF, 11) + [Text.Encoding]::ASCII.GetBytes('NETSCAPE2.0') + @(3, 1, 0, 0, 0); $gif.Write($loop, 0, $loop.Length)
foreach ($f in $frames) {
    $j = Get-Gif $f[0] $f[1] ([Drawing.Color]::FromName($f[4])); $table = 3 * [math]::Pow(2, ($j[10] -band 7) + 1); $at = 13 + $table
    while ($j[$at] -eq 0x21) { $at += 2; while ($j[$at]) { $at += $j[$at] + 1 }; $at++ }
    [byte[]]$part = @(0x21, 0xF9, 4, ($f[6] * 4), $f[5], 0, 0, 0, 0x2C, $f[2], 0, $f[3], 0, $f[0], 0, $f[1], 0, (0x80 -bor ($j[10] -band 7))) + $j[13..(12 + $table)] + $j[($at + 10)..($j.Length - 2)]
    $gif.Write($part, 0, $part.Length)
}
$gif.WriteByte(0x3B); [IO.File]::WriteAllBytes("$out\21 moving.gif", $gif.ToArray())
[IO.File]::WriteAllText("$out\22 broken.jpg", 'This is not a picture.'); [IO.File]::WriteAllText("$out\not a picture.txt", 'x')
Copy-Item "$out\07 tiny.png" "$out\23 $([char]0x5B57)$([char]0x00E9) long name.png"
Get-ChildItem $out | ForEach-Object { "$($_.Name)  $($_.Length)" }
