# Packs apps\<name>\litany.txt into a finished program, and checks it against the code: every text the program
# tells must be there in all fourteen languages with the same {0}, {1} and so on, and nothing else may be.
# -Check only checks. In litany.txt an English text starts its line, and each translation follows on a line of
# its own after two spaces and its code. \n and \t mean what they do in the code.
param([Parameter(Mandatory)][string]$App, [string]$Exe, [switch]$Check)
$codes = 'ru', 'ja', 'pt', 'zh', 'cs', 'es', 'de', 'fr', 'tr', 'tw', 'ko', 'uk', 'ar', 'pl'
$root = Split-Path $PSScriptRoot
if (-not ('Nosferatile.Litany' -as [type])) {
    Add-Type -TypeDefinition @'
using System; using System.ComponentModel; using System.Runtime.InteropServices; using System.Text;
namespace Nosferatile {
public static class Litany {
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)] static extern IntPtr BeginUpdateResourceW(string file, bool wipe);
    [DllImport("kernel32.dll", SetLastError = true)] static extern bool UpdateResourceW(IntPtr h, IntPtr kind, IntPtr id, ushort lang, byte[] data, int len);
    [DllImport("kernel32.dll", SetLastError = true)] static extern bool EndUpdateResourceW(IntPtr h, bool discard);
    [DllImport("ntdll.dll")] static extern int RtlGetCompressionWorkSpaceSize(ushort how, out uint whole, out uint part);
    [DllImport("ntdll.dll")] static extern int RtlCompressBuffer(ushort how, byte[] from, int fromLen, byte[] into, int intoLen, uint chunk, out int got, byte[] room);
    public static uint Mark(string s) { uint h = 0x811C9DC5; foreach (byte b in Encoding.UTF8.GetBytes(s)) h = unchecked((h ^ b) * 0x01000193); return h; }
    public static byte[] Pack(byte[] raw, int count) {
        uint whole, part; RtlGetCompressionWorkSpaceSize(0x104, out whole, out part);
        var into = new byte[raw.Length * 2 + 4096]; int got;
        int bad = RtlCompressBuffer(0x104, raw, raw.Length, into, into.Length, 4096, out got, new byte[whole]);
        if (bad != 0) throw new Win32Exception("RtlCompressBuffer: 0x" + bad.ToString("X"));
        var all = new byte[got + 8];
        BitConverter.GetBytes(raw.Length).CopyTo(all, 0); BitConverter.GetBytes(count).CopyTo(all, 4);
        Array.Copy(into, 0, all, 8, got); return all;
    }
    public static void Stamp(string exe, byte[] data) {
        IntPtr h = BeginUpdateResourceW(exe, false); if (h == IntPtr.Zero) throw new Win32Exception();
        bool ok = UpdateResourceW(h, (IntPtr)10, (IntPtr)1, 1033, data, data.Length);
        if (!EndUpdateResourceW(h, !ok) || !ok) throw new Win32Exception();
    }
} }
'@
}
$bad = @(); $now = $null; $texts = New-Object Collections.Specialized.OrderedDictionary ([StringComparer]::Ordinal)
foreach ($line in [IO.File]::ReadAllLines("$root\apps\$App\litany.txt")) {
    if (-not $line -or $line[0] -eq '#') { continue }
    if ($line -cmatch '^  ([a-z]{2}) (.+)$') { if ($texts[$now].Contains($Matches[1])) { $bad += "twice in $($Matches[1]): $now" } else { $texts[$now][$Matches[1]] = $Matches[2] } }
    elseif ($line[0] -eq ' ') { $bad += "what is this: $line" }
    elseif ($texts.Contains($line)) { $bad += "twice: $line" } else { $now = $line; $texts[$now] = @{} }
}
# What the code tells: literals handed to tell, chant and sing, and to functions marked with "// Tells: name".
$told = New-Object 'Collections.Generic.HashSet[string]'
$code = (Get-ChildItem "$root\apps\$App", "$root\lib\visage" -Filter *.blood | Where-Object Name -notlike '*_tests.blood' | ForEach-Object { [IO.File]::ReadAllText($_.FullName) }) -join "`n"
$text = '"((?:[^"\\]|\\.)*)"'
foreach ($m in [regex]::Matches($code, "\.(?:tell|chant|sing)\((?:mut )?[\w.]+, $text")) { [void]$told.Add($m.Groups[1].Value) }
foreach ($mark in [regex]::Matches($code, '// Tells: (\S+) (\d+)')) {
    # Which of the literals in such a call are told, counted from 0.
    foreach ($call in [regex]::Matches($code, "(?<!fn [\w.]*)\b$([regex]::Escape($mark.Groups[1].Value))\((?:[^""()]|\((?:[^""()]|\([^""()]*\))*\)|$text)*\)")) {
        $all = @([regex]::Matches($call.Value, $text)); if ($all.Count -gt [int]$mark.Groups[2].Value) { [void]$told.Add($all[[int]$mark.Groups[2].Value].Groups[1].Value) }
    }
}
# Lists of names and texts by turns, set apart by |.
foreach ($m in [regex]::Matches($code, "// Tells every second of these\.\s+(?:priv |pub )?const \w+: str = $text")) { $parts = $m.Groups[1].Value.Split('|'); for ($i = 1; $i -lt $parts.Length; $i += 2) { [void]$told.Add($parts[$i]) } }
[void]$told.Remove('')
foreach ($m in [regex]::Matches($code, '// Tells "([^"]+)"')) { [void]$told.Add($m.Groups[1].Value) }
if (Test-Path "$root\apps\$App\litany.txt") {
    $told | Where-Object { -not $texts.Contains($_) } | ForEach-Object { $bad += "not in litany.txt: $_" }
    $texts.Keys | Where-Object { -not $told.Contains($_) } | ForEach-Object { $bad += "nobody tells: $_" }
}
$holes = { param($s) (([regex]::Matches($s, '\{\d\}|\\[nt]') | ForEach-Object Value | Sort-Object) -join '') }
foreach ($k in $texts.Keys) {
    foreach ($c in $codes) { if (-not $texts[$k].Contains($c)) { $bad += "no ${c}: $k" } elseif ((& $holes $k) -ne (& $holes $texts[$k][$c])) { $bad += "other holes in ${c}: $k" } elseif ($texts[$k][$c] -match '[\ud800-\udfff]') { $bad += "a letter rune() can't write in ${c}: $k" } }
}
$plain = { param($s) [regex]::Replace($s, '\\(.)', { param($m) switch -CaseSensitive ($m.Groups[1].Value) { 'n' { "`n" } 't' { "`t" } default { $_ } } }) }
$marks = @($texts.Keys | ForEach-Object { [Nosferatile.Litany]::Mark((& $plain $_)) })
if (@($marks | Select-Object -Unique).Count -ne $marks.Count) { $bad += 'two texts have the same mark' }
if ($bad) { $bad | ForEach-Object { "${App}: $_" }; exit 1 }
if ($Check) { "${App}: $($texts.Count) texts in $($codes.Count) languages"; exit 0 }
$m = New-Object IO.MemoryStream; $w = New-Object IO.BinaryWriter $m
$marks | ForEach-Object { $w.Write([uint32]$_) }
foreach ($c in $codes) { foreach ($k in $texts.Keys) { $w.Write([Text.Encoding]::UTF8.GetBytes((& $plain $texts[$k][$c]))); $w.Write([byte]0) } }
[Nosferatile.Litany]::Stamp((Resolve-Path $Exe).ProviderPath, [Nosferatile.Litany]::Pack($m.ToArray(), $marks.Count))
