# Builds build\rehearsal.exe: leech with its entry point swapped for one that works on a folder.
$root = Split-Path $PSScriptRoot
. "$root\env.ps1"
$src = "$root\build\rehearsal-src"
New-Item -ItemType Directory -Force "$src\apps\leech", "$src\lib\marrow", "$src\lib\litany" | Out-Null
Copy-Item "$root\workspace.blood" $src -Force
[IO.File]::WriteAllText("$src\workspace.blood", "Workspace { members: [`"lib/marrow`", `"lib/litany`", `"apps/leech`"] }`n")
Copy-Item "$root\lib\marrow\*.blood" "$src\lib\marrow" -Exclude '*_tests.blood' -Force
Copy-Item "$root\lib\litany\*.blood" "$src\lib\litany" -Exclude '*_tests.blood' -Force
Copy-Item "$root\apps\leech\*.blood" "$src\apps\leech" -Exclude '*_tests.blood', 'main.blood' -Force
Copy-Item "$root\tools\rehearsal\main.blood" "$src\apps\leech" -Force
Push-Location $src
try { blood --no-color build leech.main -o "$root\build\rehearsal.exe" --opt s --lto full } finally { Pop-Location }