#include "FileScanner.hpp"
#include "TemporaryDirectoryTest.hpp"

#include <gtest/gtest.h>

#include <filesystem>
#include <system_error>
#include <vector>

#ifdef _WIN32
#include <Windows.h>
#endif

namespace fs = std::filesystem;

namespace {

bool cannotCreateSymlink(const std::error_code& error)
{
#ifdef _WIN32
    if (error == std::error_code(ERROR_PRIVILEGE_NOT_HELD, std::system_category())) {
        return true;
    }
#endif
    return error == std::errc::permission_denied ||
           error == std::errc::operation_not_permitted ||
           error == std::errc::operation_not_supported;
}

} // namespace

class FileScannerTest : public TemporaryDirectoryTest {
protected:
    FileScanner scanner;
};

TEST_F(FileScannerTest, FindsSortedRelativePathsAndSkipsDirectories)
{
    fs::create_directories(directory / "nested" / "deeper");
    fs::create_directory(directory / "empty");
    writeFile("z.txt", "last");
    writeFile("nested/deeper/a.txt", "nested");
    writeFile("a space.txt", "");
    writeFile("nested/report.txt", "report");

    const auto result = scanner.scan(directory);

    EXPECT_TRUE(result.errors.empty());
    const std::vector<fs::path> expected{"a space.txt", "nested/deeper/a.txt", "nested/report.txt", "z.txt"};
    EXPECT_EQ(result.files, expected);
}

TEST_F(FileScannerTest, AcceptsAnEmptyDirectory)
{
    const auto result = scanner.scan(directory);

    EXPECT_TRUE(result.files.empty());
    EXPECT_TRUE(result.errors.empty());
}

TEST_F(FileScannerTest, ReportsAMissingRoot)
{
    const auto result = scanner.scan(directory / "missing");

    EXPECT_TRUE(result.files.empty());
    ASSERT_EQ(result.errors.size(), 1u);
    EXPECT_TRUE(result.errors.front().relativePath.empty());
    EXPECT_EQ(result.errors.front().code, std::errc::no_such_file_or_directory);
}

TEST_F(FileScannerTest, RejectsARegularFileAsRoot)
{
    const auto result = scanner.scan(writeFile("file.txt", "contents"));

    EXPECT_TRUE(result.files.empty());
    ASSERT_EQ(result.errors.size(), 1u);
    EXPECT_TRUE(result.errors.front().relativePath.empty());
    EXPECT_EQ(result.errors.front().code, std::errc::not_a_directory);
}

TEST_F(FileScannerTest, SkipsFileAndDirectorySymlinks)
{
    const auto root = directory / "scan";
    const auto outside = directory / "outside";
    fs::create_directory(root);
    fs::create_directory(outside);
    writeFile("scan/visible.txt", "within root");
    const auto targetFile = writeFile("outside/target.txt", "outside root");

    std::error_code error;
    fs::create_symlink(targetFile, root / "file-link", error);
    if (cannotCreateSymlink(error)) {
        GTEST_SKIP() << error.message();
    }
    ASSERT_FALSE(error) << error.message();
    fs::create_directory_symlink(outside, root / "directory-link", error);
    if (cannotCreateSymlink(error)) {
        GTEST_SKIP() << error.message();
    }
    ASSERT_FALSE(error) << error.message();

    const auto result = scanner.scan(root);

    EXPECT_TRUE(result.errors.empty());
    EXPECT_EQ(result.files, std::vector<fs::path>{"visible.txt"});
}

TEST_F(FileScannerTest, RejectsASymlinkRootWithATrailingSeparator)
{
    const auto target = directory / "target";
    const auto link = directory / "link";
    fs::create_directory(target);
    writeFile("target/file.txt", "contents");
    std::error_code error;
    fs::create_directory_symlink(target, link, error);
    if (cannotCreateSymlink(error)) {
        GTEST_SKIP() << error.message();
    }
    ASSERT_FALSE(error) << error.message();

    const auto result = scanner.scan(link / "");

    EXPECT_TRUE(result.files.empty());
    ASSERT_EQ(result.errors.size(), 1u);
    EXPECT_TRUE(result.errors.front().relativePath.empty());
    EXPECT_EQ(result.errors.front().code, std::errc::not_a_directory);
}
