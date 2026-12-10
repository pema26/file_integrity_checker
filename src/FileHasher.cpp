#include "FileHasher.hpp"

#include <openssl/evp.h>

#include <array>
#include <cstddef>
#include <fstream>
#include <iomanip>
#include <memory>
#include <sstream>
#include <stdexcept>

FileHash FileHasher::hashFile(const std::filesystem::path& path) const
{
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        throw std::runtime_error("could not open file");
    }

    // OpenSSL allocates the context and provides its matching cleanup function.
    std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)> context(
        EVP_MD_CTX_new(), EVP_MD_CTX_free);
    if (!context || EVP_DigestInit_ex2(context.get(), EVP_sha256(), nullptr) != 1) {
        throw std::runtime_error("could not initialise SHA-256");
    }

    std::array<char, 4096> buffer{};
    std::uintmax_t bytesRead = 0;
    while (input) {
        input.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
        // A final partial read reaches EOF and still supplies bytes in gcount().
        const auto chunkSize = static_cast<std::size_t>(input.gcount());
        if (chunkSize > 0 && EVP_DigestUpdate(context.get(), buffer.data(), chunkSize) != 1) {
            throw std::runtime_error("could not update SHA-256");
        }
        bytesRead += chunkSize;
    }

    if (input.bad() || !input.eof()) {
        throw std::runtime_error("could not read file");
    }

    std::array<unsigned char, EVP_MAX_MD_SIZE> digest{};
    unsigned int digestSize = 0;
    if (EVP_DigestFinal_ex(context.get(), digest.data(), &digestSize) != 1) {
        throw std::runtime_error("could not finish SHA-256");
    }

    std::ostringstream hex;
    hex << std::hex << std::setfill('0');
    for (unsigned int index = 0; index < digestSize; ++index) {
        hex << std::setw(2) << static_cast<unsigned int>(digest[index]);
    }
    return {hex.str(), bytesRead};
}
