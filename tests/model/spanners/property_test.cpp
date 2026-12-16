// Property-based tests (SPEC-001-R-201, QuickCheck-style; Claessen and Hughes
// 2000) over every primitive so far: the organisation, time and content
// objects of T-M01-06b and T-M01-06c and the attachments and spanners of
// T-M01-06d. Seeded random primitive sequences.
//
// Each case is a short sequence of primitives (one "transaction") generated
// at random against the current document: ReplaceItems with random rhythms
// whose events and notes carry random attachments; staff, system, event and
// note attachments of every kind; spanners of every kind with note, event
// and time anchors; Sets of every property with valid and invalid values;
// planned and raw deletes (retarget-nearest, nullify, cascade); moves; bar
// insertion and deletion (clipping); ties; players, flows, meter and clef
// changes; copy and paste of flows; ID allocation. For every case:
//  1. the document it started from is unchanged afterwards (persistence);
//  2. if every primitive applied, the inverses in reverse order restore the
//     start exactly (SPEC-001-R-172, R-200);
//  3. the result is kept only if the full validator passes (as a
//     transaction would, SPEC-001-R-170), so every kept document satisfies
//     every invariant (validate_all);
//  4. a failed sequence leaves the document unchanged (R-201 item 4);
// and the same seed gives the same final documents (R-201 item 5,
// SPEC-002-R-115).
//
// At least 100 000 cases (task acceptance); JUBELLE_PROPERTY_CASES raises
// the count. T-M01-06d.
#include "../attachments/marking_support.h"
#include "jubelle/core/hash.h"

#include <catch2/catch_test_macros.hpp>
#include <cstdlib>
#include <iostream>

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
};

struct Gen {
    Rng& rng;
    const Score& s;
    std::vector<Id> ids;

    std::vector<Id> of(ObjectKind k) const {
        std::vector<Id> v;
        for (Id id : ids) {
            if (s.find(id)->kind() == k) {
                v.push_back(id);
            }
        }
        return v;
    }
    Id pick_of(ObjectKind k) {
        auto v = of(k);
        return v.empty() ? Id() : rng.pick(v);
    }
    Id any_id() {
        if (ids.empty() || rng.chance(8)) {
            return rng.chance(50) ? Id() : Id::from_value(static_cast<std::uint64_t>(rng.range(1, 900)));
        }
        return rng.pick(ids);
    }
    Rational rational() {
        static const std::vector<std::pair<std::int64_t, std::int64_t>> pool = {
            {0, 1}, {1, 1}, {1, 2}, {-1, 2}, {3, 4}, {1, 4}, {3, 2}, {7, 8}, {5, 1}};
        const auto& [n, d] = rng.pick(pool);
        return rat(n, d);
    }
    std::optional<Rational> opt_rational() {
        return rng.chance(60) ? std::optional<Rational>() : std::optional(rational());
    }
    SpelledPitch pitch_value() {
        return SpelledPitch::make(static_cast<Letter>(rng.below(7)), rat(rng.range(-2, 2)),
                                  static_cast<std::int32_t>(rng.range(rng.chance(3) ? -2 : 3, rng.chance(3) ? 10 : 6)))
            .value();
    }
    template <class E>
    E enumeration(E last) {
        return static_cast<E>(rng.range(0, static_cast<std::int64_t>(last) + (rng.chance(3) ? 1 : 0)));
    }
    std::string text() {
        static const std::vector<std::string> pool = {"", "A", "la", "segno", "strings.arco", "x y", "2", "p"};
        return rng.pick(pool);
    }
    std::optional<std::string> opt_text() {
        return rng.chance(60) ? std::optional<std::string>() : std::optional(text());
    }
    NoteValue note_value() {
        return NoteValue{enumeration(BaseValue::n1024th), rng.range(0, rng.chance(5) ? 5 : 2)};
    }
    Anchor anchor() {
        const Id bar = rng.chance(90) ? pick_of(ObjectKind::bar) : any_id();
        static const std::vector<std::pair<std::int64_t, std::int64_t>> offsets = {
            {0, 1}, {0, 1}, {1, 4}, {1, 2}, {3, 4}, {1, 1}};
        const auto& [n, d] = rng.pick(offsets);
        return Anchor{bar, rat(n, d), static_cast<std::int32_t>(rng.chance(85) ? 0 : rng.range(-2, 1))};
    }
    Meter meter_value() {
        Meter m = meter(rng.chance(70) ? 4 : 3, 4);
        m.open = rng.chance(5);
        return m;
    }
    std::vector<TextRun> runs() {
        std::vector<TextRun> out;
        const std::size_t n = rng.below(3) + (rng.chance(90) ? 1 : 0);
        for (std::size_t i = 0; i < n; ++i) {
            TextRun r = run(text());
            r.kind = enumeration(RunKind::field);
            r.bold = rng.chance(30);
            r.size = rng.chance(80) ? std::optional<Rational>() : std::optional(rational());
            if (rng.chance(2)) {
                r.style = any_id();
            }
            out.push_back(r);
        }
        return out;
    }
    ChordStep step() { return ChordStep{static_cast<Letter>(rng.below(rng.chance(97) ? 7 : 9)), rat(rng.range(-3, 3))}; }
    ChordHarmony harmony() {
        ChordHarmony h;
        h.quality = enumeration(ChordQuality::other);
        if (h.quality == ChordQuality::other && rng.chance(80)) {
            h.quality_text = "alt";
        }
        if (h.quality != ChordQuality::no_chord || rng.chance(5)) {
            h.root = step();
        }
        h.extension = enumeration(ChordExtension::six_nine);
        if (rng.chance(30)) {
            h.alterations = {ChordDegree{rng.range(1, 16), rat(rng.range(-2, 2))}};
        }
        if (rng.chance(20)) {
            h.bass = step();
        }
        return h;
    }

