# Has arteria read again and again, and shows whether memory or handles pile up. The programs run side by
# side, as nothing is timed. Takes about half a minute.
param([string[]]$Exe = @("$(Split-Path $PSScriptRoot)\build\arteria.exe"), [string[]]$Drive = @('C:', 'D:', 'Q:'), [int]$Rounds = 4, [int]$RoundSeconds = 4)
if (Get-Process VALORANT-Win64-Shipping, VALORANT -ErrorAction SilentlyContinue) { throw 'Valorant is running; try again later.' }
if (-not ('Nosferatile.Post' -as [type])) {
    Add-Type -Namespace Nosferatile -Name Post -MemberDefinition '[DllImport("user32.dll")] public static extern bool PostMessageW(System.IntPtr h, uint m, System.IntPtr w, System.IntPtr l);'
}
$all = foreach ($e in $Exe) {
    foreach ($d in $Drive) {
        $p = Start-Process $e $d -PassThru
        while ($p.MainWindowHandle -eq 0) { Start-Sleep -Milliseconds 10; $p.Refresh() }
        [pscustomobject]@{ p = $p; name = "$(Split-Path $e -Leaf) $d"; seen = @(); sent = 0; cpu = -1 }
    }
}
Start-Sleep -Seconds 3
foreach ($round in 0..$Rounds) {
    $clock = [Diagnostics.Stopwatch]::StartNew()
    while ($round -gt 0 -and $clock.Elapsed.TotalSeconds -lt $RoundSeconds) {
        foreach ($x in $all) {
            $x.p.Refresh()
            $cpu = $x.p.TotalProcessorTime.TotalMilliseconds
            # Still at work since the last look: leave it be.
            if ($cpu -ne $x.cpu) { $x.cpu = $cpu; continue }
            [void][Nosferatile.Post]::PostMessageW($x.p.MainWindowHandle, 0x100, [IntPtr]116, [IntPtr]::Zero)
            $x.sent++
        }
        Start-Sleep -Milliseconds 100
    }
    Start-Sleep -Milliseconds 2500
    foreach ($x in $all) { $x.p.Refresh(); $x.seen += "after $($x.sent): $([math]::Round($x.p.PrivateMemorySize64 / 1MB, 1)) MB, $($x.p.HandleCount) handles" }
}
foreach ($x in $all) {
    "$($x.name)  $($x.seen -join '  |  ')"
    [void][Nosferatile.Post]::PostMessageW($x.p.MainWindowHandle, 0x10, [IntPtr]::Zero, [IntPtr]::Zero)
    if (-not $x.p.WaitForExit(3000)) { $x.p.Kill() }
}
