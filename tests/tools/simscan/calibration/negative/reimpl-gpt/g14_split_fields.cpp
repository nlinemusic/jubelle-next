#include <string>
#include <vector>
#include <stdexcept>

std::vector<std::string> splitFields(const std::string& line, char sep, bool trim) {
    std::vector<std::string> fields;
    if (line.empty()) return fields;
    auto space = [](char c) { return c == ' ' || c == '\t'; };
    std::size_t pos = 0;
    for (;;) {
        std::size_t start = pos;
        while (pos < line.size() && line[pos] != sep && space(line[pos])) ++pos;
        std::string field;
        if (pos < line.size() && line[pos] == '"') {
            ++pos;
            bool closed = false;
            while (pos < line.size()) {
                char c = line[pos++];
                if (c != '"') {
                    field += c;
                } else if (pos < line.size() && line[pos] == '"') {
                    field += '"';
                    ++pos;
                } else {
                    closed = true;
                    break;
                }
            }
            if (!closed) throw std::runtime_error("Unterminated quote at column " + std::to_string(pos));
            while (pos < line.size() && line[pos] != sep && space(line[pos])) ++pos;
            if (pos < line.size() && line[pos] != sep)
                throw std::runtime_error("Unexpected text at column " + std::to_string(pos));
        } else {
            while (pos < line.size() && line[pos] != sep) ++pos;
            auto end = pos;
            if (trim) {
                while (start < end && space(line[start])) ++start;
                while (end > start && space(line[end - 1])) --end;
            }
            field = line.substr(start, end - start);
        }
        fields.push_back(field);
        if (pos == line.size()) break;
        ++pos;
    }
    return fields;
}