    // An attachment content of a random kind (sometimes invalid values).
    AttachmentContent content(int kind) {
        switch (kind) {
        case 0: return Articulation{enumeration(ArticulationKind::left_hand_pizzicato)};
        case 1: {
            JazzArticulation j;
            j.kind = enumeration(JazzKind::valve_trill);
            if (rng.chance(30)) j.start = rational();
            if (j.kind == JazzKind::bend || rng.chance(5)) j.depth = opt_rational();
            if (j.kind == JazzKind::jazz_turn || rng.chance(5)) j.turn_speed = opt_rational();
            return j;
        }
        case 2: {
            Ornament o;
            o.kind = enumeration(OrnamentKind::turn_with_slash);
            o.above = opt_rational();
            if (rng.chance(20)) o.auxiliary = pitch_value();
            return o;
        }
        case 3: return Arpeggio{enumeration(ArpeggioDirection::non_arpeggio)};
        case 4: return BreathMark{enumeration(BreathKind::short_caesura), opt_rational()};
        case 5: {
            Dynamic dy;
            dy.kind = enumeration(DynamicKind::custom);
            if (dy.kind == DynamicKind::custom || rng.chance(5)) dy.custom_text = text();
            dy.level_db = opt_rational();
            return dy;
        }
        case 6: return Text{enumeration(TextKind::system_text), runs(), rng.chance(20) ? opt_text() : std::nullopt};
        case 7: return PlayingTechnique{text(), rng.chance(90) ? "strings.bowing" : "", {}};
        case 8: return RehearsalMark{opt_text(), enumeration(Enclosure::circle)};
        case 9: {
            LyricSyllable l;
            l.line = rng.range(0, 3);
            l.text = runs();
            l.syllabic = enumeration(Syllabic::end);
            if (rng.chance(30)) l.extender = rng.chance(80) ? pick_of(ObjectKind::event) : any_id();
            return l;
        }
        case 10: {
            ChordSymbol c;
            c.harmony = harmony();
            if (rng.chance(10)) c.upper = harmony();
            c.typed = opt_text();
            return c;
        }
        case 11: {
            FretboardDiagram f;
            f.string_count = rng.range(rng.chance(3) ? 0 : 4, 6);
            f.strings.assign(static_cast<std::size_t>(rng.chance(90) ? f.string_count : 3), StringState{});
            if (rng.chance(30)) f.barres = {Barre{1, rng.range(0, 3), rng.range(2, 7), FretFinger::one}};
            if (rng.chance(30)) f.chord_symbol = rng.chance(80) ? pick_of(ObjectKind::attachment) : any_id();
            return f;
        }
        case 12: return Fingering{rng.chance(90) ? std::string("3") : text(), {}};
        case 13: return StringNumber{rng.range(0, 7)};
        case 14: return GuitarBend{rng.chance(90) ? rat(1, 2) : rational(), rng.chance(50), rng.chance(50)};
        case 15: return Tapping{};
        default: return CapoChange{rng.chance(50) ? std::optional<std::int64_t>() : std::optional(rng.range(0, 30))};
        }
    }

