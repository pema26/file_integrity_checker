#include "FileScanner.hpp"

#include <algorithm>
#include <utility>

namespace fs = std::filesystem;

FileScanResult FileScanner::scan(const fs::path& root) const
{
    FileScanResult result;
    fs::path scanRoot = root;
    // A trailing separator or dot can cause symlink_status to resolve a root link.
    while (scanRoot.has_relative_path() && scanRoot.has_parent_path() &&
           (scanRoot.filename().empty() || scanRoot.filename() == ".")) {
        scanRoot = scanRoot.parent_path();
    }

    std::error_code error;
    const auto rootStatus = fs::symlink_status(scanRoot, error);
    if (error || !fs::is_directory(rootStatus)) {
        result.errors.push_back({{}, error ? error : std::make_error_code(std::errc::not_a_directory)});
        return result;
    }

    // The empty path starts the scan at the root itself.
    std::vector<fs::path> pendingDirectories{fs::path{}};
    while (!pendingDirectories.empty()) {
        auto relativeDirectory = std::move(pendingDirectories.back());
        pendingDirectories.pop_back();
        const auto directory = relativeDirectory.empty() ? scanRoot : scanRoot / relativeDirectory;

        fs::directory_iterator entry(directory, error);
        if (error) {
            result.errors.push_back({relativeDirectory, error});
            continue;
        }

        const fs::directory_iterator end;
        while (entry != end) {
            const auto relativePath = relativeDirectory / entry->path().filename();
            const auto status = entry->symlink_status(error);
            if (error) {
                result.errors.push_back({relativePath, error});
            } else if (fs::is_directory(status)) {
                pendingDirectories.push_back(relativePath);
            } else if (fs::is_regular_file(status)) {
                result.files.push_back(relativePath);
            }

            entry.increment(error);
            if (error) {
                result.errors.push_back({relativeDirectory, error});
                break;
            }
        }
    }

    std::sort(result.files.begin(), result.files.end());
    std::sort(result.errors.begin(), result.errors.end(),
              [](const FileScanError& left, const FileScanError& right) {
                  return left.relativePath < right.relativePath;
              });
    return result;
}
