#include "chains.h"
#include <algorithm>
#include <tuple>

namespace jubelle::perform::clock {
namespace {
auto boundary(const ChainNote& n, Tick t) noexcept {
    return std::tuple{n.instrument,t,n.tone.pitch};
}
bool can_join(const ChainNote& a, const ChainNote& b) noexcept {
    if (a.cut || a.window.clipped || a.tone.let_ring || !a.tone.forward.is_valid()) return false;
    if (b.copy_run && b.copy_run != a.copy_run) return false;
    return true;
}
} // namespace

Chains assemble(const Timeline& timeline, WaitIndex waits, std::span<const Chord> chords,
                std::span<ChainNote> notes, std::span<std::size_t> ends) noexcept {
    constexpr Chains invalid{{},Failure::invalid,0}, full{{},Failure::overflow,0};
    std::size_t used = 0;
    for (const auto& c : chords) {
        if (!c.instrument.is_valid() || !c.event.is_valid() || !c.voice.is_valid() ||
            !c.range.bar.is_valid() || c.range.from >= c.range.to || c.length.sign() <= 0)
            return invalid;
        if (c.beat.offset < c.range.from || c.beat.offset >= c.range.to) continue;
        auto w = note_window(timeline, waits, c.range, c.beat, c.length);
        if (!w) return invalid;
        const bool cut = c.instrument_change && *c.instrument_change <= w->end;
        if (cut) {
            if (*c.instrument_change <= w->start) return invalid;
            w->end = *c.instrument_change;
        }
        for (const auto& t : c.tones) {
            if (!audible(t.flags)) continue;
            if (!t.note.is_valid() || t.pitch.key < 0 || t.pitch.key > 127 ||
                t.pitch.hundredth_cents < -5000 || t.pitch.hundredth_cents >= 5000)
                return invalid;
            if (used == notes.size() || used == ends.size()) return full;
            notes[used] = {{t.note,c.range.bar,c.occurrence},c.event,c.voice,
                           c.instrument,t,*w,c.copy_run,{},false,cut};
            ends[used] = used;
            ++used;
        }
    }
    notes = notes.first(used);
    ends = ends.first(used);
    std::sort(notes.begin(),notes.end(),[](const auto& a,const auto& b) {
        return std::tuple{boundary(a,a.window.start),a.key} <
               std::tuple{boundary(b,b.window.start),b.key};
    });
    std::sort(ends.begin(),ends.end(),[notes](auto i,auto j) {
        const auto& a = notes[i];
        const auto& b = notes[j];
        return std::tuple{boundary(a,a.window.end),a.key} <
               std::tuple{boundary(b,b.window.end),b.key};
    });

    // Claim explicit targets first so an ambiguous alternate-ending tie
    // cannot steal a simultaneous unison with a named destination.
    std::size_t attacks = used;
    for (bool fallback : {false,true}) {
        std::size_t first = 0;
        for (std::size_t i = 0; i < used; ++i) {
            auto& target = notes[i];
            if (target.continuation || (fallback && !target.tone.elsewhere)) continue;
            const auto point = boundary(target,target.window.start);
            while (first < used && boundary(notes[ends[first]],notes[ends[first]].window.end) < point)
                ++first;
            for (auto k = first; k < used; ++k) {
                auto& source = notes[ends[k]];
                if (boundary(source,source.window.end) != point) break;
                if (source.next || !can_join(source,target)) continue;
                if (!fallback && source.tone.forward != target.tone.note) continue;
                source.next = i;
                target.continuation = true;
                --attacks;
                break;
            }
        }
    }
    // Preserve individual windows on continuations while extending each root.
    for (auto& root : notes) {
        if (root.continuation) continue;
        for (auto next = root.next; next; next = notes[*next].next) {
            const auto& tail = notes[*next];
            root.window.end = tail.window.end;
            root.window.held = root.window.held || tail.window.held;
            root.window.clipped = tail.window.clipped;
            root.cut = tail.cut;
        }
    }
    return {notes,Failure::none,attacks};
}
} // namespace jubelle::perform::clock
