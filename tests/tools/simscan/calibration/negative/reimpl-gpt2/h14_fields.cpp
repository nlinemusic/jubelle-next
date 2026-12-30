#include <string>
#include <vector>
#include <stdexcept>

std::vector<std::string> splitRecord(const std::string& line, char sep, bool trim) {
    std::vector<std::string> fields;
    if (line.empty())
        return fields;
    std::size_t i = 0;
    auto skip = [&] {
        while (i < line.size() && line[i] != sep && (line[i] == ' ' || line[i] == '\t'))
            ++i;
    };
    while (true) {
        auto start = i;
        skip();
        std::string field;
        if (i < line.size() && line[i] == '"') {
            auto opening = i++;
            while (true) {
                if (i == line.size())
                    throw std::invalid_argument("unclosed quote at column " + std::to_string(opening));
                char c = line[i++];
                if (c == '"') {
                    if (i == line.size() || line[i] != '"')
                        break;
                    ++i;
                }
                field += c;
            }
            skip();
            if (i < line.size() && line[i] != sep)
                throw std::invalid_argument("unexpected text at column " + std::to_string(i));
        } else {
            if (trim)
                start = i;
            while (i < line.size() && line[i] != sep)
                ++i;
            field = line.substr(start, i - start);
            if (trim)
                field.erase(field.find_last_not_of(" \t") + 1);
        }
        fields.push_back(field);
        if (i == line.size())
            return fields;
        ++i;
    }
}
