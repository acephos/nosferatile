# Starts a program, saves pictures of its own window only (never the screen), and closes it again.
# Keys: virtual-key codes posted to the window between pictures. Clicks: "x,y" posted the same way.
param([string]$Exe, [string]$Arguments = '', [string]$Out, [int]$Wait = 3000, [string[]]$Steps = @())
if (Get-Process VALORANT-Win64-Shipping, VALORANT -ErrorAction SilentlyContinue) { throw 'Valorant is running' }
Add-Type -AssemblyName System.Drawing
Add-Type -TypeDefinition @"
using System; using System.Text; using System.Runtime.InteropServices; using System.Collections.Generic;
public static class Portrait {
  public delegate bool Each(IntPtr h, IntPtr p);
  [DllImport("user32.dll")] public static extern bool EnumWindows(Each f, IntPtr p);
  [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out int pid);
  [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out R r);
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr dc, uint how);
  [DllImport("user32.dll")] public static extern bool PostMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetWindowTextW(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetClassNameW(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
  public struct R { public int L, T, Rt, B; }
  public static List<IntPtr> Of(int pid) { var o = new List<IntPtr>(); EnumWindows((h, p) => { int q; GetWindowThreadProcessId(h, out q); if (q == pid && IsWindowVisible(h)) o.Add(h); return true; }, IntPtr.Zero); return o; }
  public static string Title(IntPtr h) { var s = new StringBuilder(512); GetWindowTextW(h, s, 512); var c = new StringBuilder(256); GetClassNameW(h, c, 256); return c + " | " + s; }
}
"@
[Portrait]::SetProcessDPIAware() | Out-Null
$start = @{ FilePath = $Exe; PassThru = $true }; if ($Arguments) { $start.ArgumentList = $Arguments }
$p = Start-Process @start
try {
    $clock = [Diagnostics.Stopwatch]::StartNew(); $all = @()
    while ($clock.ElapsedMilliseconds -lt 10000 -and -not $all.Count -and -not $p.HasExited) { Start-Sleep -Milliseconds 50; $all = @([Portrait]::Of($p.Id)) }
    if (-not $all.Count) { "no window; exited: $($p.HasExited)"; return }
    "window after $($clock.ElapsedMilliseconds) ms: $([Portrait]::Title($all[0]))"
    Start-Sleep -Milliseconds $Wait
    $h = $all[0]; $n = 0
    foreach ($step in @('') + $Steps) {
        if ($step -match '^wheel(up|down)@(\d+),(\d+)$') {
            # The wheel speaks in screen coordinates.
            $r = New-Object Portrait+R; [Portrait]::GetWindowRect($h, [ref]$r) | Out-Null
            $turn = if ($Matches[1] -eq 'up') { 120 } else { -120 }
            [Portrait]::PostMessageW($h, 0x20A, [IntPtr]([int64]$turn * 65536), [IntPtr]((($r.T + [int]$Matches[3]) -shl 16) -bor ($r.L + [int]$Matches[2]))) | Out-Null
        } elseif ($step -match '^(\w+)@(\d+),(\d+)$') {
            $at = [IntPtr](([int]$Matches[3] -shl 16) -bor [int]$Matches[2])
            $m = @{ left = 0x201, 0x202; right = 0x204, 0x205; double = 0x203, 0x202; move = , 0x200 }[$Matches[1]]
            foreach ($x in $m) { [Portrait]::PostMessageW($h, $x, [IntPtr]0, $at) | Out-Null }
        } elseif ($step) { foreach ($x in 0x100, 0x101) { [Portrait]::PostMessageW($h, $x, [IntPtr][int]$step, [IntPtr]0) | Out-Null } }
        if ($step) { Start-Sleep -Milliseconds 700 }
        $r = New-Object Portrait+R; [Portrait]::GetWindowRect($h, [ref]$r) | Out-Null
        $b = New-Object Drawing.Bitmap ($r.Rt - $r.L), ($r.B - $r.T); $g = [Drawing.Graphics]::FromImage($b); $dc = $g.GetHdc()
        [Portrait]::PrintWindow($h, $dc, 2) | Out-Null; $g.ReleaseHdc($dc); $g.Dispose(); $b.Save("$Out-$n.png"); $b.Dispose()
        "$Out-$n.png $($r.Rt - $r.L)x$($r.B - $r.T) step '$step' title: $([Portrait]::Title($h)); windows: $(@([Portrait]::Of($p.Id)).Count)"; $n++
    }
    $p.Refresh(); "private $([math]::Round($p.PrivateMemorySize64/1MB,1)) MB, working set $([math]::Round($p.WorkingSet64/1MB,1)) MB, processor $([int]$p.TotalProcessorTime.TotalMilliseconds) ms"
} finally {
    foreach ($h in [Portrait]::Of($p.Id)) { [Portrait]::PostMessageW($h, 0x10, [IntPtr]0, [IntPtr]0) | Out-Null }
    if (-not $p.WaitForExit(3000)) { $p.Kill() }
}