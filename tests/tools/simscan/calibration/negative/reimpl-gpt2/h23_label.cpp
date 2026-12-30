#include <string>
#include <algorithm>

std::string rehearsalLabel(long long index) {
    constexpr char letters[] = "ABCDEFGHJKLMNPQRSTUVWXYZ";
    std::string label;
    while (index >= 0) {
        label += letters[index % 24];
        index = index / 24 - 1;
    }
    std::reverse(label.begin(), label.end());
    return label;
}
