# Times programs side by side, taking turns so that drive caching and background load hit all alike.
# Reports medians. Time is the kernel's own start-to-exit time; memory is the kernel's peak count.
param([string[]]$Exe, [string[]]$Arguments = @('D:', '--json'), [int]$Rounds = 9)
if (Get-Process VALORANT-Win64-Shipping, VALORANT -ErrorAction SilentlyContinue) { 'Valorant is running: not measuring.'; exit 3 }
foreach ($e in $Exe) { if (-not (Test-Path $e)) { "missing: $e"; exit 2 } }
Add-Type -TypeDefinition @"
using System; using System.Diagnostics; using System.Runtime.InteropServices;
public static class Meter {
  [StructLayout(LayoutKind.Sequential)] struct Mem { public uint cb, faults; public UIntPtr peakWs, ws, a, b, c, d, pagefile, peakPagefile; }
  [DllImport("kernel32.dll", EntryPoint="K32GetProcessMemoryInfo")] static extern bool Info(IntPtr h, out Mem m, uint cb);
  [DllImport("kernel32.dll")] static extern bool QueryProcessCycleTime(IntPtr h, out ulong c);
  [DllImport("kernel32.dll")] static extern bool GetProcessTimes(IntPtr h, out long c, out long e, out long k, out long u);
  public static double[] Run(string exe, string args) {
    var s = new ProcessStartInfo(exe, args) { UseShellExecute = false, CreateNoWindow = true, RedirectStandardOutput = true, RedirectStandardError = true };
    using (var p = Process.Start(s)) {
      var h = p.Handle; p.ErrorDataReceived += delegate {}; p.BeginErrorReadLine(); p.StandardOutput.ReadToEnd(); p.WaitForExit();
      Mem m; Info(h, out m, (uint)Marshal.SizeOf(typeof(Mem))); long c, e, k, u; GetProcessTimes(h, out c, out e, out k, out u); ulong y; QueryProcessCycleTime(h, out y);
      return new double[] { (e - c) / 1e4, y / 1e6, m.peakWs.ToUInt64() / 1048576.0, m.peakPagefile.ToUInt64() / 1048576.0, p.ExitCode };
    } } }
"@
$runs = @{}; foreach ($e in $Exe) { $runs[$e] = New-Object Collections.ArrayList }
for ($i = -1; $i -lt $Rounds; $i++) { foreach ($e in $Exe) { $r = [Meter]::Run($e, ($Arguments -join ' ')); if ($i -ge 0) { [void]$runs[$e].Add($r) } } }
function Mid($e, $n) { $v = @($runs[$e] | ForEach-Object { $_[$n] } | Sort-Object); $v[[int][math]::Floor($v.Count / 2)] }
"args: $Arguments, $Rounds rounds after one warm-up"
$Exe | ForEach-Object { $e = $_; $t = @($runs[$e] | ForEach-Object { $_[0] } | Sort-Object)
    [pscustomobject]@{ program = Split-Path $e -Leaf; bytes = (Get-Item $e).Length; ms = [math]::Round((Mid $e 0), 1); fastest = [math]::Round($t[0], 1); slowest = [math]::Round($t[-1], 1); Mcycles = [math]::Round((Mid $e 1), 1); peak_ws_MB = [math]::Round((Mid $e 2), 1); peak_private_MB = [math]::Round((Mid $e 3), 1); exit = $runs[$e][0][4] } } | Format-Table -AutoSize | Out-String -Width 200