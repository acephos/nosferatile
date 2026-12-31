# Checks, tests and builds everything into build\. Uses only the tools in toolchain\.
. "$PSScriptRoot\env.ps1"
Push-Location $PSScriptRoot
try {
    blood --no-color check; if ($LASTEXITCODE) { exit $LASTEXITCODE }
    blood --no-color test; if ($LASTEXITCODE) { exit $LASTEXITCODE }
    foreach ($app in Get-ChildItem apps -Directory) {
        $exe = "build\$($app.Name).exe"
        # Twice the speed for 3.5 KB. The others would only grow.
        Set-Inlining $(if ($app.Name -eq 'bloodhound') { 68 } else { 0 })
        blood --no-color build "$($app.Name).main" -o $exe --opt s --lto full
        if ($LASTEXITCODE) { exit $LASTEXITCODE }
        # Programs with a window get an icon.
        if (Select-String -Path "$($app.FullName)\package.blood" -Pattern 'SUBSYSTEM:WINDOWS' -Quiet) { & "$PSScriptRoot\tools\drop.ps1" -Exe $exe }
        # What it says in the other languages.
        if (Test-Path "$($app.FullName)\litany.txt") { & "$PSScriptRoot\tools\litany.ps1" -App $app.Name -Exe $exe; if ($LASTEXITCODE) { exit $LASTEXITCODE } }
    }
} finally { Set-Inlining 0; Pop-Location }
