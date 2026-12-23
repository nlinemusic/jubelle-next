// Description 14: split one line of a delimited record into fields.
#include <cstddef>
#include <string>
#include <vector>

namespace reimpl_s3 {

struct RecordSplit {
    bool ok = true;
    std::vector<std::string> fields;
    std::size_t error_column = 0;
};

namespace {

bool is_blank(char c) { return c == ' ' || c == '\t'; }

std::string trim_blanks(const std::string& s) {
    std::size_t first = 0;
    std::size_t last = s.size();
    while (first < last && is_blank(s[first])) ++first;
    while (last > first && is_blank(s[last - 1])) --last;
    return s.substr(first, last - first);
}

RecordSplit fail_at(std::size_t column) {
    RecordSplit r;
    r.ok = false;
    r.error_column = column;
    return r;
}

}  // namespace

RecordSplit split_record(const std::string& line, char separator, bool trim_unquoted) {
    RecordSplit result;
    if (line.empty()) return result;

    const std::size_t n = line.size();
    std::size_t pos = 0;
    for (;;) {
        std::size_t look = pos;
        while (look < n && is_blank(line[look])) ++look;

        if (look < n && line[look] == '"') {
            const std::size_t open = look;
            std::string value;
            std::size_t i = open + 1;
            bool closed = false;
            while (i < n) {
                if (line[i] == '"') {
                    if (i + 1 < n && line[i + 1] == '"') {
                        value.push_back('"');
                        i += 2;
                        continue;
                    }
                    ++i;
                    closed = true;
                    break;
                }
                value.push_back(line[i]);
                ++i;
            }
            if (!closed) return fail_at(open);
            while (i < n && is_blank(line[i])) ++i;
            result.fields.push_back(value);
            if (i == n) return result;
            if (line[i] != separator) return fail_at(i);
            pos = i + 1;
            continue;
        }

        const std::size_t stop = line.find(separator, pos);
        std::string value = stop == std::string::npos ? line.substr(pos)
                                                      : line.substr(pos, stop - pos);
        if (trim_unquoted) value = trim_blanks(value);
        result.fields.push_back(value);
        if (stop == std::string::npos) return result;
        pos = stop + 1;
    }
}

}  // namespace reimpl_s3

#ifdef REIMPL_S3_CHECK
#include "check.h"
int main() {
    using reimpl_s3::split_record;
    auto a = split_record("a, b ,c", ',', true);
    CHECK(a.ok && a.fields.size() == 3 && a.fields[1] == "b");
    auto b = split_record("x,", ',', false);
    CHECK(b.ok && b.fields.size() == 2 && b.fields[1].empty());
    CHECK(split_record("", ',', false).fields.empty());
    auto c = split_record("  \"he said \"\"hi\"\"\" ;2", ';', false);
    CHECK(c.ok && c.fields[0] == "he said \"hi\"" && c.fields[1] == "2");
    auto d = split_record("\"open", ',', false);
    CHECK(!d.ok && d.error_column == 0);
    auto e = split_record("\"q\"x,1", ',', false);
    CHECK(!e.ok && e.error_column == 3);
    auto f = split_record("\"a,b\",c", ',', false);
    CHECK(f.ok && f.fields[0] == "a,b");
    return CHECK_RESULT();
}
#endif
