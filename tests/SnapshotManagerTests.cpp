#include "SnapshotManager.hpp"
#include "TemporaryDirectoryTest.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {

std::string readManifest(const fs::path& path)
{
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        throw std::runtime_error("could not open test manifest");
    }
    return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}

constexpr char header[] = "file-integrity-checker-manifest-v1\n";
constexpr char abcHash[] = "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad";
constexpr char emptyHash[] = "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855";

} // namespace

class SnapshotManagerTest : public TemporaryDirectoryTest {
protected:
    SnapshotManager manager;
};

TEST_F(SnapshotManagerTest, SavesSortedRelativePathsAndKnownHashes)
{
    const auto root = directory / "source";
    fs::create_directories(root / "nested");
    writeFile("source/z.txt", "");
    writeFile("source/nested/a space.txt", "abc");
    const auto manifest = directory / "first.manifest";
    const auto secondManifest = directory / "second.manifest";

    EXPECT_EQ(manager.createSnapshot(root, manifest), 2u);
    EXPECT_EQ(manager.createSnapshot(root, secondManifest), 2u);

    const auto expected = std::string(header) + abcHash + "\tnested/a space.txt\n" + emptyHash + "\tz.txt\n";
    EXPECT_EQ(readManifest(manifest), expected);
    EXPECT_EQ(readManifest(secondManifest), expected);

    const auto loaded = manager.loadSnapshot(manifest);
    ASSERT_EQ(loaded.size(), 2u);
    EXPECT_EQ(loaded[0].relativePath, fs::path("nested/a space.txt"));
    EXPECT_EQ(loaded[0].sha256, abcHash);
    EXPECT_EQ(loaded[1].relativePath, fs::path("z.txt"));
    EXPECT_EQ(loaded[1].sha256, emptyHash);
}

TEST_F(SnapshotManagerTest, SavesHeaderForAnEmptyDirectory)
{
    const auto root = directory / "empty";
    fs::create_directory(root);
    const auto manifest = directory / "empty.manifest";

    EXPECT_EQ(manager.createSnapshot(root, manifest), 0u);
    EXPECT_EQ(readManifest(manifest), header);
    EXPECT_TRUE(manager.loadSnapshot(manifest).empty());
}

TEST_F(SnapshotManagerTest, ExcludesTheNewManifestInsideTheRoot)
{
    writeFile("data.txt", "abc");
    const auto manifest = directory / "baseline.manifest";

    EXPECT_EQ(manager.createSnapshot(directory, manifest), 1u);
    EXPECT_EQ(readManifest(manifest), std::string(header) + abcHash + "\tdata.txt\n");
}

TEST_F(SnapshotManagerTest, PreservesUnicodeAndEscapesPercent)
{
    const auto file = fs::u8path(u8"data \u03B1 %.txt");
    writeFile(file, "abc");
    const auto manifest = directory / fs::u8path(u8"baseline \u03B2.manifest");

    EXPECT_EQ(manager.createSnapshot(directory, manifest), 1u);
    EXPECT_EQ(readManifest(manifest), std::string(header) + abcHash + "\tdata %CE%B1 %25.txt\n");

    const auto loaded = manager.loadSnapshot(manifest);
    ASSERT_EQ(loaded.size(), 1u);
    EXPECT_EQ(loaded.front().relativePath, file);
    EXPECT_EQ(loaded.front().sha256, abcHash);
}

#ifndef _WIN32
TEST_F(SnapshotManagerTest, EscapesTabsNewlinesAndBackslashesInFileNames)
{
    writeFile("line\tbreak\nback\\slash.txt", "abc");
    const auto manifest = directory / "baseline.manifest";

    EXPECT_EQ(manager.createSnapshot(directory, manifest), 1u);
    EXPECT_EQ(readManifest(manifest), std::string(header) + abcHash + "\tline%09break%0Aback%5Cslash.txt\n");

    const auto loaded = manager.loadSnapshot(manifest);
    ASSERT_EQ(loaded.size(), 1u);
    EXPECT_EQ(loaded.front().relativePath, fs::path("line\tbreak\nback\\slash.txt"));
}
#endif

