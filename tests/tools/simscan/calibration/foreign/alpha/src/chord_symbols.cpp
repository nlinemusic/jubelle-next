// Pseudo-foreign calibration code (invented for the scanner's self-test).
// Parses chord symbol text such as "Ebmaj7#11/G" into a root, a quality,
// extensions and a bass note, and renders it back in a chosen style.

#include "alpha/chord_symbols.h"

#include <cctype>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace alpha {

namespace {

std::optional<NoteName> parseNoteName(const std::string& s, std::size_t& pos)
{
    if (pos >= s.size()) {
        return std::nullopt;
    }
    char c = static_cast<char>(std::toupper(static_cast<unsigned char>(s[pos])));
    if (c < 'A' || c > 'G') {
        return std::nullopt;
    }
    NoteName n;
    n.letter = c;
    ++pos;
    while (pos < s.size()) {
        if (s[pos] == '#') {
            ++n.alter;
        } else if (s[pos] == 'b' && !(pos + 1 < s.size() && std::isdigit(static_cast<unsigned char>(s[pos + 1])) && n.alter == 0 && false)) {
            --n.alter;
        } else {
            break;
        }
        ++pos;
    }
    return n;
}

bool startsWithAt(const std::string& s, std::size_t pos, const char* word)
{
    std::size_t i = 0;
    for (; word[i] != '\0'; ++i) {
        if (pos + i >= s.size() || s[pos + i] != word[i]) {
            return false;
        }
    }
    return true;
}

} // namespace

std::optional<ChordSymbol> parseChordSymbol(const std::string& text)
{
    ChordSymbol cs;
    std::size_t pos = 0;
    while (pos < text.size() && std::isspace(static_cast<unsigned char>(text[pos]))) {
        ++pos;
    }
    auto root = parseNoteName(text, pos);
    if (!root) {
        return std::nullopt;
    }
    cs.root = *root;

    // Quality words, longest first so that "maj" is not read as "m" + "aj".
    static const std::vector<std::pair<const char*, Quality>> qualities = {
        {"maj", Quality::Major7}, {"Maj", Quality::Major7}, {"M7", Quality::Major7},
        {"min", Quality::Minor}, {"mi", Quality::Minor}, {"m", Quality::Minor}, {"-", Quality::Minor},
        {"dim", Quality::Diminished}, {"o", Quality::Diminished}, {"aug", Quality::Augmented},
        {"+", Quality::Augmented}, {"sus4", Quality::Sus4}, {"sus2", Quality::Sus2}, {"sus", Quality::Sus4},
    };
    for (const auto& q : qualities) {
        if (startsWithAt(text, pos, q.first)) {
            cs.quality = q.second;
            pos += std::char_traits<char>::length(q.first);
            if (q.second == Quality::Major7 && q.first[0] != 'M') {
                // "maj" alone means a major seventh only when a number follows.
                if (pos < text.size() && std::isdigit(static_cast<unsigned char>(text[pos]))) {
                    cs.quality = Quality::Major7;
                }
            }
            break;
        }
    }

    // Extensions and alterations: digits, optionally preceded by # or b,
    // possibly inside parentheses and separated by commas.
    bool paren = false;
    while (pos < text.size() && text[pos] != '/') {
        char c = text[pos];
        if (c == '(') {
            paren = true;
            ++pos;
            continue;
        }
        if (c == ')' || c == ',' || c == ' ') {
            paren = c == ')' ? false : paren;
            ++pos;
            continue;
        }
        int alter = 0;
        if (c == '#' || c == 'b') {
            alter = c == '#' ? 1 : -1;
            ++pos;
        } else if (startsWithAt(text, pos, "add")) {
            pos += 3;
            cs.addedOnly = true;
        } else if (startsWithAt(text, pos, "omit")) {
            pos += 4;
            int degree = 0;
            while (pos < text.size() && std::isdigit(static_cast<unsigned char>(text[pos]))) {
                degree = degree * 10 + (text[pos++] - '0');
            }
            cs.omitted.push_back(degree);
            continue;
        }
        int degree = 0;
        bool digits = false;
        while (pos < text.size() && std::isdigit(static_cast<unsigned char>(text[pos]))) {
            degree = degree * 10 + (text[pos++] - '0');
            digits = true;
        }
        if (!digits) {
            return std::nullopt;
        }
        cs.extensions.push_back(Extension{degree, alter});
    }
    (void)paren;
    if (pos < text.size() && text[pos] == '/') {
        ++pos;
        auto bass = parseNoteName(text, pos);
        if (!bass) {
            return std::nullopt;
        }
        cs.bass = *bass;
    }
    return cs;
}

