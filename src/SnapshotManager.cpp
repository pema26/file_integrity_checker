#include "SnapshotManager.hpp"

#include "FileHasher.hpp"
#include "FileScanner.hpp"

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <fstream>
#include <map>
#include <memory>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

namespace fs = std::filesystem;

namespace {

constexpr std::string_view manifestHeader = "file-integrity-checker-manifest-v1";
constexpr std::size_t digestLength = 64;
constexpr std::string_view hexDigits = "0123456789ABCDEF";

bool needsPathEscape(unsigned char byte)
{
    return byte < 0x20 || byte >= 0x7F || byte == '%' || byte == '\\';
}

std::string encodePath(const fs::path& path)
{
    std::string encoded;
    for (const unsigned char byte : path.generic_u8string()) {
        if (needsPathEscape(byte)) {
            encoded += '%';
            encoded += hexDigits[byte >> 4];
            encoded += hexDigits[byte & 0x0F];
        } else {
            encoded += static_cast<char>(byte);
        }
    }
    return encoded;
}

std::string decodePath(std::string_view encoded)
{
    std::string decoded;
    for (std::size_t index = 0; index < encoded.size(); ++index) {
        const auto byte = static_cast<unsigned char>(encoded[index]);
        if (byte == '%') {
            if (encoded.size() - index < 3) {
                throw std::runtime_error("incomplete path escape");
            }
            const auto high = hexDigits.find(encoded[index + 1]);
            const auto low = hexDigits.find(encoded[index + 2]);
            if (high == std::string_view::npos || low == std::string_view::npos) {
                throw std::runtime_error("invalid path escape");
            }
            const auto value = static_cast<unsigned char>((high << 4) | low);
            if (value == 0 || !needsPathEscape(value)) {
                throw std::runtime_error("invalid byte in path escape");
            }
            decoded += static_cast<char>(value);
            index += 2;
        } else {
            if (needsPathEscape(byte)) {
                throw std::runtime_error("unescaped byte in path");
            }
            decoded += static_cast<char>(byte);
        }
    }
    return decoded;
}

SnapshotEntry parseEntry(std::string_view line)
{
    if (line.size() <= digestLength || line[digestLength] != '\t') {
        throw std::runtime_error("expected a SHA-256 digest followed by a tab and a path");
    }
    const auto digest = line.substr(0, digestLength);
    if (digest.find_first_not_of("0123456789abcdef") != std::string_view::npos) {
        throw std::runtime_error("invalid SHA-256 digest");
    }

    const auto decoded = decodePath(line.substr(digestLength + 1));
    auto path = fs::u8path(decoded);
    if (path.has_root_path() || !path.has_filename() || decoded.find("//") != std::string::npos ||
        path.generic_u8string() != decoded ||
        std::any_of(path.begin(), path.end(), [](const fs::path& component) {
            return component == "." || component == "..";
        })) {
        throw std::runtime_error("expected a relative file path without dot components");
    }
#ifdef _WIN32
    // A drive or alternate stream separator can also occur inside a path component.
    if (decoded.find_first_of(":\"<>|?*") != std::string::npos ||
        std::any_of(path.begin(), path.end(), [](const fs::path& component) {
            const auto& name = component.native();
            return name.back() == L'.' || name.back() == L' ' ||
                std::any_of(name.begin(), name.end(), [](wchar_t character) { return character < L' '; });
        })) {
        throw std::runtime_error("invalid Windows path component");
    }
#endif
    return {std::move(path), std::string(digest)};
}

void writeManifest(const fs::path& path, const Snapshot& snapshot)
{
    std::string contents(manifestHeader);
    contents += '\n';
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

Snapshot scanAndHash(const fs::path& root, const fs::path& excludedManifest = {})
{
    const auto scan = FileScanner{}.scan(root);
    if (!scan.errors.empty()) {
        const auto& failure = scan.errors.front();
        const auto path = failure.relativePath.empty() ? root : root / failure.relativePath;
        throw std::system_error(failure.code, "could not scan '" + path.generic_u8string() + "'");
    }

    // Resolve the root and manifest before comparing the manifest with scanned paths.
    const auto excludedPath = excludedManifest.empty() ? fs::path{} :
        fs::canonical(excludedManifest).lexically_relative(fs::canonical(root));
    const FileHasher hasher;
    Snapshot snapshot;
    snapshot.reserve(scan.files.size());
    for (const auto& relativePath : scan.files) {
        if (relativePath == excludedPath) {
            continue;
        }
        const auto path = root / relativePath;
        try {
            auto hash = hasher.hashFile(path);
            snapshot.push_back({relativePath, std::move(hash.sha256)});
        } catch (const std::runtime_error& failure) {
            throw std::runtime_error("could not hash '" + path.generic_u8string() + "': " + failure.what());
        }
    }
    return snapshot;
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

    const auto snapshot = scanAndHash(root);
    writeManifest(manifest, snapshot);
    return snapshot.size();
}

Snapshot SnapshotManager::loadSnapshot(const fs::path& manifest) const
{
    const std::string name = "manifest '" + manifest.generic_u8string() + "'";
    std::error_code error;
    const auto status = fs::symlink_status(manifest, error);
    if (error) {
        throw std::system_error(error, "could not inspect " + name);
    }
    if (!fs::is_regular_file(status)) {
        throw std::runtime_error(name + " is not a regular file");
    }

    std::ifstream input(manifest, std::ios::binary);
    if (!input) {
        throw std::runtime_error("could not open " + name);
    }

    Snapshot snapshot;
    std::set<fs::path> paths;
    std::string line;
    std::size_t lineNumber = 0;
    const auto invalid = [&](std::string_view reason) {
        return std::runtime_error("invalid " + name + " at line " +
                                  std::to_string(lineNumber) + ": " + std::string(reason));
    };

    while (std::getline(input, line)) {
        ++lineNumber;
        if (input.eof()) {
            throw invalid("line must end with LF");
        }
        if (lineNumber == 1) {
            if (line != manifestHeader) {
                throw invalid("missing or unsupported version header");
            }
            continue;
        }

        SnapshotEntry entry;
        try {
            entry = parseEntry(line);
        } catch (const std::runtime_error& failure) {
            throw invalid(failure.what());
        }
        if (!paths.insert(entry.relativePath).second) {
            throw invalid("duplicate relative path");
        }
        snapshot.push_back(std::move(entry));
    }

    if (input.bad() || !input.eof()) {
        throw std::runtime_error("could not read " + name);
    }
    if (lineNumber == 0) {
        ++lineNumber;
        throw invalid("missing version header");
    }
    return snapshot;
}

std::vector<SnapshotChange> SnapshotManager::compareSnapshot(const fs::path& root,
                                                              const fs::path& manifest) const
{
    auto previous = loadSnapshot(manifest);
    const auto current = scanAndHash(root, manifest);

    std::map<fs::path, std::string> remaining;
    for (auto& entry : previous) {
        remaining.emplace(std::move(entry.relativePath), std::move(entry.sha256));
    }

    std::vector<SnapshotChange> changes;
    changes.reserve(current.size());
    for (const auto& entry : current) {
        const auto match = remaining.find(entry.relativePath);
        if (match == remaining.end()) {
            changes.push_back({entry.relativePath, SnapshotStatus::Added});
        } else {
            const auto status = entry.sha256 == match->second ?
                SnapshotStatus::Unchanged : SnapshotStatus::Modified;
            changes.push_back({entry.relativePath, status});
            remaining.erase(match);
        }
    }
    for (const auto& entry : remaining) {
        changes.push_back({entry.first, SnapshotStatus::Deleted});
    }

    std::sort(changes.begin(), changes.end(), [](const SnapshotChange& left, const SnapshotChange& right) {
        return left.relativePath < right.relativePath;
    });
    return changes;
}
