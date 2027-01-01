#include "projection.h"
#include <limits>

namespace jubelle::perform::clock {
Failure resolve_sources(std::span<const RepeatSign> signs, std::span<SourceBar> bars) noexcept {
    std::size_t prior = 0;
    for (const auto& sign : signs) {
        if ((sign.group != 1 && sign.group != 2 && sign.group != 4) ||
            sign.begin < sign.group || sign.begin < prior || sign.end <= sign.begin ||
            sign.end > bars.size() || (sign.end - sign.begin) % sign.group)
            return Failure::invalid;
        prior = sign.end;
    }
    for (std::size_t i = 0; i < bars.size(); ++i) bars[i] = {i,false};
    for (const auto& sign : signs)
        for (auto i = sign.begin; i < sign.end; ++i)
            bars[i] = {bars[i-sign.group].index,true};
    return Failure::none;
}

Projection project(std::span<const StaffVisit> visits, std::span<const SourceBar> sources,
                   std::span<const std::span<const WrittenEvent>> events,
                   std::span<Chord> storage) noexcept {
    constexpr Projection invalid{{},Failure::invalid}, full{{},Failure::overflow};
    if (sources.size() != events.size()) return invalid;
    std::size_t used = 0;
    std::uint32_t run = 0;
    for (std::size_t i = 0; i < visits.size(); ++i) {
        const auto& v = visits[i];
        if (v.written >= sources.size() || !v.instrument.is_valid() ||
            !v.range.bar.is_valid() || v.range.from.sign() < 0 || v.range.from >= v.range.to)
            return invalid;
        const auto source = sources[v.written];
        if (source.index >= events.size()) return invalid;
        if (source.copied && (!i || !sources[visits[i-1].written].copied ||
            visits[i-1].written + 1 != v.written ||
            sources[visits[i-1].written].index + 1 != source.index)) {
            if (run == std::numeric_limits<std::uint32_t>::max()) return full;
            ++run;
        }
        for (const auto& e : events[source.index]) {
            if (e.offset < v.range.from || e.offset >= v.range.to) continue;
            if (used == storage.size()) return full;
            storage[used++] = {e.event,e.voice,v.instrument,v.range,{i,e.offset},e.length,
                               v.occurrence,e.tones,v.change,source.copied ? run : 0};
        }
    }
    return {storage.first(used),Failure::none};
}

MarkSettings apply_passage(MarkSettings mark, core::Id instrument, core::Rational at,
                           std::span<const Passage> candidates, bool enabled) noexcept {
    const Passage* best = nullptr;
    if (enabled) {
        for (const auto& p : candidates) {
            if (p.mark != mark.kind || p.instrument != instrument || at < p.from || at >= p.to)
                continue;
            if (!best || p.from > best->from || (p.from == best->from && p.id > best->id))
                best = &p;
        }
    }
    mark.passage = best ? best->id : core::Id{};
    mark.overrides[static_cast<std::size_t>(Source::passage)] = best ? best->settings : Override{};
    return mark;
}

PerformedGroup place_graces(const ChainNote& principal, GraceContext context,
                            std::span<const core::Rational> values, std::span<GraceSlice> slices,
                            Tick feel_offset) noexcept {
    constexpr PerformedGroup overflow{Failure::overflow};
    const auto& w = principal.window;
    if (principal.continuation || w.start < 0 || w.end <= w.start) return {Failure::invalid};
    context.principal_duration = w.end - w.start;
    const auto group = grace_timing(context,values,slices);
    if (group.failure != Failure::none) return {group.failure};
    constexpr Tick max = std::numeric_limits<Tick>::max();
    constexpr Tick min = std::numeric_limits<Tick>::min();
    if (feel_offset > max - w.end) return overflow;
    const Tick origin = w.start + feel_offset;
    if (slices[0].shift < 0 && origin < min - slices[0].shift) return overflow;
    for (auto& slice : slices.first(values.size())) slice.shift += origin;
    PerformedGroup result{Failure::none,origin + group.principal_shift};
    if (group.previous_limit) result.previous_limit = origin + *group.previous_limit;
    if (group.principal_limit) result.principal_limit = origin + *group.principal_limit;
    return result;
}
} // namespace jubelle::perform::clock
