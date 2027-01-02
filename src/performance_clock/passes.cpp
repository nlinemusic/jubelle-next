#include "passes.h"
#include <algorithm>
#include <limits>

namespace jubelle::perform::clock {
PassPlan resolve_passes(Number count, bool enabled, std::span<const Ending> endings,
                        Entry entry, std::span<Pass> storage) noexcept {
    constexpr PassPlan invalid{{}, Failure::invalid}, full{{}, Failure::overflow};
    const bool last_only = entry.after_jump && entry.visited_before && !entry.replay_repeats;
    const auto landing = entry.landing_ending;
    if (landing && *landing >= endings.size()) return invalid;
    if (endings.empty()) {
        if (count < 2) return invalid;
        const Number last = enabled ? count : 1;
        const Number size = last_only ? 1 : last;
        if (size > storage.size()) return full;
        for (Number i = 0; i < size; ++i)
            storage[i] = {last_only ? last : i + 1, {}, false, false};
        return {storage.first(size), Failure::none};
    }

    // Index by actual pass labels, never by the largest label. A gap in
    // numbering terminates playback even if a later number is very large.
    std::size_t used = 0;
    for (std::size_t i = 0; i < endings.size(); ++i) {
        const auto labels = endings[i].numbers;
        if (labels.empty()) return invalid;
        const auto largest = *std::max_element(labels.begin(), labels.end());
        for (Number p : labels) {
            if (!p) return invalid;
            if (used == storage.size()) return full;
            storage[used++] = {p, i, p == largest, false};
        }
    }
    auto rows = storage.first(used);
    std::sort(rows.begin(), rows.end(), [](const Pass& a, const Pass& b) {
        return a.number < b.number;
    });
    for (std::size_t i = 1; i < used; ++i)
        if (rows[i].number == rows[i - 1].number) return invalid;

    std::size_t prefix = 0;
    while (prefix < used && rows[prefix].number == prefix + 1) ++prefix;
    const bool skip = prefix < used || endings[*rows.back().ending].own_repeat;
    // A gap may have removed the highest label of an ending. Track the
    // last reachable pass of each ending by scanning its own labels once.
    if (prefix < used) {
        for (const auto& ending : endings) {
            Number last = 0;
            for (Number n : ending.numbers) if (n <= prefix) last = std::max(last, n);
            if (last) rows[last - 1].last_for_ending = true;
        }
    }
    std::size_t out = 0;
    for (auto pass : rows.first(prefix)) {
        const auto& e = endings[*pass.ending];
        if (!e.play || (e.own_repeat && !e.repeat_enabled)) continue;
        if (landing && pass.ending != landing) continue;
        storage[out++] = pass;
    }
    if (skip && !landing) {
        if (out == storage.size() || prefix >= std::numeric_limits<Number>::max()) return full;
        storage[out++] = {static_cast<Number>(prefix + 1), {}, false, false};
    }
    if (!out) {
        if (landing) {
            const auto labels = endings[*landing].numbers;
            storage[0] = {*std::min_element(labels.begin(), labels.end()), landing, true, true};
        } else {
            // [confirm] SPEC-060-R-12: label the body-only fallback pass 1.
            storage[0] = {1, {}, false, false};
        }
        out = 1;
    }
    if (last_only) {
        storage[0] = storage[out - 1];
        out = 1;
    }
    storage[0].starts_inside_ending = landing.has_value();
    PassPlan result{storage.first(out), Failure::none};
    if (skip && prefix < std::numeric_limits<Number>::max())
        result.unserved = static_cast<Number>(prefix + 1);
    return result;
}

SectionOrder expand_section(PassPlan plan, std::span<const PlayedRange> body,
                            std::span<const std::span<const PlayedRange>> endings,
                            std::span<PlayedBar> storage) noexcept {
    if (plan.failure != Failure::none) return {{}, plan.failure};
    constexpr SectionOrder invalid{{}, Failure::invalid};
    if (plan.order.empty()) return invalid;
    std::size_t used = 0;
    for (const auto& pass : plan.order) {
        if (!pass.number || (pass.ending && *pass.ending >= endings.size())) return invalid;
        const auto ending = pass.ending ? endings[*pass.ending] : std::span<const PlayedRange>{};
        const auto common = pass.starts_inside_ending ? body.first(0) : body;
        for (auto group : {common, ending}) {
            if (group.size() > storage.size() - used) return {{}, Failure::overflow};
            for (const auto& bar : group) {
                if (!bar.bar.is_valid() || bar.from.sign() < 0 || bar.from >= bar.to) return invalid;
                storage[used++] = {bar, pass.number};
            }
        }
    }
    return {storage.first(used), Failure::none};
}
} // namespace jubelle::perform::clock
