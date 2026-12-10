#include "FileHasher.hpp"

#include <iostream>
#include <stdexcept>

int main(int argc, char* argv[])
{
    if (argc == 1) {
        std::cout << "File Integrity Checker\n";
        return 0;
    }

    if (argc != 2) {
        std::cerr << "Usage: file_integrity_checker <file>\n";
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
