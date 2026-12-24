#include <string>
#include <vector>
#include <functional>

bool wildcardMatch(const std::string& str, const std::string& pattern) {
    const auto n = str.size(), m = pattern.size();
    std::vector<std::vector<int>> memo(n + 1, std::vector<int>(m + 1, -1));
    std::function<bool(std::size_t, std::size_t)> match = [&](std::size_t i, std::size_t p) {
        int& result = memo[i][p];
        if (result != -1) return result != 0;
        bool ok = false;
        if (p == m) ok = i == n;
        else if (pattern[p] == '*') ok = match(i, p + 1) || (i < n && match(i + 1, p));
        else if (i < n) {
            char c = pattern[p];
            if (c == '?') ok = match(i + 1, p + 1);
            else if (c == '\\' && p + 1 < m)
                ok = str[i] == pattern[p + 1] && match(i + 1, p + 2);
            else if (c == '[') {
                std::size_t start = p + 1;
                bool negated = start < m && pattern[start] == '!';
                if (negated) ++start;
                auto end = start;
                if (end < m && pattern[end] == ']') ++end;
                while (end < m && pattern[end] != ']') {
                    if (pattern[end] == '\\' && end + 1 < m) ++end;
                    ++end;
                }
                if (end == m) ok = str[i] == '[' && match(i + 1, p + 1);
                else {
                    bool member = false;
                    auto nextChar = [&](std::size_t& pos) {
                        if (pattern[pos] == '\\' && pos + 1 < end) ++pos;
                        return static_cast<unsigned char>(pattern[pos++]);
                    };
                    auto value = static_cast<unsigned char>(str[i]);
                    while (start < end) {
                        auto first = nextChar(start);
                        if (start + 1 < end && pattern[start] == '-') {
                            ++start;
                            auto last = nextChar(start);
                            member = member || (value >= first && value <= last);
                        } else member = member || value == first;
                    }
                    ok = (member != negated) && match(i + 1, end + 1);
                }
            } else ok = c == str[i] && match(i + 1, p + 1);
        }
        result = ok;
        return ok;
    };
    return match(0, 0);
}
