// jubelle_platform: clocks (SPEC-002-R-67, R-122). Context: RT-safe.
// No engine decision that affects a document, layout, performance or export may
// depend on these (SPEC-002-R-67, R-122); they are for scheduling, timeouts,
// latency, log ordering and display only.
// [confirm] SPEC-002-R-67: the audio clock (device stream sample time) belongs
// to the audio device layer, which does not exist yet; it is not part of this task.
#pragma once

#include <cstdint>

namespace jubelle::platform {

// Monotonic nanoseconds from an arbitrary fixed origin; never goes backwards.
std::int64_t monotonic_ns() noexcept;
// UTC wall clock: nanoseconds since 1970-01-01T00:00:00Z. May jump. Display and
// log timestamps only.
std::int64_t wall_clock_utc_ns() noexcept;

// An injectable source so that code that must read a clock can be tested
// without real time.
class Clock {
public:
    virtual ~Clock() = default;
    virtual std::int64_t monotonic_ns() const noexcept = 0;
    virtual std::int64_t wall_clock_utc_ns() const noexcept = 0;
};

class SystemClock final : public Clock {
public:
    std::int64_t monotonic_ns() const noexcept override { return platform::monotonic_ns(); }
    std::int64_t wall_clock_utc_ns() const noexcept override { return platform::wall_clock_utc_ns(); }
};

// A clock that moves only when told to.
class ManualClock final : public Clock {
public:
    std::int64_t monotonic_ns() const noexcept override { return mono_; }
    std::int64_t wall_clock_utc_ns() const noexcept override { return wall_; }
    void advance(std::int64_t ns) noexcept { mono_ += ns; wall_ += ns; }
    void set_wall(std::int64_t ns) noexcept { wall_ = ns; } // a wall-clock jump
private:
    std::int64_t mono_ = 0;
    std::int64_t wall_ = 0;
};

} // namespace jubelle::platform