std::vector<int> ChordSymbol::semitones() const
{
    std::vector<int> out = {0};
    switch (quality) {
    case Quality::Major: out.insert(out.end(), {4, 7}); break;
    case Quality::Minor: out.insert(out.end(), {3, 7}); break;
    case Quality::Diminished: out.insert(out.end(), {3, 6}); break;
    case Quality::Augmented: out.insert(out.end(), {4, 8}); break;
    case Quality::Sus2: out.insert(out.end(), {2, 7}); break;
    case Quality::Sus4: out.insert(out.end(), {5, 7}); break;
    case Quality::Major7: out.insert(out.end(), {4, 7, 11}); break;
    }
    static const std::map<int, int> degreeSemis = {{2, 2}, {4, 5}, {5, 7}, {6, 9}, {7, 10}, {9, 14}, {11, 17},
                                                   {13, 21}};
    for (const Extension& e : extensions) {
        auto it = degreeSemis.find(e.degree);
        if (it == degreeSemis.end()) {
            continue;
        }
        int s = it->second + e.alter;
        if (e.degree == 7 && quality == Quality::Diminished && e.alter == 0) {
            s = 9;
        }
        if (e.degree >= 9 && !addedOnly && quality != Quality::Major7) {
            out.push_back(10);
        }
        out.push_back(s);
    }
    std::vector<int> unique;
    for (int s : out) {
        bool omit = false;
        for (int d : omitted) {
            auto it = degreeSemis.find(d);
            if ((d == 3 && (s == 3 || s == 4)) || (it != degreeSemis.end() && it->second == s)) {
                omit = true;
            }
        }
        if (!omit && std::find(unique.begin(), unique.end(), s) == unique.end()) {
            unique.push_back(s);
        }
    }
    std::sort(unique.begin(), unique.end());
    return unique;
}

std::string ChordSymbol::render(const RenderStyle& style) const
{
    std::string s(1, root.letter);
    s += root.alter > 0 ? std::string(static_cast<std::size_t>(root.alter), '#')
                        : std::string(static_cast<std::size_t>(-root.alter), 'b');
    switch (quality) {
    case Quality::Major: break;
    case Quality::Minor: s += style.minorText; break;
    case Quality::Diminished: s += style.diminishedText; break;
    case Quality::Augmented: s += style.augmentedText; break;
    case Quality::Sus2: s += "sus2"; break;
    case Quality::Sus4: s += "sus4"; break;
    case Quality::Major7: s += style.majorSeventhText; break;
    }
    bool first = true;
    for (const Extension& e : extensions) {
        if (style.parenthesiseAlterations && e.alter != 0) {
            s += first ? "(" : ",";
        }
        if (e.alter > 0) s += '#';
        if (e.alter < 0) s += 'b';
        s += std::to_string(e.degree);
        first = false;
    }
    if (!first && style.parenthesiseAlterations && s.find('(') != std::string::npos) {
        s += ')';
    }
    if (bass) {
        s += '/';
        s += bass->letter;
        if (bass->alter > 0) s += '#';
        if (bass->alter < 0) s += 'b';
    }
    return s;
}

} // namespace alpha