TEST_F(SnapshotManagerTest, PreservesAnExistingManifest)
{
    const auto manifest = writeFile("baseline.manifest", "existing baseline\n");
    writeFile("data.txt", "abc");

    EXPECT_THROW(manager.createSnapshot(directory, manifest), std::runtime_error);
    EXPECT_EQ(readManifest(manifest), "existing baseline\n");
}

TEST_F(SnapshotManagerTest, DoesNotCreateAManifestWhenTheRootIsInvalid)
{
    const auto manifest = directory / "baseline.manifest";

    EXPECT_THROW(manager.createSnapshot(directory / "missing", manifest), std::runtime_error);
    EXPECT_FALSE(fs::exists(manifest));
}

TEST_F(SnapshotManagerTest, ReportsAnUnavailableOutputDirectory)
{
    const auto manifest = directory / "missing" / "baseline.manifest";
    writeFile("data.txt", "abc");

    EXPECT_THROW(manager.createSnapshot(directory, manifest), std::runtime_error);
    EXPECT_FALSE(fs::exists(manifest));
}

TEST_F(SnapshotManagerTest, RejectsMissingOrNonRegularManifest)
{
    EXPECT_THROW(manager.loadSnapshot(directory / "missing.manifest"), std::runtime_error);
    EXPECT_THROW(manager.loadSnapshot(directory), std::runtime_error);
}

TEST_F(SnapshotManagerTest, RejectsMissingUnsupportedOrUnterminatedHeader)
{
    for (const auto* contents : {"", "file-integrity-checker-manifest-v2\n",
                                 "file-integrity-checker-manifest-v1"}) {
        SCOPED_TRACE(contents);
        const auto manifest = writeFile("bad.manifest", contents);
        EXPECT_THROW(manager.loadSnapshot(manifest), std::runtime_error);
    }
}

TEST_F(SnapshotManagerTest, RejectsMalformedRecords)
{
    for (const auto& row : {std::string("abc\tfile.txt\n"), std::string(64, 'g') + "\tfile.txt\n",
                           std::string(64, 'A') + "\tfile.txt\n", std::string(abcHash) + " file.txt\n",
                           std::string(abcHash) + "\tfile.txt", std::string(abcHash) + "\tfile\tname\n",
                           std::string(abcHash) + "\tfile.txt\r\n", std::string("\n")}) {
        SCOPED_TRACE(row);
        const auto manifest = writeFile("bad.manifest", std::string(header) + row);
        EXPECT_THROW(manager.loadSnapshot(manifest), std::runtime_error);
    }
}

TEST_F(SnapshotManagerTest, RejectsInvalidPathsAndEscapes)
{
    for (const auto* path : {"", "/absolute.txt", "../outside.txt", "nested/../file.txt", "./file.txt",
                             "nested/", "nested//file.txt", "file%", "file%GG", "file%aF", "file%00",
                             "nested%2Ffile.txt", "file\\name"}) {
        SCOPED_TRACE(path);
        const auto manifest = writeFile("bad.manifest", std::string(header) + abcHash + '\t' + path + '\n');
        EXPECT_THROW(manager.loadSnapshot(manifest), std::runtime_error);
    }
}

#ifdef _WIN32
TEST_F(SnapshotManagerTest, RejectsAmbiguousWindowsPaths)
{
    for (const auto* path : {"C:relative.txt", "nested/file.txt:stream", "nested/.. /file.txt",
                             "nested/file%5Cname", "file%09name.txt"}) {
        SCOPED_TRACE(path);
        const auto manifest = writeFile("bad.manifest", std::string(header) + abcHash + '\t' + path + '\n');
        EXPECT_THROW(manager.loadSnapshot(manifest), std::runtime_error);
    }
}
#endif

TEST_F(SnapshotManagerTest, ReportsLineNumberForDuplicateRelativePath)
{
    const auto manifest = writeFile("duplicate.manifest", std::string(header) + abcHash +
                                    "\tfile.txt\n" + emptyHash + "\tfile.txt\n");
    try {
        manager.loadSnapshot(manifest);
        FAIL() << "Expected duplicate path to be rejected";
    } catch (const std::runtime_error& error) {
        EXPECT_NE(std::string(error.what()).find("line 3: duplicate relative path"), std::string::npos);
    }
}

