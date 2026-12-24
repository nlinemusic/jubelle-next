#include <algorithm>
#include <string>
#include <vector>

std::vector<std::string> wrapText(const std::string& text, int width) {
    const std::size_t limit = std::max(1, width);
    std::vector<std::string> lines;
    std::size_t begin = 0;
    for (;;) {
        auto end = text.find('\n', begin);
        if (end == std::string::npos) end = text.size();
        std::string line;
        bool sawWord = false;
        for (std::size_t i = begin; i < end;) {
            if (text[i] == ' ' || text[i] == '\t') { ++i; continue; }
            auto j = i;
            while (j < end && text[j] != ' ' && text[j] != '\t') ++j;
            sawWord = true;
            if (j - i > limit) {
                if (!line.empty()) { lines.push_back(line); line.clear(); }
                while (j - i >= limit) {
                    lines.push_back(text.substr(i, limit));
                    i += limit;
                }
            }
            if (i < j) {
                if (!line.empty() && line.size() + 1 + j - i > limit) {
                    lines.push_back(line);
                    line.clear();
                }
                if (!line.empty()) line += ' ';
                line.append(text, i, j - i);
            }
            i = j;
        }
        if (!line.empty() || !sawWord) lines.push_back(line);
        if (end == text.size()) break;
        begin = end + 1;
    }
    return lines;
}
