// Property-based tests (SPEC-001-R-201, QuickCheck-style; Claessen and Hughes
// 2000) over every primitive so far, with the objects of T-M01-06e:
// seeded random primitive sequences.
//
// Each case is a short sequence of primitives (one "transaction") generated
// at random against the current document: navigation markers and jumps,
// repeat flags, voltas, bar repeats, gradual tempo changes, playback
// passages, tempo marks (absolute and relative), recorded-tempo tracks,
// takes and points (and recording over a range), swing feels, changes,
// overrides, markings and settings, global and local key changes with
// written-key overrides, library objects; Sets of every T-M01-06e property
// with valid and invalid values; planned and raw deletes (forbid, nullify,
// cascade); moves; bar insertion and deletion (R-162, R-210, R-211); musical
// content (ReplaceItems); copy and paste of flows; ID allocation. For every
// case:
//  1. the document it started from is unchanged afterwards (persistence);
//  2. if every primitive applied, the inverses in reverse order restore the
//     start exactly (SPEC-001-R-172, R-200);
//  3. the result is kept only if the complete validator passes
//     (validate_complete: validate_all and the flow-start presence checks),
//     as a transaction would (SPEC-001-R-170), so every kept document
//     satisfies every invariant;
//  4. a failed sequence leaves the document unchanged (R-201 item 4);
//  5. on kept documents, the derived playback order, tempo map and timing
//     are computed without error;
// and the same seed gives the same final documents (R-201 item 5,
// SPEC-002-R-115).
//
// At least 100 000 cases (task acceptance); JUBELLE_PROPERTY_CASES raises
// the count. T-M01-06e.
#include "structure_support.h"
#include "jubelle/core/hash.h"

#include <catch2/catch_test_macros.hpp>
#include <cstdlib>
#include <iostream>
#include <map>

using namespace jm_test;

namespace {

struct Rng {
    std::uint64_t state;
    std::uint64_t next() {
        state += 0x9E3779B97F4A7C15u;
        return jubelle::core::mix64(state);
    }
    std::size_t below(std::size_t n) { return n == 0 ? 0 : static_cast<std::size_t>(next() % n); }
    std::int64_t range(std::int64_t lo, std::int64_t hi) {
        return lo + static_cast<std::int64_t>(next() % static_cast<std::uint64_t>(hi - lo + 1));
    }
    bool chance(unsigned percent) { return below(100) < percent; }
    template <class T>
    const T& pick(const std::vector<T>& v) {
        return v[below(v.size())];
    }
    template <class E>
    E enumeration(E last) {
        return static_cast<E>(below(static_cast<std::size_t>(last) + 1));
    }
};

struct Gen {
    Rng& rng;
    const Score& s;

    std::vector<Id> of(ObjectKind k) const {
        std::vector<Id> v;
        s.for_each_object([&](const Object& o) {
            if (o.kind() == k) {
                v.push_back(o.id);
            }
        });
        return v;
    }
    Id pick_of(ObjectKind k) {
        const std::vector<Id> v = of(k);
        return v.empty() ? Id() : rng.pick(v);
    }
    Id flow() { return pick_of(ObjectKind::flow); }

