// Description 63: find a free file name "stem (n).ext" not already taken.
#include <cstddef>
#include <set>
#include <string>

namespace reimpl_s3 {

std::string free_file_name(const std::string& name, const std::set<std::string>& taken) {
    if (taken.count(name) == 0) return name;

    const std::size_t slash = name.find_last_of('/');
    const std::size_t part_start = slash == std::string::npos ? 0 : slash + 1;
    std::size_t dot = name.find_last_of('.');
    if (dot == std::string::npos || dot < part_start || dot == part_start) dot = name.size();

    std::string stem = name.substr(0, dot);
    const std::string ext = name.substr(dot);

    // Drop an existing " (digits)" suffix from the stem.
    if (!stem.empty() && stem.back() == ')') {
        std::size_t k = stem.size() - 1;
        std::size_t digits = 0;
        while (k > 0 && stem[k - 1] >= '0' && stem[k - 1] <= '9') {
            --k;
            ++digits;
        }
        if (digits > 0 && k >= 2 && stem[k - 1] == '(' && stem[k - 2] == ' ') {
            stem.erase(k - 2);
        }
    }

    for (unsigned long n = 2;; ++n) {
        std::string candidate = stem + " (" + std::to_string(n) + ")" + ext;
        if (taken.count(candidate) == 0) return candidate;
    }
}

}  // namespace reimpl_s3

#ifdef REIMPL_S3_CHECK
#include "check.h"
int main() {
    using reimpl_s3::free_file_name;
    CHECK(free_file_name("song.jnx", {}) == "song.jnx");
    CHECK(free_file_name("song.jnx", {"song.jnx"}) == "song (2).jnx");
    CHECK(free_file_name("song.jnx", {"song.jnx", "song (2).jnx"}) == "song (3).jnx");
    CHECK(free_file_name("song (2).jnx", {"song (2).jnx"}) == "song (3).jnx");
    CHECK(free_file_name("song (7).jnx", {"song (7).jnx"}) == "song (2).jnx");
    CHECK(free_file_name("dir/.hidden", {"dir/.hidden"}) == "dir/.hidden (2)");
    CHECK(free_file_name("a.b/readme", {"a.b/readme"}) == "a.b/readme (2)");
    CHECK(free_file_name("x.tar.gz", {"x.tar.gz"}) == "x.tar (2).gz");
    return CHECK_RESULT();
}
#endif
