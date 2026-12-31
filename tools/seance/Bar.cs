// Plays the bar (nf-bar.exe), the taskbar (nf-taskbar.exe) or a launcher (anything else), by its own file name.
using System; using System.IO; using System.Threading; using System.Runtime.InteropServices; using System.Diagnostics;
static class Bar {
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern IntPtr FindWindowW(string c, string t);
    [DllImport("user32.dll")] static extern bool ShowWindow(IntPtr h, int how);
    [DllImport("kernel32.dll")] static extern void ExitProcess(uint code);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern ushort RegisterClassW(ref Class c);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern IntPtr CreateWindowExW(uint ex, string c, string t, uint style, int x, int y, int w, int h, IntPtr p, IntPtr m, IntPtr i, IntPtr l);
    [DllImport("user32.dll")] static extern IntPtr DefWindowProcW(IntPtr h, uint m, IntPtr w, IntPtr l);
    [DllImport("user32.dll")] static extern int GetMessageW(out Msg m, IntPtr h, uint a, uint b);
    [DllImport("user32.dll")] static extern IntPtr DispatchMessageW(ref Msg m);
    delegate IntPtr Proc(IntPtr h, uint m, IntPtr w, IntPtr l);
    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)] struct Class { public uint style; public Proc proc; public int a, b; public IntPtr inst, icon, cursor, brush; public string menu, name; }
    [StructLayout(LayoutKind.Sequential)] struct Msg { public IntPtr h; public uint m; public IntPtr w, l; public uint t; public int x, y; }
    static Proc keep = DefWindowProcW;
    static void Main(string[] args) {
        string me = Process.GetCurrentProcess().MainModule.FileName, dir = Path.GetDirectoryName(me), name = Path.GetFileNameWithoutExtension(me);
        if (name == "nf-taskbar") {
            var c = new Class { proc = keep, name = "NfTaskbar" }; RegisterClassW(ref c);
            CreateWindowExW(0x08000080, "NfTaskbar", "", 0x80000000, 0, 0, 0, 0, IntPtr.Zero, IntPtr.Zero, IntPtr.Zero, IntPtr.Zero);
            Msg m; while (GetMessageW(out m, IntPtr.Zero, 0, 0) > 0) DispatchMessageW(ref m);
        } else if (name == "nf-bar") {
            string[] plan = File.ReadAllText(Path.Combine(dir, "plan.txt")).Split(' '); // exit code, milliseconds, whether --restore works
            if (args.Length == 1 && args[0] == "--restore") {
                File.AppendAllText(Path.Combine(dir, "restores.txt"), "x");
                if (plan[2] == "yes") ShowWindow(FindWindowW("NfTaskbar", null), 5);
                return;
            }
            File.AppendAllText(Path.Combine(dir, "starts.txt"), "x");
            Thread.Sleep(int.Parse(plan[1]));
            ExitProcess(Convert.ToUInt32(plan[0], 16));
        } else Thread.Sleep(60000);
    }
}