    Rational rational() {
        return rat(rng.range(rng.chance(90) ? 1 : -2, 8), rng.range(1, 4));
    }
    Anchor anchor(Id flow_id, bool end_allowed = false) {
        const auto bars = s.children(flow_id, Slot::flow_bars);
        if (bars.empty()) {
            return Anchor{};
        }
        const Id bar = rng.pick(std::vector<Id>(bars.begin(), bars.end()));
        const Rational duration = std::get<BarData>(s.find(bar)->data).actual_duration;
        if (end_allowed && rng.chance(25)) {
            return Anchor{bar, duration, 0};
        }
        if (rng.chance(75)) {
            return Anchor{bar, Rational(), rng.chance(97) ? 0 : -1};
        }
        return Anchor{bar, rat(rng.range(0, 7), 8), 0};
    }
    // A bar-aligned range [start, end) of whole bars of the flow.
    SpannerEnds bar_range(Id flow_id) {
        const auto bars = s.children(flow_id, Slot::flow_bars);
        SpannerEnds e;
        e.kind = AnchorKind::time;
        if (bars.empty()) {
            return e;
        }
        const std::size_t a = rng.below(bars.size());
        const std::size_t b = std::min(bars.size() - 1, a + rng.below(3));
        e.start.position = Anchor{bars[a], Rational(), 0};
        const Rational duration = std::get<BarData>(s.find(bars[b])->data).actual_duration;
        e.end.position = rng.chance(50) || b + 1 >= bars.size()
                             ? Anchor{bars[b], duration, 0}
                             : Anchor{bars[b + 1], Rational(), 0};
        return e;
    }
    FeelRef feel() {
        const Id custom = pick_of(ObjectKind::swing_feel);
        if (custom.is_valid() && rng.chance(40)) {
            return custom_feel(custom);
        }
        if (rng.chance(3)) {
            return FeelRef{std::nullopt, Id()}; // INV-040
        }
        return builtin_feel(rng.enumeration(BuiltInFeel::basie));
    }
    KeySignature key() {
        KeySignature k;
        const auto form = rng.below(10);
        if (form < 7) {
            k.fifths = rng.range(-7, 7) + (rng.chance(3) ? 9 : 0);
            if (rng.chance(30)) {
                k.mode = rng.enumeration(KeyMode::locrian);
            }
        } else if (form < 9) {
            k.form = KeyForm::custom;
            const std::size_t n = rng.below(3) + (rng.chance(95) ? 1 : 0);
            for (std::size_t i = 0; i < n; ++i) {
                k.accidentals.push_back(KeyAccidental{rng.enumeration(Letter::B), rat(rng.range(-2, 2), rng.range(1, 2)),
                                                      rng.chance(50) ? std::optional<std::int32_t>(4) : std::nullopt});
            }
        } else {
            k.form = KeyForm::open;
        }
        return k;
    }
    NoteValue unit() {
        return NoteValue{rng.chance(80) ? jubelle::core::BaseValue::quarter : rng.enumeration(jubelle::core::BaseValue::n16th),
                         static_cast<std::int64_t>(rng.below(2))};
    }
    TempoMarkData tempo_mark(Id flow_id) {
        TempoMarkData t = tempo_data(anchor(flow_id), rng.range(rng.chance(97) ? 30 : 0, 240), unit());
        t.display = rng.enumeration(TempoDisplay::hidden);
        if (rng.chance(30)) {
            t.text = rng.chance(95) ? std::optional<std::string>("Allegro") : std::optional<std::string>("");
        }
        if (rng.chance(25)) {
            const Id other = pick_of(ObjectKind::tempo_mark);
            t.relative = rng.chance(50) && other.is_valid()
                             ? RelativeTempo{RelativeTempoKind::earlier_mark, other}
                             : RelativeTempo{RelativeTempoKind::before_last_gradual, Id()};
        }
        if (rng.chance(10)) {
            t.equation = BeatEquation{unit(), unit()};
        }
        return t;
    }
    SpannerContent spanner_content(Id flow_id, int kind) {
        switch (kind) {
        case 0: {
            Volta v;
            v.endings = {rng.range(1, 2)};
            if (rng.chance(40)) {
                v.endings.push_back(v.endings.back() + rng.range(rng.chance(95) ? 1 : 0, 2));
            }
            v.play = rng.chance(85);
            v.hook = rng.enumeration(VoltaHook::open);
            return v;
        }
        case 1: {
            TempoChange c;
            c.direction = rng.enumeration(TempoChangeDirection::custom);
            if (c.direction == TempoChangeDirection::custom || rng.chance(10)) {
                c.text = "poco rit.";
            }
            c.target.kind = rng.enumeration(TempoTargetKind::next_mark);
            if (c.target.kind != TempoTargetKind::next_mark) {
                c.target.value = rat(rng.range(rng.chance(97) ? 20 : 0, 200));
            }
            c.curve.kind = rng.enumeration(TempoCurveKind::power);
            if (c.curve.kind == TempoCurveKind::power) {
                c.curve.exponent = rat(rng.range(1, 4), rng.range(1, 2));
            }
            return c;
        }
        case 2:
            return BarRepeat{rng.pick(std::vector<std::int64_t>{1, 1, 2, 4, 3}),
                             rng.chance(30) ? std::optional<std::int64_t>(rng.range(0, 4)) : std::nullopt};
        default: {
            PlaybackPassage p;
            const auto players = std::get<FlowData>(s.find(flow_id)->data).players;
            if (!players.empty()) {
                const auto inst = s.children(rng.pick(players), Slot::player_instruments);
                if (!inst.empty()) {
                    p.instrument = inst[0];
                }
            }
            if (!p.instrument.is_valid()) {
                p.instrument = pick_of(ObjectKind::instrument);
            }
            if (rng.chance(60)) {
                p.blocks.push_back(ArticulationOverrideBlock{"accent", {{"velocity", rat(rng.range(-20, 20))}}});
            }
            if (rng.chance(40)) {
                p.blocks.push_back(ArticulationOverrideBlock{"staccato", {{"length", rat(1, 2)}}});
            }
            return p;
        }
        }
    }
    SpannerData spanner(Id flow_id) {
        const int kind = static_cast<int>(rng.below(4));
        SpannerData d;
        d.content = spanner_content(flow_id, kind);
        d.ends = bar_range(flow_id);
        if (kind == 1 || kind == 3) {
            d.ends.start.position = anchor(flow_id);
            d.ends.end.position = anchor(flow_id, true);
        }
        d.scope = kind == 2 ? SpannerScope::staff : kind == 3 ? SpannerScope::instrument : SpannerScope::system;
        if (kind == 2) {
            d.staff = pick_of(ObjectKind::staff);
        }
        d.visible = kind != 3;
        return d;
    }
    JumpData jump(Id flow_id) {
        const auto markers = s.children(flow_id, Slot::flow_markers);
        auto marker = [&](MarkerKind want) {
            for (Id m : markers) {
                if (std::get<MarkerData>(s.find(m)->data).kind == want && rng.chance(80)) {
                    return m;
                }
            }
            return rng.chance(10) ? pick_of(ObjectKind::marker) : Id();
        };
        JumpData j = jump_data(anchor(flow_id, true), rng.enumeration(JumpKind::custom),
                               rng.enumeration(JumpEnding::al_segno));
        if (j.kind == JumpKind::dal_segno || j.kind == JumpKind::dal_segno_segno ||
            (j.kind == JumpKind::custom && rng.chance(50))) {
            j.target = marker(MarkerKind::segno);
        }
        switch (j.ending) {
        case JumpEnding::al_fine:
            j.play_until = marker(MarkerKind::fine);
            break;
        case JumpEnding::al_coda:
            j.play_until = marker(MarkerKind::to_coda);
            j.continue_at = marker(MarkerKind::coda);
            break;
        case JumpEnding::al_segno:
            j.play_until = marker(MarkerKind::segno);
            break;
        default:
            break;
        }
        j.play_repeats = rng.chance(30);
        j.play = rng.chance(90);
        return j;
    }

