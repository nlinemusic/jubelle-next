#include <algorithm>
#include <string>
#include <vector>
#include <sstream>

std::string relativePath(std::string target, std::string base) {
    struct Path { bool absolute; std::vector<std::string> parts; };
    auto normalize = [](std::string text) {
        std::replace(text.begin(), text.end(), '\\', '/');
        Path path{!text.empty() && text.front() == '/', {}};
        std::istringstream stream(text);
        std::string part;
        while (std::getline(stream, part, '/')) {
            if (part.empty() || part == ".") continue;
            if (part == "..") {
                if (!path.parts.empty() && path.parts.back() != "..") path.parts.pop_back();
                else if (!path.absolute) path.parts.push_back(part);
            } else path.parts.push_back(part);
        }
        return path;
    };
    auto format = [](Path path) {
        std::string out = path.absolute ? "/" : "";
        for (const auto& part : path.parts) {
            if (!out.empty() && out.back() != '/') out += '/';
            out += part;
        }
        return out.empty() ? "." : out;
    };
    auto a = normalize(target), b = normalize(base);
    if (a.absolute != b.absolute) return format(a);
    std::size_t common = 0;
    while (common < a.parts.size() && common < b.parts.size() &&
           a.parts[common] == b.parts[common]) ++common;
    Path result{false, {}};
    for (std::size_t i = common; i < b.parts.size(); ++i) {
        if (b.parts[i] == "..") return format(a);
        result.parts.push_back("..");
    }
    result.parts.insert(result.parts.end(), a.parts.begin()+common, a.parts.end());
    return format(result);
}
