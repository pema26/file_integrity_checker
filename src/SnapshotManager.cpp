#include "SnapshotManager.hpp"

#include "FileHasher.hpp"
#include "FileScanner.hpp"

#include <cerrno>
#include <cstdio>
#include <memory>
#include <stdexcept>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace fs = std::filesystem;

namespace {

struct SnapshotEntry {
    fs::path relativePath;
    std::string sha256;
};

std::string encodePath(const fs::path& path)
{
    constexpr char hexDigits[] = "0123456789ABCDEF";
    std::string encoded;
    for (const unsigned char byte : path.generic_u8string()) {
        if (byte < 0x20 || byte >= 0x7F || byte == '%' || byte == '\\') {
            encoded += '%';
            encoded += hexDigits[byte >> 4];
            encoded += hexDigits[byte & 0x0F];
        } else {
            encoded += static_cast<char>(byte);
        }
    }
    return encoded;
}

void writeManifest(const fs::path& path, const std::vector<SnapshotEntry>& snapshot)
{
    std::string contents = "file-integrity-checker-manifest-v1\n";
    for (const auto& entry : snapshot) {
        contents += entry.sha256;
        contents += '\t';
        contents += encodePath(entry.relativePath);
        contents += '\n';
    }

    const std::string manifestName = "manifest '" + path.generic_u8string() + "'";
    // Exclusive creation also protects a manifest created by another process after the scan.
#ifdef _WIN32
    std::FILE* file = nullptr;
    const int openError = _wfopen_s(&file, path.c_str(), L"wbx");
#else
    std::FILE* file = std::fopen(path.c_str(), "wbx");
    const int openError = file ? 0 : errno;
#endif
    std::unique_ptr<std::FILE, decltype(&std::fclose)> output(file, std::fclose);
    if (!output) {
        throw std::system_error(openError, std::generic_category(), "could not create " + manifestName);
    }

    errno = 0;
    const auto written = std::fwrite(contents.data(), 1, contents.size(), output.get());
    int writeError = written == contents.size() ? 0 : errno;
    if (written != contents.size() && writeError == 0) {
        writeError = EIO;
    }
    errno = 0;
    if (std::fclose(output.release()) != 0 && writeError == 0) {
        writeError = errno == 0 ? EIO : errno;
    }
    if (writeError != 0) {
        std::error_code cleanupError;
        fs::remove(path, cleanupError);
        if (cleanupError) {
            throw std::system_error(cleanupError, "could not write or remove incomplete " + manifestName);
        }
        throw std::system_error(writeError, std::generic_category(), "could not write " + manifestName);
    }
}

} // namespace

std::size_t SnapshotManager::createSnapshot(const fs::path& root, const fs::path& manifest) const
{
    if (manifest.filename().empty()) {
        throw std::runtime_error("a manifest file path is required");
    }

    std::error_code error;
    const auto status = fs::symlink_status(manifest, error);
    if (fs::exists(status)) {
        throw std::runtime_error("manifest already exists: " + manifest.generic_u8string());
    }
    if (error && error != std::errc::no_such_file_or_directory) {
        throw std::system_error(error, "could not inspect manifest '" + manifest.generic_u8string() + "'");
    }

    const auto scan = FileScanner{}.scan(root);
    if (!scan.errors.empty()) {
        const auto& failure = scan.errors.front();
        const auto path = failure.relativePath.empty() ? root : root / failure.relativePath;
        throw std::system_error(failure.code, "could not scan '" + path.generic_u8string() + "'");
    }

    const FileHasher hasher;
    std::vector<SnapshotEntry> snapshot;
    snapshot.reserve(scan.files.size());
    for (const auto& relativePath : scan.files) {
        const auto path = root / relativePath;
        try {
            auto hash = hasher.hashFile(path);
            snapshot.push_back({relativePath, std::move(hash.sha256)});
        } catch (const std::runtime_error& failure) {
            throw std::runtime_error("could not hash '" + path.generic_u8string() + "': " + failure.what());
        }
    }

    writeManifest(manifest, snapshot);
    return snapshot.size();
}
