# transfusion

HTTPS artifact downloader, signed manifest & SHA-256 verifier, semver rollback guard, and crash-safe atomic binary swapper.

    build\transfusion.exe --dev-download <run_id> <artifact_id>
    build\transfusion.exe --sha256 <file>
    build\transfusion.exe --verify <file> <sha256>
    build\transfusion.exe --verify-manifest <manifest> <dir>
    build\transfusion.exe --swap <new> <target>
    build\transfusion.exe --recover <target>

## What it does

- **Dev artifact download (`--dev-download`):** Acquires the user's GitHub token via unelevated `git credential fill` (Git Credential Manager), downloads the Actions artifact zip over TLS (`WinHttpOpen` + `WINHTTP_FLAG_SECURE`, port 443), writes the archive atomically (`.tmp` + `MoveFileExW`), hashes it with Windows CNG (`bcrypt` via `lib/signet`), and writes newline-sanitized `last-download.txt` and 7-field `last-download-status.txt`.
- **Manifest & hash verification (`--sha256`, `--verify`, `--verify-manifest`):** Parses `winrust-manifest 1` files, enforces strict filename safety (plain `.exe` only; rejects `..`, slashes, colons, non-executables), verifies every file in a staging directory via SHA-256, and enforces monotonic version checks (`ACT_ROLLBACK` / `ACT_UP_TO_DATE` / `ACT_PROCEED`).
- **Crash-safe atomic swap & recovery (`--swap`, `--recover`):** Stages `<target>.new`, renames live `<target>` to `<target>.old`, then renames `<target>.new` into `<target>` (rolling `<target>.old` back on failure). If interrupted between renames, `--recover` restores `<target>.old` to `<target>`.
- **15 languages:** Embedded translations via `litany` (`en` + 14 languages).

## Measured (Windows 11, `--opt s --lto full`, 15 languages)

| Metric | `transfusion.exe` |
| --- | --- |
| Binary size | **61,440 B** |
| `--sha256` wall time (median of 5) | **5.4 ms** |
| Unit tests (`blood test apps\transfusion`) | **2/2 passed** |
| Translations (`tools\litany.ps1 -App transfusion -Check`) | **12 texts in 14 languages** |

## Scope & caveats

- NIST SHA-256 vector, positive ID validation, newline-sanitized status formatting, JSON field extraction, manifest parsing, path-traversal refusal, semver rollback protection, directory manifest verification, and real file-level atomic swap + interrupted recovery are verified by automated unit tests on an isolated temporary directory (`%TEMP%\zz-nosferatile-transfusion`, cleaned up immediately).
- Live `--dev-download` against GitHub Actions requires an authenticated Git Credential Manager session and network access; it is not executed against remote endpoints during automated offline testing.
