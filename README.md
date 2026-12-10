# File Integrity Checker

A C++17 command-line project for detecting changes to files in a directory using SHA-256. The goal is to compare a directory against a saved baseline so changes to research data, project files or backups are easier to spot.

The current executable can report a file's SHA-256 digest and list the regular files in a directory tree.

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

Quote paths that contain spaces. Exit code `0` indicates success, `1` indicates a file, hashing or scan error, and `2` indicates invalid command arguments.

## Run the tests

```powershell
ctest --test-dir build/sha256 -C Debug --output-on-failure
```
