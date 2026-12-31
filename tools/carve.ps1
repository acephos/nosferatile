# Copies the programs embedded in WinRust.exe into baseline\, to compare with. Only reads WinRust.exe.
param([string]$From = 'C:\Program Files\WinRust\WinRust.exe', [int[]]$Size)
$out = "$(Split-Path $PSScriptRoot)\baseline"
$names = @{
    758784 = 'rs-du'; 1059840 = 'wiztree'; 396800 = 'reshell'; 1093632 = 'photoview'; 1313792 = 'rs'; 7097856 = 'rs-launcher'
    736768 = 'rust-shortcuts'; 276992 = 'rs-wallpaper'; 2384896 = 'rtaskmgr'; 3512320 = 'wintools'; 4052480 = 'rust-settings'
    687104 = 'rs-shell'; 5687808 = 'rust-explorer'; 14470144 = 'topbar'; 7689728 = 'oxid-settings'; 964096 = 'view-bar-spotify'
    937984 = 'rusty-lyrics'; 462848 = 'purge'; 611840 = 'debloat'; 1057280 = 'winrust-dev-dl'
}
$b = [IO.File]::ReadAllBytes($From)
if (-not ('Nosferatile.Carve' -as [type])) {
    Add-Type -TypeDefinition @'
using System; using System.Collections.Generic;
namespace Nosferatile { public static class Carve {
    // Every program inside b, as its start and length: the furthest end of any section.
    public static List<int[]> Find(byte[] b) {
        var r = new List<int[]>();
        for (int i = 1; i + 0x200 < b.Length; i++) {
            if (b[i] != 0x4D || b[i + 1] != 0x5A) continue;
            int pe = BitConverter.ToInt32(b, i + 0x3C);
            if (pe < 0x40 || pe > 0x400 || i + pe + 0x200 > b.Length || BitConverter.ToInt32(b, i + pe) != 0x4550) continue;
            int n = BitConverter.ToUInt16(b, i + pe + 6), at = i + pe + 24 + BitConverter.ToUInt16(b, i + pe + 20), end = 0;
            for (int k = 0; k < n; k++) end = Math.Max(end, BitConverter.ToInt32(b, at + k * 40 + 16) + BitConverter.ToInt32(b, at + k * 40 + 20));
            if (end > 0 && i + (long)end <= b.Length) { r.Add(new[] { i, end }); i += end - 1; }
        }
        return r;
    }
} }
'@
}
foreach ($x in [Nosferatile.Carve]::Find($b)) {
    if ($Size -and $Size -notcontains $x[1]) { continue }
    $name = if ($names[$x[1]]) { $names[$x[1]] } else { "unknown-$($x[1])" }
    $file = "$out\$name.exe"
    if (-not (Test-Path $file)) { $part = New-Object byte[] $x[1]; [Array]::Copy($b, $x[0], $part, 0, $x[1]); [IO.File]::WriteAllBytes($file, $part) }
    "$name $($x[1])"
}
