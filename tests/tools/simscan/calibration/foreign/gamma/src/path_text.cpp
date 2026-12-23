// Pseudo-foreign calibration code (invented for the scanner's self-test).
// Path strings with '/' separators: normalising, relative paths and
// numbered copies of a name.

#include <cctype>
#include <set>
#include <string>
#include <vector>

namespace pgam {

static std::vector<std::string> splitParts(const std::string& p)
{
    std::vector<std::string> parts;
    std::string cur;
    for (char c : p) {
        if (c == '/' || c == '\\') {
            if (!cur.empty()) {
                parts.push_back(cur);
                cur.clear();
            }
        } else {
            cur.push_back(c);
        }
    }
    if (!cur.empty()) {
        parts.push_back(cur);
    }
    return parts;
}

// Normal form: backslashes become '/', repeated separators collapse, "."
// parts vanish, ".." removes the part before it. On an absolute path, ".."
// at the root is dropped; on a relative path, leading ".." parts are kept.
// An empty relative result is ".". No trailing '/' except the root itself.
std::string normalisePath(const std::string& p)
{
    bool absolute = !p.empty() && (p[0] == '/' || p[0] == '\\');
    std::vector<std::string> out;
    for (const std::string& part : splitParts(p)) {
        if (part == ".") {
            continue;
        }
        if (part == "..") {
            if (!out.empty() && out.back() != "..") {
                out.pop_back();
            } else if (!absolute) {
                out.push_back(part);
            }
            continue;
        }
        out.push_back(part);
    }
    std::string res = absolute ? "/" : "";
    for (std::size_t i = 0; i < out.size(); ++i) {
        if (i > 0) {
            res.push_back('/');
        }
        res += out[i];
    }
    if (res.empty()) {
        res = ".";
    }
    return res;
}

// Path of 'target' as seen from the directory 'base'. Both are normalised
// first; both must be absolute or both relative, otherwise the normalised
// target is returned unchanged. Same location gives ".".
std::string relativeTo(const std::string& base, const std::string& target)
{
    std::string nb = normalisePath(base);
    std::string nt = normalisePath(target);
    bool ab = nb[0] == '/';
    bool at = nt[0] == '/';
    if (ab != at) {
        return nt;
    }
    std::vector<std::string> b = splitParts(nb == "." ? "" : nb);
    std::vector<std::string> t = splitParts(nt == "." ? "" : nt);
    std::size_t common = 0;
    while (common < b.size() && common < t.size() && b[common] == t[common]) {
        ++common;
    }
    for (std::size_t i = common; i < b.size(); ++i) {
        if (b[i] == "..") {
            return nt; // cannot climb back out of an unknown parent
        }
    }
    std::string res;
    for (std::size_t i = common; i < b.size(); ++i) {
        res += res.empty() ? ".." : "/..";
    }
    for (std::size_t i = common; i < t.size(); ++i) {
        if (!res.empty()) {
            res.push_back('/');
        }
        res += t[i];
    }
    return res.empty() ? "." : res;
}

// A name not in 'taken': the name itself if free, else "stem (2).ext",
// "stem (3).ext", ... An existing " (n)" at the end of the stem is removed
// first. The extension is the part from the last '.' of the final part,
// unless that '.' is its first character.
std::string freeName(const std::string& name, const std::set<std::string>& taken)
{
    if (taken.count(name) == 0) {
        return name;
    }
    std::size_t slash = name.find_last_of('/');
    std::size_t baseStart = slash == std::string::npos ? 0 : slash + 1;
    std::size_t dot = name.find_last_of('.');
    std::string stem;
    std::string ext;
    if (dot != std::string::npos && dot > baseStart) {
        stem = name.substr(0, dot);
        ext = name.substr(dot);
    } else {
        stem = name;
    }
    if (stem.size() >= 4 && stem.back() == ')') {
        std::size_t open = stem.rfind(" (");
        if (open != std::string::npos && open + 2 < stem.size() - 1) {
            bool digits = true;
            for (std::size_t k = open + 2; k + 1 < stem.size(); ++k) {
                if (!std::isdigit(static_cast<unsigned char>(stem[k]))) {
                    digits = false;
                    break;
                }
            }
            if (digits) {
                stem = stem.substr(0, open);
            }
        }
    }
    for (int n = 2;; ++n) {
        std::string cand = stem + " (" + std::to_string(n) + ")" + ext;
        if (taken.count(cand) == 0) {
            return cand;
        }
    }
}

} // namespace pgam
