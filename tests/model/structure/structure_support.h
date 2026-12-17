// Test support for structure, tempo, swing and keys (T-M01-06e): builds
// markers, jumps, repeats, voltas, bar repeats, tempo marks, recorded tempo,
// swing objects and key changes through the primitives, on top of the
// attachment and spanner support of T-M01-06d
// (tests/model/attachments/marking_support.h, used unchanged).
#pragma once

#include "../attachments/marking_support.h"
#include "jubelle/model/keys.h"
#include "jubelle/model/structure.h"
#include "jubelle/model/tempo.h"

#include <optional>
#include <string>
#include <vector>

namespace jm_test {

inline KeySignature std_key(std::int64_t fifths, std::optional<KeyMode> mode = std::nullopt) {
    KeySignature k;
    k.fifths = fifths;
    k.mode = mode;
    return k;
}
inline KeySignature open_key() {
    KeySignature k;
    k.form = KeyForm::open;
    return k;
}

inline MarkerData marker_data(Anchor at, MarkerKind kind, std::string label) {
    MarkerData m;
    m.position = at;
    m.kind = kind;
    m.label = std::move(label);
    return m;
}

inline JumpData jump_data(Anchor at, JumpKind kind, JumpEnding ending = JumpEnding::none,
                          Id target = Id(), Id until = Id(), Id continue_at = Id()) {
    JumpData j;
    j.position = at;
    j.kind = kind;
    j.ending = ending;
    j.target = target;
    j.play_until = until;
    j.continue_at = continue_at;
    return j;
}

inline TempoMarkData tempo_data(Anchor at, std::int64_t bpm, NoteValue unit = NoteValue{}) {
    TempoMarkData t;
    t.position = at;
    t.bpm = rat(bpm);
    t.beat_unit = unit;
    return t;
}

inline FeelRef builtin_feel(BuiltInFeel f) {
    return FeelRef{f, Id()};
}
inline FeelRef custom_feel(Id feel) {
    return FeelRef{std::nullopt, feel};
}

// A MarkDoc with helpers for the objects of T-M01-06e.
class StructDoc : public MarkDoc {
public:
    StructDoc() = default;
    explicit StructDoc(Score s) : MarkDoc(std::move(s)) {}

    Id add(Id owner, Slot slot, ObjectData data) {
        CreatePrimitive c = create_in(owner, slot, std::move(data));
        const Id id = c.subtree.front().id;
        apply(std::move(c));
        return id;
    }
    Id marker(Id flow, Anchor at, MarkerKind kind, std::string label) {
        return add(flow, Slot::flow_markers, marker_data(at, kind, std::move(label)));
    }
    Id jump(Id flow, JumpData j) { return add(flow, Slot::flow_jumps, std::move(j)); }
    Id tempo(Id flow, TempoMarkData t) { return add(flow, Slot::flow_tempo_marks, std::move(t)); }
    Id tempo(Id flow, Anchor at, std::int64_t bpm, NoteValue unit = NoteValue{}) {
        return tempo(flow, tempo_data(at, bpm, unit));
    }
    Id key(Id flow, Anchor at, KeySignature k) {
        KeyChangeData d;
        d.position = at;
        d.key = std::move(k);
        return add(flow, Slot::flow_key_changes, std::move(d));
    }
    Id local_key(Id flow, Id staff, Anchor at, KeySignature k, bool yields = true) {
        LocalKeyChangeData d;
        d.position = at;
        d.key = std::move(k);
        d.yields_to_global = yields;
        return add(timeline(flow, staff), Slot::timeline_local_keys, std::move(d));
    }
    Id feel(const std::string& name, Rational ratio) {
        SwingFeelData d;
        d.name = name;
        d.fixed_ratio = ratio;
        return add(Id(), Slot::score_swing_feels, std::move(d));
    }
    Id settings(FeelRef f) {
        PlaybackSettingsData d;
        d.default_feel = f;
        return add(Id(), Slot::score_playback_settings, std::move(d));
    }
    Id swing_change(Id flow, Anchor at, FeelRef f, std::vector<Id> players = {}) {
        SwingChangeData d;
        d.position = at;
        d.feel = f;
        d.players = std::move(players);
        return add(flow, Slot::flow_swing_changes, std::move(d));
    }
    Id swing_override(Id flow, Id instrument, FeelRef f, std::optional<Anchor> from = std::nullopt) {
        SwingOverrideData d;
        d.instrument = instrument;
        d.feel = f;
        d.from = from;
        return add(flow, Slot::flow_swing_overrides, std::move(d));
    }
    Id swing_marking(Id flow, Anchor at, Id change, bool generated = false) {
        SwingMarkingData d;
        d.position = at;
        d.change = change;
        d.generated = generated;
        return add(flow, Slot::flow_swing_markings, std::move(d));
    }
    Id track(Id flow, bool enabled = true) {
        TempoTrackData d;
        d.enabled = enabled;
        return add(flow, Slot::flow_tempo_tracks, std::move(d));
    }
    Id take(Id track_id, Anchor start, Anchor end) {
        TempoTakeData d;
        d.start = start;
        d.end = end;
        return add(track_id, Slot::track_takes, std::move(d));
    }
    Id point(Id take_id, Anchor at, std::int64_t bpm,
             TempoTransition transition = TempoTransition::step) {
        TempoPointData d;
        d.position = at;
        d.bpm = rat(bpm);
        d.transition = transition;
        return add(take_id, Slot::take_points, std::move(d));
    }
    Id volta(Id flow, Anchor start, Anchor end, std::vector<std::int64_t> endings) {
        Volta v;
        v.endings = std::move(endings);
        return span(flow, spanner_data(v, time_ends(start, end), SpannerScope::system));
    }
    void end_repeat(Id bar, std::int64_t count = 2, bool play = true) {
        set(bar, Property::bar_end_repeat, std::optional<EndRepeat>(EndRepeat{count, play}));
    }
    void start_repeat(Id bar) { set(bar, Property::bar_start_repeat, true); }

