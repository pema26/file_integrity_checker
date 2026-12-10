# File Integrity Checker

A C++17 command-line project for detecting changes to files in a directory using SHA-256. The goal is to compare a directory against a saved baseline so changes to research data, project files or backups are easier to spot.

The current executable reads one file in binary mode and reports its byte count and SHA-256 digest.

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

The digest covers the exact bytes on disk, including the file's line ending. Quote paths that contain spaces. Exit code `0` indicates success, `1` indicates a file or hashing error, and `2` indicates too many arguments.

## Run the tests

```powershell
ctest --test-dir build/sha256 -C Debug --output-on-failure
```
