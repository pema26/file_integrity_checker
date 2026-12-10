# File Integrity Checker

A C++17 command-line project for detecting changes to files in a directory using SHA-256. The goal is to compare a directory against a saved baseline so changes to research data, project files or backups are easier to spot.

The current executable reads one file in binary mode and reports the number of bytes read.

## Build and run on Windows

Use Visual Studio with the **Desktop development with C++** workload and its bundled CMake. Run these commands from the repository root in Developer PowerShell for Visual Studio.

```powershell
cmake -S . -B build
cmake --build build --config Debug
.\build\Debug\file_integrity_checker.exe
```

Running with no arguments prints `File Integrity Checker`. To try the binary reader, pass a file path.

```powershell
.\build\Debug\file_integrity_checker.exe .\examples\sample.txt
```

The program prints `Bytes read:` followed by the size it read from disk, including the file's line ending. Quote paths that contain spaces. Exit code `0` indicates success, `1` indicates a file open or read error, and `2` indicates too many arguments.
