#include <string>
#include <unordered_map>
#include <vector>
#include <stdexcept>

class StringPool {
    std::unordered_map<std::string, std::size_t> ids;
    std::vector<std::string> strings;
public:
    std::size_t find(const std::string& word) const {
        auto pos = ids.find(word);
        return pos == ids.end() ? 0 : pos->second;
    }
    std::size_t intern(const std::string& word) {
        auto found = find(word);
        if (found) return found;
        strings.push_back(word);
        ids.emplace(word, strings.size());
        return strings.size();
    }
    std::string get(std::size_t id) const {
        if (id == 0 || id > strings.size()) throw std::out_of_range("Unknown string id");
        return strings[id - 1];
    }
};
