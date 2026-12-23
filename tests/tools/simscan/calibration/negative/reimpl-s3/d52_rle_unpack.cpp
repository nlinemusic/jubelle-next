// Description 52: unpack the run-length scheme of description 51.
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace reimpl_s3 {

std::optional<std::vector<std::uint8_t>> rle_unpack(const std::vector<std::uint8_t>& in) {
    std::vector<std::uint8_t> out;
    std::size_t i = 0;
    while (i < in.size()) {
        const std::uint8_t control = in[i++];
        if (control < 128) {
            const std::size_t count = std::size_t{control} + 1;
            if (in.size() - i < count) return std::nullopt;
            out.insert(out.end(), in.begin() + static_cast<std::ptrdiff_t>(i),
                       in.begin() + static_cast<std::ptrdiff_t>(i + count));
            i += count;
        } else {
            if (i >= in.size()) return std::nullopt;
            const std::size_t count = std::size_t{control} - 128 + 3;
            out.insert(out.end(), count, in[i]);
            ++i;
        }
    }
    return out;
}

}  // namespace reimpl_s3

#ifdef REIMPL_S3_CHECK
#include "check.h"
int main() {
    using reimpl_s3::rle_unpack;
    using Bytes = std::vector<std::uint8_t>;
    CHECK((rle_unpack({0, 1, 129, 5, 0, 2}) == Bytes{1, 5, 5, 5, 5, 2}));
    CHECK((rle_unpack({255, 9}) == Bytes(130, 9)));
    CHECK(rle_unpack({}) && rle_unpack({})->empty());
    CHECK(!rle_unpack({2, 1, 2}));
    CHECK(!rle_unpack({130}));
    return CHECK_RESULT();
}
#endif
