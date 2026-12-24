#include <string>
#include <set>
#include <algorithm>

std::string freeFileName(const std::string& name, const std::set<std::string>& taken) {
    if (!taken.count(name)) return name;
    auto separator = name.find_last_of("/\\");
    std::size_t partStart = separator == std::string::npos ? 0 : separator+1;
    auto dot = name.find_last_of('.');
    if (dot == std::string::npos || dot <= partStart) dot = name.size();
    std::string stem = name.substr(0, dot), ext = name.substr(dot);
    if (!stem.empty() && stem.back() == ')') {
        auto open = stem.rfind(" (");
        if (open != std::string::npos && open >= partStart && open+3 < stem.size() &&
            std::all_of(stem.begin()+open+2, stem.end()-1,
                        [](char c) { return c >= '0' && c <= '9'; })) stem.resize(open);
    }
    for (std::size_t suffix = 2;; ++suffix) {
        auto candidate = stem + " (" + std::to_string(suffix) + ")" + ext;
        if (!taken.count(candidate)) return candidate;
    }
}
