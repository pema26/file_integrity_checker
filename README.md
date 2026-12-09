# File Integrity Checker

A C++17 command-line project for detecting changes to files in a directory using SHA-256. The goal is to compare a directory against a saved baseline so changes to research data, project files or backups are easier to spot.

The current executable prints the project name as a build check.

## Build and run on Windows

Use Visual Studio with the **Desktop development with C++** workload and its bundled CMake. Run these commands from the repository root in Developer PowerShell for Visual Studio.

```powershell
cmake -S . -B build
cmake --build build --config Debug
.\build\Debug\file_integrity_checker.exe
```

Expected output: `File Integrity Checker`.
