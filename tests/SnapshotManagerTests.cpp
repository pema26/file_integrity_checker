#include "SnapshotManager.hpp"
#include "TemporaryDirectoryTest.hpp"

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>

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
}

TEST_F(SnapshotManagerTest, SavesHeaderForAnEmptyDirectory)
{
    const auto root = directory / "empty";
    fs::create_directory(root);
    const auto manifest = directory / "empty.manifest";

    EXPECT_EQ(manager.createSnapshot(root, manifest), 0u);
    EXPECT_EQ(readManifest(manifest), header);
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
}

#ifndef _WIN32
TEST_F(SnapshotManagerTest, EscapesTabsNewlinesAndBackslashesInFileNames)
{
    writeFile("line\tbreak\nback\\slash.txt", "abc");
    const auto manifest = directory / "baseline.manifest";

    EXPECT_EQ(manager.createSnapshot(directory, manifest), 1u);
    EXPECT_EQ(readManifest(manifest), std::string(header) + abcHash + "\tline%09break%0Aback%5Cslash.txt\n");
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
