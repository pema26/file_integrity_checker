#include <array>
#include <cstdint>
#include <fstream>
#include <iostream>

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
    std::ifstream input(filePath, std::ios::binary);
    if (!input) {
        std::cerr << "Error: could not open file '" << filePath << "'.\n";
        return 1;
    }

    std::array<char, 4096> buffer{};
    std::uintmax_t bytesRead = 0;
    while (input) {
        input.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
        // A final partial read reaches EOF and still supplies bytes in gcount().
        bytesRead += static_cast<std::uintmax_t>(input.gcount());
    }

    if (input.bad() || !input.eof()) {
        std::cerr << "Error: could not read file '" << filePath << "'.\n";
        return 1;
    }

    std::cout << "Bytes read: " << bytesRead << '\n';
    return 0;
}
