# Building

`build.ps1` checks, tests and builds everything into `build\`:

    .\build.ps1

It uses only the tools in `toolchain\`, which isn't in git. Nothing is installed and the system's PATH stays as it is. It takes
Windows 10 or 11 on x64 and Windows PowerShell 5.1.

## Setting up the toolchain

Three downloads go to `toolchain\downloads`. Their SHA-256 sums are those of the files used here.

| File | From | SHA-256 |
|---|---|---|
| `blood-0.0.28-windows-x86_64.zip` | [Blood](https://github.com/anomalyco/blood/releases) | `096ab95093b94792736121437f43f5eed7a240d14030196c126db79dd1f6aa0b` |
| `LLVM-23.1.7-win64.msi` | [LLVM](https://github.com/llvm/llvm-project/releases/tag/llvmorg-23.1.7) | `cd0b22824b56c238f1049d87d62e849469b1cc8e8101b594e1d96d66d12ddbac` |
| `xwin-0.10.0-x86_64-pc-windows-msvc.tar.gz` | [xwin](https://github.com/Jake-Shadle/xwin/releases/tag/0.10.0) | `96e83665ef5c1406aabd0be603a8d08e67e604f36fda630b6807ee948a614e26` |

Git is only needed to fetch the project. A copy unpacked to `toolchain\git` is used if there is one.

Then, in the project's folder:

```powershell
$t = "$PWD\toolchain"
'blood', 'xwin', 'llvm' | ForEach-Object { New-Item -ItemType Directory -Force "$t\$_" | Out-Null }
tar.exe -xf "$t\downloads\blood-0.0.28-windows-x86_64.zip" -C "$t\blood"
tar.exe -xf "$t\downloads\xwin-0.10.0-x86_64-pc-windows-msvc.tar.gz" -C "$t\xwin"
# Unpacks LLVM without installing it.
Start-Process msiexec.exe -Wait -ArgumentList '/a', "`"$t\downloads\LLVM-23.1.7-win64.msi`"", '/qn', "TARGETDIR=`"$t\llvm`""
```

xwin fetches Microsoft's C runtime and Windows SDK 10.0.26100 from Microsoft, and first asks whether you accept their terms:

```powershell
& "$t\xwin\xwin-0.10.0-x86_64-pc-windows-msvc\xwin.exe" --arch x86_64 --cache-dir "$t\xwin-cache" splat --disable-symlinks --preserve-ms-arch-notation --use-winsysroot-style --output "$t\winsdk"
```

Blood keeps its cache in a folder beside the project, named like it with `-cache` added, as it refuses one inside a git
checkout.

## While working on it

`. .\env.ps1` puts the toolchain into the PATH of that one PowerShell window. Then `blood check` and `blood test` work as
usual. A program built by hand needs two more steps to get its icon and its languages:

```powershell
. .\env.ps1
blood build sigil.main -o build\sigil.exe --opt s --lto full
tools\drop.ps1 -Exe build\sigil.exe
tools\litany.ps1 -App sigil -Exe build\sigil.exe
```

`tools\litany.ps1` fails if a text is missing in any language. English costs nothing there: the others are only unpacked
when wanted.

## Tests beyond the unit tests

The scripts in `tools\` say in their first lines what they do. Most run the programs on a desktop out of sight, with made-up
settings and files. `looks.ps1` tries all 15 languages and several looks.

- The scripts were written for one PC. Some expect an NTFS drive D: with the project on it, and administrator rights.
- They stop when VALORANT is running, so as not to disturb the game or its guard.
- Those that build something (`seance`, `gag`) share the compiler's settings file: run them one after the other.
- To compare with the originals, install WinRust 0.9.1; `tools\carve.ps1` copies its programs into `baseline\` (also not in
  git). It only reads.
