#include <string_view>
#include <vector>
#include <array>

bool matches(std::string_view text, std::string_view pattern) {
    std::vector<bool> reachable(text.size() + 1);
    reachable[0] = true;
    std::size_t p = 0;
    auto literal = [&](std::size_t& i) -> unsigned char {
        if (pattern[i] == '\\' && i + 1 < pattern.size())
            ++i;
        return pattern[i++];
    };
    while (p < pattern.size()) {
        std::array<bool, 256> accept{};
        if (pattern[p] == '*') {
            ++p;
            for (std::size_t j = 1; j <= text.size(); ++j)
                reachable[j] = reachable[j] || reachable[j - 1];
            continue;
        }
        if (pattern[p] == '?') {
            accept.fill(true);
            ++p;
        } else if (pattern[p] == '[') {
            auto i = p + 1;
            bool negate = i < pattern.size() && pattern[i] == '!';
            if (negate)
                ++i;
            auto start = i;
            while (i < pattern.size() && (i == start || pattern[i] != ']')) {
                unsigned from = literal(i);
                unsigned to = from;
                if (i + 1 < pattern.size() && pattern[i] == '-' && pattern[i + 1] != ']') {
                    ++i;
                    to = literal(i);
                }
                for (unsigned c = from; c <= to; ++c)
                    accept[c] = true;
            }
            if (i == pattern.size()) {
                accept.fill(false);
                accept['['] = true;
                ++p;
            } else {
                p = i + 1;
                if (negate)
                    for (auto& bit : accept)
                        bit = !bit;
            }
        } else {
            accept[literal(p)] = true;
        }
        for (auto j = text.size(); j > 0; --j)
            reachable[j] = reachable[j-1] && accept[static_cast<unsigned char>(text[j-1])];
        reachable[0] = false;
    }
    return reachable.back();
}