    SpannerContent spanner_content(int kind) {
        switch (kind) {
        case 0: return Slur{enumeration(CurveDirection::down), enumeration(LineStyle::dotted)};
        case 1: return Hairpin{enumeration(HairpinKind::diminuendo), rng.chance(30), HairpinStyle::wedge, std::nullopt};
        case 2: return OctaveLine{enumeration(OctaveKind::ventiduesima_bassa)};
        case 3: {
            Pedal p;
            if (rng.chance(40)) p.changes = {anchor()};
            return p;
        }
        case 4: return TrillLine{rng.chance(50)};
        case 5: {
            Glissando g;
            g.line = rng.chance(50) ? LineStyle::solid : LineStyle::wavy;
            if (rng.chance(20)) g.start = GlissandoStart{true, rat(1, 2)};
            return g;
        }
        case 6: return GenericLine{opt_text(), {}, {}, enumeration(LineEnd::arrow), LineStyle::dashed};
        case 7: return Ossia{};
        case 8: {
            Cue c;
            c.player = pick_of(ObjectKind::player);
            c.instrument = pick_of(ObjectKind::instrument);
            c.staff = pick_of(ObjectKind::staff);
            if (rng.chance(40)) {
                // A consistent source.
                if (const Object* st = s.find(c.staff)) {
                    c.instrument = st->parent;
                    if (const Object* in = s.find(c.instrument)) {
                        c.player = in->parent;
                    }
                }
            }
            return c;
        }
        case 9: return HammerOn{};
        case 10: return PullOff{};
        case 11: return StaffArpeggio{};
        case 12: return CrossStaffTremolo{rng.range(1, 5)};
        default: return SlashRegion{};
        }
    }

