#include <string>
#include <cctype>

int naturalCompare(const std::string& a, const std::string& b) {
    auto digit = [](char c) { return c >= '0' && c <= '9'; };
    std::size_t i = 0, j = 0;
    int widthOrder = 0;
    while (i < a.size() && j < b.size()) {
        if (digit(a[i]) && digit(b[j])) {
            auto x = i, y = j;
            while (i < a.size() && digit(a[i])) ++i;
            while (j < b.size() && digit(b[j])) ++j;
            if (!widthOrder && i - x != j - y)
                widthOrder = i - x < j - y ? -1 : 1;
            while (x < i && a[x] == '0') ++x;
            while (y < j && b[y] == '0') ++y;
            if (i - x != j - y) return i - x < j - y ? -1 : 1;
            int order = a.compare(x, i - x, b, y, j - y);
            if (order) return order < 0 ? -1 : 1;
        } else {
            int x = std::tolower(static_cast<unsigned char>(a[i++]));
            int y = std::tolower(static_cast<unsigned char>(b[j++]));
            if (x != y) return x < y ? -1 : 1;
        }
    }
    if (i < a.size()) return 1;
    if (j < b.size()) return -1;
    if (widthOrder) return widthOrder;
    return a == b ? 0 : a < b ? -1 : 1;
}
