#include <string>
#include <algorithm>
#include <map>

int dynamicLoudness(std::string marking, int previous) {
    previous = std::clamp(previous, 1, 127);
    if (marking.compare(0, 7, "subito ") == 0) marking.erase(0, 7);
    else if (marking.compare(0, 4, "sub.") == 0) {
        auto pos = marking.find_first_not_of(' ', 4);
        marking = pos == std::string::npos ? "" : marking.substr(pos);
    }
    static const std::map<std::string, int> levels = {
        {"pppp",12},{"ppp",20},{"pp",33},{"p",46},{"mp",60},{"mf",74},
        {"f",88},{"ff",102},{"fff",114},{"ffff",124},{"fp",88}
    };
    auto level = levels.find(marking);
    if (level != levels.end()) return level->second;
    if (marking == "sf" || marking == "sfz" || marking == "fz" || marking == "rf")
        return std::min(previous+20, 127);
    return previous;
}
