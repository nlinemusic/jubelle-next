// Description 18: edit distance with an upper limit and early exit.
#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

namespace reimpl_s3 {

int bounded_edit_distance(const std::string& a, const std::string& b, int limit) {
    if (limit < 0) return 0;
    const std::size_t la = a.size();
    const std::size_t lb = b.size();
    const std::size_t diff = la > lb ? la - lb : lb - la;
    if (diff > static_cast<std::size_t>(limit)) return limit + 1;

    std::vector<int> prev(lb + 1);
    std::vector<int> cur(lb + 1);
    for (std::size_t j = 0; j <= lb; ++j) prev[j] = static_cast<int>(j);

    for (std::size_t i = 1; i <= la; ++i) {
        cur[0] = static_cast<int>(i);
        int row_min = cur[0];
        for (std::size_t j = 1; j <= lb; ++j) {
            const int substitute = prev[j - 1] + (a[i - 1] == b[j - 1] ? 0 : 1);
            const int remove = prev[j] + 1;
            const int insert = cur[j - 1] + 1;
            cur[j] = std::min({substitute, remove, insert});
            row_min = std::min(row_min, cur[j]);
        }
        if (row_min > limit) return limit + 1;
        std::swap(prev, cur);
    }
    const int d = prev[lb];
    return d > limit ? limit + 1 : d;
}

}  // namespace reimpl_s3

#ifdef REIMPL_S3_CHECK
#include "check.h"
int main() {
    using reimpl_s3::bounded_edit_distance;
    CHECK(bounded_edit_distance("kitten", "sitting", 10) == 3);
    CHECK(bounded_edit_distance("kitten", "sitting", 2) == 3);
    CHECK(bounded_edit_distance("a", "abcdef", 2) == 3);
    CHECK(bounded_edit_distance("abc", "abc", 0) == 0);
    CHECK(bounded_edit_distance("abc", "xyz", -1) == 0);
    CHECK(bounded_edit_distance("", "ab", 5) == 2);
    return CHECK_RESULT();
}
#endif
