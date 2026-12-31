# Times programs that draw a window: until it shows, until the point -At is no longer the background, and
# what that cost. Runs them in turn, one at a time. Pictures only the program's own window.
param([string[]]$Exe, [string[]]$Arguments = @('C:'), [int]$Rounds = 7, [int[]]$At = @(300, 300), [string]$Background = 'ff161618', [int]$Settle = 700)
if (Get-Process VALORANT-Win64-Shipping, VALORANT -ErrorAction SilentlyContinue) { throw 'Valorant is running; try again later.' }
Add-Type -AssemblyName System.Drawing
if (-not ('Nosferatile.Watch' -as [type])) {
    Add-Type -Namespace Nosferatile -Name Watch -MemberDefinition @'
[DllImport("user32.dll")] public static extern bool PrintWindow(System.IntPtr h, System.IntPtr dc, uint how);
[DllImport("user32.dll")] public static extern bool PostMessageW(System.IntPtr h, uint m, System.IntPtr w, System.IntPtr l);
[DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
'@
    [void][Nosferatile.Watch]::SetProcessDPIAware()
}
$found = @{}
foreach ($round in 0..$Rounds) {
    foreach ($e in $Exe) {
        $p = New-Object Diagnostics.Process
        $p.StartInfo = New-Object Diagnostics.ProcessStartInfo $e, ($Arguments -join ' ')
        $p.StartInfo.UseShellExecute = $false
        $clock = [Diagnostics.Stopwatch]::StartNew()
        [void]$p.Start()
        while ($p.MainWindowHandle -eq 0 -and $clock.ElapsedMilliseconds -lt 5000) { [Threading.Thread]::Sleep(1); $p.Refresh() }
        $shown = $clock.Elapsed.TotalMilliseconds
        $bmp = New-Object Drawing.Bitmap ($At[0] + 1), ($At[1] + 1)
        $drawn = $null
        while ($clock.ElapsedMilliseconds -lt 15000) {
            $g = [Drawing.Graphics]::FromImage($bmp); $dc = $g.GetHdc()
            [void][Nosferatile.Watch]::PrintWindow($p.MainWindowHandle, $dc, 2)
            $g.ReleaseHdc($dc); $g.Dispose()
            $name = $bmp.GetPixel($At[0], $At[1]).Name
            if ($name -ne $Background -and $name -ne 'ff000000' -and $name -ne '0' -and $name -ne 'ffffffff') { $drawn = $clock.Elapsed.TotalMilliseconds; break }
            [Threading.Thread]::Sleep(2)
        }
        $bmp.Dispose()
        [Threading.Thread]::Sleep($Settle)
        $p.Refresh()
        $row = [pscustomobject]@{ shown = $shown; drawn = $drawn; cpu = $p.TotalProcessorTime.TotalMilliseconds; private = $p.PrivateMemorySize64 / 1MB; peak = $p.PeakPagedMemorySize64 / 1MB; ws = $p.WorkingSet64 / 1MB }
        [void][Nosferatile.Watch]::PostMessageW($p.MainWindowHandle, 0x10, [IntPtr]::Zero, [IntPtr]::Zero)
        if (-not $p.WaitForExit(3000)) { $p.Kill() }
        # The first round only warms the caches.
        if ($round -gt 0) { if (-not $found[$e]) { $found[$e] = @() }; $found[$e] += $row }
    }
}
function Middle($v) { $s = @($v | Sort-Object); $s[[math]::Floor($s.Count / 2)] }
$Exe | ForEach-Object {
    $r = $found[$_]
    [pscustomobject]@{
        program = Split-Path $_ -Leaf; bytes = (Get-Item $_).Length
        window_ms = [math]::Round((Middle $r.shown)); map_ms = [math]::Round((Middle $r.drawn)); map_fastest = [math]::Round(($r.drawn | Measure-Object -Minimum).Minimum); map_slowest = [math]::Round(($r.drawn | Measure-Object -Maximum).Maximum)
        cpu_ms = [math]::Round((Middle $r.cpu)); private_MB = [math]::Round((Middle $r.private), 1); peak_MB = [math]::Round((Middle $r.peak), 1); ws_MB = [math]::Round((Middle $r.ws), 1)
    }
} | Format-Table -AutoSize | Out-String -Width 200
