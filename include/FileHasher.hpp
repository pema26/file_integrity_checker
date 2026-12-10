#pragma once

#include <cstdint>
#include <filesystem>
#include <string>

struct FileHash {
    std::string sha256;
    std::uintmax_t bytesRead;
};

class FileHasher {
public:
    FileHash hashFile(const std::filesystem::path& path) const;
};