    template <class T>
    const T& get(Id id) const {
        return std::get<T>(score.find(id)->data);
    }
};

// MarkFixture's score (Flute; Piano with two staves; one flow of four 4/4
// bars) with a global key (C major) and a tempo mark (quarter = 120) at the
// flow start: valid under the complete validator.
struct StructFixture {
    StructDoc d;
    Id flute, piano, flute_inst, piano_inst, flute_staff, upper, lower, flow;
    Id start_key, start_tempo;

    StructFixture() {
        const MarkFixture fx;
        d = StructDoc(fx.d.score);
        flute = fx.flute;
        piano = fx.piano;
        flute_inst = fx.flute_inst;
        piano_inst = fx.piano_inst;
        flute_staff = fx.flute_staff;
        upper = fx.upper;
        lower = fx.lower;
        flow = fx.flow;
        start_key = d.key(flow, at(0), std_key(0, KeyMode::major));
        start_tempo = d.tempo(flow, at(0), 120);
        REQUIRE(validate_complete(d.score).has_value());
    }
    Id bar(std::size_t i) const { return d.bar(flow, i); }
    Anchor at(std::size_t bar_index, Rational offset = Rational(), std::int32_t grace = 0) const {
        return Anchor{bar(bar_index), offset, grace};
    }
    Anchor bar_end(std::size_t bar_index) const { return Anchor{bar(bar_index), rat(1), 0}; }
    // The bar indices of a playback order.
    std::vector<std::size_t> order() const {
        auto o = playback_order(d.score, flow);
        REQUIRE(o.has_value());
        std::vector<std::size_t> out;
        for (const PlaybackStep& s : *o) {
            const auto bars = d.score.children(flow, Slot::flow_bars);
            out.push_back(static_cast<std::size_t>(std::find(bars.begin(), bars.end(), s.bar) -
                                                   bars.begin()));
        }
        return out;
    }
};

// True if find_complete_violations reports `inv`.
inline bool violates_complete(const Score& s, std::string_view inv) {
    auto v = find_complete_violations(s);
    REQUIRE(v.has_value());
    for (const Violation& x : *v) {
        if (x.invariant.view() == inv) {
            return true;
        }
    }
    return false;
}

inline bool valid_complete(const Score& s) {
    const bool ok = validate_complete(s).has_value();
    if (!ok && std::getenv("JUBELLE_TEST_VERBOSE") != nullptr) {
        auto v = find_complete_violations(s);
        for (const Violation& x : *v) {
            std::cerr << std::string(x.invariant.view()) << " #" << x.object.value() << " "
                      << std::string(x.what.view()) << "\n";
        }
    }
    return ok;
}

// Applies a plan of primitives to a copy; the result must apply.
inline Score applied(const Score& s, const std::vector<Primitive>& plan) {
    auto r = apply_all(s, plan);
    REQUIRE(r.has_value());
    return *r;
}

// The exact-inverse check of one primitive (SPEC-001-R-168, R-200).
inline void exact_inverse(const Score& s, const Primitive& p) {
    auto after = apply_primitive(s, p);
    REQUIRE(after.has_value());
    auto inv = inverse(p);
    REQUIRE(inv.has_value());
    REQUIRE(inv->has_value());
    auto back = apply_primitive(*after, **inv);
    REQUIRE(back.has_value());
    CHECK(canonically_equal(*back, s, CompareAllocator::no, CompareSaveStamps::yes));
}

} // namespace jm_test