    // A spanner of a random kind with fitting (mostly) anchors in `flow`.
    SpannerData spanner(Id flow) {
        const int kind = static_cast<int>(rng.below(14));
        SpannerData d;
        d.content = spanner_content(kind);
        const SpannerRules rules = spanner_rules(kind_of(d.content));
        if (rules_allow(rules, AnchorKind::time)) {
            d.ends = time_ends(anchor(), anchor());
            const auto bars = s.children(flow, Slot::flow_bars);
            if (!bars.empty() && rng.chance(70)) {
                // An ordered range within the flow.
                const std::size_t a = rng.below(bars.size());
                const std::size_t b = a + rng.below(bars.size() - a);
                d.ends.start.position = Anchor{bars[a], rng.chance(70) ? rat(0) : rat(1, 4), 0};
                d.ends.end.position = Anchor{bars[b], rng.chance(50) ? rat(3, 4) : rat(1), 0};
            }
            d.scope = rules_allow(rules, SpannerScope::voice) ? SpannerScope::voice
                      : rules_allow(rules, SpannerScope::staff) && (rng.chance(80) || !rules_allow(rules, SpannerScope::system))
                          ? SpannerScope::staff
                          : SpannerScope::system;
            if (d.scope != SpannerScope::system) {
                d.staff = pick_of(ObjectKind::staff);
            }
            if (rules.voice == VoiceUse::required || (rules.voice == VoiceUse::optional && rng.chance(30))) {
                d.voice = rng.range(1, 2);
            }
        } else {
            const AnchorKind a = rules_allow(rules, AnchorKind::note) &&
                                         (!rules_allow(rules, AnchorKind::event) || rng.chance(50))
                                     ? AnchorKind::note
                                     : AnchorKind::event;
            const ObjectKind k = a == AnchorKind::note ? ObjectKind::note : ObjectKind::event;
            d.ends.kind = a;
            d.ends.start.element = pick_of(k);
            d.ends.end.element = pick_of(k);
            if (!d.ends.start.element.is_valid() || !d.ends.end.element.is_valid()) {
                d.ends.start.element = d.ends.end.element = any_id();
            }
            d.scope = rules_allow(rules, SpannerScope::staff) ? SpannerScope::staff : SpannerScope::instrument;
        }
        if (rng.chance(3)) {
            d.scope = enumeration(SpannerScope::system);
        }
        return d;
    }

#define V(N, ...) PropertyValue(std::in_place_index<N>, __VA_ARGS__)
    PropertyValue value(std::size_t type) {
        switch (type) {
        case 0: return V(0, rng.chance(50));
        case 1: return V(1, rng.range(-2, 10));
        case 2: return V(2, rng.chance(40) ? std::optional<std::int64_t>() : std::optional(rng.range(-1, 9)));
        case 3: return V(3, text());
        case 4: return V(4, opt_text());
        case 5: return V(5, rational());
        case 6: return V(6, any_id());
        case 7: return V(7, std::vector<Id>{any_id()});
        case 8: return V(8, SpelledInterval::make(rng.range(-8, 8), rat(rng.range(-14, 14))));
        case 9: return V(9, std::optional<InstrumentRanges>());
        case 10: return V(10, Clef{enumeration(ClefKind::none), static_cast<std::int32_t>(rng.range(0, 6)),
                                   static_cast<std::int32_t>(rng.range(-3, 3))});
        case 11: return V(11, StaffTypeSpec{});
        case 12: return V(12, anchor());
        case 13: return V(13, StemExportCategory{StemExportCategoryKind::snare, ""});
        case 14: return V(14, std::vector<std::string>{text()});
        case 15: return V(15, std::vector<CustomField>{});
        case 16: return V(16, std::vector<TuningString>{{pitch_value(), 0}});
        case 17: return V(17, std::vector<ImportOption>{});
        case 18: return V(18, enumeration(PlayerKind::percussion_multi));
        case 19: return V(19, std::optional<InstrumentFamily>());
        case 20: return V(20, enumeration(InstrumentFamily::other));
        case 21: return V(21, enumeration(BracketHint::sub_bracket));
        case 22: return V(22, enumeration(KeySignaturePolicy::none));
        case 23: return V(23, enumeration(StemDirection::down));
        case 24: return V(24, enumeration(ImportSourceKind::midi_file));
        case 25: return V(25, enumeration(BarlineKind::none));
        case 26: return V(26, opt_rational());
        case 27: return V(27, meter_value());
        case 28: return V(28, enumeration(ClefAppliesTo::concert_only));
        case 29: return V(29, enumeration(StemChoice::down));
        case 30: return V(30, enumeration(EventVariant::space));
        case 31: return V(31, note_value());
        case 32: return V(32, BeamMode{});
        case 33: return V(33, enumeration(Feather::ritardando));
        case 34: return V(34, SingleTremolo{});
        case 35: return V(35, rng.chance(50) ? std::optional<Colour>() : std::optional(Colour{1, 2, 3, 4}));
        case 36: return V(36, enumeration(TupletNumber::ratio_with_note));
        case 37: return V(37, enumeration(TupletBracket::off));
        case 38: return V(38, enumeration(GracePosition::after));
        case 39: return V(39, enumeration(GraceKind::appoggiatura));
        case 40: return V(40, enumeration(GracePlayback::before_beat));
        case 41: return V(41, std::optional<GraceDuration>());
        case 42: return V(42, enumeration(PitchKind::slash));
        case 43: return V(43, pitch_value());
        case 44: return V(44, std::optional<SpelledPitch>());
        case 45: return V(45, enumeration(AccidentalDisplay::courtesy_brackets));
        case 46: return V(46, content(static_cast<int>(rng.below(17))));
        case 47: return V(47, enumeration(Placement::below));
        case 48: {
            LayoutScope l{enumeration(LayoutScopeKind::explicit_set), {}};
            if (rng.chance(5)) l.layouts = {any_id()};
            return V(48, l);
        }
        case 49: {
            PlaybackOverrides p;
            if (rng.chance(50)) p.push_back(PlaybackParam{rng.chance(90) ? "velocity" : "Bad", rational()});
            return V(49, p);
        }
        case 50: return V(50, spanner_content(static_cast<int>(rng.below(14))));
        case 51: {
            const Id flow = pick_of(ObjectKind::flow);
            return V(51, spanner(flow).ends);
        }
        default: return V(52, enumeration(SpannerScope::system));
        }
    }
#undef V

