#include <string_view>
#include <cctype>

int naturalCompare(std::string_view a, std::string_view b) {
    auto x = a, y = b;
    int padding = 0;
    auto digit = [](char c) { return c >= '0' && c <= '9'; };
    auto number = [&](std::string_view& s) {
        std::size_t n = 0;
        while (n < s.size() && digit(s[n]))
            ++n;
        auto run = s.substr(0, n);
        s.remove_prefix(n);
        return run;
    };
    while (!x.empty() && !y.empty()) {
        if (digit(x.front()) && digit(y.front())) {
            auto u = number(x), v = number(y);
            if (!padding && u.size() != v.size())
                padding = u.size() < v.size() ? -1 : 1;
            while (!u.empty() && u.front() == '0')
                u.remove_prefix(1);
            while (!v.empty() && v.front() == '0')
                v.remove_prefix(1);
            if (u.size() != v.size())
                return u.size() < v.size() ? -1 : 1;
            if (u != v)
                return u.compare(v);
        } else {
            int d = std::tolower(static_cast<unsigned char>(x.front()))
                  - std::tolower(static_cast<unsigned char>(y.front()));
            if (d)
                return d;
            x.remove_prefix(1);
            y.remove_prefix(1);
        }
    }
    if (x.empty() != y.empty())
        return x.empty() ? -1 : 1;
    return padding ? padding : a.compare(b);
}
