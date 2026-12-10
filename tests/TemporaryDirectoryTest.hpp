#pragma once

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <random>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>

class TemporaryDirectoryTest : public testing::Test {
protected:
    void SetUp() override
    {
        const auto candidate = std::filesystem::temp_directory_path() /
            ("file-integrity-test-" + std::to_string(std::random_device{}()));
        ASSERT_TRUE(std::filesystem::create_directory(candidate));
        directory = candidate;
    }

    void TearDown() override
    {
        if (!directory.empty()) {
            std::error_code error;
            std::filesystem::remove_all(directory, error);
            EXPECT_FALSE(error) << error.message();
        }
    }

    std::filesystem::path writeFile(const std::filesystem::path& relativePath,
                                    std::string_view contents) const
    {
        const auto path = directory / relativePath;
        std::ofstream output(path, std::ios::binary);
        output.write(contents.data(), static_cast<std::streamsize>(contents.size()));
        output.close();
        if (!output) {
            throw std::runtime_error("could not write test file");
        }
        return path;
    }

    std::filesystem::path directory;
};
