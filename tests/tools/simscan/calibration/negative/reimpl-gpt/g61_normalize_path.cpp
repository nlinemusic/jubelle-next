#include <algorithm>
#include <string>
#include <vector>
#include <sstream>

std::string normalizePath(std::string path) {
    std::replace(path.begin(), path.end(), '\\', '/');
    const bool absolute = !path.empty() && path[0] == '/';
    std::vector<std::string> components;
    std::istringstream in(path);
    std::string part;
    while (std::getline(in, part, '/')) {
        if (part.empty() || part == ".") continue;
        if (part == "..") {
            if (!components.empty() && components.back() != "..") components.pop_back();
            else if (!absolute) components.push_back(part);
        } else components.push_back(part);
    }
    std::string result = absolute ? "/" : "";
    for (const auto& component : components) {
        if (!result.empty() && result.back() != '/') result += '/';
        result += component;
    }
    return result.empty() ? "." : result;
}
