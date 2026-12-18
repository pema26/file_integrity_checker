#include "FileHasher.hpp"
#include "FileScanner.hpp"
#include "SnapshotManager.hpp"

#include <cstddef>
#include <filesystem>
#include <iostream>
#include <stdexcept>

namespace {

constexpr int operationError = 1;
constexpr int usageError = 2;
constexpr int differencesFound = 3;
constexpr char defaultManifest[] = "file_integrity_checker.manifest";

void printUsage(std::ostream& output)
{
    output << "Usage: file_integrity_checker snapshot <directory> [--manifest <file>]\n"
           << "       file_integrity_checker verify <directory> [--manifest <file>]\n"
           << "       file_integrity_checker --help | --version\n"
           << "       file_integrity_checker <file>\n"
           << "       file_integrity_checker --list <directory>\n"
           << "       file_integrity_checker --snapshot <directory> <manifest>\n"
           << "       file_integrity_checker --load-snapshot <manifest>\n"
           << "       file_integrity_checker --compare <directory> <manifest>\n";
}

bool isOption(const std::filesystem::path& argument)
{
    const auto& text = argument.native();
    return text.size() >= 2 && text[0] == '-' && text[1] == '-';
}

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
    return result.errors.empty() ? 0 : operationError;
}

int saveSnapshot(const std::filesystem::path& root, const std::filesystem::path& manifest)
{
    try {
        const auto files = SnapshotManager{}.createSnapshot(root, manifest);
        std::cout << "Snapshot saved: " << manifest.generic_u8string() << '\n'
                  << "Files recorded: " << files << '\n';
    } catch (const std::runtime_error& error) {
        std::cerr << "Error creating snapshot: " << error.what() << '\n';
        return operationError;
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
        return operationError;
    }
    return 0;
}

struct StatusCounts {
    std::size_t unchanged = 0;
    std::size_t modified = 0;
    std::size_t deleted = 0;
    std::size_t added = 0;
};

const char* recordStatus(SnapshotStatus status, StatusCounts& counts)
{
    switch (status) {
    case SnapshotStatus::Unchanged:
        ++counts.unchanged;
        return "UNCHANGED";
    case SnapshotStatus::Modified:
        ++counts.modified;
        return "MODIFIED";
    case SnapshotStatus::Deleted:
        ++counts.deleted;
        return "DELETED";
    case SnapshotStatus::Added:
        ++counts.added;
        return "NEW";
    }
    return "UNKNOWN";
}

int compareSnapshot(const std::filesystem::path& root, const std::filesystem::path& manifest, bool verify)
{
    try {
        const auto changes = SnapshotManager{}.compareSnapshot(root, manifest);
        StatusCounts counts;
        for (const auto& change : changes) {
            std::cout << '[' << recordStatus(change.status, counts) << "] "
                      << change.relativePath.generic_u8string() << '\n';
        }
        if (verify) {
            std::cout << "\nUnchanged: " << counts.unchanged
                      << "\nModified: " << counts.modified
                      << "\nDeleted: " << counts.deleted
                      << "\nNew: " << counts.added << "\nErrors: 0\n";
            return counts.unchanged == changes.size() ? 0 : differencesFound;
        }
    } catch (const std::runtime_error& error) {
        std::cerr << (verify ? "Error verifying snapshot: " : "Error comparing snapshot: ")
                  << error.what() << '\n';
        return operationError;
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
    if (argument == "--help" && argc == 2) {
        printUsage(std::cout);
        std::cout << "\nThe default manifest is " << defaultManifest << " in the working directory.\n"
                  << "Exit codes: 0 success, 1 operation error, 2 invalid arguments, 3 verification differences.\n";
        return 0;
    }
    if (argument == "--version" && argc == 2) {
        std::cout << "file_integrity_checker " << FILE_INTEGRITY_CHECKER_VERSION << '\n';
        return 0;
    }

    if (argument == "snapshot" || argument == "verify") {
        const bool hasCustomManifest = argc == 5 && std::filesystem::path(argv[3]) == "--manifest";
        if (argc == 3 || hasCustomManifest) {
            const std::filesystem::path root{argv[2]};
            const auto manifest = hasCustomManifest ? std::filesystem::path(argv[4]) :
                                                      std::filesystem::path(defaultManifest);
            if (!root.empty() && !manifest.empty() && !isOption(root) && !isOption(manifest)) {
                return argument == "snapshot" ? saveSnapshot(root, manifest) : compareSnapshot(root, manifest, true);
            }
        }
        printUsage(std::cerr);
        return usageError;
    }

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
        return compareSnapshot(argv[2], argv[3], false);
    }

    if (argc != 2 || isOption(argument)) {
        printUsage(std::cerr);
        return usageError;
    }

    try {
        const FileHash result = FileHasher{}.hashFile(argument);
        std::cout << "Bytes read: " << result.bytesRead << '\n';
        std::cout << "SHA-256: " << result.sha256 << '\n';
    } catch (const std::runtime_error& error) {
        std::cerr << "Error hashing '" << argument.u8string() << "': " << error.what() << ".\n";
        return operationError;
    }

    return 0;
}
