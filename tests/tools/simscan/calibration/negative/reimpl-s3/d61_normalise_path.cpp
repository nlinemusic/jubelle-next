// Description 61: normalise a path ('\\' as '/', ".", "..", repeated separators).
#include <cstddef>
#include <string>
#include <vector>

namespace reimpl_s3 {

std::string normalise_path(const std::string& path) {
    std::string p = path;
    for (char& c : p) {
        if (c == '\\') c = '/';
    }
    const bool absolute = !p.empty() && p[0] == '/';

    std::vector<std::string> parts;
    std::size_t start = 0;
    while (start <= p.size()) {
        std::size_t slash = p.find('/', start);
        if (slash == std::string::npos) slash = p.size();
        const std::string part = p.substr(start, slash - start);
        start = slash + 1;

        if (part.empty() || part == ".") continue;
        if (part == "..") {
            if (!parts.empty() && parts.back() != "..") {
                parts.pop_back();
            } else if (!absolute) {
                parts.push_back(part);
            }
            continue;
        }
        parts.push_back(part);
    }

    std::string out = absolute ? "/" : "";
    for (std::size_t i = 0; i < parts.size(); ++i) {
        if (i > 0) out += '/';
        out += parts[i];
    }
    if (out.empty()) out = ".";
    return out;
}

}  // namespace reimpl_s3

#ifdef REIMPL_S3_CHECK
#include "check.h"
int main() {
    using reimpl_s3::normalise_path;
    CHECK(normalise_path("a//b/./c/") == "a/b/c");
    CHECK(normalise_path("a\\b\\..\\c") == "a/c");
    CHECK(normalise_path("/../x") == "/x");
    CHECK(normalise_path("../../x/..") == "../..");
    CHECK(normalise_path("a/../..") == "..");
    CHECK(normalise_path("/") == "/");
    CHECK(normalise_path("//") == "/");
    CHECK(normalise_path("") == ".");
    CHECK(normalise_path("a/..") == ".");
    return CHECK_RESULT();
}
#endif
