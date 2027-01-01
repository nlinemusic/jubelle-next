#include "grace.h"
#include <algorithm>
#include <limits>

namespace jubelle::perform::clock {
GraceTiming grace_timing(const GraceContext& c, std::span<const core::Rational> values,
                         std::span<GraceSlice> out) noexcept {
    using Q = core::Rational;
    constexpr GraceTiming invalid{Failure::invalid}, overflow{Failure::overflow};
    if (values.empty() || c.principal_duration <= 0 || c.quarter_bpm.sign() <= 0 ||
        c.placement < Placement::automatic || c.placement > Placement::after ||
        (c.previous_gap && *c.previous_gap < 0) ||
        (c.stored_duration && *c.stored_duration <= 0)) return invalid;
    if (values.size() > out.size() || values.size() > static_cast<std::size_t>(Q::max_component))
        return overflow;
    auto where = c.placement;
    if (where == Placement::automatic)
        where = c.written_after ? Placement::after : (c.slashed ? Placement::before : Placement::on);
    const bool proportional = where == Placement::on || c.stored_duration.has_value();
    Q sum{};
    for (auto value : values) {
        if (value.sign() <= 0) return invalid;
        if (proportional) {
            const auto next = sum.add(value);
            if (!next) return overflow;
            sum = *next;
        }
    }

    const Tick count = static_cast<Tick>(values.size());
    Tick cap = c.principal_duration / 2;
    if (where == Placement::before)
        cap = c.previous_gap ? *c.previous_gap / 2 : std::numeric_limits<Tick>::max();
    if (where == Placement::on && c.dotted)
        cap = (c.principal_duration / 3) * 2 + (c.principal_duration % 3 == 2);
    Tick total = cap;
    if (c.stored_duration) {
        total = std::min(cap, *c.stored_duration);
    } else if (where == Placement::on) {
        const auto length = position(0, sum, c.quarter_bpm, *Q::make(1, 4));
        if (length.failure == Failure::none) total = std::min(cap, length.time);
    } else {
        // [confirm] SPEC-060-R-35: audition the 40–90 ms defaults.
        constexpr Tick low = frequency / 25, high = frequency * 9 / 100;
        const auto length = position(0, *Q::make(1, 32), c.quarter_bpm, *Q::make(1, 4));
        const auto each = length.failure == Failure::overflow ? high :
                          std::clamp(length.time, low, high);
        if (each <= cap / count) total = each * count;
    }

    GraceTiming result{Failure::none};
    Tick cursor = 0;
    if (where == Placement::before) {
        cursor = -total;
        if (c.previous_gap) result.previous_limit = cursor;
    } else if (where == Placement::after) {
        cursor = c.principal_duration - total;
        result.principal_limit = cursor;
    } else {
        result.principal_shift = total;
    }
    Tick remaining = total;
    for (std::size_t i = 0; i < values.size(); ++i) {
        Tick length = remaining;
        if (i + 1 != values.size()) {
            length = total / count;
            if (proportional) {
                const auto share = values[i].divide(sum);
                if (!share) return overflow;
                const auto part = scaled_ticks(total, *share, Rounding::down);
                if (part.failure != Failure::none) return overflow;
                length = part.time;
            }
        }
        if (!length) return invalid;
        out[i] = {cursor, length};
        remaining -= length;
        cursor += length;
    }
    return result;
}
} // namespace jubelle::perform::clock