    // Random items filling `length` (usually exactly), with attachments.
    std::vector<Item> rhythm(Rational length) {
        std::vector<Item> out;
        Rational left = length;
        static const std::vector<BaseValue> bases = {half, quarter, eighth};
        int guard = 0;
        while (left.sign() > 0 && ++guard < 10) {
            BaseValue b = rng.pick(bases);
            Rational d = plain_duration(nv(b)).value();
            while (d > left && b != BaseValue::n1024th) {
                b = static_cast<BaseValue>(static_cast<int>(b) + 1);
                d = plain_duration(nv(b)).value();
            }
            Item it = rng.chance(70) ? chord(nv(b), {pitch_value()})
                                     : (rng.chance(85) ? rest(nv(b)) : space(nv(b)));
            if (rng.chance(25)) {
                // An event-level attachment (sometimes of a kind the event
                // cannot host).
                const int kind = rng.chance(85) ? static_cast<int>(rng.pick(std::vector<int>{0, 1, 2, 3, 9})) : static_cast<int>(rng.below(17));
                it.add(Slot::event_attachments, Item{att(content(kind)), {}, {}});
            }
            if (rng.chance(15) && !it.children.empty() && it.slots.front() == Slot::event_notes) {
                const int kind = rng.chance(85) ? static_cast<int>(rng.pick(std::vector<int>{0, 12, 13, 14, 15})) : static_cast<int>(rng.below(17));
                it.children.front().add(Slot::note_attachments, Item{att(content(kind)), {}, {}});
            }
            out.push_back(std::move(it));
            left = left.subtract(d).value();
        }
        if (rng.chance(3)) {
            out.push_back(rest(nv(quarter)));
        }
        return out;
    }
};

