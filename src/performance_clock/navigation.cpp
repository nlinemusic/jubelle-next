#include "navigation.h"
#include <algorithm>

namespace jubelle::perform::clock {
Route navigate(std::span<const SignBar> bars, std::span<const Jump> jumps,
               std::span<SectionState> state, std::span<bool> taken,
               std::span<PlayedBar> output) noexcept {
    constexpr Route invalid{{}, NavigationError::invalid};
    constexpr Route capacity{{}, NavigationError::capacity};
    if (state.size() < bars.size() || taken.size() < jumps.size()) return capacity;
    std::optional<std::size_t> largest;
    std::size_t first = 0;
    for (std::size_t i = 0; i < bars.size(); ++i) {
        const auto& bar = bars[i];
        if (!bar.id.is_valid() || bar.length.sign() <= 0 || bar.end_count == 1) return invalid;
        state[i] = {i, i, false, bar.repeat_start};
        if (bar.repeat_start || bar.section_start) first = i;
        if (!bar.end_count) continue;
        state[first].unused_start = false;
        for (auto j = first; j <= i; ++j) {
            state[j].first = first;
            state[j].last = i;
        }
        if (bar.enabled && (!largest || bars[*largest].end_count < bar.end_count)) largest = i;
        first = i + 1;
    }
    const auto valid = [&](Point p) {
        return p.bar < bars.size() && p.offset.sign() >= 0 && p.offset <= bars[p.bar].length;
    };
    for (std::size_t i = 0; i < jumps.size(); ++i) {
        const auto& j = jumps[i];
        if (!valid(j.at) || !valid(j.target) || (j.until && !valid(*j.until)) ||
            (j.continuation && (!j.until || !valid(*j.continuation))) ||
            (i && jumps[i-1].at >= j.at)) return invalid;
        taken[i] = false;
    }

    Point cursor{};
    const Jump* active = nullptr;
    bool last_only = false;
    Number pass = 1;
    bool entering = true;
    std::size_t used = 0;
    while (cursor.bar < bars.size()) {
        const auto& bar = bars[cursor.bar];
        const auto& section = state[cursor.bar];
        const auto& end = bars[section.last];
        const Number count = end.enabled && end.end_count ? end.end_count : 1;
        if (entering) {
            pass = last_only && state[section.first].heard ? count : 1;
            state[section.first].heard = true;
            entering = false;
        }
        Point stop{cursor.bar, bar.length};
        const Jump* jump = nullptr;
        bool leave = false;
        if (pass == count) {
            if (active && active->until && *active->until >= cursor && *active->until <= stop) {
                stop = *active->until;
                leave = true;
            }
            auto it = std::lower_bound(jumps.begin(), jumps.end(), cursor,
                [](const Jump& j, Point p) { return j.at < p; });
            for (; it != jumps.end() && it->at <= stop; ++it) {
                if (leave && it->at == stop) break;
                const auto index = static_cast<std::size_t>(it - jumps.begin());
                if (!it->enabled || taken[index]) continue;
                jump = &*it;
                taken[index] = true;
                stop = it->at;
                leave = false;
                break;
            }
        }
        if (cursor.offset < stop.offset) {
            // [confirm] SPEC-060-R-16 provisional flow visit ceiling.
            if (used == 200000) return {{}, NavigationError::too_long, largest};
            if (used == output.size()) return capacity;
            output[used++] = {{bar.id, cursor.offset, stop.offset}, pass};
        }
        if (jump || leave) {
            if (jump) {
                active = jump;
                last_only = !jump->replay;
                cursor = jump->target;
            } else {
                if (!active->continuation) break;
                cursor = *active->continuation;
                active = nullptr;
            }
            if (cursor.offset == bars[cursor.bar].length) cursor = {cursor.bar + 1, {}};
            entering = true;
        } else if (cursor.bar == section.last && pass < count) {
            ++pass;
            cursor = {section.first, {}};
        } else {
            entering = cursor.bar == section.last;
            cursor = {cursor.bar + 1, {}};
        }
    }
    return {output.first(used), NavigationError::none};
}
} // namespace jubelle::perform::clock
