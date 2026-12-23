// Description 43: give each distinct string a number from 1 in order of appearance.
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

namespace reimpl_s3 {

class StringPool {
public:
    std::uint32_t add(const std::string& s) {
        auto it = ids_.find(s);
        if (it != ids_.end()) return it->second;
        strings_.push_back(s);
        const auto id = static_cast<std::uint32_t>(strings_.size());
        ids_.emplace(s, id);
        return id;
    }

    std::uint32_t find(const std::string& s) const {
        auto it = ids_.find(s);
        return it == ids_.end() ? 0 : it->second;
    }

    const std::string& text(std::uint32_t id) const {
        if (id == 0 || id > strings_.size()) throw std::out_of_range("unknown string number");
        return strings_[id - 1];
    }

    std::size_t size() const { return strings_.size(); }

private:
    std::unordered_map<std::string, std::uint32_t> ids_;
    std::vector<std::string> strings_;
};

}  // namespace reimpl_s3

#ifdef REIMPL_S3_CHECK
#include "check.h"
int main() {
    reimpl_s3::StringPool pool;
    CHECK(pool.add("violin") == 1);
    CHECK(pool.add("viola") == 2);
    CHECK(pool.add("violin") == 1);
    CHECK(pool.find("viola") == 2 && pool.find("cello") == 0);
    CHECK(pool.text(2) == "viola");
    bool threw = false;
    try {
        pool.text(3);
    } catch (const std::out_of_range&) {
        threw = true;
    }
    CHECK(threw);
    return CHECK_RESULT();
}
#endif
