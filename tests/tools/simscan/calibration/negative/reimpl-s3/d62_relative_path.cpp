// Description 62: express a target path relative to a base directory.
#include <cstddef>
#include <string>
#include <vector>

namespace reimpl_s3 {

namespace {

// Same rules as description 61.
std::string normalise(const std::string& path) {
    std::string p = path;
    for (char& c : p) {
        if (c == '\\') c = '/';
    }
    const bool absolute = !p.empty() && p[0] == '/';
    std::vector<std::string> parts;
    std::string part;
    auto take = [&]() {
        if (part.empty() || part == ".") {
        } else if (part == "..") {
            if (!parts.empty() && parts.back() != "..") {
                parts.pop_back();
            } else if (!absolute) {
                parts.push_back(part);
            }
        } else {
            parts.push_back(part);
        }
        part.clear();
    };
    for (char c : p) {
        if (c == '/') {
            take();
        } else {
            part += c;
        }
    }
    take();
    std::string out = absolute ? "/" : "";
    for (std::size_t i = 0; i < parts.size(); ++i) {
        if (i > 0) out += '/';
        out += parts[i];
    }
    return out.empty() ? "." : out;
}

std::vector<std::string> components(const std::string& normal) {
    std::vector<std::string> out;
    std::string cur;
    for (char c : normal) {
        if (c == '/') {
            if (!cur.empty()) out.push_back(cur);
            cur.clear();
        } else {
            cur += c;
        }
    }
    if (!cur.empty() && cur != ".") out.push_back(cur);
    return out;
}

}  // namespace

std::string relative_path(const std::string& target, const std::string& base) {
    const std::string t = normalise(target);
    const std::string b = normalise(base);
    const bool t_abs = t[0] == '/';
    const bool b_abs = b[0] == '/';
    if (t_abs != b_abs) return t;

    const std::vector<std::string> tp = components(t);
    const std::vector<std::string> bp = components(b);
    std::size_t common = 0;
    while (common < tp.size() && common < bp.size() && tp[common] == bp[common]) ++common;

    std::string out;
    for (std::size_t i = common; i < bp.size(); ++i) {
        if (bp[i] == "..") return t;  // cannot climb out of an unknown directory
        if (!out.empty()) out += '/';
        out += "..";
    }
    for (std::size_t i = common; i < tp.size(); ++i) {
        if (!out.empty()) out += '/';
        out += tp[i];
    }
    return out.empty() ? "." : out;
}

}  // namespace reimpl_s3

#ifdef REIMPL_S3_CHECK
#include "check.h"
int main() {
    using reimpl_s3::relative_path;
    CHECK(relative_path("/a/b/c.txt", "/a/x") == "../b/c.txt");
    CHECK(relative_path("/a/b", "/a/b/") == ".");
    CHECK(relative_path("a/b", "/a") == "a/b");
    CHECK(relative_path("x/y", ".") == "x/y");
    CHECK(relative_path("x", "../q") == "x");
    CHECK(relative_path("../p", "../q") == "../p");
    CHECK(relative_path("/", "/a/b") == "../..");
    CHECK(relative_path("a\\b\\c", "a/d") == "../b/c");
    return CHECK_RESULT();
}
#endif
