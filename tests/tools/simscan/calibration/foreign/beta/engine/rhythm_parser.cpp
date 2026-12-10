// Pseudo-foreign calibration code (invented for the scanner's self-test).
// Parses a compact rhythm notation, e.g. "4 8. 16 [3:2 8 8 8] 2~4", into
// durations with dots, ties and nested tuplets, and reports errors by column.

#include "beta/rhythm_parser.h"

#include <cctype>
#include <sstream>
#include <string>
#include <vector>

namespace beta {

namespace {

struct Scanner {
    const std::string& text;
    std::size_t pos = 0;

    bool atEnd() const { return pos >= text.size(); }
    char peek() const { return atEnd() ? '\0' : text[pos]; }

    void skipSpace()
    {
        while (!atEnd() && std::isspace(static_cast<unsigned char>(text[pos]))) {
            ++pos;
        }
    }

    bool accept(char c)
    {
        if (peek() == c) {
            ++pos;
            return true;
        }
        return false;
    }

    int number()
    {
        int v = 0;
        bool any = false;
        while (!atEnd() && std::isdigit(static_cast<unsigned char>(text[pos]))) {
            v = v * 10 + (text[pos] - '0');
            ++pos;
            any = true;
        }
        return any ? v : -1;
    }
};

bool isPowerOfTwo(int v)
{
    return v > 0 && (v & (v - 1)) == 0;
}

} // namespace

std::string ParseError::describe() const
{
    std::ostringstream os;
    os << "column " << (column + 1) << ": " << message;
    return os.str();
}

Fraction RhythmItem::length() const
{
    // A value of n is 1/n of a whole note; each dot adds half of the previous
    // addition, so k dots multiply by (2^(k+1) - 1) / 2^k.
    Fraction f{1, value};
    if (dots > 0) {
        long long num = (1LL << (dots + 1)) - 1;
        long long den = 1LL << dots;
        f = f * Fraction{num, den};
    }
    return f * scale;
}

ParseResult RhythmParser::parse(const std::string& text) const
{
    ParseResult result;
    Scanner sc{text};
    std::vector<Fraction> scaleStack = {Fraction{1, 1}};
    std::vector<std::size_t> openAt;
    bool pendingTie = false;
    sc.skipSpace();
    while (!sc.atEnd()) {
        std::size_t start = sc.pos;
        if (sc.accept('[')) {
            int actual = sc.number();
            if (actual <= 0 || !sc.accept(':')) {
                result.errors.push_back({start, "tuplet must start with [actual:normal"});
                return result;
            }
            int normal = sc.number();
            if (normal <= 0) {
                result.errors.push_back({start, "tuplet normal count missing"});
                return result;
            }
            scaleStack.push_back(scaleStack.back() * Fraction{normal, actual});
            openAt.push_back(start);
            sc.skipSpace();
            continue;
        }
        if (sc.accept(']')) {
            if (scaleStack.size() == 1) {
                result.errors.push_back({start, "closing bracket without a tuplet"});
                return result;
            }
            scaleStack.pop_back();
            openAt.pop_back();
            sc.skipSpace();
            continue;
        }
        bool rest = sc.accept('r');
        int value = sc.number();
        if (value < 0) {
            result.errors.push_back({start, "expected a duration"});
            return result;
        }
        if (!isPowerOfTwo(value) || value > maxValue_) {
            result.errors.push_back({start, "duration must be a power of two up to the configured limit"});
            return result;
        }
        RhythmItem item;
        item.value = value;
        item.isRest = rest;
        item.scale = scaleStack.back();
        item.column = start;
        while (sc.accept('.')) {
            ++item.dots;
        }
        if (item.dots > maxDots_) {
            result.errors.push_back({start, "too many dots"});
            return result;
        }
        if (pendingTie) {
            if (rest || result.items.empty() || result.items.back().isRest) {
                result.errors.push_back({start, "a tie must join two notes"});
                return result;
            }
            result.items.back().tiedToNext = true;
            pendingTie = false;
        }
        result.items.push_back(item);
        if (sc.accept('~')) {
            pendingTie = true;
            continue;
        }
        sc.skipSpace();
    }
    if (pendingTie) {
        result.errors.push_back({text.size(), "tie at the end of the input"});
    }
    if (!openAt.empty()) {
        result.errors.push_back({openAt.back(), "tuplet is not closed"});
    }
    return result;
}

Fraction ParseResult::total() const
{
    Fraction sum{0, 1};
    for (const RhythmItem& i : items) {
        sum = sum + i.length();
    }
    return sum;
}

std::string RhythmParser::format(const std::vector<RhythmItem>& items) const
{
    std::ostringstream os;
    Fraction scale{1, 1};
    bool first = true;
    for (std::size_t i = 0; i < items.size(); ++i) {
        const RhythmItem& it = items[i];
        if (!(it.scale == scale)) {
            if (!(scale == Fraction{1, 1})) {
                os << ']';
            }
            if (!(it.scale == Fraction{1, 1})) {
                os << (first ? "" : " ") << '[' << it.scale.den << ':' << it.scale.num;
                first = false;
            }
            scale = it.scale;
        }
        if (!first) {
            os << ' ';
        }
        if (it.isRest) {
            os << 'r';
        }
        os << it.value;
        for (int d = 0; d < it.dots; ++d) {
            os << '.';
        }
        if (it.tiedToNext) {
            os << '~';
            os << items[i + 1 < items.size() ? i + 1 : i].value;
            ++i;
        }
        first = false;
    }
    if (!(scale == Fraction{1, 1})) {
        os << ']';
    }
    return os.str();
}

std::vector<std::size_t> barStarts(const std::vector<RhythmItem>& items, const Fraction& barLength)
{
    // Indices of the items that begin a new bar; an item that crosses a bar
    // line is reported at the bar where it begins.
    std::vector<std::size_t> out;
    Fraction pos{0, 1};
    Fraction nextBar{0, 1};
    for (std::size_t i = 0; i < items.size(); ++i) {
        if (!(pos < nextBar)) {
            out.push_back(i);
            while (!(pos < nextBar)) {
                nextBar = nextBar + barLength;
            }
        }
        pos = pos + items[i].length();
    }
    return out;
}

} // namespace beta
