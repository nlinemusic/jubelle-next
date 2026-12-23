// Description 26: write whole numbers as a compact sorted list with ranges.
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace reimpl_s3 {

std::string compact_list(std::vector<std::int64_t> values) {
    std::sort(values.begin(), values.end());
    values.erase(std::unique(values.begin(), values.end()), values.end());

    std::string out;
    auto append = [&out](const std::string& piece) {
        if (!out.empty()) out += ", ";
        out += piece;
    };

    std::size_t i = 0;
    while (i < values.size()) {
        std::size_t j = i;
        while (j + 1 < values.size() && values[j + 1] == values[j] + 1) ++j;
        const std::size_t run = j - i + 1;
        if (run >= 3) {
            append(std::to_string(values[i]) + "-" + std::to_string(values[j]));
        } else {
            for (std::size_t k = i; k <= j; ++k) append(std::to_string(values[k]));
        }
        i = j + 1;
    }
    return out;
}

}  // namespace reimpl_s3

#ifdef REIMPL_S3_CHECK
#include "check.h"
int main() {
    using reimpl_s3::compact_list;
    CHECK(compact_list({5, 1, 2, 3, 3, 9, 10}) == "1-3, 5, 9, 10");
    CHECK(compact_list({}).empty());
    CHECK(compact_list({-2, -1, 0, 1}) == "-2-1");
    CHECK(compact_list({7}) == "7");
    return CHECK_RESULT();
}
#endif
