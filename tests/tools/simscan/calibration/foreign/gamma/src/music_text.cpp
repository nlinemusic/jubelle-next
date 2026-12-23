// Pseudo-foreign calibration code (invented for the scanner's self-test).
// Music text helpers of the pseudo-gamma code base: meter strings, splitting
// a length into notatable values, key-signature letters, note names and
// dynamic markings.

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace pgam {

struct Meter {
    std::vector<int> groups; // numerator parts, e.g. 3+2 -> {3, 2}
    int unit = 4;            // denominator
    bool common = false;     // written as a symbol
    bool cut = false;
};

// Reads "4/4", "3+2+3/8", "C" (common time, 4/4) or "C|" (cut, 2/2). Spaces
// are ignored. Each numerator part is 1..99; the denominator is a power of
// two from 1 to 64.
std::optional<Meter> parseMeter(const std::string& raw)
{
    std::string s;
    for (char c : raw) {
        if (!std::isspace(static_cast<unsigned char>(c))) {
            s.push_back(c);
        }
    }
    Meter m;
    if (s == "C" || s == "c") {
        m.groups = {4};
        m.unit = 4;
        m.common = true;
        return m;
    }
    if (s == "C|" || s == "c|") {
        m.groups = {2};
        m.unit = 2;
        m.cut = true;
        return m;
    }
    std::size_t slash = s.find('/');
    if (slash == std::string::npos || slash == 0 || slash + 1 >= s.size()) {
        return std::nullopt;
    }
    std::string top = s.substr(0, slash);
    std::string bottom = s.substr(slash + 1);
    std::size_t start = 0;
    while (true) {
        std::size_t plus = top.find('+', start);
        std::string part = top.substr(start, plus == std::string::npos ? std::string::npos : plus - start);
        if (part.empty() || part.size() > 2) {
            return std::nullopt;
        }
        int v = 0;
        for (char c : part) {
            if (!std::isdigit(static_cast<unsigned char>(c))) {
                return std::nullopt;
            }
            v = v * 10 + (c - '0');
        }
        if (v < 1) {
            return std::nullopt;
        }
        m.groups.push_back(v);
        if (plus == std::string::npos) {
            break;
        }
        start = plus + 1;
    }
    if (bottom.size() > 2) {
        return std::nullopt;
    }
    int d = 0;
    for (char c : bottom) {
        if (!std::isdigit(static_cast<unsigned char>(c))) {
            return std::nullopt;
        }
        d = d * 10 + (c - '0');
    }
    if (d < 1 || d > 64 || (d & (d - 1)) != 0) {
        return std::nullopt;
    }
    m.unit = d;
    return m;
}

struct NoteValue {
    int base;  // 1 = whole, 2 = half, 4 = quarter, ... 128
    int dots;  // 0, 1 or 2
};

// Splits a length, given in 128th notes (a whole note is 128), into written
// values from longest to shortest, each plain, dotted or double-dotted,
// taking at each step the longest value that still fits. Lengths that are
// not positive give an empty list.
std::vector<NoteValue> splitLength(int length128)
{
    std::vector<NoteValue> out;
    if (length128 <= 0) {
        return out;
    }
    struct Cand { int len; NoteValue v; };
    std::vector<Cand> table;
    for (int base = 1; base <= 128; base *= 2) {
        int plain = 128 / base;
        table.push_back(Cand{plain, NoteValue{base, 0}});
        if (plain % 2 == 0) {
            table.push_back(Cand{plain + plain / 2, NoteValue{base, 1}});
        }
        if (plain % 4 == 0) {
            table.push_back(Cand{plain + plain / 2 + plain / 4, NoteValue{base, 2}});
        }
    }
    // longest first; for equal lengths prefer fewer dots
    for (std::size_t i = 1; i < table.size(); ++i) {
        for (std::size_t j = i; j > 0; --j) {
            const Cand& a = table[j - 1];
            const Cand& b = table[j];
            bool swap = b.len > a.len || (b.len == a.len && b.v.dots < a.v.dots);
            if (!swap) {
                break;
            }
            std::swap(table[j - 1], table[j]);
        }
    }
    int left = length128;
    while (left > 0) {
        for (const Cand& c : table) {
            if (c.len <= left) {
                out.push_back(c.v);
                left -= c.len;
                break;
            }
        }
    }
    return out;
}

// Letters altered by a key signature of 'fifths' (-7..7): sharps in the
// order F C G D A E B, flats in the reverse order. Out-of-range input gives
// an empty list.
std::vector<char> signatureLetters(int fifths)
{
    static const char order[] = {'F', 'C', 'G', 'D', 'A', 'E', 'B'};
    std::vector<char> out;
    if (fifths < -7 || fifths > 7) {
        return out;
    }
    if (fifths > 0) {
        for (int i = 0; i < fifths; ++i) {
            out.push_back(order[i]);
        }
    } else {
        for (int i = 0; i < -fifths; ++i) {
            out.push_back(order[6 - i]);
        }
    }
    return out;
}

// Name of a key number 0..127 (60 is middle C, written C4), with sharps or
// flats for the black keys, e.g. 61 -> "C#4" or "Db4", 0 -> "C-1".
std::string keyName(int key, bool flats)
{
    static const char* sharpNames[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    static const char* flatNames[] = {"C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B"};
    if (key < 0 || key > 127) {
        return std::string();
    }
    int pc = key % 12;
    int octave = key / 12 - 1;
    return std::string(flats ? flatNames[pc] : sharpNames[pc]) + std::to_string(octave);
}

// Inverse of keyName, more lenient: letter in either case, any number of
// '#' or 'b' (also 'x' for a double sharp), optional octave (default 4,
// may be negative). Results outside 0..127 are rejected.
std::optional<int> keyFromName(const std::string& name)
{
    if (name.empty()) {
        return std::nullopt;
    }
    static const int steps[] = {9, 11, 0, 2, 4, 5, 7}; // A B C D E F G
    char letter = static_cast<char>(std::toupper(static_cast<unsigned char>(name[0])));
    if (letter < 'A' || letter > 'G') {
        return std::nullopt;
    }
    int pc = steps[letter - 'A'];
    std::size_t i = 1;
    int alter = 0;
    while (i < name.size() && (name[i] == '#' || name[i] == 'b' || name[i] == 'x')) {
        alter += name[i] == '#' ? 1 : (name[i] == 'x' ? 2 : -1);
        ++i;
    }
    int octave = 4;
    if (i < name.size()) {
        std::string rest = name.substr(i);
        std::size_t k = 0;
        bool neg = false;
        if (rest[0] == '-') {
            neg = true;
            k = 1;
        }
        if (k >= rest.size() || rest.size() - k > 2) {
            return std::nullopt;
        }
        int v = 0;
        for (; k < rest.size(); ++k) {
            if (!std::isdigit(static_cast<unsigned char>(rest[k]))) {
                return std::nullopt;
            }
            v = v * 10 + (rest[k] - '0');
        }
        octave = neg ? -v : v;
    }
    int key = (octave + 1) * 12 + pc + alter;
    if (key < 0 || key > 127) {
        return std::nullopt;
    }
    return key;
}

// Playback velocity (1..127) for a dynamic marking. Plain levels from pppp
// to ffff use a table; "sf", "sfz", "fz" and "rf" are accents worth the
// previous level plus 20 (capped); "fp" plays as f. Unknown text keeps the
// previous level. Any leading "sub." or "subito " is ignored.
int velocityFor(const std::string& mark, int previous)
{
    static const std::map<std::string, int> levels = {
        {"pppp", 12}, {"ppp", 20}, {"pp", 33}, {"p", 46}, {"mp", 60},
        {"mf", 74}, {"f", 88}, {"ff", 102}, {"fff", 114}, {"ffff", 124},
    };
    std::string m = mark;
    if (m.rfind("subito ", 0) == 0) {
        m = m.substr(7);
    } else if (m.rfind("sub.", 0) == 0) {
        m = m.substr(4);
        while (!m.empty() && m[0] == ' ') {
            m.erase(0, 1);
        }
    }
    if (previous < 1) {
        previous = 1;
    }
    if (previous > 127) {
        previous = 127;
    }
    auto it = levels.find(m);
    if (it != levels.end()) {
        return it->second;
    }
    if (m == "sf" || m == "sfz" || m == "fz" || m == "rf") {
        return previous + 20 > 127 ? 127 : previous + 20;
    }
    if (m == "fp") {
        return levels.at("f");
    }
    return previous;
}

} // namespace pgam
