// Description 51: run-length packing with literal and repeat control bytes.
#include <cstddef>
#include <cstdint>
#include <vector>

namespace reimpl_s3 {

std::vector<std::uint8_t> rle_pack(const std::vector<std::uint8_t>& in) {
    std::vector<std::uint8_t> out;
    std::vector<std::uint8_t> literals;

    auto flush_literals = [&]() {
        if (literals.empty()) return;
        out.push_back(static_cast<std::uint8_t>(literals.size() - 1));
        out.insert(out.end(), literals.begin(), literals.end());
        literals.clear();
    };

    std::size_t i = 0;
    while (i < in.size()) {
        std::size_t run = 1;
        while (i + run < in.size() && run < 130 && in[i + run] == in[i]) ++run;
        if (run >= 3) {
            flush_literals();
            out.push_back(static_cast<std::uint8_t>(128 + (run - 3)));
            out.push_back(in[i]);
            i += run;
            continue;
        }
        literals.push_back(in[i]);
        ++i;
        if (literals.size() == 128) flush_literals();
    }
    flush_literals();
    return out;
}

}  // namespace reimpl_s3

#ifdef REIMPL_S3_CHECK
#include "check.h"
int main() {
    using reimpl_s3::rle_pack;
    using Bytes = std::vector<std::uint8_t>;
    CHECK(rle_pack({}).empty());
    CHECK((rle_pack({1, 2}) == Bytes{1, 1, 2}));
    CHECK((rle_pack({7, 7, 7}) == Bytes{128, 7}));
    CHECK((rle_pack({1, 5, 5, 5, 5, 2}) == Bytes{0, 1, 129, 5, 0, 2}));
    CHECK((rle_pack(Bytes(135, 9)) == Bytes{255, 9, 130, 9}));
    CHECK((rle_pack(Bytes(132, 9)) == Bytes{255, 9, 1, 9, 9}));
    Bytes varied;
    for (int k = 0; k < 130; ++k) varied.push_back(static_cast<std::uint8_t>(k));
    const Bytes packed = rle_pack(varied);
    CHECK(packed.size() == 132 && packed[0] == 127 && packed[129] == 1);
    return CHECK_RESULT();
}
#endif
