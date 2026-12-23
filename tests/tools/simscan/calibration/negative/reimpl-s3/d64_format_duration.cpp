// Description 64: format milliseconds as "m:ss" or "h:mm:ss", optional ".mmm".
#include <cstdint>
#include <cstdio>
#include <string>

namespace reimpl_s3 {

std::string format_duration(std::int64_t ms, bool with_millis) {
    const bool negative = ms < 0;
    const std::uint64_t magnitude =
        negative ? static_cast<std::uint64_t>(-(ms + 1)) + 1 : static_cast<std::uint64_t>(ms);

    const std::uint64_t total_seconds = magnitude / 1000;
    const unsigned millis = static_cast<unsigned>(magnitude % 1000);
    const std::uint64_t hours = total_seconds / 3600;
    const unsigned minutes = static_cast<unsigned>((total_seconds / 60) % 60);
    const unsigned seconds = static_cast<unsigned>(total_seconds % 60);

    char buf[64];
    if (hours > 0) {
        std::snprintf(buf, sizeof buf, "%llu:%02u:%02u", static_cast<unsigned long long>(hours),
                      minutes, seconds);
    } else {
        std::snprintf(buf, sizeof buf, "%u:%02u", minutes, seconds);
    }
    std::string out = negative ? "-" : "";
    out += buf;
    if (with_millis) {
        std::snprintf(buf, sizeof buf, ".%03u", millis);
        out += buf;
    }
    return out;
}

}  // namespace reimpl_s3

#ifdef REIMPL_S3_CHECK
#include <limits>
#include "check.h"
int main() {
    using reimpl_s3::format_duration;
    CHECK(format_duration(0, false) == "0:00");
    CHECK(format_duration(65432, true) == "1:05.432");
    CHECK(format_duration(65999, false) == "1:05");
    CHECK(format_duration(3600000, false) == "1:00:00");
    CHECK(format_duration(-61001, true) == "-1:01.001");
    const std::string most = format_duration(std::numeric_limits<std::int64_t>::min(), true);
    CHECK(most == "-2562047788015:12:55.808");
    return CHECK_RESULT();
}
#endif
