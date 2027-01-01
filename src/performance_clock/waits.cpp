#include "waits.h"
#include <algorithm>
#include <limits>

namespace jubelle::perform::clock {
namespace {
using Q = core::Rational;
constexpr Tick limit = std::numeric_limits<Tick>::max();

bool advance(Tick& value, Tick amount) noexcept {
    if (value > limit - amount) return false;
    value += amount;
    return true;
}
} // namespace

// [confirm] SPEC-060-R-23: initial factors pending listening review.
Q default_factor(Fermata type) noexcept {
    switch (type) {
    case Fermata::short_hold: return *Q::make(3, 2);
    case Fermata::normal: return Q::integer(2);
    case Fermata::long_hold: return Q::integer(3);
    case Fermata::very_long: return Q::integer(4);
    }
    return {};
}

Position extra_hold(Tick duration, Q factor) noexcept {
    if (factor < Q::integer(1)) return {0, Failure::invalid};
    return scaled_ticks(duration, *factor.subtract(Q::integer(1)));
}

Position breath_shortening(Tick duration) noexcept {
    if (duration < 0) return {0, Failure::invalid};
    // [confirm] SPEC-060-R-24: use half-up plan ticks for a quarter duration.
    constexpr Tick cap = frequency * 150 / 1000;
    if (duration >= 4 * cap) return {cap, Failure::none};
    return scaled_ticks(duration, *Q::make(1, 4));
}

WaitIndex index_waits(std::span<Wait> input, std::span<Boundary> storage) noexcept {
    constexpr WaitIndex invalid{{}, Failure::invalid};
    constexpr WaitIndex overflow{{}, Failure::overflow};
    if (storage.size() < input.size()) return invalid;
    for (const auto& w : input) {
        if (w.begin < 0 || w.end < w.begin || w.hold < 0 || w.pause < 0 ||
            (w.begin == w.end && w.hold)) return invalid;
    }

    // Point pauses cannot bridge intervals. Keep them out of the sweep.
    auto split = std::partition(input.begin(), input.end(),
                                [](Wait w) { return w.begin < w.end; });
    std::sort(input.begin(), split, [](Wait a, Wait b) { return a.begin < b.begin; });
    auto out = input.begin();
    for (auto it = input.begin(); it != split; ++it) {
        if (out == input.begin() || it->begin >= (out - 1)->end) {
            *out++ = *it;
            continue;
        }
        auto& group = *(out - 1);
        group.end = std::max(group.end, it->end);
        group.hold = std::max(group.hold, it->hold);
        // [confirm] SPEC-060-R-23: attached pauses follow the merged hold.
        group.pause = std::max(group.pause, it->pause);
    }
    for (auto it = split; it != input.end(); ++it) *out++ = *it;
    std::sort(input.begin(), out, [](Wait a, Wait b) { return a.end < b.end; });

    std::size_t count = 0;
    Tick delay = 0;
    for (auto it = input.begin(); it != out;) {
        Wait w = *it++;
        while (it != out && it->end == w.end) {
            w.hold = std::max(w.hold, it->hold);
            w.pause = std::max(w.pause, it->pause);
            ++it;
        }
        if (!w.hold && !w.pause) continue;
        Tick time = w.end;
        if (!advance(time, delay)) return overflow;
        const Tick arrival = time;
        if (!advance(time, w.hold)) return overflow;
        const Tick release = time;
        if (!advance(time, w.pause)) return overflow;
        storage[count++] = {w.end, arrival, release, time};
        delay = time - w.end;
    }
    return {storage.first(count), Failure::none};
}

std::optional<Boundary> WaitIndex::at(Tick bare) const noexcept {
    if (failure != Failure::none) return {};
    auto next = std::upper_bound(points.begin(), points.end(), bare,
        [](Tick t, const Boundary& p) { return t < p.bare; });
    Tick time = bare;
    if (next != points.begin()) {
        const auto& p = *--next;
        if (bare == p.bare) return p;
        if (!advance(time, p.departure - p.bare)) return {};
    }
    return Boundary{bare, time, time, time};
}

std::optional<Tick> WaitIndex::bare_time(Tick playback) const noexcept {
    if (failure != Failure::none) return {};
    auto next = std::upper_bound(points.begin(), points.end(), playback,
        [](Tick t, const Boundary& p) { return t < p.arrival; });
    if (next == points.begin()) return playback;
    const auto& p = *--next;
    if (playback <= p.departure) return p.bare;
    return playback - (p.departure - p.bare);
}
} // namespace jubelle::perform::clock
