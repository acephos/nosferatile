// Runs one of our programs on a desktop of its own, out of sight, puts it through some steps and prints what it
// sees. Usage: medium.exe [-station|-asis] program argument step step ...
// With -asis the window keeps the size it chose, and nothing pauses before looking: for measuring.
// With -station it gets a window station of its own instead, and so a clipboard of its own; Windows never
// paints there, so pixels can't be looked at.
// With -lowly the program gets no administrator's rights, though we have them.
// With -kind:Name it drives the hidden window of that class, for programs that wait to be called.
using System; using System.Collections.Generic; using System.Diagnostics; using System.Drawing; using System.Runtime.InteropServices; using System.Text; using System.Text.RegularExpressions; using System.Threading;
static class Medium {
    [DllImport("user32.dll", CharSet = CharSet.Unicode, SetLastError = true)] static extern IntPtr CreateWindowStationW(string n, uint f, uint a, IntPtr s);
    [DllImport("user32.dll", SetLastError = true)] static extern bool SetProcessWindowStation(IntPtr h);
    [DllImport("user32.dll", CharSet = CharSet.Unicode, SetLastError = true)] static extern IntPtr CreateDesktopW(string n, IntPtr a, IntPtr b, uint f, uint access, IntPtr s);
    [DllImport("user32.dll", SetLastError = true)] static extern bool SetThreadDesktop(IntPtr h);
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)] static extern bool CreateProcessW(string a, StringBuilder l, IntPtr p, IntPtr t, bool i, uint f, IntPtr e, string d, ref Start s, out Made m);
    [DllImport("advapi32.dll", CharSet = CharSet.Unicode, SetLastError = true)] static extern bool CreateProcessAsUserW(IntPtr who, string a, StringBuilder l, IntPtr p, IntPtr t, bool i, uint f, IntPtr e, string d, ref Start s, out Made m);
    [DllImport("advapi32.dll", SetLastError = true)] static extern bool OpenProcessToken(IntPtr p, uint a, out IntPtr t); [DllImport("advapi32.dll", SetLastError = true)] static extern bool CreateRestrictedToken(IntPtr t, uint f, uint a, IntPtr b, uint c, IntPtr d, uint e, IntPtr g, out IntPtr n);
    [DllImport("advapi32.dll", CharSet = CharSet.Unicode, SetLastError = true)] static extern bool ConvertStringSidToSidW(string s, out IntPtr sid); [DllImport("advapi32.dll", SetLastError = true)] static extern bool SetTokenInformation(IntPtr t, int what, IntPtr[] x, int n);
    [DllImport("advapi32.dll", CharSet = CharSet.Unicode, SetLastError = true)] static extern bool ConvertStringSecurityDescriptorToSecurityDescriptorW(string s, uint v, out IntPtr d, IntPtr n);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern IntPtr FindWindowExW(IntPtr p, IntPtr after, string kind, string title); [DllImport("user32.dll")] static extern bool PostThreadMessageW(uint t, uint m, IntPtr w, IntPtr l);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern IntPtr CreateWindowExW(uint x, string kind, string title, uint style, int a, int b, int c, int d, IntPtr p, IntPtr m, IntPtr i, IntPtr z); [DllImport("user32.dll")] static extern bool SetForegroundWindow(IntPtr h);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern IntPtr SendMessageW(IntPtr h, uint m, IntPtr w, StringBuilder l);
    [DllImport("user32.dll")] static extern bool EmptyClipboard(); [DllImport("user32.dll")] static extern IntPtr SetClipboardData(uint f, IntPtr h);
    static IntPtr Lowly() { IntPtr l, t, sid; if (!OpenProcessToken((IntPtr)(-1), 0xF01FF, out l) || !CreateRestrictedToken(l, 4, 0, IntPtr.Zero, 0, IntPtr.Zero, 0, IntPtr.Zero, out t) || !ConvertStringSidToSidW("S-1-16-8192", out sid) || !SetTokenInformation(t, 25, new[] { sid, (IntPtr)0x20 }, 28)) throw new Exception("no lowly rights " + Marshal.GetLastWin32Error());
        // Whatever it makes, processes too, belongs to its user and not to the administrators it is none of now.
        IntPtr me; ConvertStringSidToSidW(System.Security.Principal.WindowsIdentity.GetCurrent().User.Value, out me); SetTokenInformation(t, 4, new[] { me }, 8);
        IntPtr d, acl; bool has, plain; ConvertStringSecurityDescriptorToSecurityDescriptorW("D:(A;;GA;;;SY)(A;;GA;;;" + System.Security.Principal.WindowsIdentity.GetCurrent().User.Value + ")", 1, out d, IntPtr.Zero); GetSecurityDescriptorDacl(d, out has, out acl, out plain); SetTokenInformation(t, 6, new[] { acl }, 8); return t; }
    [DllImport("kernel32.dll")] static extern IntPtr GetStdHandle(int n);
    [DllImport("advapi32.dll")] static extern bool GetSecurityDescriptorDacl(IntPtr d, out bool has, out IntPtr acl, out bool plain);
    // Everybody may use what is made with this: a program without rights has to get in.
    static IntPtr Open() { IntPtr d; ConvertStringSecurityDescriptorToSecurityDescriptorW("D:(A;;GA;;;WD)S:(ML;;NW;;;LW)", 1, out d, IntPtr.Zero); var p = Marshal.AllocHGlobal(24); Marshal.WriteInt32(p, 24); Marshal.WriteIntPtr(p, 8, d); Marshal.WriteInt32(p, 16, 0); return p; }
    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)] struct Start { public int cb; public string r, desktop, title; public int x, y, w, h, cw, ch, fill, flags; public short show, r2; public IntPtr r3, a, b, c; }
    [StructLayout(LayoutKind.Sequential)] struct Made { public IntPtr process, thread; public int pid, tid; }
    [StructLayout(LayoutKind.Sequential)] struct R { public int L, T, Rt, B; }
    [StructLayout(LayoutKind.Sequential)] struct P { public int X, Y; }
    delegate bool Each(IntPtr h, IntPtr p);
    [DllImport("user32.dll")] static extern bool EnumDesktopWindows(IntPtr d, Each e, IntPtr p);
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out int pid);
    [DllImport("user32.dll")] static extern int GetWindowLongW(IntPtr h, int i);
    // Its own mark only: on a station out of sight nothing counts as visible.
    static bool Shown(IntPtr h) { return (GetWindowLongW(h, -16) & 0x10000000) != 0; }
    [DllImport("user32.dll")] static extern bool GetClientRect(IntPtr h, out R r);
    [DllImport("user32.dll")] static extern bool ClientToScreen(IntPtr h, ref P p);
    [DllImport("user32.dll")] static extern bool PrintWindow(IntPtr h, IntPtr dc, uint how);
    [DllImport("user32.dll")] static extern bool PostMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetWindowTextW(IntPtr h, StringBuilder s, int n);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetClassNameW(IntPtr h, StringBuilder s, int n);
    [DllImport("user32.dll")] static extern bool SetWindowPos(IntPtr h, IntPtr a, int x, int y, int w, int t, uint f);
    [DllImport("user32.dll")] static extern bool SetProcessDPIAware();
    [DllImport("user32.dll")] static extern bool OpenClipboard(IntPtr h); [DllImport("user32.dll")] static extern bool CloseClipboard(); [DllImport("user32.dll")] static extern IntPtr GetClipboardData(uint f);
    [DllImport("kernel32.dll")] static extern IntPtr GlobalLock(IntPtr h); [DllImport("kernel32.dll")] static extern bool GlobalUnlock(IntPtr h); [DllImport("kernel32.dll")] static extern IntPtr GlobalAlloc(uint f, UIntPtr n);
    [DllImport("kernel32.dll")] static extern bool TerminateProcess(IntPtr p, uint c); [DllImport("kernel32.dll")] static extern uint WaitForSingleObject(IntPtr p, uint ms); [DllImport("kernel32.dll")] static extern bool GetExitCodeProcess(IntPtr p, out uint c);
    [DllImport("user32.dll")] static extern bool AttachThreadInput(uint a, uint b, bool on); [DllImport("kernel32.dll")] static extern uint GetCurrentThreadId();
    [DllImport("user32.dll")] static extern bool GetKeyboardState(byte[] k); [DllImport("user32.dll")] static extern bool SetKeyboardState(byte[] k);
    [DllImport("user32.dll")] static extern bool GetWindowRect(IntPtr h, out R r);
    static void Hold(string v, bool down) { var k = new byte[256]; GetKeyboardState(k); foreach (int i in Numbers(v)) k[i] = (byte)(down ? 0x80 : 0); SetKeyboardState(k); }
    static IntPtr desktop, window, first; static int pid;
    static List<IntPtr> Windows() { var o = new List<IntPtr>(); EnumDesktopWindows(desktop, (h, p) => { int q; GetWindowThreadProcessId(h, out q); if (q == pid && Shown(h)) o.Add(h); return true; }, IntPtr.Zero); return o; }
    static string Title(IntPtr h) { var s = new StringBuilder(1024); GetWindowTextW(h, s, 1024); return s.ToString(); }
    static string Kind(IntPtr h) { var s = new StringBuilder(256); GetClassNameW(h, s, 256); return s.ToString(); }
    static Bitmap Shot() {
        R r; GetClientRect(window, out r); var b = new Bitmap(Math.Max(1, r.Rt), Math.Max(1, r.B));
        using (var g = Graphics.FromImage(b)) { IntPtr dc = g.GetHdc(); PrintWindow(window, dc, 1); g.ReleaseHdc(dc); } return b;
    }
    // A window that is still growing has no such pixel yet.
    static Color Px(Bitmap b, int x, int y) { return x < b.Width && y < b.Height ? b.GetPixel(x, y) : Color.Empty; }
    static void Post(uint m, long w, long l) { PostMessageW(window, m, (IntPtr)w, (IntPtr)l); }
    static long At(int x, int y) { return ((long)(ushort)(short)y << 16) | (ushort)(short)x; }
    static IntPtr Box(IntPtr h) { IntPtr c = IntPtr.Zero; while ((c = FindWindowExW(h, c, null, null)) != IntPtr.Zero) { if (Kind(c) == "Edit") return c; var d = Box(c); if (d != IntPtr.Zero) return d; } return IntPtr.Zero; }
    static int[] Numbers(string s) { return Array.ConvertAll(s.Split(','), int.Parse); }
    static void Dib(IntPtr h) {
        IntPtr p = GlobalLock(h); int w = Marshal.ReadInt32(p, 4), t = Marshal.ReadInt32(p, 8), bits = Marshal.ReadInt16(p, 14), stride = (w * bits / 8 + 3) / 4 * 4;
        // From the middle of each edge, in the order top, right, bottom, left; the rows run bottom to top.
        var o = new StringBuilder("clipboard picture " + w + "x" + t + " " + bits);
        foreach (var q in new[] { new P { X = w / 2, Y = 2 }, new P { X = w - 3, Y = t / 2 }, new P { X = w / 2, Y = t - 3 }, new P { X = 2, Y = t / 2 } }) { int a = 40 + (t - 1 - q.Y) * stride + q.X * bits / 8; o.Append(" " + Marshal.ReadByte(p, a + 2).ToString("X2") + Marshal.ReadByte(p, a + 1).ToString("X2") + Marshal.ReadByte(p, a).ToString("X2")); }
        GlobalUnlock(h); Console.WriteLine(o);
    }
    static int Main(string[] a) {
        Console.OutputEncoding = new UTF8Encoding(false); SetProcessDPIAware();
        string kind = null; if (a[0].StartsWith("-kind:")) { kind = a[0].Substring(6); var less = new string[a.Length - 1]; Array.Copy(a, 1, less, 0, less.Length); a = less; } bool lowly = a[0] == "-lowly"; if (lowly) { var less = new string[a.Length - 1]; Array.Copy(a, 1, less, 0, less.Length); a = less; } bool apart = a[0] == "-station", asis = a[0] == "-asis" || kind != null; var since = new Stopwatch(); if (apart || a[0] == "-asis") { var rest = new string[a.Length - 1]; Array.Copy(a, 1, rest, 0, rest.Length); a = rest; }
        string name = "NfMedium" + Process.GetCurrentProcess().Id; Made made = new Made(); uint code; bool started = false; int result = 0;
        var thread = new Thread(() => {
            if (apart) {
                IntPtr station = CreateWindowStationW(name, 0, 0x37F, lowly ? Open() : IntPtr.Zero);
                if (station == IntPtr.Zero || !SetProcessWindowStation(station)) { Console.WriteLine("no window station " + Marshal.GetLastWin32Error()); result = 2; return; }
            }
            desktop = CreateDesktopW(apart ? "Default" : name, IntPtr.Zero, IntPtr.Zero, 0, 0x1FF, lowly ? Open() : IntPtr.Zero);
            if (desktop == IntPtr.Zero || !SetThreadDesktop(desktop)) { Console.WriteLine("no desktop " + Marshal.GetLastWin32Error()); result = 2; return; }
            var s = new Start(); s.cb = Marshal.SizeOf(typeof(Start)); s.desktop = apart ? name + "\\Default" : "WinSta0\\" + name;
            since.Start();
            var line = new StringBuilder("\"" + a[0] + "\"" + (a[1] == "" ? "" : " \"" + a[1] + "\""));
            // Its last words, if it has any, are ours to pass on.
            if (lowly) { s.flags = 0x100; s.b = s.c = GetStdHandle(-11); }
            if (lowly ? !CreateProcessAsUserW(Lowly(), null, line, IntPtr.Zero, IntPtr.Zero, true, 0, IntPtr.Zero, null, ref s, out made) : !CreateProcessW(null, line, IntPtr.Zero, IntPtr.Zero, false, 0, IntPtr.Zero, null, ref s, out made)) { Console.WriteLine("not started " + Marshal.GetLastWin32Error()); result = 2; return; }
            started = true; pid = made.pid;
            while (window == IntPtr.Zero && since.ElapsedMilliseconds < 5000) { var w = Windows(); if (kind != null) { w.Clear(); EnumDesktopWindows(desktop, (h, p) => { int q; GetWindowThreadProcessId(h, out q); if (q == pid && Kind(h) == kind) w.Add(h); return true; }, IntPtr.Zero); } if (w.Count > 0) window = w[0]; else Thread.Sleep(asis ? 0 : 10); }
            if (asis && window != IntPtr.Zero) Console.WriteLine("window " + since.Elapsed.TotalMilliseconds.ToString("0.0"));
            if (window == IntPtr.Zero) { EnumDesktopWindows(desktop, (h, p) => { int q; GetWindowThreadProcessId(h, out q); if (q == pid) Console.WriteLine("hidden " + Kind(h) + "|" + Title(h)); return true; }, IntPtr.Zero); Console.WriteLine("no window"); result = 3; return; }
            if (kind != null) { int q; Thread.Sleep(200); AttachThreadInput(GetCurrentThreadId(), GetWindowThreadProcessId(window, out q), true); }
            first = window;
            // Whatever size it had last time, the steps count on this one.
            if (!asis) { SetWindowPos(window, IntPtr.Zero, 0, 0, 1280, 800, 0x16); Thread.Sleep(50); }
            for (int i = 2; i < a.Length; i++) try {
                string[] p = a[i].Split(new[] { ':' }, 2); string v = p.Length > 1 ? p[1] : ""; int[] n;
                switch (p[0]) {
                    case "wait": Thread.Sleep(int.Parse(v)); break;
                    case "key": since.Restart(); Post(0x100, int.Parse(v), 0); Post(0x101, int.Parse(v), 0); break;
                    // Keys that are down while others are pressed, and up again; give the program a moment to see the others first.
                    case "hold": Thread.Sleep(30); Hold(v, true); break;
                    case "free": Thread.Sleep(30); Hold(v, false); break;
                    case "type": foreach (char c in v) Post(0x102, c, 0); break;
                    case "send": n = Numbers(v); since.Restart(); Post((uint)n[0], n[1], n[2]); break;
                    case "right": n = Numbers(v); Post(0x204, 2, At(n[0], n[1])); Post(0x205, 0, At(n[0], n[1])); break;
                    case "seen": Console.WriteLine(Shown(window) ? "seen" : "unseen"); break;
                    case "place": R at; GetWindowRect(window, out at); Console.WriteLine("place " + at.L + "," + at.T + " " + (at.Rt - at.L) + "x" + (at.B - at.T)); break;
                    case "cmd": Post(0x111, int.Parse(v), 0); break;
                    case "close": Post(0x10, 0, 0); break;
                    case "click": n = Numbers(v); Post(0x201, 1, At(n[0], n[1])); Post(0x202, 0, At(n[0], n[1])); break;
                    case "double": n = Numbers(v); Post(0x203, 1, At(n[0], n[1])); Post(0x202, 0, At(n[0], n[1])); break;
                    case "move": n = Numbers(v); Post(0x200, 0, At(n[0], n[1])); break;
                    case "drag": n = Numbers(v); Post(0x201, 1, At(n[0], n[1])); Post(0x200, 1, At((n[0] + n[2]) / 2, (n[1] + n[3]) / 2)); Post(0x200, 1, At(n[2], n[3])); Post(0x202, 0, At(n[2], n[3])); break;
                    case "wheel": n = Numbers(v); var q = new P { X = n[1], Y = n[2] }; ClientToScreen(window, ref q); Post(0x20A, (long)n[0] << 16, At(q.X, q.Y)); break;
                    case "size": n = Numbers(v); SetWindowPos(window, IntPtr.Zero, 0, 0, n[0], n[1], 0x16); break;
                    case "drop": var bytes = Encoding.Unicode.GetBytes(v + "\0\0"); IntPtr h = GlobalAlloc(0x42, (UIntPtr)(uint)(bytes.Length + 20)), g = GlobalLock(h); Marshal.WriteInt32(g, 0, 20); Marshal.WriteInt32(g, 16, 1); Marshal.Copy(bytes, 0, (IntPtr)((long)g + 20), bytes.Length); GlobalUnlock(h); PostMessageW(window, 0x233, h, IntPtr.Zero); break;
                    case "until": var clock = Stopwatch.StartNew(); while (!Regex.IsMatch(Title(window), v) && clock.ElapsedMilliseconds < 5000) Thread.Sleep(5); if (!Regex.IsMatch(Title(window), v)) Console.WriteLine("never became " + v); break;
                    case "title": Console.WriteLine("title " + Title(window)); break;
                    case "windows": Console.WriteLine("windows " + string.Join(" / ", Windows().ConvertAll(x => Kind(x) + "|" + Title(x)))); break;
                    case "inside": R r; GetClientRect(window, out r); Console.WriteLine("inside " + r.Rt + "x" + r.B); break;
                    case "shot": using (var b = Shot()) b.Save(v); break;
                    case "px": n = Numbers(v); using (var b = Shot()) { var o = new StringBuilder("px"); for (int k = 0; k + 1 < n.Length; k += 2) { var c = b.GetPixel(n[k], n[k + 1]); o.Append(" " + c.R.ToString("X2") + c.G.ToString("X2") + c.B.ToString("X2")); } Console.WriteLine(o); } break;
                    case "film": // every distinct look of some points over a while: "milliseconds,x,y,x,y"
                        n = Numbers(v); var seen = new List<string>(); var t = Stopwatch.StartNew();
                        while (t.ElapsedMilliseconds < n[0]) { using (var b = Shot()) { string o = ""; for (int k = 1; k + 1 < n.Length; k += 2) { var c = b.GetPixel(n[k], n[k + 1]); o += c.R.ToString("X2") + c.G.ToString("X2") + c.B.ToString("X2") + " "; } if (seen.Count == 0 || seen[seen.Count - 1] != o) seen.Add(o); } Thread.Sleep(20); }
                        Console.WriteLine("film " + string.Join("/ ", seen)); break;
                    case "text": string said = "nothing"; if (OpenClipboard(IntPtr.Zero)) { IntPtr tx = GetClipboardData(13); if (tx != IntPtr.Zero) { said = Marshal.PtrToStringUni(GlobalLock(tx)); GlobalUnlock(tx); } CloseClipboard(); } Console.WriteLine("text " + said + "|"); break;
                    case "clip":
                        if (!OpenClipboard(IntPtr.Zero)) { Console.WriteLine("clipboard busy"); break; }
                        IntPtr d = GetClipboardData(8); if (d == IntPtr.Zero) Console.WriteLine("clipboard without picture"); else Dib(d);
                        d = GetClipboardData(15); if (d == IntPtr.Zero) Console.WriteLine("clipboard without file"); else { IntPtr f = GlobalLock(d); Console.WriteLine("clipboard file " + Marshal.PtrToStringUni((IntPtr)((long)f + 20))); GlobalUnlock(d); }
                        CloseClipboard(); break;
                    case "copy": if (OpenClipboard(IntPtr.Zero)) { EmptyClipboard(); IntPtr c0 = GlobalAlloc(2, (UIntPtr)(uint)(v.Length * 2 + 2)); IntPtr c1 = GlobalLock(c0); Marshal.Copy((v + "\0").ToCharArray(), 0, c1, v.Length + 1); GlobalUnlock(c0); SetClipboardData(13, c0); CloseClipboard(); } break;
                    case "raise": IntPtr nw = CreateWindowExW(0, "STATIC", v, 0x10CF0000, 10, 10, 200, 100, IntPtr.Zero, IntPtr.Zero, IntPtr.Zero, IntPtr.Zero); SetForegroundWindow(nw); break;
                    case "rap": // a message to the thread behind the program's hidden ear
                        n = Numbers(v); IntPtr ear = IntPtr.Zero; bool told = false;
                        while (!told && (ear = FindWindowExW((IntPtr)(-3), ear, "STATIC", null)) != IntPtr.Zero) { int whose; uint th = GetWindowThreadProcessId(ear, out whose); if (whose == pid) told = PostThreadMessageW(th, (uint)n[0], (IntPtr)n[1], (IntPtr)n[2]); }
                        if (!told) Console.WriteLine("no ear"); break;
                    case "memory": using (var z = Process.GetProcessById(pid)) Console.WriteLine("memory " + z.PrivateMemorySize64 / 1024 + " KB, handles " + z.HandleCount); break;
                    case "mark": // time since the start or the last key until a point has a colour
                        string[] m = v.Split(','); int mx = int.Parse(m[0]), my = int.Parse(m[1]), want = Convert.ToInt32(m[2], 16); bool hit = false;
                        while (!hit && since.ElapsedMilliseconds < 20000) using (var b = Shot()) { var c = Px(b, mx, my); hit = Math.Abs(c.R - (want >> 16)) + Math.Abs(c.G - (want >> 8 & 255)) + Math.Abs(c.B - (want & 255)) < 48; }
                        Console.WriteLine(hit ? "mark " + since.Elapsed.TotalMilliseconds.ToString("0.0") : "never seen"); break;
                    case "work": using (var z = Process.GetProcessById(pid)) Console.WriteLine("work " + z.TotalProcessorTime.TotalMilliseconds.ToString("0")); break;
                    case "turn": // on to another window of the program, or a part of this one, by its class; "turn:" alone goes back
                        if (v == "") { window = first; break; }
                        var look = Stopwatch.StartNew(); IntPtr there = IntPtr.Zero; var nth = v.Split('#'); int which = nth.Length > 2 ? int.Parse(nth[2]) : nth.Length == 2 && nth[0] != "" ? int.Parse(nth[1]) : 0; string cls = v.StartsWith("#") ? "#" + nth[1] : nth[0];
                        while (there == IntPtr.Zero && look.ElapsedMilliseconds < 5000) {
                            var all = Windows().FindAll(x => Kind(x) == cls); if (all.Count == 0) { IntPtr c2 = IntPtr.Zero; while ((c2 = FindWindowExW(window, c2, cls, null)) != IntPtr.Zero) all.Add(c2); }
                            if (all.Count > which) there = all[which]; else Thread.Sleep(1);
                        }
                        if (there == IntPtr.Zero) Console.WriteLine("no " + v); else { window = there; int q2; AttachThreadInput(GetCurrentThreadId(), GetWindowThreadProcessId(window, out q2), true); } break;
                    case "words": // what the parts of the window say
                        var said2 = new List<string>(); IntPtr c3 = IntPtr.Zero; while ((c3 = FindWindowExW(window, c3, null, null)) != IntPtr.Zero) { var big = new StringBuilder(65536); SendMessageW(c3, 13, (IntPtr)65536, big); said2.Add(big.ToString()); }
                        Console.WriteLine("words " + string.Join("~", said2).Replace("\r", "").Replace("\n", "^")); break;
                    case "fill": // writes into the first box for text, however deep it lies
                        var box = Box(window); if (box == IntPtr.Zero) Console.WriteLine("no box"); else SendMessageW(box, 12, IntPtr.Zero, new StringBuilder(v)); break;
                    case "again": Made twin; if (!CreateProcessW(null, new StringBuilder("\"" + a[0] + "\" " + v), IntPtr.Zero, IntPtr.Zero, false, 0, IntPtr.Zero, null, ref s, out twin)) Console.WriteLine("not started"); else Console.WriteLine(WaitForSingleObject(twin.process, 5000) == 0 ? "handed over" : "a second one"); break;
                    case "gone": Console.WriteLine(WaitForSingleObject(made.process, 3000) == 0 ? "gone" : "still there"); break;
                    default: Console.WriteLine("unknown step " + a[i]); break;
                }
            } catch (Exception e) { Console.WriteLine("unknown trouble in " + a[i] + ": " + e.Message); }
        });
        thread.Start(); thread.Join();
        if (started) { if (WaitForSingleObject(made.process, 0) != 0) { PostMessageW(first == IntPtr.Zero ? window : first, 0x10, IntPtr.Zero, IntPtr.Zero); if (WaitForSingleObject(made.process, 2000) != 0) { Console.WriteLine("had to be ended"); TerminateProcess(made.process, 1); } } GetExitCodeProcess(made.process, out code); Console.WriteLine("exit " + code); }
        return result;
    }
}
