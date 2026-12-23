// Pseudo-foreign calibration code (invented for the scanner's self-test).
// Numbering helpers: Roman numerals, rehearsal-style letter labels and
// bar-number range lists ("1-4, 7, 9-").

#include <algorithm>
#include <cctype>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace pgam {

// Roman numeral for 1..3999 in the usual subtractive form; upper or lower case.
std::string romanFromInt(int value, bool lower)
{
    if (value < 1 || value > 3999) {
        return std::string();
    }
    struct Step { int v; const char* s; };
    static const Step steps[] = {
        {1000, "M"}, {900, "CM"}, {500, "D"}, {400, "CD"},
        {100, "C"},  {90, "XC"},  {50, "L"},  {40, "XL"},
        {10, "X"},   {9, "IX"},   {5, "V"},   {4, "IV"}, {1, "I"},
    };
    std::string out;
    for (const Step& st : steps) {
        while (value >= st.v) {
            out += st.s;
            value -= st.v;
        }
    }
    if (lower) {
        for (char& c : out) {
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }
    }
    return out;
}

// Reads a Roman numeral in either case. Only the canonical spelling is
// accepted: the value is computed, converted back, and compared.
std::optional<int> intFromRoman(const std::string& text)
{
    if (text.empty() || text.size() > 15) {
        return std::nullopt;
    }
    auto digit = [](char c) -> int {
        switch (std::toupper(static_cast<unsigned char>(c))) {
        case 'I': return 1;
        case 'V': return 5;
        case 'X': return 10;
        case 'L': return 50;
        case 'C': return 100;
        case 'D': return 500;
        case 'M': return 1000;
        default: return 0;
        }
    };
    int total = 0;
    for (std::size_t i = 0; i < text.size(); ++i) {
        int d = digit(text[i]);
        if (d == 0) {
            return std::nullopt;
        }
        int next = i + 1 < text.size() ? digit(text[i + 1]) : 0;
        total += d < next ? -d : d;
    }
    std::string upper;
    for (char c : text) {
        upper.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(c))));
    }
    if (total < 1 || romanFromInt(total, false) != upper) {
        return std::nullopt;
    }
    return total;
}

// Letter label for the n-th mark (0-based): A, B, ... skipping I and O, then
// two letters AA, AB, ..., then three, like a bijective numeral over the 24
// usable letters.
std::string markLabel(long index)
{
    static const char letters[] = "ABCDEFGHJKLMNPQRSTUVWXYZ";
    const long base = 24;
    if (index < 0) {
        return std::string();
    }
    std::string out;
    long n = index + 1;
    while (n > 0) {
        long r = (n - 1) % base;
        out.push_back(letters[r]);
        n = (n - 1) / base;
    }
    std::reverse(out.begin(), out.end());
    return out;
}

// Inverse of markLabel; returns -1 for anything that is not a label.
long markIndex(const std::string& label)
{
    static const std::string letters = "ABCDEFGHJKLMNPQRSTUVWXYZ";
    if (label.empty() || label.size() > 6) {
        return -1;
    }
    long n = 0;
    for (char c : label) {
        std::size_t pos = letters.find(static_cast<char>(std::toupper(static_cast<unsigned char>(c))));
        if (pos == std::string::npos) {
            return -1;
        }
        n = n * 24 + static_cast<long>(pos) + 1;
    }
    return n - 1;
}

struct RangeListResult {
    std::vector<std::pair<int, int>> ranges; // inclusive, sorted, merged
    bool ok = true;
    std::string error;
};

// Parses a list such as "1-4, 7, 9-" against the numbers lo..hi. Items are
// separated by commas; spaces are ignored. "a-" runs to hi, "-b" from lo.
// Out-of-range, reversed or malformed items are errors. Overlapping and
// touching ranges are merged.
RangeListResult parseRangeList(const std::string& text, int lo, int hi)
{
    RangeListResult res;
    std::string compact;
    for (char c : text) {
        if (c != ' ' && c != '\t') {
            compact.push_back(c);
        }
    }
    if (compact.empty()) {
        return res;
    }
    std::vector<std::pair<int, int>> items;
    std::size_t pos = 0;
    while (pos <= compact.size()) {
        std::size_t comma = compact.find(',', pos);
        std::string item = compact.substr(pos, comma == std::string::npos ? std::string::npos : comma - pos);
        if (item.empty()) {
            res.ok = false;
            res.error = "empty item";
            return res;
        }
        std::size_t dash = item.find('-');
        auto readNum = [](const std::string& s, int& v) -> bool {
            if (s.empty() || s.size() > 9) {
                return false;
            }
            v = 0;
            for (char c : s) {
                if (!std::isdigit(static_cast<unsigned char>(c))) {
                    return false;
                }
                v = v * 10 + (c - '0');
            }
            return true;
        };
        int a = 0;
        int b = 0;
        if (dash == std::string::npos) {
            if (!readNum(item, a)) {
                res.ok = false;
                res.error = "bad number: " + item;
                return res;
            }
            b = a;
        } else {
            std::string left = item.substr(0, dash);
            std::string right = item.substr(dash + 1);
            if (left.empty() && right.empty()) {
                res.ok = false;
                res.error = "lone dash";
                return res;
            }
            if (left.empty()) {
                a = lo;
            } else if (!readNum(left, a)) {
                res.ok = false;
                res.error = "bad number: " + left;
                return res;
            }
            if (right.empty()) {
                b = hi;
            } else if (!readNum(right, b)) {
                res.ok = false;
                res.error = "bad number: " + right;
                return res;
            }
        }
        if (a > b) {
            res.ok = false;
            res.error = "reversed range: " + item;
            return res;
        }
        if (a < lo || b > hi) {
            res.ok = false;
            res.error = "out of range: " + item;
            return res;
        }
        items.emplace_back(a, b);
        if (comma == std::string::npos) {
            break;
        }
        pos = comma + 1;
    }
    std::sort(items.begin(), items.end());
    for (const auto& r : items) {
        if (!res.ranges.empty() && r.first <= res.ranges.back().second + 1) {
            res.ranges.back().second = std::max(res.ranges.back().second, r.second);
        } else {
            res.ranges.push_back(r);
        }
    }
    return res;
}

// Writes a set of numbers (any order, duplicates allowed) back as a compact
// list: runs of three or more become "a-b", a run of two is written "a, b".
std::string formatRangeList(std::vector<int> numbers)
{
    std::sort(numbers.begin(), numbers.end());
    numbers.erase(std::unique(numbers.begin(), numbers.end()), numbers.end());
    std::string out;
    std::size_t i = 0;
    auto append = [&out](const std::string& piece) {
        if (!out.empty()) {
            out += ", ";
        }
        out += piece;
    };
    while (i < numbers.size()) {
        std::size_t j = i;
        while (j + 1 < numbers.size() && numbers[j + 1] == numbers[j] + 1) {
            ++j;
        }
        std::size_t len = j - i + 1;
        if (len >= 3) {
            append(std::to_string(numbers[i]) + "-" + std::to_string(numbers[j]));
        } else {
            for (std::size_t k = i; k <= j; ++k) {
                append(std::to_string(numbers[k]));
            }
        }
        i = j + 1;
    }
    return out;
}

} // namespace pgam
