// Negative control for SPEC-906-R-104 (a), description 6.
// Written by session T-M01-04b from the plain-language description only.
#include <string>
#include <vector>

namespace calib_s2 {

enum class SyllablePart { Whole, Start, Middle, End };

struct LyricSyllable {
    std::string text;
    SyllablePart part = SyllablePart::Whole;
    int extenderSteps = 0; // how many underscores followed this syllable
};

std::vector<LyricSyllable> splitLyricLine(const std::string& line)
{
    std::vector<LyricSyllable> out;
    std::string current;
    bool continuesWord = false; // previous syllable ended with a hyphen

    auto flush = [&](bool hyphenFollows) {
        if (current.empty())
            return;
        LyricSyllable s;
        s.text = current;
        if (continuesWord)
            s.part = hyphenFollows ? SyllablePart::Middle : SyllablePart::End;
        else
            s.part = hyphenFollows ? SyllablePart::Start : SyllablePart::Whole;
        out.push_back(s);
        current.clear();
        continuesWord = hyphenFollows;
    };

    for (char c : line) {
        switch (c) {
        case '-':
            flush(true);
            break;
        case ' ':
            flush(false);
            continuesWord = false;
            break;
        case '_':
            flush(false);
            if (!out.empty())
                ++out.back().extenderSteps;
            break;
        default:
            current += c;
        }
    }
    flush(false);
    return out;
}

} // namespace calib_s2
