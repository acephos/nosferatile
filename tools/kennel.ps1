# Checks bloodhound: its answers against the original's, page by page, and its service against a folder in which
# files come, go and change names. The service gets a pipe of its own and is ended again; nothing is installed.
# -Flood also makes enough files for it to read the drive again.
param([string]$Exe = "$(Split-Path $PSScriptRoot)\build\bloodhound.exe", [string]$Old = "$(Split-Path $PSScriptRoot)\baseline\rs.exe", [switch]$Flood)
if (Get-Process VALORANT* -ErrorAction SilentlyContinue) { 'Valorant is running.'; exit 3 }
$ErrorActionPreference = 'Stop'
[Console]::OutputEncoding = [Text.Encoding]::UTF8
$script:right = 0; $script:wrong = 0
function Assert-That($what, $ok) { if ($ok) { $script:right++ } else { $script:wrong++; "WRONG: $what" } }
# Without a service bloodhound reads the drive itself and would be right all the same.
function Ask([string]$exe, [string[]]$q) { if ($den.HasExited) { throw "the service has ended before: $q" }; , @(& $exe @q 2>$null | Where-Object { $_ }) }
function Get-All([string]$exe, [string[]]$q) {
    $all = New-Object Collections.Generic.List[string]
    for ($page = 1; $page -le 12; $page++) {
        $o = Ask $exe $(if ($page -gt 1) { $q[0, 1] + "page:$page" + $q[2..9] } else { $q })
        $all.AddRange([string[]]@($o | Where-Object { $_ -notmatch '^\.\.\. \d+ more' }))
        if (-not ($o[-1] -match '^\.\.\. \d+ more')) { break }
    }
    , $all
}

