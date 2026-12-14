# File Integrity Checker

A C++17 command-line project for detecting changes to files in a directory using SHA-256. The goal is to compare a directory against a saved baseline so changes to research data, project files or backups are easier to spot.

The current executable can hash a single file, list the regular files in a directory tree, and save a snapshot manifest.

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
.\build\sha256\Debug\file_integrity_checker.exe --snapshot .\examples .\build\example.manifest
Get-Content -Encoding UTF8 .\build\example.manifest
```

The command scans and hashes the files before creating the manifest. It requires a new manifest path and leaves an existing manifest intact. A new manifest inside the scanned directory is excluded because it is created after the scan. A scan or hash error stops creation before anything is written.

The manifest starts with `file-integrity-checker-manifest-v1`. Each following line contains a lowercase SHA-256 digest, one tab, and the path relative to the scanned directory. Paths use `/` as the directory separator. Printable ASCII, including spaces, stays as written except for percent signs and literal backslashes. Those characters and all other path bytes, including the UTF-8 bytes of Unicode names, are escaped as `%HH` with uppercase hexadecimal digits. The file uses LF line endings and no byte-order mark. An empty directory produces just the header line.

You can pass Unicode file, directory and manifest paths on Windows. Quote paths that contain spaces. Exit code `0` indicates success, `1` indicates a file, hashing, scan or snapshot error, and `2` indicates invalid command arguments.

## Load a snapshot

```powershell
.\build\sha256\Debug\file_integrity_checker.exe --load-snapshot .\build\example.manifest
```

The command reads an existing v1 manifest and prints the number of records. It decodes paths and checks the version, digests, line endings and relative paths. A malformed record or duplicate path reports the line number and exits with code `1`. Loading opens only the manifest.

## Run the tests

```powershell
ctest --test-dir build/sha256 -C Debug --output-on-failure
```
