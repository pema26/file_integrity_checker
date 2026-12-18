# File Integrity Checker

A C++17 command-line project for detecting changes to files in a directory using SHA-256. The goal is to compare a directory against a saved baseline so changes to research data, project files or backups are easier to spot.

Use `snapshot` to record a directory's file hashes and `verify` to compare the directory with that baseline. Run `--help` for the command list and `--version` for the application version.

## Build and run on Windows

Use Visual Studio with the **Desktop development with C++** workload, CMake and vcpkg. Run these commands from the repository root in Developer PowerShell for Visual Studio. The first configure installs the dependencies pinned in `vcpkg.json`. Building OpenSSL from source can take several minutes.

```powershell
$vcpkgRoot = Split-Path -Parent (Get-Command vcpkg).Source
cmake -S . -B build/sha256 -A x64 "-DCMAKE_TOOLCHAIN_FILE=$vcpkgRoot/scripts/buildsystems/vcpkg.cmake"
cmake --build build/sha256 --config Debug
```

Running with no arguments prints `File Integrity Checker`. To hash a file, pass its path.

```powershell
.\build\sha256\Debug\file_integrity_checker.exe .\examples\sample.txt
```

The digest covers the exact bytes on disk, including the file's line ending.

To list files recursively, pass a directory to `--list`.

```powershell
.\build\sha256\Debug\file_integrity_checker.exe --list .\examples
```

The example prints `sample.txt`. Paths are sorted and relative to the supplied directory. The scanner skips symbolic links and Windows directory junctions inside the tree and rejects them as scan roots. It reports filesystem errors on standard error and can still list files it found in accessible directories.

## Create a snapshot

```powershell
.\build\sha256\Debug\file_integrity_checker.exe snapshot .\examples --manifest .\build\example.manifest
Get-Content -Encoding UTF8 .\build\example.manifest
```

The command scans and hashes the files before creating the manifest. It requires a new manifest path and leaves an existing manifest intact. A new manifest inside the scanned directory is excluded because it is created after the scan. A scan or hash error stops creation before anything is written. Both `snapshot` and `verify` default to `file_integrity_checker.manifest` in the working directory. Supply `--manifest <file>` after the directory to use a different path.

The manifest starts with `file-integrity-checker-manifest-v1`. Each following line contains a lowercase SHA-256 digest, one tab, and the path relative to the scanned directory. Paths use `/` as the directory separator. Printable ASCII, including spaces, stays as written except for percent signs and literal backslashes. Those characters and all other path bytes, including the UTF-8 bytes of Unicode names, are escaped as `%HH` with uppercase hexadecimal digits. The file uses LF line endings and no byte-order mark. An empty directory produces just the header line.

You can pass Unicode file, directory and manifest paths on Windows. Quote paths that contain spaces.

## Load a snapshot

```powershell
.\build\sha256\Debug\file_integrity_checker.exe --load-snapshot .\build\example.manifest
```

The command reads an existing v1 manifest and prints the number of records. It decodes paths and checks the version, digests, line endings and relative paths. A malformed record or duplicate path reports the line number and exits with code `1`. Loading opens only the manifest.

## Verify against a snapshot

```powershell
.\build\sha256\Debug\file_integrity_checker.exe verify .\examples --manifest .\build\example.manifest
```

Each line contains `UNCHANGED`, `MODIFIED`, `DELETED` or `NEW` and a path relative to the supplied directory. The results are sorted by path and followed by totals. Verification reads the baseline and skips it if it is inside the scanned directory. A manifest, scan or hash error stops verification before it prints file statuses.

| Exit code | Meaning |
| --- | --- |
| `0` | The command succeeded. For `verify`, all recorded files matched and no new files were found. |
| `1` | An operation failed, such as opening a manifest or hashing a file. |
| `2` | The command arguments were invalid. |
| `3` | Verification completed and found added, modified, or deleted files. |

The earlier `--snapshot <directory> <manifest>` and `--compare <directory> <manifest>` commands remain available. `--compare` prints the file statuses and exits with `0` after a completed comparison, including when it finds differences.

## Run the tests

```powershell
ctest --test-dir build/sha256 -C Debug --output-on-failure
```
