#pragma once
#include <limits>
#include "articulation.h"
#include "grace.h"

namespace jubelle::perform::clock {
// A resolved slur covers both endpoint attacks. Only a later attack in
// the same voice makes the current one connected.
struct SlurSpan {
    core::Id voice;
    Beat first, last;
};
struct PhraseInput {
    core::Id voice;
    PlayedRange bar;
    Beat at;
    core::Rational duration;
    std::optional<Beat> next_in_voice;
    std::span<const MarkSettings> marks;
    int level;
    // Preserve unsupported ornament IDs through the first-sound path.
    std::span<const core::Id> deferred;
};
struct PhraseResult {
    NoteWindow principal;
    GraceTiming grace;
    Style style;
    bool connected;
    std::span<const core::Id> deferred;
};
[[nodiscard]] inline std::optional<PhraseResult> phrase(
    const Timeline& line, WaitIndex waits, PhraseInput input,
    std::span<const SlurSpan> slurs, GraceContext context,
    std::span<const core::Rational> values, std::span<GraceSlice> scratch) noexcept {
    if (!input.voice.is_valid() || (input.next_in_voice && *input.next_in_voice<=input.at))
        return {};
    auto window=note_window(line,waits,input.bar,input.at,input.duration);
    auto style=resolve_marks(input.marks,input.level);
    if (!window || !style) return {};
    bool connected=false;
    for (auto s:slurs) {
        if (!s.voice.is_valid() || s.last<=s.first) return {};
        if (s.voice==input.voice && s.first<=input.at && input.next_in_voice &&
            *input.next_in_voice<=s.last) connected=true;
    }
    GraceTiming grace{Failure::none};
    if (!values.empty()) {
        context.principal_duration=window->end-window->start;
        grace=grace_timing(context,values,scratch);
        if (grace.failure!=Failure::none) return {};
        const Tick origin=window->start;
        if (grace.principal_limit) window->end=origin+*grace.principal_limit;
        window->start+=grace.principal_shift;
        if (window->start>=window->end) return {};
    }
    auto end=sounding_end(*window,window->start,*style,connected,window->end);
    if (end.failure!=Failure::none || end.time<=window->start) return {};
    window->end=end.time;
    return PhraseResult{*window,grace,*style,connected,input.deferred};
}

// Cursor takes delivered frames. Remove output and limiter latency before
// wrapping, so the highlight follows the sound through a loop boundary.
[[nodiscard]] inline std::optional<Beat> cursor(
    const Timeline& line,WaitIndex waits,Tick delivered,Tick delay,
    unsigned rate,Tick first,Tick limit,bool loop) noexcept {
    if (delay<0 || delivered<delay || !rate || first<0 || limit<=first) return {};
    Tick elapsed=delivered-delay;
    if (!loop && elapsed>=limit-first) return {};
    const Tick f=first+elapsed%(limit-first);
    if (f/rate>std::numeric_limits<Tick>::max()/frequency) return {};
    const Tick base=(f/rate)*frequency;
    const Tick tail=(f%rate)*frequency/rate;
    if (tail>std::numeric_limits<Tick>::max()-base) return {};
    return line.locate(base+tail,waits);
}
}
