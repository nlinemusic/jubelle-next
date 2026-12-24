#include <string>
#include <algorithm>
#include <cstdint>

std::string rehearsalLabel(std::int64_t index) {
    if (index < 0) return {};
    constexpr char alphabet[] = "ABCDEFGHJKLMNPQRSTUVWXYZ";
    std::string result;
    do {
        result += alphabet[index % 24];
        index = index / 24 - 1;
    } while (index >= 0);
    std::reverse(result.begin(), result.end());
    return result;
}
