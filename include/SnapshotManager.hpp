#pragma once

#include <cstddef>
#include <filesystem>
#include <string>
#include <vector>

struct SnapshotEntry {
    std::filesystem::path relativePath;
    std::string sha256;
};

using Snapshot = std::vector<SnapshotEntry>;

class SnapshotManager {
public:
    std::size_t createSnapshot(const std::filesystem::path& root,
                               const std::filesystem::path& manifest) const;
    Snapshot loadSnapshot(const std::filesystem::path& manifest) const;
};
