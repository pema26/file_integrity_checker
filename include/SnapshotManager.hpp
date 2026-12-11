#pragma once

#include <cstddef>
#include <filesystem>

class SnapshotManager {
public:
    std::size_t createSnapshot(const std::filesystem::path& root,
                               const std::filesystem::path& manifest) const;
};
