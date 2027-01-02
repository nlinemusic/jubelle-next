#include "navigation.h"
#include <algorithm>

namespace jubelle::perform::clock {
namespace {
using States = std::span<SectionState>;

// Preserve both levels of a repeat inside a volta. Ordinary end signs
// inside the ending do not close the surrounding section.
bool prepare_groups(std::span<const SignBar> bars, States state,
                    std::span<const VoltaGroup> groups) noexcept {
    std::size_t prior_end = 0;
    for (const auto& group : groups) {
        if (group.endings.empty()) return false;
        auto next = group.endings.front().begin;
        if (next < prior_end) return false;
        for (std::size_t e = 0; e < group.endings.size(); ++e) {
            const auto& v = group.endings[e];
            if (v.begin != next || v.begin >= v.end || v.end > bars.size()) return false;
            next = v.end;
            std::optional<std::size_t> start;
            for (auto i = v.begin; i < v.end; ++i) {
                state[i].ending = e;
                state[i].group = &group;
                if (bars[i].repeat_start) start = i;
                if (!bars[i].end_count) continue;
                if (start) {
                    state[*start].unused_start = false;
                    for (auto j = *start; j <= i; ++j) {
                        state[j].first = *start;
                        state[j].last = i;
                        state[j].inner = true;
                    }
                    start.reset();
                } else if (i + 1 < v.end) state[i].unused_end = true;
                else state[i].ignored_count = true;
            }
        }
        prior_end = next;
    }
    return true;
}

PassPlan enter_group(std::span<const SignBar> bars, States state, const VoltaGroup& group,
                     Entry entry, NavigationScratch scratch) noexcept {
    if (scratch.endings.size() < group.endings.size()) return {{}, Failure::overflow};
    auto endings = scratch.endings.first(group.endings.size());
    for (std::size_t e = 0; e < endings.size(); ++e) {
        const auto& v = group.endings[e];
        const auto last = v.end - 1;
        endings[e] = {v.numbers, v.play, state[last].ignored_count, bars[last].enabled};
    }
    return resolve_passes(2, true, endings, entry, scratch.passes);
}
} // namespace

Route navigate(std::span<const SignBar> bars, std::span<const Jump> jumps,
               std::span<SectionState> state, std::span<bool> taken,
               std::span<PlayedBar> output, std::span<const VoltaGroup> groups,
               NavigationScratch scratch) noexcept {
    constexpr Route invalid{{}, NavigationError::invalid};
    constexpr Route capacity{{}, NavigationError::capacity};
    if (state.size() < bars.size() || taken.size() < jumps.size()) return capacity;
    std::optional<std::size_t> largest;
    std::size_t first = 0;
    for (std::size_t i = 0; i < bars.size(); ++i) {
        const auto& bar = bars[i];
        if (!bar.id.is_valid() || bar.length.sign() <= 0 || bar.end_count == 1) return invalid;
        state[i] = {i, i, false, bar.repeat_start};
    }
    if (!prepare_groups(bars, state, groups)) return invalid;
    for (std::size_t i = 0; i < bars.size(); ++i) {
        const auto& bar = bars[i];
        if (const auto* group = state[i].group) {
            const auto end = group->endings.back().end;
            if (bar.section_start) first = i;
            if (first < i) state[first].unused_start = false;
            for (auto j = first; j < end; ++j) {
                state[j].group = group;
                state[j].group_start = first;
            }
            first = end;
            i = end - 1;
            continue;
        }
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
    std::span<const Pass> order;
    std::size_t turn = 0;
    bool new_group = true;
    bool jumped = false;
    while (cursor.bar < bars.size()) {
        const auto& bar = bars[cursor.bar];
        const auto& section = state[cursor.bar];
        const auto* group = section.group;
        if (group && new_group) {
            auto& heard = state[section.group_start].group_heard;
            const auto landing = jumped ? section.ending : std::nullopt;
            const auto plan = enter_group(bars, state, *group,
                {heard, last_only, false, landing}, scratch);
            if (plan.failure == Failure::overflow) return capacity;
            if (plan.failure != Failure::none) return invalid;
            order = plan.order;
            state[section.group_start].unserved = plan.unserved;
            heard = true;
            turn = 0;
            new_group = false;
        }
        const bool bodyless = group && section.group_start == group->endings.front().begin;
        if (bodyless && !jumped && cursor.bar == section.group_start && entering &&
            order[turn].ending != section.ending) {
            if (order[turn].ending) cursor.bar = group->endings[*order[turn].ending].begin;
            else {
                cursor.bar = group->endings.back().end;
                new_group = true;
            }
            continue;
        }
        jumped = false;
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
        bool eligible = pass == count;
        if (group && !section.inner) {
            pass = order[turn].number;
            eligible = section.ending ? order[turn].last_for_ending : turn + 1 == order.size();
        }
        if (eligible) {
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
            output[used++] = {{bar.id, cursor.offset, stop.offset}, pass,
                section.inner ? std::optional<Number>{order[turn].number} : std::nullopt};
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
            new_group = true;
            jumped = true;
        } else if ((!group || section.inner) && cursor.bar == section.last && pass < count) {
            ++pass;
            cursor = {section.first, {}};
        } else if (group) {
            entering = cursor.bar == section.last;
            const auto endings = group->endings;
            const auto next = cursor.bar + 1;
            if (!section.ending && next == endings.front().begin && order[turn].ending) {
                cursor = {endings[*order[turn].ending].begin, {}};
            } else if ((!section.ending && next == endings.front().begin) ||
                       (section.ending && next == endings[*section.ending].end)) {
                if (++turn == order.size()) {
                    cursor = {endings.back().end, {}};
                    new_group = true;
                } else cursor = {section.group_start, {}};
            } else cursor = {next, {}};
        } else {
            entering = cursor.bar == section.last;
            cursor = {cursor.bar + 1, {}};
        }
    }
    return {output.first(used), NavigationError::none};
}
} // namespace jubelle::perform::clock
