# Builds a familiar whose stores ask a folder on this PC instead of GitHub, and which writes down what it would have
# opened in the browser or the editor. Nothing else is different; the program that is handed out has no such switch.
param([int]$Port = 48123)
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path $PSScriptRoot); $to = "$root\build\standin"; $exe = "$to\familiar.exe"; $utf8 = New-Object Text.UTF8Encoding $false
$from = Get-ChildItem "$root\apps\familiar", "$root\lib", $PSCommandPath -Recurse -File
if ((Test-Path $exe) -and -not ($from | Where-Object LastWriteTime -gt (Get-Item $exe).LastWriteTime)) { return }
. "$root\env.ps1"
foreach ($d in 'apps', 'lib') { if (Test-Path "$to\$d") { Remove-Item -Recurse -Force "$to\$d" } }
New-Item -ItemType Directory -Force "$to\apps" | Out-Null
Copy-Item "$root\workspace.blood" $to; Copy-Item -Recurse "$root\lib" "$to\lib"; Copy-Item -Recurse "$root\apps\familiar" "$to\apps\familiar"
[IO.File]::WriteAllText("$to\workspace.blood", ([IO.File]::ReadAllText("$to\workspace.blood") -replace ', "probes/\*"'), $utf8)
$notes = "$to\notes.cmd".Replace('\', '\\')
function Set-Text($name, $pairs) { $f = "$to\apps\familiar\$name.blood"; $x = [IO.File]::ReadAllText($f); foreach ($p in $pairs) { if (-not $x.Contains($p[0])) { throw "$name has no: $($p[0])" }; $x = $x.Replace($p[0], $p[1]) }; [IO.File]::WriteAllText($f, $x, $utf8) }
Set-Text 'barter' @(@('"https://raw.githubusercontent.com/HuhDept/WinRust/main/"', "`"http://127.0.0.1:$Port/`""), @('"https://raw.githubusercontent.com/"', "`"http://127.0.0.1:$Port/github/`""))
Set-Text 'courier' @(@('if !marrow.starts(url, "https://") { return false }', 'if !marrow.starts(url, "http://") { return false }'), @('let rest = url.window(16, url.len - 16)', 'let rest = url.window(14, url.len - 14)'), @('0, 0, 0, 0x80_0000)', '0, 0, 0, 0)'))
Set-Text 'vials' @(, @('marrow.starts(v, "https://")', 'marrow.starts(v, "http://")'))
Set-Text 'thrall' @(, @('let _ = visage.Gui.run(0, .None, what.sealed(), .None, .None, 1)', 'let to = litany.whereabouts("APPDATA"); to.write("\\visited.txt"); let raw = marrow.Vein.open(what.len * 2 + 64); narrow(what, mut raw); let _ = enshrine(to, raw)'))
Set-Text 'parlour' @(@('"notepad.exe \""', "`"$notes \`"`""), @('parcel(OPEN, 0, 0, v,', 'parcel(VISIT, 0, 0, v,'))
[IO.File]::WriteAllText("$to\notes.cmd", "@echo %*>> `"%APPDATA%\noted.txt`"`r`n", $utf8)
Push-Location $to
try { $said = blood --no-color build familiar.main -o $exe --opt s --lto full; if ($LASTEXITCODE) { throw ($said -join "`n") } } finally { Pop-Location }
& "$root\tools\litany.ps1" -App familiar -Exe $exe | Out-Null