std::vector<Primitive> random_sequence(Rng& rng, const Score& s) {
    Gen g{rng, s, {}};
    s.for_each_object([&](const Object& o) { g.ids.push_back(o.id); });
    std::sort(g.ids.begin(), g.ids.end());
    MarkDoc b(s); // scratch builder: its log is the sequence
    const bool big = s.object_count() > 600;
    const Id flow = g.pick_of(ObjectKind::flow);
    const Id staff = g.pick_of(ObjectKind::staff);
    switch (rng.below(16)) {
    case 0:
    case 1: { // content with attachments in a random (flow, staff, bar, voice)
        if (!flow.is_valid() || !staff.is_valid() || b.score.children(flow, Slot::flow_bars).empty() || big) {
            return {AllocateIdsPrimitive{1}};
        }
        const auto bars = b.score.children(flow, Slot::flow_bars);
        const Id bar = bars[rng.below(bars.size())];
        const Id voice = b.voice(flow, staff, bar, rng.chance(80) ? 1 : 2);
        const Rational length = std::get<BarData>(b.score.find(bar)->data).actual_duration;
        std::vector<Subtree> subs;
        for (const Item& i : g.rhythm(length)) {
            subs.push_back(b.make(voice, Slot::voice_items, i));
        }
        const auto old = b.score.children(voice, Slot::voice_items);
        if (!old.empty() && !subs.empty() && rng.chance(30)) {
            subs.front() = subtree_of(b.score, old.front()).value(); // keep identity (R-209 (a))
        }
        auto plan = plan_replace_items(b.score, voice, subs);
        if (plan) {
            for (Primitive& p : *plan) {
                b.log.push_back(p);
            }
        }
        return b.log;
    }
    case 2:
    case 3: { // set a property of a random object
        if (g.ids.empty()) {
            return {AllocateIdsPrimitive{1}};
        }
        // Mostly attachments and spanners.
        std::vector<Id> marks = g.of(ObjectKind::attachment);
        for (Id x : g.of(ObjectKind::spanner)) {
            marks.push_back(x);
        }
        const Id target = !marks.empty() && rng.chance(70) ? rng.pick(marks) : rng.pick(g.ids);
        std::vector<Property> props;
        for (std::size_t i = 0; i < model_property_count; ++i) {
            const PropertyInfo& info = property_info(static_cast<Property>(i));
            if (!info.on_root && info.owner == s.find(target)->kind()) {
                props.push_back(info.property);
            }
        }
        if (props.empty()) {
            return {AllocateIdsPrimitive{1}};
        }
        const Property p = rng.pick(props);
        auto set = make_set(s, target, p, g.value(property_info(p).type));
        REQUIRE(set.has_value());
        return {*set};
    }
    case 4: { // planned delete (policies)
        if (g.ids.empty()) {
            return {AllocateIdsPrimitive{1}};
        }
        std::vector<Id> pool = g.of(ObjectKind::note);
        for (Id x : g.of(ObjectKind::event)) {
            pool.push_back(x);
        }
        const Id victim = !pool.empty() && rng.chance(60) ? rng.pick(pool) : rng.pick(g.ids);
        auto plan = plan_delete(s, victim);
        return plan ? *plan : std::vector<Primitive>{};
    }
    case 5: { // raw delete or move
        if (g.ids.empty()) {
            return {AllocateIdsPrimitive{2}};
        }
        const Id id = rng.pick(g.ids);
        if (rng.chance(50)) {
            return {make_delete(s, id).value()};
        }
        const Object* o = s.find(id);
        Id parent = o->parent;
        if (!slot_is_root(o->slot) && rng.chance(50)) {
            const Id other = g.pick_of(slot_owner_kind(o->slot));
            if (other.is_valid()) {
                parent = other;
            }
        }
        const std::size_t size = s.children(parent, o->slot).size();
        return {make_move(s, id, parent, o->slot, rng.below(size + 2)).value()};
    }
    case 6: { // bars: insert or delete (clipping, R-162)
        if (!flow.is_valid()) {
            return {AllocateIdsPrimitive{1}};
        }
        const auto bars = s.children(flow, Slot::flow_bars);
        if (rng.chance(40) && !big) {
            auto plan = plan_insert_bars(s, flow, rng.below(bars.size() + 1), 1, rat(1));
            return plan ? *plan : std::vector<Primitive>{};
        }
        std::vector<Id> cut;
        for (Id bar : bars) {
            if (rng.chance(30)) {
                cut.push_back(bar);
            }
        }
        auto plan = plan_delete_bars(s, flow, cut);
        return plan ? *plan : std::vector<Primitive>{};
    }
    case 7:
    case 8: { // a staff or system attachment
        if (!flow.is_valid() || big) {
            return {AllocateIdsPrimitive{1}};
        }
        static const std::vector<int> staff_kinds = {4, 5, 6, 7, 10, 11, 16};
        if (rng.chance(75) && staff.is_valid()) {
            const int kind = rng.chance(90) ? rng.pick(staff_kinds) : static_cast<int>(rng.below(17));
            const Id tl = b.timeline(flow, staff);
            AttachmentData d = att(g.content(kind), g.anchor(),
                                   rng.chance(30) ? std::optional(rng.range(0, 3)) : std::nullopt);
            b.log.push_back(b.create_in(tl, Slot::timeline_attachments, std::move(d)));
        } else {
            AttachmentContent c = rng.chance(50) ? AttachmentContent(RehearsalMark{})
                                                 : AttachmentContent(Text{TextKind::system_text, {run("Tutti")}, {}});
            if (rng.chance(10)) {
                c = g.content(static_cast<int>(rng.below(17)));
            }
            b.log.push_back(b.create_in(flow, Slot::flow_attachments, att(std::move(c), g.anchor())));
        }
        return b.log;
    }
    case 9: { // an event or note attachment
        const bool on_note = rng.chance(40);
        const Id host = g.pick_of(on_note ? ObjectKind::note : ObjectKind::event);
        if (!host.is_valid() || big) {
            return {AllocateIdsPrimitive{1}};
        }
        static const std::vector<int> note_kinds = {0, 12, 13, 14, 15};
        static const std::vector<int> event_kinds = {0, 1, 2, 3, 9};
        const int kind = rng.chance(90) ? rng.pick(on_note ? note_kinds : event_kinds) : static_cast<int>(rng.below(17));
        b.log.push_back(b.create_in(host, on_note ? Slot::note_attachments : Slot::event_attachments,
                                    att(g.content(kind))));
        return b.log;
    }
    case 10:
    case 11: { // a spanner
        if (!flow.is_valid() || big) {
            return {AllocateIdsPrimitive{1}};
        }
        b.log.push_back(b.create_in(flow, Slot::flow_spanners, g.spanner(flow)));
        return b.log;
    }
    case 12: { // a tie
        const Id a = g.pick_of(ObjectKind::note);
        const Id c = g.pick_of(ObjectKind::note);
        if (!a.is_valid() || !c.is_valid()) {
            return {AllocateIdsPrimitive{1}};
        }
        return {make_set(s, a, Property::note_tie_target, c).value()};
    }
    case 13: { // copy and paste a flow (identity rebinding)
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
    case 14: { // organisation and time objects
        if (big) {
            return {AllocateIdsPrimitive{1}};
        }
        const Id bar = g.pick_of(ObjectKind::bar);
        switch (rng.below(4)) {
        case 0:
            b.add_player("P");
            break;
        case 1:
            if (flow.is_valid() && bar.is_valid()) {
                b.add_meter(flow, bar, meter(3, 4));
            }
            break;
        case 2:
            if (flow.is_valid() && staff.is_valid()) {
                if (bar.is_valid()) {
                    b.clef(flow, staff, Anchor{bar, rng.chance(70) ? rat(0) : rat(1, 4), 0},
                           Clef{ClefKind::f, 4, 0});
                }
            }
            break;
        default: {
            const Id player = g.pick_of(ObjectKind::player);
            if (player.is_valid() && !s.children(player, Slot::player_instruments).empty()) {
                b.flow({player}, 1 + rng.below(3));
            }
            break;
        }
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
    std::uint64_t attachments = 0; // in the final documents
    std::uint64_t spanners = 0;
    std::uint64_t element_spanners = 0; // note- or event-anchored
    std::uint64_t attachment_kinds = 0;  // distinct kinds seen (bit set)
};

std::string run(std::uint64_t seed, std::uint64_t cases, std::uint64_t length, Stats& stats) {
    const MarkFixture fx;
    // The flute gets a tablature tuning, so that capo changes can be valid
    // on its staff.
    MarkDoc start_doc(fx.d.score);
    const Id tuning = start_doc.allocate(1);
    TuningData td;
    td.strings = {TuningString{pitch(Letter::E, 0, 4), 0}, TuningString{pitch(Letter::B, 0, 3), 0}};
    start_doc.apply(CreatePrimitive{Id(), Slot::score_tunings, 0, {Object{tuning, Id(), Slot::score_tunings, td}}});
    start_doc.set(fx.flute_inst, Property::instrument_tuning, tuning);
    REQUIRE(validate_all(start_doc.score).has_value());
    std::string finals;
    std::uint64_t done = 0;
    for (std::uint64_t doc = 0; done < cases; ++doc) {
        Rng rng{seed * 1000003u + doc};
        Score cur = start_doc.score;
        for (std::uint64_t k = 0; k < length && done < cases; ++k, ++done) {
            ++stats.cases;
            const Score start = cur;
            const std::vector<Primitive> seq = random_sequence(rng, cur);
            auto after = apply_all(cur, seq);
            REQUIRE(cur == start); // 1 and 4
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
            if (validate_all(*after).has_value()) { // 3
                cur = *after;
                ++stats.committed;
            }
        }
        cur.for_each_object([&](const Object& o) {
            stats.attachments += o.kind() == ObjectKind::attachment;
            stats.spanners += o.kind() == ObjectKind::spanner;
            if (const auto* sd = std::get_if<SpannerData>(&o.data)) {
                stats.element_spanners += sd->ends.kind != AnchorKind::time;
            }
            if (const auto* ad = std::get_if<AttachmentData>(&o.data)) {
                stats.attachment_kinds |= std::uint64_t{1} << ad->content.index();
            }
        });
        auto v = find_all_violations(cur);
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
          "every primitive so far, attachments and spanners included, keep every invariant, "
          "invert exactly and leave earlier values unchanged",
          "[model][property]") {
    Stats stats;
    run(0x6D0A77ACu, configured_cases(), 25, stats);
    if (std::getenv("JUBELLE_TEST_VERBOSE") != nullptr) {
        std::cout << "property: cases " << stats.cases << ", applied " << stats.applied
                  << ", committed " << stats.committed << ", attachments " << stats.attachments
                  << ", spanners " << stats.spanners << " (" << stats.element_spanners
                  << " note- or event-anchored) in final documents; attachment kinds " << stats.attachment_kinds << "\n";
    }
    INFO("cases " << stats.cases << ", applied " << stats.applied << ", committed "
                  << stats.committed << ", attachments " << stats.attachments << ", spanners "
                  << stats.spanners);
    CHECK(stats.cases >= 100000);
    CHECK(stats.applied > stats.cases / 2);
    CHECK(stats.committed > stats.cases / 10);
    CHECK(stats.committed < stats.applied);
    CHECK(stats.attachments > 1000);
    CHECK(stats.spanners > 100);
    CHECK(stats.element_spanners > 10);
    // Every attachment kind occurs in some final document.
    CHECK(stats.attachment_kinds == (std::uint64_t{1} << std::variant_size_v<AttachmentContent>) - 1);
}

TEST_CASE("SPEC-001-R-201 SPEC-002-R-115 the same seed gives the same documents with attachments "
          "and spanners, IDs included",
          "[model][property]") {
    Stats a;
    Stats b;
    const std::string first = run(77, 2000, 25, a);
    const std::string second = run(77, 2000, 25, b);
    CHECK(first == second);
    CHECK(a.committed == b.committed);
    CHECK(a.attachments == b.attachments);
    Stats c;
    CHECK(run(78, 2000, 25, c) != first);
}
