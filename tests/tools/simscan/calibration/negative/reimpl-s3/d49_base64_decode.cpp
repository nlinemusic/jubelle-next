// Description 49: base-64 decoding, either alphabet, optional padding, white space ignored.
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace reimpl_s3 {

namespace {

int sextet(char c) {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+' || c == '-') return 62;
    if (c == '/' || c == '_') return 63;
    return -1;
}

}  // namespace

std::optional<std::vector<std::uint8_t>> base64_decode(const std::string& text) {
    std::vector<int> values;
    std::size_t padding = 0;
    for (char c : text) {
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') continue;
        if (c == '=') {
            ++padding;
            continue;
        }
        if (padding > 0) return std::nullopt;  // data after padding
        const int v = sextet(c);
        if (v < 0) return std::nullopt;
        values.push_back(v);
    }

    const std::size_t tail = values.size() % 4;
    if (tail == 1) return std::nullopt;
    if (padding > 0) {
        if (padding > 2) return std::nullopt;
        if (tail == 0 || tail + padding != 4) return std::nullopt;
    }

    std::vector<std::uint8_t> out;
    out.reserve(values.size() * 3 / 4);
    std::size_t i = 0;
    for (; i + 4 <= values.size(); i += 4) {
        const std::uint32_t g = (static_cast<std::uint32_t>(values[i]) << 18) |
                                (static_cast<std::uint32_t>(values[i + 1]) << 12) |
                                (static_cast<std::uint32_t>(values[i + 2]) << 6) |
                                static_cast<std::uint32_t>(values[i + 3]);
        out.push_back(static_cast<std::uint8_t>(g >> 16));
        out.push_back(static_cast<std::uint8_t>(g >> 8));
        out.push_back(static_cast<std::uint8_t>(g));
    }
    if (tail >= 2) {
        std::uint32_t g = (static_cast<std::uint32_t>(values[i]) << 18) |
                          (static_cast<std::uint32_t>(values[i + 1]) << 12);
        if (tail == 3) g |= static_cast<std::uint32_t>(values[i + 2]) << 6;
        out.push_back(static_cast<std::uint8_t>(g >> 16));
        if (tail == 3) out.push_back(static_cast<std::uint8_t>(g >> 8));
    }
    return out;
}

}  // namespace reimpl_s3

#ifdef REIMPL_S3_CHECK
#include "check.h"
int main() {
    using reimpl_s3::base64_decode;
    auto str = [](const std::optional<std::vector<std::uint8_t>>& v) {
        return v ? std::string(v->begin(), v->end()) : std::string("<invalid>");
    };
    CHECK(str(base64_decode("TWFu")) == "Man");
    CHECK(str(base64_decode("TWE=")) == "Ma");
    CHECK(str(base64_decode("TQ")) == "M");
    CHECK(str(base64_decode(" T Q = =\n")) == "M");
    CHECK(base64_decode("+/8=") == base64_decode("-_8"));
    CHECK(!base64_decode("T"));
    CHECK(!base64_decode("TQ="));
    CHECK(!base64_decode("TWFu="));
    CHECK(!base64_decode("TQ==TQ=="));
    CHECK(!base64_decode("TQ==="));
    CHECK(!base64_decode("T*=="));
    CHECK(base64_decode("") && base64_decode("")->empty());
    return CHECK_RESULT();
}
#endif
