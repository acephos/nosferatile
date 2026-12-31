# Dot-source this to use the project's own toolchain: . .\env.ps1
# Changes this PowerShell window only; nothing is installed or added to the system PATH.
$tc = Join-Path $PSScriptRoot 'toolchain'
$vc = (Get-ChildItem "$tc\winsdk\VC\Tools\MSVC" -Directory | Select-Object -First 1).FullName
$sdk = "$tc\winsdk\Windows Kits\10"
$ver = (Get-ChildItem "$sdk\Lib" -Directory | Select-Object -First 1).Name
$env:PATH = "$tc\blood\bin;$tc\llvm\LLVM\bin;$tc\git\cmd;$env:PATH"
$env:LIB = "$vc\lib\x64;$sdk\Lib\$ver\ucrt\x64;$sdk\Lib\$ver\um\x64"
$env:INCLUDE = "$vc\include;$sdk\Include\$ver\ucrt;$sdk\Include\$ver\um;$sdk\Include\$ver\shared"
$env:BLOOD_CC = "$tc\llvm\LLVM\bin\clang.exe"
$env:BLOOD_LLVM_BIN = "$tc\llvm\LLVM\bin"
# Blood refuses a cache inside a git checkout, so it sits beside the project.
# Built for size, clang stops putting even Blood's one-instruction memory reads in place once a program has many of them:
# bloodhound's search took three times as long. Blood passes no options on, but clang reads this file. Blood doesn't see
# it either, so each limit has a cache of its own. 0 is clang's own limit.
function Set-Inlining([int]$Limit) {
    $file = "$PSScriptRoot\toolchain\llvm\LLVM\bin\clang.cfg"
    $base = "-Wno-unused-command-line-argument`n-ffunction-sections`n-fdata-sections`n"
    if ($Limit) {
        [IO.File]::WriteAllText($file, $base + "-mllvm`n-inline-threshold=$Limit`n-Wl,-mllvm:-inline-threshold=$Limit`n")
    } else {
        [IO.File]::WriteAllText($file, $base)
    }
    $env:BLOOD_CACHE_DIR = "$PSScriptRoot-cache" + $(if ($Limit) { "\inline-$Limit" })
}
Set-Inlining 0
