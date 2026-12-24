#include <string>
#include <cstdint>
#include <sstream>
#include <iomanip>

std::string formatDuration(std::int64_t ms, bool fraction) {
    const std::uint64_t magnitude = ms < 0 ?
        std::uint64_t(-(ms+1))+1 : std::uint64_t(ms);
    std::uint64_t seconds = magnitude/1000;
    std::ostringstream out;
    if (ms < 0) out << '-';
    out << std::setfill('0');
    if (seconds >= 3600) out << seconds/3600 << ':' << std::setw(2) << (seconds/60)%60;
    else out << seconds/60;
    out << ':' << std::setw(2) << seconds%60;
    if (fraction) out << '.' << std::setw(3) << magnitude%1000;
    return out.str();
}
