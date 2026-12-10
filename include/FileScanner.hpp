#pragma once

#include <filesystem>
#include <system_error>
#include <vector>

struct FileScanError {
    // An empty relative path identifies the root directory.
    std::filesystem::path relativePath;
    std::error_code code;
};

struct FileScanResult {
    std::vector<std::filesystem::path> files;
    std::vector<FileScanError> errors;
};

class FileScanner {
public:
    FileScanResult scan(const std::filesystem::path& root) const;
};
