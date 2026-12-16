#include "FileHasher.hpp"
#include "FileScanner.hpp"
#include "SnapshotManager.hpp"

#include <filesystem>
#include <iostream>
#include <stdexcept>

namespace {

int listFiles(const std::filesystem::path& root)
{
    const FileScanResult result = FileScanner{}.scan(root);
    for (const auto& path : result.files) {
        std::cout << path.generic_u8string() << '\n';
    }
    for (const auto& error : result.errors) {
        const auto path = error.relativePath.empty() ? root : root / error.relativePath;
        std::cerr << "Error scanning '" << path.generic_u8string() << "': "
                  << error.code.message() << '\n';
    }
    return result.errors.empty() ? 0 : 1;
}

int saveSnapshot(const std::filesystem::path& root, const std::filesystem::path& manifest)
{
    try {
        const auto files = SnapshotManager{}.createSnapshot(root, manifest);
        std::cout << "Snapshot saved: " << manifest.generic_u8string() << '\n'
                  << "Files recorded: " << files << '\n';
    } catch (const std::runtime_error& error) {
        std::cerr << "Error creating snapshot: " << error.what() << '\n';
        return 1;
    }
    return 0;
}

int loadSnapshot(const std::filesystem::path& manifest)
{
    try {
        const auto snapshot = SnapshotManager{}.loadSnapshot(manifest);
        std::cout << "Snapshot loaded: " << manifest.generic_u8string() << '\n'
                  << "Files recorded: " << snapshot.size() << '\n';
    } catch (const std::runtime_error& error) {
        std::cerr << "Error loading snapshot: " << error.what() << '\n';
        return 1;
    }
    return 0;
}

const char* statusLabel(SnapshotStatus status)
{
    switch (status) {
    case SnapshotStatus::Unchanged: return "UNCHANGED";
    case SnapshotStatus::Modified: return "MODIFIED";
    case SnapshotStatus::Deleted: return "DELETED";
    case SnapshotStatus::Added: return "NEW";
    }
    return "UNKNOWN";
}

int compareSnapshot(const std::filesystem::path& root, const std::filesystem::path& manifest)
{
    try {
        const auto changes = SnapshotManager{}.compareSnapshot(root, manifest);
        for (const auto& change : changes) {
            std::cout << '[' << statusLabel(change.status) << "] " << change.relativePath.generic_u8string() << '\n';
        }
    } catch (const std::runtime_error& error) {
        std::cerr << "Error comparing snapshot: " << error.what() << '\n';
        return 1;
    }
    return 0;
}

} // namespace

#ifdef _WIN32
int wmain(int argc, wchar_t* argv[])
#else
int main(int argc, char* argv[])
#endif
{
    if (argc == 1) {
        std::cout << "File Integrity Checker\n";
        return 0;
    }

    const std::filesystem::path argument{argv[1]};
    const bool listRequested = argument == "--list";
    const bool snapshotRequested = argument == "--snapshot";
    const bool loadRequested = argument == "--load-snapshot";
    const bool compareRequested = argument == "--compare";
    if (listRequested && argc == 3) {
        return listFiles(argv[2]);
    }
    if (snapshotRequested && argc == 4) {
        return saveSnapshot(argv[2], argv[3]);
    }
    if (loadRequested && argc == 3) {
        return loadSnapshot(argv[2]);
    }
    if (compareRequested && argc == 4) {
        return compareSnapshot(argv[2], argv[3]);
    }

    if (argc != 2 || listRequested || snapshotRequested || loadRequested || compareRequested) {
        std::cerr << "Usage: file_integrity_checker <file>\n"
                  << "       file_integrity_checker --list <directory>\n"
                  << "       file_integrity_checker --snapshot <directory> <manifest>\n"
                  << "       file_integrity_checker --load-snapshot <manifest>\n"
                  << "       file_integrity_checker --compare <directory> <manifest>\n";
        return 2;
    }

    try {
        const FileHash result = FileHasher{}.hashFile(argument);
        std::cout << "Bytes read: " << result.bytesRead << '\n';
        std::cout << "SHA-256: " << result.sha256 << '\n';
    } catch (const std::runtime_error& error) {
        std::cerr << "Error hashing '" << argument.u8string() << "': " << error.what() << ".\n";
        return 1;
    }

    return 0;
}
