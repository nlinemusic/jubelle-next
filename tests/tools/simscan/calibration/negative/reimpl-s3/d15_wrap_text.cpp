// Description 15: greedy word wrapping with paragraph breaks kept.
#include <cstddef>
#include <string>
#include <vector>

namespace reimpl_s3 {

namespace {

std::vector<std::string> words_of(const std::string& paragraph) {
    std::vector<std::string> words;
    std::string current;
    for (char c : paragraph) {
        if (c == ' ' || c == '\t') {
            if (!current.empty()) {
                words.push_back(current);
                current.clear();
            }
        } else {
            current.push_back(c);
        }
    }
    if (!current.empty()) words.push_back(current);
    return words;
}

void wrap_paragraph(const std::string& paragraph, std::size_t width,
                    std::vector<std::string>& out) {
    const std::vector<std::string> words = words_of(paragraph);
    if (words.empty()) {
        out.emplace_back();
        return;
    }
    std::string line;
    for (std::string word : words) {
        while (word.size() > width) {
            if (!line.empty()) {
                out.push_back(line);
                line.clear();
            }
            out.push_back(word.substr(0, width));
            word.erase(0, width);
        }
        if (word.empty()) continue;
        if (line.empty()) {
            line = word;
        } else if (line.size() + 1 + word.size() <= width) {
            line += ' ';
            line += word;
        } else {
            out.push_back(line);
            line = word;
        }
    }
    if (!line.empty()) out.push_back(line);
}

}  // namespace

std::vector<std::string> wrap_text(const std::string& text, int width) {
    const std::size_t w = width < 1 ? 1 : static_cast<std::size_t>(width);
    std::vector<std::string> lines;
    std::size_t start = 0;
    for (;;) {
        const std::size_t nl = text.find('\n', start);
        if (nl == std::string::npos) {
            wrap_paragraph(text.substr(start), w, lines);
            break;
        }
        wrap_paragraph(text.substr(start, nl - start), w, lines);
        start = nl + 1;
    }
    return lines;
}

}  // namespace reimpl_s3

#ifdef REIMPL_S3_CHECK
#include "check.h"
int main() {
    using reimpl_s3::wrap_text;
    auto a = wrap_text("the quick  brown fox", 10);
    CHECK(a.size() == 2 && a[0] == "the quick" && a[1] == "brown fox");
    auto b = wrap_text("abcdefghij xy", 4);
    CHECK(b.size() == 4 && b[0] == "abcd" && b[1] == "efgh" && b[2] == "ij" && b[3] == "xy");
    auto c = wrap_text("one\n\ntwo", 0);
    CHECK(c.size() == 7 && c[0] == "o" && c[3].empty() && c[6] == "o");
    auto d = wrap_text("a\n\nb", 5);
    CHECK(d.size() == 3 && d[1].empty());
    auto e = wrap_text("ab cdefg h", 3);
    CHECK(e.size() == 4 && e[0] == "ab" && e[1] == "cde" && e[2] == "fg" && e[3] == "h");
    return CHECK_RESULT();
}
#endif
