#include "FileHasher.hpp"
#include "FileScanner.hpp"
#include "SnapshotManager.hpp"

#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string_view>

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

} // namespace

int main(int argc, char* argv[])
{
    if (argc == 1) {
        std::cout << "File Integrity Checker\n";
        return 0;
    }

    const std::string_view command{argv[1]};
    if (command == "--list" && argc == 3) {
        return listFiles(argv[2]);
    }
    if (command == "--snapshot" && argc == 4) {
        return saveSnapshot(argv[2], argv[3]);
    }

    if (argc != 2 || command == "--list" || command == "--snapshot") {
        std::cerr << "Usage: file_integrity_checker <file>\n"
                  << "       file_integrity_checker --list <directory>\n"
                  << "       file_integrity_checker --snapshot <directory> <manifest>\n";
        return 2;
    }

    const char* filePath = argv[1];
    try {
        const FileHash result = FileHasher{}.hashFile(filePath);
        std::cout << "Bytes read: " << result.bytesRead << '\n';
        std::cout << "SHA-256: " << result.sha256 << '\n';
    } catch (const std::runtime_error& error) {
        std::cerr << "Error hashing '" << filePath << "': " << error.what() << ".\n";
        return 1;
    }

    return 0;
}
