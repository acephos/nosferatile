// Plays Explorer for a wallpaper player: a desktop out of sight with a made-up "Progman" on it, in which the player finds
// its place. Usage: rite.exe raised|worker|old program steps…
//   raised: as from Windows 11 24H2 on, worker: as in Windows 11 before that, old: as in Windows 10.
// Steps: wait:ms  tree (what is in the desktop, from the top)  px:n,x,y,x,y (colours in the player's nth window)
//   film:n,ms,x,y (every colour of a point over a while)  file:from,to (copies a file over another)  large  small (a window that fills the screen comes, goes)
//   shuffle (puts the player's windows on top)  icons (makes the window of the icons anew)  host (makes the whole desktop anew)
//   work  memory  gone  again (starts it a second time)
using System; using System.Collections.Generic; using System.Diagnostics; using System.Drawing; using System.IO; using System.Runtime.InteropServices; using System.Text; using System.Threading;
static class Rite {
    delegate IntPtr Proc(IntPtr h, uint m, IntPtr w, IntPtr l); delegate bool Each(IntPtr h, IntPtr l);
    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)] struct Class { public uint style; public Proc proc; public int a, b; public IntPtr module, icon, cursor, brush; public string menu, name; }
    [StructLayout(LayoutKind.Sequential)] struct R { public int L, T, Rt, B; }
    [StructLayout(LayoutKind.Sequential)] struct Msg { public IntPtr h; public uint m; public IntPtr w, l; public uint t; public int x, y; }
    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)] struct Start { public int cb; public string r, desktop, title; public int x, y, w, h, cx, cy, fill, flags; public short show, n; public IntPtr p, i, o, e; }
    [StructLayout(LayoutKind.Sequential)] struct Made { public IntPtr process, thread; public int pid, tid; }
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern IntPtr CreateDesktopW(string n, IntPtr d, IntPtr m, int f, uint a, IntPtr s);
    [DllImport("user32.dll")] static extern bool SetThreadDesktop(IntPtr d);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern ushort RegisterClassW(ref Class c);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern IntPtr CreateWindowExW(uint ex, string c, string t, uint s, int x, int y, int w, int h, IntPtr p, IntPtr m, IntPtr i, IntPtr l);
    [DllImport("user32.dll")] static extern IntPtr DefWindowProcW(IntPtr h, uint m, IntPtr w, IntPtr l);
    [DllImport("user32.dll")] static extern int GetMessageW(out Msg m, IntPtr h, uint a, uint b);
    [DllImport("user32.dll")] static extern IntPtr DispatchMessageW(ref Msg m);
    [DllImport("user32.dll")] static extern bool PostThreadMessageW(uint t, uint m, IntPtr w, IntPtr l);
    [DllImport("kernel32.dll")] static extern uint GetCurrentThreadId();
    [DllImport("user32.dll")] static extern bool DestroyWindow(IntPtr h);
    [DllImport("user32.dll")] static extern bool ShowWindow(IntPtr h, int how);
    [DllImport("user32.dll")] static extern IntPtr GetWindow(IntPtr h, uint w);
    [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr h);
    [DllImport("user32.dll")] static extern bool GetWindowRect(IntPtr h, out R r);
    [DllImport("user32.dll")] static extern bool SetWindowPos(IntPtr h, IntPtr a, int x, int y, int w, int t, uint f);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetClassNameW(IntPtr h, StringBuilder s, int n);
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out int p);
    [DllImport("user32.dll")] static extern bool PrintWindow(IntPtr h, IntPtr dc, uint how);
    [DllImport("user32.dll")] static extern int GetSystemMetrics(int w);
    [DllImport("user32.dll")] static extern bool SetProcessDpiAwarenessContext(IntPtr h);
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)] static extern bool CreateProcessW(string a, StringBuilder l, IntPtr p, IntPtr t, bool i, uint f, IntPtr e, string d, ref Start s, out Made m);
    [DllImport("kernel32.dll")] static extern uint WaitForSingleObject(IntPtr h, uint ms);
    [DllImport("kernel32.dll")] static extern bool TerminateProcess(IntPtr h, uint c);
    [DllImport("kernel32.dll")] static extern bool GetExitCodeProcess(IntPtr h, out uint c);
    static readonly Proc proc = (h, m, w, l) => DefWindowProcW(h, m, w, l);
    static IntPtr desk, host, icons, large; static uint pump; static int pid; static string mode;
    static readonly AutoResetEvent done = new AutoResetEvent(false);
    static int Sx { get { return GetSystemMetrics(76); } } static int Sy { get { return GetSystemMetrics(77); } }
    static int Sw { get { return GetSystemMetrics(78); } } static int Sh { get { return GetSystemMetrics(79); } }

    static IntPtr Make(string kind, IntPtr parent, uint ex, uint style) { return CreateWindowExW(ex, kind, null, style, parent == IntPtr.Zero ? Sx : 0, parent == IntPtr.Zero ? Sy : 0, Sw, Sh, parent, IntPtr.Zero, IntPtr.Zero, IntPtr.Zero); }
    // The real one can be seen through. This one is small instead.
    static IntPtr Icons(IntPtr parent) { return CreateWindowExW(0, "SHELLDLL_DefView", null, 0x54000000, 0, 0, 60, 60, parent, IntPtr.Zero, IntPtr.Zero, IntPtr.Zero); }
    static void Build() {
        if (mode == "raised") { desk = Make("Progman", IntPtr.Zero, 0x200000, 0x92000000); host = desk; icons = Icons(desk); }
        else if (mode == "worker") { desk = Make("Progman", IntPtr.Zero, 0, 0x92000000); icons = Icons(desk); host = Make("WorkerW", desk, 0, 0x54000000); }
        else { desk = Make("Progman", IntPtr.Zero, 0, 0x92000000); host = Make("WorkerW", IntPtr.Zero, 0, 0x92000000); icons = Make("WorkerW", IntPtr.Zero, 0, 0x92000000); Make("SHELLDLL_DefView", icons, 0, 0x54000000); }
    }
    static void Pump() {
        SetThreadDesktop(desktop); pump = GetCurrentThreadId();
        foreach (var k in new[] { "Progman", "WorkerW", "SHELLDLL_DefView", "NfLarge" }) { var c = new Class { proc = proc, name = k }; RegisterClassW(ref c); }
        Build(); done.Set(); Msg m;
        while (GetMessageW(out m, IntPtr.Zero, 0, 0) > 0) {
            if (m.h == IntPtr.Zero && m.m == 0x8001) {
                switch ((int)m.w) {
                    case 1: large = CreateWindowExW(0, "NfLarge", null, 0x91CF0000, 0, 0, 500, 400, IntPtr.Zero, IntPtr.Zero, IntPtr.Zero, IntPtr.Zero); break;
                    case 2: DestroyWindow(large); break;
                    case 3: if (mode == "raised") { DestroyWindow(icons); icons = Icons(desk); } break;
                    case 4: if (icons != IntPtr.Zero && mode == "old") DestroyWindow(icons); if (mode == "old") DestroyWindow(host); DestroyWindow(desk); Build(); break;
                }
                done.Set();
            } else DispatchMessageW(ref m);
        }
    }
    static void Do(int what) { PostThreadMessageW(pump, 0x8001, (IntPtr)what, IntPtr.Zero); done.WaitOne(5000); }
    static string Kind(IntPtr h) { var s = new StringBuilder(256); GetClassNameW(h, s, 256); return s.ToString(); }
    static bool Ours(IntPtr h) { int p; GetWindowThreadProcessId(h, out p); return p == pid; }
    static List<IntPtr> Inside() { var o = new List<IntPtr>(); for (var h = GetWindow(host, 5); h != IntPtr.Zero; h = GetWindow(h, 2)) o.Add(h); return o; }
    static List<IntPtr> Players() { return Inside().FindAll(Ours); }
    static Bitmap Shot(IntPtr h) { R r; GetWindowRect(h, out r); var b = new Bitmap(Math.Max(r.Rt - r.L, 1), Math.Max(r.B - r.T, 1)); using (var g = Graphics.FromImage(b)) { var dc = g.GetHdc(); PrintWindow(h, dc, 2); g.ReleaseHdc(dc); } return b; }
    static string Name(Color c) { return c.R.ToString("X2") + c.G.ToString("X2") + c.B.ToString("X2"); }
    static IntPtr desktop;
    [DllImport("kernel32.dll")] static extern bool QueryProcessCycleTime(IntPtr p, out ulong c);
    static ulong Cycles(IntPtr p) { ulong c; QueryProcessCycleTime(p, out c); return c / 1000000; }

    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)] struct Device { public int cb; [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string name; [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 128)] public string text; public int flags; [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 128)] public string id; [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 128)] public string key; }
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern bool EnumDisplayDevicesW(string d, int i, ref Device o, int how);
    static int Main(string[] a) {
        if (a[0] == "screens") { SetProcessDpiAwarenessContext((IntPtr)(-4)); foreach (var q in System.Windows.Forms.Screen.AllScreens) { var d = new Device(); d.cb = Marshal.SizeOf(typeof(Device)); EnumDisplayDevicesW(q.DeviceName, 0, ref d, 1); Console.WriteLine(d.id + "\t" + q.Bounds.X + "," + q.Bounds.Y + " " + q.Bounds.Width + "x" + q.Bounds.Height); } return 0; }
        SetProcessDpiAwarenessContext((IntPtr)(-4)); mode = a[0];
        string name = "NfRite" + Process.GetCurrentProcess().Id; desktop = CreateDesktopW(name, IntPtr.Zero, IntPtr.Zero, 0, 0x10000000, IntPtr.Zero);
        if (desktop == IntPtr.Zero || !SetThreadDesktop(desktop)) { Console.WriteLine("no desktop"); return 2; }
        var t = new Thread(Pump); t.IsBackground = true; t.Start(); done.WaitOne(5000);
        var s = new Start { desktop = name }; s.cb = Marshal.SizeOf(typeof(Start)); Made made;
        if (!CreateProcessW(null, new StringBuilder("\"" + a[1] + "\""), IntPtr.Zero, IntPtr.Zero, false, 0, IntPtr.Zero, null, ref s, out made)) { Console.WriteLine("not started " + Marshal.GetLastWin32Error()); return 2; }
        pid = made.pid;
        try {
            for (int i = 2; i < a.Length; i++) {
                int k = a[i].IndexOf(':'); string step = k < 0 ? a[i] : a[i].Substring(0, k), v = k < 0 ? "" : a[i].Substring(k + 1); int[] n;
                switch (step) {
                    case "wait": Thread.Sleep(int.Parse(v)); break;
                    case "tree": Console.WriteLine("tree " + string.Join(" / ", Inside().ConvertAll(h => { R r; GetWindowRect(h, out r); return (Ours(h) ? "player" : Kind(h)) + (IsWindowVisible(h) ? "" : " unseen") + " " + r.L + "," + r.T + " " + (r.Rt - r.L) + "x" + (r.B - r.T); }))); break;
                    case "px": n = Array.ConvertAll(v.Split(','), int.Parse); var p = Players(); if (n[0] >= p.Count) { Console.WriteLine("px none"); break; } using (var b = Shot(p[n[0]])) { var o = "px"; for (int q = 1; q + 1 < n.Length; q += 2) o += " " + Name(b.GetPixel(n[q], n[q + 1])); Console.WriteLine(o); } break;
                    case "film": n = Array.ConvertAll(v.Split(','), int.Parse); var w = Stopwatch.StartNew(); var seen = new List<string>(); while (w.ElapsedMilliseconds < n[1]) { p = Players(); if (n[0] < p.Count) using (var b = Shot(p[n[0]])) { var c = Name(b.GetPixel(n[2], n[3])); if (seen.Count == 0 || seen[seen.Count - 1] != c) seen.Add(c); } Thread.Sleep(20); } Console.WriteLine("film " + string.Join(" ", seen)); break;
                    case "file": var f = v.Split(','); if (f[0] == "") File.Delete(f[1]); else File.Copy(f[0], f[1], true); if (f[0] != "") File.SetLastWriteTimeUtc(f[1], DateTime.UtcNow); break;
                    case "large": Do(1); break;
                    case "small": Do(2); break;
                    case "icons": Do(3); break;
                    case "host": Do(4); break;
                    case "shuffle": foreach (var h in Players()) SetWindowPos(h, IntPtr.Zero, 0, 0, 0, 0, 0x13); break;
                    case "again": Made twin; if (CreateProcessW(null, new StringBuilder("\"" + a[1] + "\""), IntPtr.Zero, IntPtr.Zero, false, 0, IntPtr.Zero, null, ref s, out twin)) Console.WriteLine(WaitForSingleObject(twin.process, 3000) == 0 ? "gave way" : "a second one"); break;
                    case "work": using (var z = Process.GetProcessById(pid)) Console.WriteLine("work " + z.TotalProcessorTime.TotalMilliseconds.ToString("0") + " cycles " + Cycles(z.Handle)); break;
                    case "memory": using (var z = Process.GetProcessById(pid)) Console.WriteLine("memory " + z.PrivateMemorySize64 / 1024 + " KB, set " + z.WorkingSet64 / 1024 + " KB, handles " + z.HandleCount + ", threads " + z.Threads.Count); break;
                    case "gone": Console.WriteLine(WaitForSingleObject(made.process, 3000) == 0 ? "gone" : "still there"); break;
                    default: Console.WriteLine("what is " + step); break;
                }
            }
        } catch (Exception e) { Console.WriteLine("trouble: " + e.Message); }
        if (WaitForSingleObject(made.process, 0) != 0) { TerminateProcess(made.process, 99); WaitForSingleObject(made.process, 2000); }
        uint code; GetExitCodeProcess(made.process, out code); Console.WriteLine("exit " + code); return 0;
    }
}
