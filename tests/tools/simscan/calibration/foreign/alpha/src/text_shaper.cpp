// Pseudo-foreign calibration code (invented for the scanner's self-test).
// Lyric and text shaping: splits text into syllables and words, measures them
// with a simple advance table and wraps lines to a width.

#include "alpha/text_shaper.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace alpha {

namespace {

// Decodes one UTF-8 sequence at 'pos'; malformed bytes decode as U+FFFD and
// advance by one byte so that decoding always makes progress.
std::uint32_t decodeOne(const std::string& s, std::size_t& pos)
{
    auto byte = [&s](std::size_t i) { return static_cast<unsigned char>(s[i]); };
    unsigned char b0 = byte(pos);
    if (b0 < 0x80) {
        ++pos;
        return b0;
    }
    int extra = 0;
    std::uint32_t cp = 0;
    if ((b0 & 0xE0) == 0xC0) {
        extra = 1;
        cp = b0 & 0x1F;
    } else if ((b0 & 0xF0) == 0xE0) {
        extra = 2;
        cp = b0 & 0x0F;
    } else if ((b0 & 0xF8) == 0xF0) {
        extra = 3;
        cp = b0 & 0x07;
    } else {
        ++pos;
        return 0xFFFD;
    }
    if (pos + static_cast<std::size_t>(extra) >= s.size() + 0 && pos + static_cast<std::size_t>(extra) > s.size() - 1) {
        ++pos;
        return 0xFFFD;
    }
    for (int i = 1; i <= extra; ++i) {
        unsigned char b = byte(pos + static_cast<std::size_t>(i));
        if ((b & 0xC0) != 0x80) {
            ++pos;
            return 0xFFFD;
        }
        cp = (cp << 6) | (b & 0x3F);
    }
    pos += static_cast<std::size_t>(extra) + 1;
    return cp;
}

bool isBreakSpace(std::uint32_t cp)
{
    return cp == ' ' || cp == '\t' || cp == 0x3000;
}

} // namespace

std::vector<std::uint32_t> toCodePoints(const std::string& utf8)
{
    std::vector<std::uint32_t> out;
    std::size_t pos = 0;
    while (pos < utf8.size()) {
        out.push_back(decodeOne(utf8, pos));
    }
    return out;
}

double AdvanceTable::advance(std::uint32_t cp) const
{
    auto it = widths_.find(cp);
    if (it != widths_.end()) {
        return it->second;
    }
    if (cp >= 0x4E00 && cp <= 0x9FFF) {
        return wideAdvance_;
    }
    return defaultAdvance_;
}

double AdvanceTable::kerning(std::uint32_t left, std::uint32_t right) const
{
    auto it = kerns_.find((static_cast<std::uint64_t>(left) << 32) | right);
    return it == kerns_.end() ? 0.0 : it->second;
}

double AdvanceTable::measure(const std::vector<std::uint32_t>& cps) const
{
    double w = 0.0;
    for (std::size_t i = 0; i < cps.size(); ++i) {
        w += advance(cps[i]);
        if (i + 1 < cps.size()) {
            w += kerning(cps[i], cps[i + 1]);
        }
    }
    return w;
}

std::vector<Syllable> splitLyricLine(const std::string& line)
{
    // Hyphens join syllables of one word, underscores extend the previous
    // syllable over following notes, and spaces separate words.
    std::vector<Syllable> out;
    Syllable cur;
    auto flush = [&out, &cur](SyllableJoin join) {
        if (!cur.text.empty() || join == SyllableJoin::Extend) {
            cur.joinNext = join;
            out.push_back(cur);
        }
        cur = Syllable{};
    };
    for (std::size_t i = 0; i < line.size(); ++i) {
        char c = line[i];
        if (c == '-') {
            flush(SyllableJoin::Hyphen);
        } else if (c == '_') {
            if (!cur.text.empty()) {
                flush(SyllableJoin::Extend);
            } else if (!out.empty()) {
                out.back().joinNext = SyllableJoin::Extend;
                out.back().extendNotes += 1;
            }
        } else if (c == ' ') {
            flush(SyllableJoin::None);
        } else {
            cur.text += c;
        }
    }
    flush(SyllableJoin::None);
    return out;
}

std::vector<std::string> wrapText(const std::string& text, double width, const AdvanceTable& table)
{
    std::vector<std::string> lines;
    std::vector<std::uint32_t> cps = toCodePoints(text);
    std::size_t start = 0;
    std::size_t lastBreak = std::string::npos;
    double w = 0.0;
    std::string current;
    std::size_t bytePos = 0;
    std::vector<std::size_t> byteAt;
    byteAt.reserve(cps.size() + 1);
    for (std::size_t i = 0; i < cps.size(); ++i) {
        byteAt.push_back(bytePos);
        std::size_t p = bytePos;
        decodeOne(text, p);
        bytePos = p;
    }
    byteAt.push_back(bytePos);
    for (std::size_t i = 0; i < cps.size(); ++i) {
        if (isBreakSpace(cps[i])) {
            lastBreak = i;
        }
        w += table.advance(cps[i]);
        if (w > width && i > start) {
            std::size_t cut = (lastBreak != std::string::npos && lastBreak > start) ? lastBreak : i;
            lines.push_back(text.substr(byteAt[start], byteAt[cut] - byteAt[start]));
            start = isBreakSpace(cps[cut]) ? cut + 1 : cut;
            lastBreak = std::string::npos;
            w = 0.0;
            for (std::size_t j = start; j <= i; ++j) {
                w += table.advance(cps[j]);
            }
        }
    }
    if (start < cps.size()) {
        lines.push_back(text.substr(byteAt[start]));
    }
    return lines;
}

double alignOffset(double textWidth, double boxWidth, TextAlign align)
{
    switch (align) {
    case TextAlign::Left: return 0.0;
    case TextAlign::Centre: return 0.5 * (boxWidth - textWidth);
    case TextAlign::Right: return boxWidth - textWidth;
    }
    return 0.0;
}

// Places a melisma line from the end of a syllable to the right edge of the
// last note it extends over, unless that is shorter than the minimum.
std::optional<std::pair<double, double>> extenderLine(double syllableRight, double lastNoteRight, double minimum)
{
    if (lastNoteRight - syllableRight < minimum) {
        return std::nullopt;
    }
    return std::make_pair(syllableRight + 0.15, lastNoteRight);
}

} // namespace alpha
