// jubelle_platform: monotonic and wall clocks (SPEC-002-R-67).
#include "jubelle/platform/clock.h"

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <ctime>
#endif

namespace jubelle::platform {

#if defined(_WIN32)
std::int64_t monotonic_ns() noexcept {
    // QueryPerformanceCounter: https://learn.microsoft.com/en-us/windows/win32/sysinfo/acquiring-high-resolution-time-stamps
    static const std::int64_t freq = [] { LARGE_INTEGER f; ::QueryPerformanceFrequency(&f); return static_cast<std::int64_t>(f.QuadPart); }();
    LARGE_INTEGER t;
    ::QueryPerformanceCounter(&t);
    const std::int64_t ticks = t.QuadPart;
    return (ticks / freq) * 1000000000LL + (ticks % freq) * 1000000000LL / freq;
}
std::int64_t wall_clock_utc_ns() noexcept {
    // GetSystemTimePreciseAsFileTime: 100 ns units since 1601-01-01 UTC
    // https://learn.microsoft.com/en-us/windows/win32/api/sysinfoapi/nf-sysinfoapi-getsystemtimepreciseasfiletime
    FILETIME ft;
    ::GetSystemTimePreciseAsFileTime(&ft);
    const std::uint64_t t = (static_cast<std::uint64_t>(ft.dwHighDateTime) << 32) | ft.dwLowDateTime;
    constexpr std::uint64_t kUnixEpoch = 116444736000000000ULL;
    return (static_cast<std::int64_t>(t) - static_cast<std::int64_t>(kUnixEpoch)) * 100;
}
#else
namespace {
std::int64_t read(clockid_t id) noexcept {
    timespec ts{};
    ::clock_gettime(id, &ts);
    return static_cast<std::int64_t>(ts.tv_sec) * 1000000000LL + ts.tv_nsec;
}
} // namespace
std::int64_t monotonic_ns() noexcept {
    // [confirm] SPEC-002-R-67 (macOS): CLOCK_MONOTONIC chosen; whether it counts time asleep
    // differs from CLOCK_UPTIME_RAW (Apple clock_gettime(3)); untested on macOS.
    return read(CLOCK_MONOTONIC);
}
std::int64_t wall_clock_utc_ns() noexcept { return read(CLOCK_REALTIME); }
#endif

} // namespace jubelle::platform