TEST_F(SnapshotManagerTest, ClassifiesAllFourChangesInPathOrder)
{
    const auto root = directory / "source";
    fs::create_directories(root / "nested");
    const auto removed = writeFile("source/a-deleted.txt", "gone");
    writeFile("source/nested/c-modified.txt", "old");
    writeFile("source/z-unchanged.txt", "same");
    const auto manifest = directory / "baseline.manifest";
    ASSERT_EQ(manager.createSnapshot(root, manifest), 3u);
    const auto originalManifest = readManifest(manifest);

    ASSERT_TRUE(fs::remove(removed));
    writeFile("source/b-added.txt", "new");
    writeFile("source/nested/c-modified.txt", "new");

    const auto changes = manager.compareSnapshot(root, manifest);
    const std::vector<SnapshotChange> expected{
        {"a-deleted.txt", SnapshotStatus::Deleted},
        {"b-added.txt", SnapshotStatus::Added},
        {"nested/c-modified.txt", SnapshotStatus::Modified},
        {"z-unchanged.txt", SnapshotStatus::Unchanged}
    };
    ASSERT_EQ(changes.size(), expected.size());
    for (std::size_t index = 0; index < changes.size(); ++index) {
        EXPECT_EQ(changes[index].relativePath, expected[index].relativePath);
        EXPECT_EQ(changes[index].status, expected[index].status);
    }
    EXPECT_EQ(readManifest(manifest), originalManifest);
}

TEST_F(SnapshotManagerTest, IgnoresTheManifestInsideTheComparedDirectory)
{
    fs::create_directory(directory / "nested");
    writeFile("nested/data.txt", "abc");
    const auto manifest = directory / "baseline.manifest";
    ASSERT_EQ(manager.createSnapshot(directory, manifest), 1u);

    const auto changes = manager.compareSnapshot(directory / ".", directory / "nested" / ".." / "baseline.manifest");

    ASSERT_EQ(changes.size(), 1u);
    EXPECT_EQ(changes.front().relativePath, fs::path("nested/data.txt"));
    EXPECT_EQ(changes.front().status, SnapshotStatus::Unchanged);
}

TEST_F(SnapshotManagerTest, AcceptsAnEmptyBaselineAndDirectory)
{
    const auto root = directory / "empty";
    fs::create_directory(root);
    const auto manifest = directory / "baseline.manifest";
    ASSERT_EQ(manager.createSnapshot(root, manifest), 0u);

    EXPECT_TRUE(manager.compareSnapshot(root, manifest).empty());
}

TEST_F(SnapshotManagerTest, ReportsDeletedFilesFromAnUnsortedManifest)
{
    const auto root = directory / "empty";
    fs::create_directory(root);
    const auto manifest = writeFile("baseline.manifest", std::string(header) + abcHash +
                                    "\tz.txt\n" + emptyHash + "\ta.txt\n");

    const auto changes = manager.compareSnapshot(root, manifest);

    ASSERT_EQ(changes.size(), 2u);
    EXPECT_EQ(changes[0].relativePath, fs::path("a.txt"));
    EXPECT_EQ(changes[0].status, SnapshotStatus::Deleted);
    EXPECT_EQ(changes[1].relativePath, fs::path("z.txt"));
    EXPECT_EQ(changes[1].status, SnapshotStatus::Deleted);
}

TEST_F(SnapshotManagerTest, RejectsAnInvalidRootOrManifestInsteadOfReportingChanges)
{
    const auto valid = writeFile("baseline.manifest", std::string(header) + abcHash + "\tfile.txt\n");
    const auto invalid = writeFile("bad.manifest", "invalid header\n");

    EXPECT_THROW(manager.compareSnapshot(directory / "missing", valid), std::runtime_error);
    EXPECT_THROW(manager.compareSnapshot(directory, invalid), std::runtime_error);
}
