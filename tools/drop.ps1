# Renders a distinct, crisp 32-bit RGBA anti-aliased icon (16, 32, 48 px) for every Necropane app
# and stamps it as Win32 icon resource #1. Zero blood-drop icons anywhere.
param(
    [Parameter(Mandatory)][string]$Exe,
    [string]$Kind = ''
)
if (-not $Kind) {
    $bn = [IO.Path]::GetFileNameWithoutExtension($Exe).ToLowerInvariant()
    if ($bn -like 'necropane-setup*' -or $bn -eq 'uninstall') { $Kind = 'setup' }
    else { $Kind = $bn }
}
$sizes = 16, 32, 48
if (-not ('Necropane.Icons' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.ComponentModel;
using System.IO;
using System.Runtime.InteropServices;

namespace Necropane {
public static class Icons {
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)] static extern IntPtr BeginUpdateResourceW(string file, bool wipe);
    [DllImport("kernel32.dll", SetLastError = true)] static extern bool UpdateResourceW(IntPtr h, IntPtr kind, IntPtr id, ushort lang, byte[] data, int len);
    [DllImport("kernel32.dll", SetLastError = true)] static extern bool EndUpdateResourceW(IntPtr h, bool discard);

    static double Clamp(double v, double lo, double hi) { return v < lo ? lo : (v > hi ? hi : v); }
    static double SdBox(double px, double py, double cx, double cy, double hx, double hy, double r) {
        double dx = Math.Abs(px - cx) - (hx - r);
        double dy = Math.Abs(py - cy) - (hy - r);
        double ox = dx > 0 ? dx : 0, oy = dy > 0 ? dy : 0;
        double ind = Math.Min(Math.Max(dx, dy), 0);
        return Math.Sqrt(ox * ox + oy * oy) + ind - r;
    }
    static double SdCircle(double px, double py, double cx, double cy, double r) {
        double dx = px - cx, dy = py - cy;
        return Math.Sqrt(dx * dx + dy * dy) - r;
    }
    static double SdSeg(double px, double py, double ax, double ay, double bx, double by) {
        double pax = px - ax, pay = py - ay, bax = bx - ax, bay = by - ay;
        double d2 = bax * bax + bay * bay;
        double t = d2 > 1e-9 ? Clamp((pax * bax + pay * bay) / d2, 0, 1) : 0;
        double dx = pax - bax * t, dy = pay - bay * t;
        return Math.Sqrt(dx * dx + dy * dy);
    }

    static void Over(ref double dr, ref double dg, ref double db, ref double da, double sr, double sg, double sb, double sa) {
        if (sa <= 0) return;
        double oa = sa + da * (1.0 - sa);
        if (oa > 1e-6) {
            dr = (sr * sa + dr * da * (1.0 - sa)) / oa;
            dg = (sg * sa + dg * da * (1.0 - sa)) / oa;
            db = (sb * sa + db * da * (1.0 - sa)) / oa;
        }
        da = oa;
    }

    static void HexRGB(uint hex, out double r, out double g, out double b) {
        r = ((hex >> 16) & 255) / 255.0;
        g = ((hex >> 8) & 255) / 255.0;
        b = (hex & 255) / 255.0;
    }

    static uint AccentFor(string kind) {
        switch (kind) {
            case "vena":        return 0xF59E0B; // warm amber folder
            case "pulse":       return 0x10B981; // emerald ECG
            case "humours":     return 0x3B82F6; // cobalt sliders
            case "philtre":     return 0xEC4899; // rose/magenta glass layers
            case "familiar":    return 0x06B6D4; // sky-cyan search
            case "chirurgeon":  return 0xF97316; // vivid orange tools grid
            case "arteria":     return 0x14B8A6; // teal treemap
            case "sigil":       return 0x8B5CF6; // violet keycap
            case "banshee":     return 0xF43F5E; // coral music note
            case "siren":       return 0xA855F7; // purple audio waves
            case "bloodmoon":   return 0xF59E0B; // sunset photo frame
            case "crimson":     return 0x6366F1; // indigo wallpaper display
            case "cautery":     return 0xEF4444; // flame/broom sweep
            case "phlebotomy":  return 0x22C55E; // green turbo bolt
            case "leech":       return 0x06B6D4; // cyan radar rings
            case "bloodhound":  return 0x14B8A6; // teal index database
            case "heart":       return 0x6366F1; // indigo shell frame
            case "revenant":    return 0xEAB308; // amber shield
            case "transfusion": return 0x0EA5E9; // sky sync arrows
            default:            return 0xE11D48; // diadem / setup architectural prism
        }
    }

    static void Sample(string kind, double u, double v, double pxw, out byte br, out byte bg, out byte bb, out byte ba) {
        double dr = 0, dg = 0, db = 0, da = 0;
        double ar, ag, ab;
        HexRGB(AccentFor(kind), out ar, out ag, out ab);

        // 1. Sleek rounded dark-glass squircle tile with subtle top-left sheen and tinted border
        double tile = SdBox(u, v, 0.5, 0.5, 0.45, 0.45, 0.19);
        double tileA = Clamp(0.5 - tile / pxw, 0, 1);
        if (tileA > 0) {
            double grad = 1.0 - (u * 0.35 + v * 0.65);
            double tr = 0.08 + 0.07 * grad + ar * 0.08 * (1.0 - v);
            double tg = 0.08 + 0.07 * grad + ag * 0.08 * (1.0 - v);
            double tb = 0.11 + 0.08 * grad + ab * 0.08 * (1.0 - v);
            Over(ref dr, ref dg, ref db, ref da, tr, tg, tb, tileA);
            // Crisp 1px tinted rim
            double rim = Math.Abs(tile + pxw * 0.55) - pxw * 0.55;
            double rimA = Clamp(0.5 - rim / pxw, 0, 1) * tileA * 0.55;
            Over(ref dr, ref dg, ref db, ref da, ar * 0.7 + 0.3, ag * 0.7 + 0.3, ab * 0.7 + 0.3, rimA);
        }

        // 2. Distinct, recognizable vector glyph per app (high-contrast crisp light + accent tint)
        double st = Math.Max(pxw * 1.45, 0.058);
        double d = 1.0;
        double gr = ar * 0.65 + 0.35, gg = ag * 0.65 + 0.35, gb = ab * 0.65 + 0.35;
        double d2 = 1.0;
        double g2r = 0.96, g2g = 0.97, g2b = 0.99;

        if (kind == "vena") {
            // Crisp dual-tone Folder icon
            double back = SdBox(u, v, 0.36, 0.34, 0.16, 0.08, 0.04);
            double body = SdBox(u, v, 0.50, 0.55, 0.30, 0.21, 0.06);
            d = Math.Min(back, body);
            double flap = SdBox(u, v, 0.50, 0.58, 0.30, 0.17, 0.06);
            d2 = flap; g2r = ar; g2g = ag; g2b = ab;
            gr = ar * 0.72; gg = ag * 0.72; gb = ab * 0.72;
        } else if (kind == "pulse") {
            // Sharp emerald ECG heartbeat waveform
            double w = SdSeg(u, v, 0.16, 0.52, 0.31, 0.52);
            w = Math.Min(w, SdSeg(u, v, 0.31, 0.52, 0.41, 0.25));
            w = Math.Min(w, SdSeg(u, v, 0.41, 0.25, 0.55, 0.76));
            w = Math.Min(w, SdSeg(u, v, 0.55, 0.76, 0.66, 0.46));
            w = Math.Min(w, SdSeg(u, v, 0.66, 0.46, 0.84, 0.46));
            d = w - st * 0.65;
            gr = ar; gg = ag; gb = ab;
        } else if (kind == "humours") {
            // 3 horizontal settings sliders with crisp white knobs
            double[] ys = { 0.31, 0.50, 0.69 };
            double[] ks = { 0.38, 0.64, 0.44 };
            double trk = 1.0, knb = 1.0;
            for (int i = 0; i < 3; i++) {
                trk = Math.Min(trk, SdSeg(u, v, 0.22, ys[i], 0.78, ys[i]) - st * 0.45);
                knb = Math.Min(knb, SdCircle(u, v, ks[i], ys[i], 0.075));
            }
            d = trk; gr = ar; gg = ag; gb = ab;
            d2 = knb;
        } else if (kind == "philtre") {
            // Overlapping translucent Liquid Glass circles/diamonds
            double c1 = SdCircle(u, v, 0.42, 0.46, 0.20);
            double c2 = SdCircle(u, v, 0.59, 0.56, 0.19);
            d = c1; gr = ar; gg = ag; gb = ab;
            d2 = c2; g2r = 0.66; g2g = 0.33; g2b = 0.97;
        } else if (kind == "familiar") {
            // Magnifying glass
            double ring = Math.Abs(SdCircle(u, v, 0.44, 0.44, 0.19)) - st * 0.62;
            double hdl  = SdSeg(u, v, 0.58, 0.58, 0.77, 0.77) - st * 0.70;
            d = Math.Min(ring, hdl);
            gr = ar; gg = ag; gb = ab;
        } else if (kind == "chirurgeon") {
            // 2x2 utility bento blocks
            double b1 = SdBox(u, v, 0.35, 0.35, 0.11, 0.11, 0.04);
            double b2 = SdBox(u, v, 0.65, 0.35, 0.11, 0.11, 0.04);
            double b3 = SdBox(u, v, 0.35, 0.65, 0.11, 0.11, 0.04);
            double b4 = SdBox(u, v, 0.65, 0.65, 0.11, 0.11, 0.04);
            d = Math.Min(b1, b4); gr = ar; gg = ag; gb = ab;
            d2 = Math.Min(b2, b3);
        } else if (kind == "arteria") {
            // Treemap blocks
            double b1 = SdBox(u, v, 0.34, 0.50, 0.13, 0.25, 0.04);
            double b2 = SdBox(u, v, 0.65, 0.36, 0.13, 0.11, 0.04);
            double b3 = SdBox(u, v, 0.65, 0.64, 0.13, 0.11, 0.04);
            d = Math.Min(b1, b3); gr = ar; gg = ag; gb = ab;
            d2 = b2; g2r = 0.96; g2g = 0.62; g2b = 0.04;
        } else if (kind == "sigil") {
            // Keycap + command symbol
            double cap = Math.Abs(SdBox(u, v, 0.50, 0.50, 0.27, 0.24, 0.07)) - st * 0.52;
            double bar = SdSeg(u, v, 0.34, 0.60, 0.66, 0.60) - st * 0.48;
            double k1  = SdSeg(u, v, 0.34, 0.42, 0.46, 0.42) - st * 0.48;
            double k2  = SdSeg(u, v, 0.54, 0.42, 0.66, 0.42) - st * 0.48;
            d = cap; gr = ar; gg = ag; gb = ab;
            d2 = Math.Min(bar, Math.Min(k1, k2));
        } else if (kind == "banshee") {
            // Music note
            double h1 = SdCircle(u, v, 0.38, 0.67, 0.10);
            double s1 = SdSeg(u, v, 0.47, 0.66, 0.47, 0.28) - st * 0.58;
            double fl = SdSeg(u, v, 0.47, 0.28, 0.72, 0.35) - st * 0.68;
            d = Math.Min(h1, Math.Min(s1, fl));
            gr = ar; gg = ag; gb = ab;
        } else if (kind == "siren") {
            // Equalizer / Lyrics bars
            double s1 = SdSeg(u, v, 0.28, 0.38, 0.28, 0.62) - st * 0.65;
            double s2 = SdSeg(u, v, 0.43, 0.24, 0.43, 0.76) - st * 0.65;
            double s3 = SdSeg(u, v, 0.58, 0.32, 0.58, 0.68) - st * 0.65;
            double s4 = SdSeg(u, v, 0.73, 0.40, 0.73, 0.60) - st * 0.65;
            d = Math.Min(s2, s4); gr = ar; gg = ag; gb = ab;
            d2 = Math.Min(s1, s3);
        } else if (kind == "bloodmoon") {
            // Photo frame with sun & mountain
            double fr = Math.Abs(SdBox(u, v, 0.50, 0.50, 0.28, 0.23, 0.05)) - st * 0.48;
            double sun = SdCircle(u, v, 0.36, 0.40, 0.065);
            double m1 = SdSeg(u, v, 0.26, 0.67, 0.48, 0.47) - st * 0.55;
            double m2 = SdSeg(u, v, 0.48, 0.47, 0.72, 0.67) - st * 0.55;
            d = Math.Min(fr, Math.Min(m1, m2));
            d2 = sun; g2r = ar; g2g = ag; g2b = ab;
        } else if (kind == "crimson") {
            // Display wallpaper monitor
            double scr = Math.Abs(SdBox(u, v, 0.50, 0.45, 0.29, 0.20, 0.05)) - st * 0.5;
            double leg = SdSeg(u, v, 0.50, 0.65, 0.50, 0.75) - st * 0.55;
            double bas = SdSeg(u, v, 0.36, 0.75, 0.64, 0.75) - st * 0.55;
            double wav = SdSeg(u, v, 0.28, 0.50, 0.50, 0.38) - st * 0.5;
            wav = Math.Min(wav, SdSeg(u, v, 0.50, 0.38, 0.72, 0.50) - st * 0.5);
            d = Math.Min(scr, Math.Min(leg, bas));
            d2 = wav; g2r = ar; g2g = ag; g2b = ab;
        } else if (kind == "phlebotomy") {
            // Lightning optimizer bolt
            double s1 = SdSeg(u, v, 0.56, 0.22, 0.36, 0.52) - st * 0.68;
            double s2 = SdSeg(u, v, 0.36, 0.52, 0.64, 0.50) - st * 0.68;
            double s3 = SdSeg(u, v, 0.64, 0.50, 0.44, 0.78) - st * 0.68;
            d = Math.Min(s1, Math.Min(s2, s3));
            gr = ar; gg = ag; gb = ab;
        } else if (kind == "leech" || kind == "bloodhound") {
            // Concentric scan rings + sweep needle
            double r1 = Math.Abs(SdCircle(u, v, 0.50, 0.50, 0.27)) - st * 0.48;
            double r2 = Math.Abs(SdCircle(u, v, 0.50, 0.50, 0.14)) - st * 0.44;
            double nd = SdSeg(u, v, 0.50, 0.50, 0.69, 0.31) - st * 0.55;
            d = Math.Min(r1, r2); gr = ar; gg = ag; gb = ab;
            d2 = nd;
        } else if (kind == "transfusion") {
            // Sync / download arrow
            double st1 = SdSeg(u, v, 0.50, 0.24, 0.50, 0.64) - st * 0.62;
            double a1  = SdSeg(u, v, 0.34, 0.50, 0.50, 0.66) - st * 0.62;
            double a2  = SdSeg(u, v, 0.66, 0.50, 0.50, 0.66) - st * 0.62;
            double tr  = SdSeg(u, v, 0.28, 0.76, 0.72, 0.76) - st * 0.62;
            d = Math.Min(Math.Min(st1, a1), Math.Min(a2, tr));
            gr = ar; gg = ag; gb = ab;
        } else if (kind == "cautery" || kind == "revenant" || kind == "heart") {
            // Crisp minimalist shield / frame
            double b = Math.Abs(SdBox(u, v, 0.50, 0.48, 0.24, 0.26, 0.08)) - st * 0.55;
            double c = SdCircle(u, v, 0.50, 0.48, 0.09);
            d = b; gr = ar; gg = ag; gb = ab;
            d2 = c;
        } else {
            // Necropane signature architectural 4-pane glass window prism (for diadem & setup — ZERO blood drop!)
            double p1 = SdBox(u, v, 0.36, 0.36, 0.11, 0.11, 0.035);
            double p2 = SdBox(u, v, 0.64, 0.36, 0.11, 0.11, 0.035);
            double p3 = SdBox(u, v, 0.36, 0.64, 0.11, 0.11, 0.035);
            double p4 = SdBox(u, v, 0.64, 0.64, 0.11, 0.11, 0.035);
            d = Math.Min(p1, Math.Min(p2, p3));
            gr = 0.94; gg = 0.95; gb = 0.98;
            d2 = p4; g2r = ar; g2g = ag; g2b = ab;
        }

        double ga1 = Clamp(0.5 - d / pxw, 0, 1);
        if (ga1 > 0) Over(ref dr, ref dg, ref db, ref da, gr, gg, gb, ga1);
        double ga2 = Clamp(0.5 - d2 / pxw, 0, 1);
        if (ga2 > 0) Over(ref dr, ref dg, ref db, ref da, g2r, g2g, g2b, ga2);

        br = (byte)Clamp(dr * 255.0 + 0.5, 0, 255);
        bg = (byte)Clamp(dg * 255.0 + 0.5, 0, 255);
        bb = (byte)Clamp(db * 255.0 + 0.5, 0, 255);
        ba = (byte)Clamp(da * 255.0 + 0.5, 0, 255);
    }

    static byte[] Picture32(string kind, int n) {
        int maskRow = (n + 31) / 32 * 4;
        var m = new MemoryStream();
        var w = new BinaryWriter(m);
        w.Write(40);
        w.Write(n);
        w.Write(n * 2);
        w.Write((short)1);
        w.Write((short)32);
        w.Write(0);
        w.Write(n * n * 4 + maskRow * n);
        w.Write(0); w.Write(0); w.Write(0); w.Write(0);

        double pxw = 1.0 / n;
        var mask = new byte[maskRow * n];
        for (int row = 0; row < n; row++) {
            double v = (n - 1 - row + 0.5) * pxw;
            for (int col = 0; col < n; col++) {
                double u = (col + 0.5) * pxw;
                byte r, g, b, a;
                Sample(kind, u, v, pxw, out r, out g, out b, out a);
                w.Write(b); w.Write(g); w.Write(r); w.Write(a);
                if (a < 16) mask[row * maskRow + col / 8] |= (byte)(0x80 >> (col % 8));
            }
        }
        w.Write(mask);
        return m.ToArray();
    }

    public static void Stamp(string exe, string kind, int[] sizes) {
        IntPtr h = BeginUpdateResourceW(exe, false);
        if (h == IntPtr.Zero) throw new Win32Exception();
        bool ok = true;
        var m = new MemoryStream();
        var all = new BinaryWriter(m);
        all.Write((short)0); all.Write((short)1); all.Write((short)sizes.Length);
        for (int i = 0; i < sizes.Length; i++) {
            byte[] p = Picture32(kind, sizes[i]);
            ok &= UpdateResourceW(h, (IntPtr)3, (IntPtr)(i + 1), 1033, p, p.Length);
            all.Write((byte)sizes[i]); all.Write((byte)sizes[i]); all.Write((byte)0); all.Write((byte)0);
            all.Write((short)1); all.Write((short)32); all.Write(p.Length); all.Write((short)(i + 1));
        }
        ok &= UpdateResourceW(h, (IntPtr)14, (IntPtr)1, 1033, m.ToArray(), (int)m.Length);
        if (!EndUpdateResourceW(h, !ok) || !ok) throw new Win32Exception();
    }
}
}
'@
}
[Necropane.Icons]::Stamp((Resolve-Path $Exe).ProviderPath, $Kind, $sizes)