    // A value for a T-M01-06e property of object `id` (mostly valid).
    PropertyValue value(Id id, Property p) {
        const Id flow_id = flow();
        switch (p) {
        case Property::bar_start_repeat:
        case Property::jump_play_repeats:
        case Property::jump_play:
        case Property::tempo_parenthesised:
        case Property::track_enabled:
        case Property::swing_marking_generated:
        case Property::swing_marking_visible:
        case Property::local_key_yields:
        case Property::style_bold:
        case Property::style_italic:
        case Property::style_underline:
        case Property::convention_superscript:
        case Property::convention_parentheses:
        case Property::convention_alt:
        case Property::convention_handwritten:
            return rng.chance(50);
        case Property::bar_end_repeat:
            return rng.chance(50) ? std::optional<EndRepeat>()
                                  : std::optional<EndRepeat>(EndRepeat{rng.range(1, 4), rng.chance(80)});
        case Property::marker_position:
        case Property::jump_position:
        case Property::tempo_position:
        case Property::take_start:
        case Property::take_end:
        case Property::point_position:
        case Property::swing_change_position:
        case Property::swing_marking_position:
        case Property::key_position:
        case Property::local_key_position: {
            const Object* o = s.find(id);
            Id owner_flow = flow_id;
            for (const Object* up = o; up != nullptr; up = s.find(up->parent)) {
                if (up->kind() == ObjectKind::flow) {
                    owner_flow = up->id;
                    break;
                }
                if (!up->parent.is_valid()) {
                    break;
                }
            }
            return anchor(owner_flow, p == Property::take_end || p == Property::marker_position ||
                                          p == Property::jump_position);
        }
        case Property::marker_kind:
            return rng.enumeration(MarkerKind::to_coda);
        case Property::marker_label:
            return std::string(rng.chance(95) ? "coda2" : "");
        case Property::marker_glyph:
            return rng.chance(50) ? std::optional<std::string>() : std::optional<std::string>("segnoSerpent1");
        case Property::marker_text:
        case Property::jump_text:
        case Property::tempo_text:
        case Property::style_font_family:
            return rng.chance(50) ? std::optional<std::string>() : std::optional<std::string>("Text");
        case Property::swing_marking_custom_text:
            return rng.chance(50) ? std::optional<std::string>() : std::optional<std::string>("Shuffle");
        case Property::jump_kind:
            return rng.enumeration(JumpKind::custom);
        case Property::jump_ending:
            return rng.enumeration(JumpEnding::al_segno);
        case Property::jump_target:
        case Property::jump_play_until:
        case Property::jump_continue_at:
            return rng.chance(20) ? Id() : pick_of(ObjectKind::marker);
        case Property::tempo_bpm:
        case Property::point_bpm:
            return rat(rng.range(rng.chance(95) ? 20 : 0, 240));
        case Property::tempo_beat_unit:
            return unit();
        case Property::tempo_display:
            return rng.enumeration(TempoDisplay::hidden);
        case Property::tempo_relative: {
            if (rng.chance(50)) {
                return std::optional<RelativeTempo>();
            }
            const Id other = pick_of(ObjectKind::tempo_mark);
            return std::optional<RelativeTempo>(rng.chance(60) ? RelativeTempo{RelativeTempoKind::earlier_mark, other}
                                                               : RelativeTempo{RelativeTempoKind::before_last_gradual, Id()});
        }
        case Property::tempo_equation:
            return rng.chance(50) ? std::optional<BeatEquation>() : std::optional<BeatEquation>(BeatEquation{unit(), unit()});
        case Property::take_smoothing:
        case Property::style_size:
            return rng.chance(50) ? std::optional<Rational>() : std::optional<Rational>(rational());
        case Property::take_source:
            return rng.enumeration(TakeSource::imported);
        case Property::take_date:
            return std::string(rng.chance(95) ? "2026-12-16" : "16/12/2026");
        case Property::point_transition:
            return rng.enumeration(TempoTransition::curve);
        case Property::point_shape:
            return rng.chance(70) ? rat(1) : rational();
        case Property::point_pass:
            return rng.chance(97) ? std::optional<std::int64_t>() : std::optional<std::int64_t>(2);
        case Property::feel_name:
        case Property::style_name:
        case Property::convention_name:
        case Property::technique_name:
            return std::string(rng.chance(90) ? (rng.chance(50) ? "Alpha" : "Beta") : "");
        case Property::technique_identifier:
        case Property::technique_cancel_group:
            return std::string(rng.chance(90) ? (rng.chance(50) ? "user.a" : "user.b") : "Bad Id");
        case Property::feel_subdivision:
            return rng.enumeration(SwingSubdivision::sixteenth);
        case Property::feel_fixed_ratio:
            return rng.chance(30) ? std::optional<Rational>() : std::optional<Rational>(rational());
        case Property::feel_tempo_ratio:
            return rng.chance(60) ? std::optional<TempoDependentRatio>() : std::optional<TempoDependentRatio>(TempoDependentRatio{});
        case Property::feel_roles:
            return rng.chance(50) ? std::vector<RoleAdjustment>{}
                                  : std::vector<RoleAdjustment>{RoleAdjustment{SwingRole::drums, rat(-1, 20), rat(1), 3}};
        case Property::swing_change_feel:
        case Property::swing_override_feel:
        case Property::settings_default_feel:
            return feel();
        case Property::swing_change_players: {
            std::vector<Id> players;
            for (Id p2 : of(ObjectKind::player)) {
                if (rng.chance(40)) {
                    players.push_back(p2);
                }
            }
            return players;
        }
        case Property::swing_override_instrument:
            return pick_of(ObjectKind::instrument);
        case Property::swing_override_from:
            return rng.chance(50) ? std::optional<Anchor>() : std::optional<Anchor>(anchor(flow_id));
        case Property::swing_marking_change:
            return rng.chance(30) ? Id() : pick_of(ObjectKind::swing_change);
        case Property::swing_marking_style:
            return rng.enumeration(SwingMarkingStyle::custom);
        case Property::settings_auto_marking: {
            AutoSwingMarking a;
            a.enabled = rng.chance(50);
            return a;
        }
        case Property::key_value:
        case Property::local_key_value:
            return key();
        case Property::key_cancellation:
        case Property::local_key_cancellation:
            return rng.enumeration(CancellationDisplay::hide);
        case Property::key_written: {
            std::vector<WrittenKeyOverride> list;
            const Id inst = pick_of(ObjectKind::instrument);
            if (inst.is_valid() && rng.chance(60)) {
                list.push_back(WrittenKeyOverride{inst, key()});
            }
            return list;
        }
        case Property::local_key_written:
            return rng.chance(60) ? std::optional<KeySignature>() : std::optional<KeySignature>(key());
        case Property::convention_symbols:
            return rng.chance(50) ? std::vector<ConventionSymbol>{}
                                  : std::vector<ConventionSymbol>{ConventionSymbol{"quality.minor", "-"}};
        case Property::convention_alteration_order:
            return rng.enumeration(AlterationOrder::descending);
        default:
            return false;
        }
    }
};

std::vector<Primitive> random_sequence(Rng& rng, const Score& s) {
    Gen g{rng, s};
    StructDoc b(s);
    const Id flow = g.flow();
    const bool big = s.object_count() > 400;
    switch (rng.below(20)) {
    case 0: // a navigation marker
        if (flow.is_valid()) {
            const MarkerKind kind = rng.enumeration(MarkerKind::to_coda);
            b.marker(flow, g.anchor(flow, true), kind, kind == MarkerKind::coda ? "coda" : "segno");
        }
        return b.log;
    case 1: // a jump
        if (flow.is_valid()) {
            b.jump(flow, g.jump(flow));
        }
        return b.log;
    case 2: // a tempo mark
        if (flow.is_valid()) {
            b.log.push_back(b.create_in(flow, Slot::flow_tempo_marks, g.tempo_mark(flow)));
        }
        return b.log;
    case 3: { // a global or local key change
        if (!flow.is_valid()) {
            return {AllocateIdsPrimitive{1}};
        }
        if (rng.chance(60)) {
            KeyChangeData k{g.anchor(flow), g.key(), rng.enumeration(CancellationDisplay::hide), {}};
            b.log.push_back(b.create_in(flow, Slot::flow_key_changes, k));
        } else {
            const Id staff = g.pick_of(ObjectKind::staff);
            if (staff.is_valid()) {
                LocalKeyChangeData lk{g.anchor(flow), g.key(), CancellationDisplay::style_default,
                                      rng.chance(70), std::nullopt};
                const Id tl = b.timeline(flow, staff);
                b.log.push_back(b.create_in(tl, Slot::timeline_local_keys, lk));
            }
        }
        return b.log;
    }
    case 4: { // swing assignments and markings
        if (!flow.is_valid()) {
            return {AllocateIdsPrimitive{1}};
        }
        switch (rng.below(4)) {
        case 0: {
            std::vector<Id> players;
            if (rng.chance(30)) {
                players = std::get<FlowData>(s.find(flow)->data).players;
                if (!players.empty()) {
                    players.resize(1);
                }
            }
            b.swing_change(flow, g.anchor(flow), g.feel(), players);
            break;
        }
        case 1: {
            const Id inst = g.pick_of(ObjectKind::instrument);
            if (inst.is_valid()) {
                b.swing_override(flow, inst, g.feel(),
                                 rng.chance(50) ? std::optional<Anchor>(g.anchor(flow)) : std::nullopt);
            }
            break;
        }
        case 2:
            b.swing_marking(flow, g.anchor(flow), rng.chance(60) ? g.pick_of(ObjectKind::swing_change) : Id(),
                            rng.chance(50));
            break;
        default:
            if (s.children(Id(), Slot::score_playback_settings).empty() || rng.chance(5)) {
                b.settings(g.feel());
            } else {
                SwingFeelData fd;
                fd.name = rng.chance(50) ? "Alpha" : "Beta";
                fd.fixed_ratio = g.rational();
                b.log.push_back(b.create_in(Id(), Slot::score_swing_feels, fd));
            }
            break;
        }
        return b.log;
    }
    case 5: // a structure or tempo spanner
        if (flow.is_valid()) {
            b.log.push_back(b.create_in(flow, Slot::flow_spanners, g.spanner(flow)));
        }
        return b.log;
    case 6: { // repeat flags
        const Id bar = g.pick_of(ObjectKind::bar);
        if (!bar.is_valid()) {
            return {AllocateIdsPrimitive{1}};
        }
        const Property p = rng.chance(60) ? Property::bar_end_repeat : Property::bar_start_repeat;
        auto set = make_set(s, bar, p, g.value(bar, p));
        REQUIRE(set.has_value());
        return {*set};
    }
    case 7: { // recorded tempo
        if (!flow.is_valid()) {
            return {AllocateIdsPrimitive{1}};
        }
        const auto tracks = s.children(flow, Slot::flow_tempo_tracks);
        if (tracks.empty() || rng.chance(3)) {
            b.track(flow, rng.chance(70));
            return b.log;
        }
        if (rng.chance(50)) {
            TempoTakeData take;
            const SpannerEnds r = g.bar_range(flow);
            take.start = r.start.position;
            take.end = r.end.position;
            std::vector<TempoPointData> points;
            TempoPointData p;
            p.position = take.start;
            p.bpm = rat(rng.range(40, 200));
            p.transition = rng.enumeration(TempoTransition::linear);
            points.push_back(p);
            auto plan = plan_record_take(s, flow, take, points);
            return plan ? *plan : std::vector<Primitive>{};
        }
        const Id take = g.pick_of(ObjectKind::tempo_take);
        if (take.is_valid()) {
            TempoPointData p;
            p.position = g.anchor(flow);
            p.bpm = rat(rng.range(rng.chance(95) ? 30 : 0, 200));
            b.log.push_back(b.create_in(take, Slot::take_points, p));
        } else {
            const SpannerEnds r = g.bar_range(flow);
            b.take(tracks[0], r.start.position, r.end.position);
        }
        return b.log;
    }
    case 8:
    case 9: { // set a property of a T-M01-06e object or a bar's repeat flag
        std::vector<Id> targets;
        s.for_each_object([&](const Object& o) {
            if (o.kind() >= ObjectKind::marker) {
                targets.push_back(o.id);
            }
        });
        if (targets.empty()) {
            return {AllocateIdsPrimitive{1}};
        }
        const Id target = rng.pick(targets);
        std::vector<Property> props;
        for (std::size_t i = model_property_count; i < structure_property_count; ++i) {
            const PropertyInfo& info = property_info(static_cast<Property>(i));
            if (info.owner == s.find(target)->kind()) {
                props.push_back(info.property);
            }
        }
        if (props.empty()) {
            return {AllocateIdsPrimitive{1}};
        }
        const Property p = rng.pick(props);
        auto set = make_set(s, target, p, g.value(target, p));
        REQUIRE(set.has_value());
        return {*set};
    }
    case 10:
    case 11: { // planned delete (policies), mostly of T-M01-06e objects
        std::vector<Id> targets;
        s.for_each_object([&](const Object& o) {
            if (o.kind() >= ObjectKind::marker || (rng.chance(3) && o.kind() != ObjectKind::flow)) {
                targets.push_back(o.id);
            }
        });
        if (targets.empty()) {
            return {AllocateIdsPrimitive{1}};
        }
        auto plan = plan_delete(s, rng.pick(targets));
        return plan ? *plan : std::vector<Primitive>{};
    }
    case 12: { // a raw delete (no policies)
        std::vector<Id> targets;
        s.for_each_object([&](const Object& o) {
            if (o.kind() >= ObjectKind::marker) {
                targets.push_back(o.id);
            }
        });
        if (targets.empty()) {
            return {AllocateIdsPrimitive{1}};
        }
        return {make_delete(s, rng.pick(targets)).value()};
    }
    case 13: { // bar insertion and deletion
        if (!flow.is_valid() || big) {
            return {AllocateIdsPrimitive{1}};
        }
        const auto bars = s.children(flow, Slot::flow_bars);
        if (rng.chance(50) || bars.size() < 3) {
            auto plan = plan_insert_bars(s, flow, rng.below(bars.size() + 1), 1 + rng.below(2), rat(1));
            return plan ? *plan : std::vector<Primitive>{};
        }
        std::vector<Id> cut{bars[rng.below(bars.size())]};
        if (rng.chance(40)) {
            const Id other = bars[rng.below(bars.size())];
            if (other != cut[0]) {
                cut.push_back(other);
            }
        }
        auto plan = plan_delete_bars(s, flow, cut);
        return plan ? *plan : std::vector<Primitive>{};
    }
    case 14: { // musical content (for mid-bar keys and bar repeats)
        const Id staff = g.pick_of(ObjectKind::staff);
        const Id bar = g.pick_of(ObjectKind::bar);
        if (!flow.is_valid() || !staff.is_valid() || !bar.is_valid() ||
            s.find(bar)->parent != flow || big) {
            return {AllocateIdsPrimitive{1}};
        }
        if (std::get<BarData>(s.find(bar)->data).actual_duration != rat(1)) {
            return {AllocateIdsPrimitive{1}};
        }
        std::vector<Item> items;
        switch (rng.below(3)) {
        case 0:
            items = {bar_rest()};
            break;
        case 1:
            items = {chord(nv(half), {pitch(Letter::C, 0, 5)}), rest(nv(half))};
            break;
        default:
            items = {chord(nv(quarter), {pitch(Letter::E, 0, 5)}), chord(nv(quarter), {pitch(Letter::G, 0, 5)}),
                     rest(nv(half))};
            break;
        }
        b.fill(flow, staff, bar, items);
        return b.log;
    }
    case 15: { // copy and paste a flow (identity rebinding)
        if (!flow.is_valid() || big || rng.chance(50)) {
            return {AllocateIdsPrimitive{1}};
        }
        const std::vector<Id> roots{flow};
        auto frag = copy_fragment(s, roots);
        REQUIRE(frag.has_value());
        RebindMap rebind;
        for (ObjectKind k : {ObjectKind::player, ObjectKind::instrument, ObjectKind::staff}) {
            for (Id x : g.of(k)) {
                if (rng.chance(95)) {
                    rebind.emplace_back(x, x);
                }
            }
        }
        auto pasted = paste_fragment(s, *frag, PasteTarget{Id(), Slot::score_flows, 0}, rebind);
        return pasted ? pasted->primitives : std::vector<Primitive>{};
    }
    case 16: { // library objects
        switch (rng.below(3)) {
        case 0: {
            TextStyleData t;
            t.name = rng.chance(50) ? "Alpha" : "Beta";
            t.size = rng.chance(50) ? std::optional<Rational>(g.rational()) : std::nullopt;
            b.log.push_back(b.create_in(Id(), Slot::score_text_styles, t));
            break;
        }
        case 1: {
            ChordConventionData c;
            c.name = rng.chance(50) ? "Alpha" : "Beta";
            b.log.push_back(b.create_in(Id(), Slot::score_chord_conventions, c));
            break;
        }
        default: {
            TechniqueData t;
            t.identifier = rng.chance(50) ? "user.a" : "user.b";
            b.log.push_back(b.create_in(Id(), Slot::score_techniques, t));
            break;
        }
        }
        return b.log;
    }
    case 17: { // a move within or between lists
        const Id x = g.pick_of(rng.chance(50) ? ObjectKind::tempo_point : ObjectKind::key_change);
        if (!x.is_valid()) {
            return {AllocateIdsPrimitive{1}};
        }
        const Object* o = s.find(x);
        Id parent = o->parent;
        if (o->kind() == ObjectKind::tempo_point && rng.chance(50)) {
            const Id other = g.pick_of(ObjectKind::tempo_take);
            if (other.is_valid()) {
                parent = other;
            }
        } else if (o->kind() == ObjectKind::key_change && rng.chance(30)) {
            const Id other = g.flow();
            if (other.is_valid()) {
                parent = other;
            }
        }
        const std::size_t size = s.children(parent, o->slot).size() - (parent == o->parent ? 1u : 0u);
        auto mv = make_move(s, x, parent, o->slot, rng.below(size + 1));
        return mv ? std::vector<Primitive>{*mv} : std::vector<Primitive>{};
    }
    case 18: { // a whole new flow for a player, with its key and tempo
        if (big) {
            return {AllocateIdsPrimitive{1}};
        }
        const Id player = g.pick_of(ObjectKind::player);
        if (!player.is_valid() || s.children(player, Slot::player_instruments).empty()) {
            return {AllocateIdsPrimitive{1}};
        }
        const Id f = b.flow({player}, 1 + rng.below(3));
        if (rng.chance(95)) {
            KeyChangeData k{Anchor{b.bar(f, 0), Rational(), 0}, g.key(), CancellationDisplay::style_default, {}};
            b.log.push_back(b.create_in(f, Slot::flow_key_changes, k));
        }
        if (rng.chance(95)) {
            b.tempo(f, Anchor{b.bar(f, 0), Rational(), 0}, rng.range(40, 200));
        }
        return b.log;
    }
    default:
        return {AllocateIdsPrimitive{static_cast<std::uint64_t>(rng.range(0, 3))}};
    }
}

struct Stats {
    std::uint64_t cases = 0;
    std::uint64_t applied = 0;
    std::uint64_t committed = 0;
    std::uint64_t kinds = 0; // T-M01-06e kinds seen in final documents (bit set)
    std::uint64_t spanner_kinds = 0;
    std::uint64_t steps = 0; // playback steps computed
};

std::string run(std::uint64_t seed, std::uint64_t cases, std::uint64_t length, Stats& stats) {
    const StructFixture fx;
    std::string finals;
    std::uint64_t done = 0;
    for (std::uint64_t doc = 0; done < cases; ++doc) {
        Rng rng{seed * 1000003u + doc};
        Score cur = fx.d.score;
        for (std::uint64_t k = 0; k < length && done < cases; ++k, ++done) {
            ++stats.cases;
            const Score start = cur;
            const std::string start_dump = k % 8 == 0 ? dump(cur) : std::string();
            const std::vector<Primitive> seq = random_sequence(rng, cur);
            auto after = apply_all(cur, seq);
            REQUIRE(cur == start); // 1 and 4
            if (!start_dump.empty()) {
                REQUIRE(dump(cur) == start_dump);
            }
            if (!after) {
                continue;
            }
            ++stats.applied;
            Score undo = *after; // 2
            for (auto it = seq.rbegin(); it != seq.rend(); ++it) {
                auto inv = inverse(*it);
                REQUIRE(inv.has_value());
                if (inv->has_value()) {
                    auto next = apply_primitive(undo, **inv);
                    REQUIRE(next.has_value());
                    undo = *next;
                }
            }
            REQUIRE(canonically_equal(undo, cur, CompareAllocator::no, CompareSaveStamps::yes));
            if (validate_complete(*after).has_value()) { // 3
                cur = *after;
                ++stats.committed;
                if (k % 5 == 0) { // 5
                    for (Id f : cur.children(Id(), Slot::score_flows)) {
                        auto timing = playback_timing(cur, f);
                        REQUIRE(timing.has_value());
                        stats.steps += timing->size();
                    }
                }
            }
        }
        cur.for_each_object([&](const Object& o) {
            if (o.kind() >= ObjectKind::marker) {
                stats.kinds |= std::uint64_t{1} << (static_cast<unsigned>(o.kind()) -
                                                    static_cast<unsigned>(ObjectKind::marker));
            }
            if (const auto* sd = std::get_if<SpannerData>(&o.data)) {
                if (kind_of(sd->content) >= SpannerKind::volta) {
                    stats.spanner_kinds |= std::uint64_t{1} << (static_cast<unsigned>(kind_of(sd->content)) -
                                                                static_cast<unsigned>(SpannerKind::volta));
                }
            }
        });
        auto v = find_complete_violations(cur);
        REQUIRE(v.has_value());
        REQUIRE(v->empty());
        if (doc % 97 == 0) {
            finals += dump(cur);
        }
    }
    return finals;
}

std::uint64_t configured_cases() {
    if (const char* env = std::getenv("JUBELLE_PROPERTY_CASES")) {
        const auto n = std::strtoull(env, nullptr, 10);
        if (n > 100000) {
            return n;
        }
    }
    return 100000;
}

} // namespace

