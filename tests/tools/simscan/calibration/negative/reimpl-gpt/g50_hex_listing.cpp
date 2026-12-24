#include <vector>
#include <cstdint>
#include <sstream>
#include <iomanip>
#include <algorithm>
#include <string>

std::string hexListing(const std::vector<std::uint8_t>& bytes, std::uint32_t offset) {
    std::ostringstream out;
    out << std::hex << std::setfill('0');
    for (std::size_t i = 0; i < bytes.size(); i += 16) {
        auto n = std::min<std::size_t>(16, bytes.size()-i);
        out << std::setw(8) << (offset + static_cast<std::uint32_t>(i)) << "  ";
        for (std::size_t j = 0; j < 16; ++j) {
            if (j < n) out << std::setw(2) << unsigned(bytes[i+j]) << ' ';
            else out << "   ";
            if (j == 7) out << ' ';
        }
        out << '|';
        for (std::size_t j = 0; j < n; ++j) {
            auto ch = bytes[i+j];
            out << static_cast<char>(32 <= ch && ch <= 126 ? ch : '.');
        }
        out << "|\n";
    }
    return out.str();
}
