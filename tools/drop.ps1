# Draws the blood drop in 16, 32 and 48 pixels and puts it into a finished program as its icon, number 1.
# Blood can't add an icon itself, and its manifest already takes the one resource file the linker allows.
param([Parameter(Mandatory)][string]$Exe)
$sizes = 16, 32, 48
# Outline to highlight, as 0xRRGGBB. Colour 0 is the see-through part.
$palette = 0x000000, 0x5A0710, 0x7D0C18, 0xA01020, 0xB81828, 0xD02C3A, 0xE8505A, 0xF6A0A4
if (-not ('Nosferatile.Drop' -as [type])) {
    Add-Type -TypeDefinition @'
using System; using System.Collections.Generic; using System.ComponentModel; using System.IO; using System.Runtime.InteropServices;
namespace Nosferatile {
public static class Drop {
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)] static extern IntPtr BeginUpdateResourceW(string file, bool wipe);
    [DllImport("kernel32.dll", SetLastError = true)] static extern bool UpdateResourceW(IntPtr h, IntPtr kind, IntPtr id, ushort lang, byte[] data, int len);
    [DllImport("kernel32.dll", SetLastError = true)] static extern bool EndUpdateResourceW(IntPtr h, bool discard);

    // In units of the picture's size: a circle below, and above it two sides curving to a point.
    static int Colour(double x, double y) {
        double dx = x - 0.5, dy = y - 0.65;
        double half = y > 0.03 && y < 0.56 ? 0.31 * Math.Pow((y - 0.03) / 0.55, 1.35) : -1;
        double inside = Math.Max(0.32 - Math.Sqrt(dx * dx + dy * dy), half - Math.Abs(dx));
        if (inside < 0) return 0;
        if (inside < 0.025) return 1;
        double glow = Math.Sqrt((x - 0.40) * (x - 0.40) + (y - 0.58) * (y - 0.58));
        return glow < 0.05 ? 7 : glow < 0.10 ? 6 : glow < 0.17 ? 5 : glow < 0.27 ? 4 : glow < 0.38 ? 3 : 2;
    }

    static byte[] Picture(int n, int[] palette) {
        int row = (n / 2 + 3) / 4 * 4, hole = (n + 31) / 32 * 4;
        var m = new MemoryStream(); var w = new BinaryWriter(m);
        // BITMAPINFOHEADER; its height counts the mask as well.
        w.Write(40); w.Write(n); w.Write(n * 2); w.Write((short)1); w.Write((short)4);
        w.Write(0); w.Write((row + hole) * n); w.Write(0); w.Write(0); w.Write(palette.Length); w.Write(0);
        foreach (int c in palette) w.Write(c);
        var mask = new byte[hole * n];
        for (int i = 0; i < n; i++) {
            var line = new byte[row];
            for (int x = 0; x < n; x++) {
                int c = Colour((x + 0.5) / n, (n - 1 - i + 0.5) / n);
                line[x / 2] |= (byte)(x % 2 == 0 ? c << 4 : c);
                if (c == 0) mask[i * hole + x / 8] |= (byte)(0x80 >> x % 8);
            }
            w.Write(line);
        }
        w.Write(mask);
        return m.ToArray();
    }

    public static void Stamp(string exe, int[] sizes, int[] palette) {
        IntPtr h = BeginUpdateResourceW(exe, false);
        if (h == IntPtr.Zero) throw new Win32Exception();
        bool ok = true;
        var m = new MemoryStream(); var all = new BinaryWriter(m);
        all.Write((short)0); all.Write((short)1); all.Write((short)sizes.Length);
        for (int i = 0; i < sizes.Length; i++) {
            byte[] p = Picture(sizes[i], palette);
            ok &= UpdateResourceW(h, (IntPtr)3, (IntPtr)(i + 1), 1033, p, p.Length);
            all.Write((byte)sizes[i]); all.Write((byte)sizes[i]); all.Write((byte)palette.Length); all.Write((byte)0);
            all.Write((short)1); all.Write((short)4); all.Write(p.Length); all.Write((short)(i + 1));
        }
        ok &= UpdateResourceW(h, (IntPtr)14, (IntPtr)1, 1033, m.ToArray(), (int)m.Length);
        if (!EndUpdateResourceW(h, !ok) || !ok) throw new Win32Exception();
    }
} }
'@
}
[Nosferatile.Drop]::Stamp((Resolve-Path $Exe).ProviderPath, $sizes, $palette)
