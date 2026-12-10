#include "FileHasher.hpp"
#include "TemporaryDirectoryTest.hpp"

#include <gtest/gtest.h>

#include <stdexcept>
#include <string>
#include <string_view>

class FileHasherTest : public TemporaryDirectoryTest {
protected:
    FileHasher hasher;
};

TEST_F(FileHasherTest, HashesKnownText)
{
    const FileHash result = hasher.hashFile(writeFile("known text.txt", "abc"));

    EXPECT_EQ(result.sha256, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    EXPECT_EQ(result.bytesRead, 3u);
}

TEST_F(FileHasherTest, HashesEmptyFile)
{
    const FileHash result = hasher.hashFile(writeFile("empty.bin", ""));

    EXPECT_EQ(result.sha256, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    EXPECT_EQ(result.bytesRead, 0u);
}

TEST_F(FileHasherTest, HashesBinaryBytesWithoutTranslation)
{
    const auto path = writeFile("binary.bin", std::string_view{"\0\r\n\x1a\xff", 5});
    const FileHash result = hasher.hashFile(path);

    EXPECT_EQ(result.sha256, "968f1b5d6071491ed9aed8a0763e16abd0a1f7e8446833465cf535edfe8bd1dd");
    EXPECT_EQ(result.bytesRead, 5u);
}

TEST_F(FileHasherTest, IdenticalFilesHaveMatchingHashes)
{
    const auto first = writeFile("first.txt", "same contents");
    const auto second = writeFile("second.txt", "same contents");

    EXPECT_EQ(hasher.hashFile(first).sha256, hasher.hashFile(second).sha256);
}

TEST_F(FileHasherTest, DifferentBytesChangeHashEvenWhenSizesMatch)
{
    const auto first = writeFile("first.bin", std::string_view{"a\0b", 3});
    const auto second = writeFile("second.bin", std::string_view{"a\0c", 3});

    EXPECT_NE(hasher.hashFile(first).sha256, hasher.hashFile(second).sha256);
}

TEST_F(FileHasherTest, HashesAnExactBuffer)
{
    const FileHash result = hasher.hashFile(writeFile("full.bin", std::string(4096, 'a')));

    EXPECT_EQ(result.sha256, "c93eee2d0db02f10acc7460d9576e122dcf8cd53c4bf8dfcae1b3e74ebcfff5a");
    EXPECT_EQ(result.bytesRead, 4096u);
}

TEST_F(FileHasherTest, HashesThePartialBufferAfterAFullBuffer)
{
    const FileHash result = hasher.hashFile(writeFile("partial.bin", std::string(4097, 'a')));

    EXPECT_EQ(result.sha256, "4e369b5618643c3abddd027b650bfa54810be3b418028a7c9d82299a59d008e8");
    EXPECT_EQ(result.bytesRead, 4097u);
}

TEST_F(FileHasherTest, ReportsMissingFile)
{
    EXPECT_THROW(hasher.hashFile(directory / "missing.bin"), std::runtime_error);
}