$home1 = "$(Split-Path $PSScriptRoot)\build\kennel"
if (Test-Path $home1) { Remove-Item -Recurse -Force $home1 }
New-Item -ItemType Directory $home1 | Out-Null
$den = Start-Process $Exe '-d D --serve' -PassThru -WindowStyle Hidden
try {
    for ($i = 0; $i -lt 200 -and -not (Test-Path '\\.\pipe\bloodhound-D') -and -not $den.HasExited; $i++) { Start-Sleep -Milliseconds 50 }
    Assert-That 'the service starts' (-not $den.HasExited)

    # The same files as the original, on the same drive. What changes meanwhile is asked about twice.
    foreach ($q in @('-d D *.blood'), @('-d D marrow'), @('-d D *.mp3'), @('-d D readme'), @('-d D git exe'), @('-d D ?????.dll'), @('-d D *ma*w*.b*d'), @("-d D $([char]0xE9)"), @("-d D ROS$([char]0xE9)"), @('-d D page'), @('-d D zzqqxx')) {
        $words = $q -split ' '
        $a = Get-All $Exe $words; $b = Get-All $Old $words
        $diff = @(Compare-Object @($a | Sort-Object -Unique) @($b | Sort-Object -Unique) -CaseSensitive -ErrorAction SilentlyContinue)
        if ($diff.Count) { $a = Get-All $Exe $words; $b = Get-All $Old $words; $diff = @(if ($a.Count -and $b.Count) { Compare-Object @($a | Sort-Object -Unique) @($b | Sort-Object -Unique) -CaseSensitive } else { $a; $b }) }
        Assert-That "'$q': $($a.Count) against $($b.Count); $(($diff | Select-Object -First 4 | ForEach-Object { "$($_.SideIndicator) $($_.InputObject)" }) -join ' ; ')" ($diff.Count -eq 0)
        Assert-That "'$q': nothing twice" (@($a | Sort-Object -Unique -CaseSensitive).Count -eq $a.Count)
    }

    # Changes, each seen by the very next question.
    $t = "nfkennel$(Get-Random)"
    function Find($word) { Ask $Exe @('-d', 'D', $word) }
    Assert-That 'nothing yet' ((Find $t).Count -eq 0)
    Set-Content "$home1\$t-one.txt" 'x'; Assert-That 'made' ((Find $t) -join '|' -eq "$home1\$t-one.txt")
    Rename-Item "$home1\$t-one.txt" "$t-two.txt"; Assert-That 'renamed' ((Find $t) -join '|' -eq "$home1\$t-two.txt")
    New-Item -ItemType Directory "$home1\$t-folder" | Out-Null
    Move-Item "$home1\$t-two.txt" "$home1\$t-folder"; Assert-That 'moved' ((Find "$t-two") -join '|' -eq "$home1\$t-folder\$t-two.txt")
    Rename-Item "$home1\$t-folder" "$t-other"; Assert-That 'folder renamed' ((Find "$t-two") -join '|' -eq "$home1\$t-other\$t-two.txt")
    New-Item -ItemType HardLink "$home1\$t-link.txt" -Value "$home1\$t-other\$t-two.txt" | Out-Null
    Assert-That 'linked' (((Find "$t-link") -join '|' -eq "$home1\$t-link.txt") -and (Find "$t-two").Count -eq 1)
    Remove-Item "$home1\$t-link.txt"; Assert-That 'link gone, file not' ((Find "$t-link").Count -eq 0 -and (Find "$t-two").Count -eq 1)
    New-Item -ItemType HardLink "$home1\$t-link.txt" -Value "$home1\$t-other\$t-two.txt" | Out-Null
    Remove-Item "$home1\$t-other\$t-two.txt"; Assert-That 'file gone, link not' ((Find "$t-link").Count -eq 1 -and (Find "$t-two").Count -eq 0)
    Remove-Item -Recurse "$home1\$t-other"; Remove-Item "$home1\$t-link.txt"; Assert-That 'all gone' ((Find $t).Count -eq 0)
    $odd = "$t $([char]0xD83D)$([char]0xDC3A) $([char]0x4E00)$([char]0xE9).txt"; Set-Content -LiteralPath "$home1\$odd" 'x'
    Assert-That 'odd letters' ((Find $t) -join '|' -eq "$home1\$odd")
    1..400 | ForEach-Object { [IO.File]::WriteAllText("$home1\$t-many-$_.tmp", '') }
    $p1 = Find "$t-many"; Assert-That "many: $($p1.Count), $($p1[-1])" ($p1.Count -eq 201 -and $p1[-1] -eq '... 200 more (page:2)')
    $p2 = Ask $Exe @('-d', 'D', "$t-many", 'page:2'); Assert-That "page 2: $($p2.Count)" ($p2.Count -eq 200 -and @($p1[0..199] + $p2 | Sort-Object -Unique).Count -eq 400)
    Remove-Item "$home1\$t-many-*"; Assert-That 'many gone' ((Find "$t-many").Count -eq 0)
    if ($Flood) {
        $den.Refresh(); $before = $den.TotalProcessorTime.TotalMilliseconds
        1..21000 | ForEach-Object { [IO.File]::WriteAllText("$home1\$t-flood-$_", '') }
        $f = Find "$t-flood"; Assert-That "flood: $($f[-1])" ($f[-1] -eq '... 20800 more (page:2)')
        [IO.Directory]::Delete($home1, $true); New-Item -ItemType Directory $home1 | Out-Null
        Assert-That 'flood gone' ((Find "$t-flood").Count -eq 0)
        $den.Refresh(); "the flood took the service $([math]::Round($den.TotalProcessorTime.TotalMilliseconds - $before)) ms"
    }

    # A caller that says nothing, one that lies about the length, and one that leaves early.
    foreach ($what in 'silent', 'liar', 'gone') {
        $pipe = New-Object IO.Pipes.NamedPipeClientStream '.', 'bloodhound-D', 'InOut'; $pipe.Connect(3000)
        if ($what -eq 'liar') { $pipe.Write([BitConverter]::GetBytes([uint64]::MaxValue), 0, 8) }
        if ($what -eq 'gone') { $pipe.Write([BitConverter]::GetBytes([uint64]2) + 101, 0, 9) }
        if ($what -ne 'silent') { $pipe.Dispose() }
        $o = Ask $Exe @('-d', 'D', 'workspace.blood'); Assert-That "after a $what caller" ($o -contains "$(Split-Path $PSScriptRoot)\workspace.blood")
        $pipe.Dispose()
    }
    $den.Refresh(); $cpu = $den.TotalProcessorTime.TotalMilliseconds; Start-Sleep 5; $den.Refresh()
    "the service: $([math]::Round($den.PrivateMemorySize64 / 1MB, 1)) MB private, $($den.HandleCount) handles, $([math]::Round($den.TotalProcessorTime.TotalMilliseconds - $cpu)) ms of processor in 5 idle seconds"
    $rs = @(Get-CimInstance Win32_Process -Filter "Name='rs.exe'" | Where-Object { $_.CommandLine -match '-d D --serve' }); if ($rs) { "the original's: $([math]::Round($rs[0].PrivatePageCount / 1MB, 1)) MB private, $($rs[0].HandleCount) handles" }
    Assert-That 'still alive' (-not $den.HasExited)
} finally {
    if (-not $den.HasExited) { $den.Kill() }
    if (Test-Path $home1) { Remove-Item -Recurse -Force $home1 }
}
"$script:right right, $script:wrong wrong"
if ($script:wrong) { exit 1 }