TEST_CASE("SPEC-001-R-201 SPEC-001-R-200 SPEC-001-R-172 SPEC-001-R-181 at least 100000 random sequences over "
          "every primitive so far, structure, tempo, swing and keys included, keep every invariant, "
          "invert exactly and leave earlier values unchanged",
          "[model][property]") {
    Stats stats;
    run(0x6E57A1EDu, configured_cases(), 25, stats);
    if (std::getenv("JUBELLE_TEST_VERBOSE") != nullptr) {
        std::cout << "property: cases " << stats.cases << ", applied " << stats.applied << ", committed "
                  << stats.committed << ", kinds " << stats.kinds << ", spanner kinds " << stats.spanner_kinds
                  << ", playback steps " << stats.steps << "\n";
    }
    INFO("cases " << stats.cases << ", applied " << stats.applied << ", committed " << stats.committed);
    CHECK(stats.cases >= 100000);
    CHECK(stats.applied > stats.cases / 2);
    CHECK(stats.committed > stats.cases / 10);
    CHECK(stats.committed < stats.applied);
    CHECK(stats.steps > 1000);
    // Every kind of T-M01-06e and every new spanner kind occurs in some
    // final document.
    CHECK(stats.kinds == (std::uint64_t{1} << (structure_object_kind_count - model_object_kind_count)) - 1);
    CHECK(stats.spanner_kinds == 0xFu);
}

TEST_CASE("SPEC-001-R-201 SPEC-002-R-115 the same seed gives the same documents with structure, "
          "tempo, swing and keys, IDs included",
          "[model][property]") {
    Stats a;
    Stats b;
    const std::string first = run(91, 2000, 25, a);
    const std::string second = run(91, 2000, 25, b);
    CHECK(first == second);
    CHECK(a.committed == b.committed);
    Stats c;
    CHECK(run(92, 2000, 25, c) != first);
}
