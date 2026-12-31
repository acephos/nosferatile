# Prints a test picture to a PDF file with bloodmoon's own code, and has it write a desktop background without
# setting it. Looks at the background itself; the PDF is for looking at.
. "$(Split-Path $PSScriptRoot)\env.ps1"
$env:NF_PRESS = "$(Split-Path $PSScriptRoot)\build\press"
New-Item -ItemType Directory -Force $env:NF_PRESS | Out-Null
Remove-Item "$env:NF_PRESS\printed.pdf", "$env:NF_PRESS\background.bmp" -ErrorAction SilentlyContinue
Push-Location (Split-Path $PSScriptRoot)
try { blood --no-color test apps/bloodmoon } finally { Pop-Location }
if ($LASTEXITCODE) { exit 1 }
Add-Type -AssemblyName System.Drawing
$b = [Drawing.Bitmap]::FromFile("$env:NF_PRESS\background.bmp")
$seen = "$($b.Width)x$($b.Height) " + (@(300, 5), @(595, 150), @(300, 295), @(5, 150), @(300, 150) | ForEach-Object { $b.GetPixel($_[0], $_[1]).Name }) -join ' '
$b.Dispose()
if ($seen -ne '601x300 ffff0000 ff00ff00 ff0000ff ffffff00 ff000000') { "WRONG background: $seen"; exit 1 }
if (-not (Get-Service Spooler -ErrorAction SilentlyContinue)) { 'background right; printing NOT tested: this Windows has no print service'; exit 0 }
for ($i = 0; $i -lt 50 -and -not (Test-Path "$env:NF_PRESS\printed.pdf"); $i++) { Start-Sleep -Milliseconds 100 }
Start-Sleep -Milliseconds 500
"background right; printed.pdf: $((Get-Item "$env:NF_PRESS\printed.pdf").Length) bytes"