#include <vector>
#include <string>
#include <algorithm>

std::vector<std::string> wrap(const std::string& text, int width) {
    std::size_t limit = std::max(1, width);
    std::vector<std::string> lines;
    std::size_t pos = 0;
    while (true) {
        std::string line;
        auto first = lines.size();
        while (pos < text.size() && text[pos] != '\n') {
            if (text[pos] == ' ' || text[pos] == '\t') {
                ++pos;
                continue;
            }
            auto start = pos;
            while (pos < text.size() && text[pos] != '\n' && text[pos] != ' ' && text[pos] != '\t')
                ++pos;
            if (!line.empty() && line.size() + 1 + (pos - start) > limit) {
                lines.push_back(line);
                line.clear();
            }
            while (pos - start >= limit) {
                lines.push_back(text.substr(start, limit));
                start += limit;
            }
            if (!line.empty())
                line += ' ';
            line.append(text, start, pos - start);
        }
        if (!line.empty() || lines.size() == first)
            lines.push_back(line);
        if (pos == text.size())
            return lines;
        ++pos;
    }
}
