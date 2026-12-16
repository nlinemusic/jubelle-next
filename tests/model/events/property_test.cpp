// Property-based tests (SPEC-001-R-201, QuickCheck-style; Claessen and Hughes
// 2000) over the combined primitives of the organisation, time and content
// objects: seeded random primitive sequences.
//
// Each case is a short sequence of primitives (one "transaction") generated
// at random against the current document: ReplaceItems with random rhythms
// (tuplets, tremolos, grace notes, chords, rests, spaces), creation of
// timelines, cells, voices, players, instrument changes, meter and clef
// changes, ties, Sets of every property kind with valid and invalid values,
// raw and planned deletes, moves, bar insertion and deletion, and ID
// allocation. For every case:
//  1. the document it started from is unchanged afterwards (persistence);
//  2. if every primitive applied, the inverses in reverse order restore the
//     start exactly (SPEC-001-R-172, R-200);
//  3. the result is kept only if the full validator passes (organisation
//     and registered checks, as a transaction would, SPEC-001-R-170);
//  4. a failed sequence leaves the document unchanged (R-201 item 4);
// and the same seed gives the same final document (R-201 item 5,
// SPEC-002-R-115).
//
// At least 100 000 cases (task acceptance); JUBELLE_PROPERTY_CASES raises
// the count.
#include "../time/time_support.h"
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
            return rng.chance(50) ? Id() : Id::from_value(static_cast<std::uint64_t>(rng.range(1, 600)));
        }
        return rng.pick(ids);
    }
    Rational rational() {
        static const std::vector<std::pair<std::int64_t, std::int64_t>> pool = {
            {0, 1}, {1, 1}, {1, 2}, {-1, 2}, {3, 4}, {1, 4}, {3, 2}, {7, 8}, {1, 8}};
        const auto& [n, d] = rng.pick(pool);
        return rat(n, d);
    }
    SpelledPitch pitch_value() {
        return SpelledPitch::make(static_cast<Letter>(rng.below(7)), rat(rng.range(-2, 2)),
                                  static_cast<std::int32_t>(rng.range(rng.chance(3) ? -2 : 2, rng.chance(3) ? 10 : 6)))
            .value();
    }
    template <class E>
    E enumeration(E last) {
        return static_cast<E>(rng.range(0, static_cast<std::int64_t>(last) + (rng.chance(3) ? 1 : 0)));
    }
    std::string text() {
        static const std::vector<std::string> pool = {"", "A", "12a", "noteheadBlack", "x y",
                                                      "2026-12-15", "timeSig4"};
        return rng.pick(pool);
    }
    NoteValue note_value() {
        return NoteValue{enumeration(BaseValue::n1024th), rng.range(0, rng.chance(5) ? 5 : 2)};
    }
    Anchor anchor() {
        const Id bar = rng.chance(85) ? pick_of(ObjectKind::bar) : any_id();
        return Anchor{bar, rng.chance(60) ? rat(0) : rational(),
                      static_cast<std::int32_t>(rng.chance(80) ? 0 : rng.range(-2, 1))};
    }
    Meter meter_value() {
        static const std::vector<std::pair<std::int64_t, std::int64_t>> pool = {
            {4, 4}, {3, 4}, {6, 8}, {2, 2}, {5, 8}, {0, 4}};
        const auto& [n, d] = rng.pick(pool);
        Meter m = meter(n, d);
        m.open = rng.chance(5);
        if (rng.chance(10)) {
            m.beats = {rational()};
        }
        return m;
    }

#define V(N, ...) PropertyValue(std::in_place_index<N>, __VA_ARGS__)
    PropertyValue value(std::size_t type) {
        switch (type) {
        case 0: return V(0, rng.chance(50));
        case 1: return V(1, rng.range(-2, 10));
        case 2: return V(2, rng.chance(30) ? std::optional<std::int64_t>() : std::optional(rng.range(-1, 130)));
        case 3: return V(3, text());
        case 4: return V(4, rng.chance(30) ? std::optional<std::string>() : std::optional(text()));
        case 5: return V(5, rational());
        case 6: return V(6, any_id());
        case 7: return V(7, std::vector<Id>{any_id()});
        case 8: return V(8, SpelledInterval::make(rng.range(-8, 8), rat(rng.range(-14, 14))));
        case 9: return V(9, std::optional<InstrumentRanges>());
        case 10: return V(10, Clef{enumeration(ClefKind::none), static_cast<std::int32_t>(rng.range(0, 6)),
                                   static_cast<std::int32_t>(rng.range(-3, 3))});
        case 11: {
            StaffTypeSpec t;
            t.kind = enumeration(StaffKind::slash);
            return V(11, t);
        }
        case 12: return V(12, anchor());
        case 13: return V(13, StemExportCategory{StemExportCategoryKind::snare, ""});
        case 14: return V(14, std::vector<std::string>{text()});
        case 15: return V(15, std::vector<CustomField>{{text(), text()}});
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
        case 26: return V(26, rng.chance(40) ? std::optional<Rational>() : std::optional(rational()));
        case 27: return V(27, meter_value());
        case 28: return V(28, enumeration(ClefAppliesTo::concert_only));
        case 29: return V(29, enumeration(StemChoice::down));
        case 30: return V(30, enumeration(EventVariant::space));
        case 31: return V(31, note_value());
        case 32: return V(32, BeamMode{enumeration(BeamModeKind::none), rng.range(0, 2)});
        case 33: return V(33, enumeration(Feather::ritardando));
        case 34: return V(34, SingleTremolo{enumeration(TremoloKind::buzz), rng.range(0, 6)});
        case 35: return V(35, rng.chance(50) ? std::optional<Colour>() : std::optional(Colour{1, 2, 3, 4}));
        case 36: return V(36, enumeration(TupletNumber::ratio_with_note));
        case 37: return V(37, enumeration(TupletBracket::off));
        case 38: return V(38, enumeration(GracePosition::after));
        case 39: return V(39, enumeration(GraceKind::appoggiatura));
        case 40: return V(40, enumeration(GracePlayback::before_beat));
        case 41: return V(41, rng.chance(50) ? std::optional<GraceDuration>()
                                             : std::optional(GraceDuration{rng.chance(50), rational()}));
        case 42: return V(42, enumeration(PitchKind::slash));
        case 43: return V(43, pitch_value());
        case 44: return V(44, rng.chance(50) ? std::optional<SpelledPitch>() : std::optional(pitch_value()));
        default: return V(45, enumeration(AccidentalDisplay::courtesy_brackets));
        }
    }
#undef V

    // Random items filling `length` (usually exactly).
    std::vector<Item> rhythm(Rational length) {
        std::vector<Item> out;
        Rational left = length;
        static const std::vector<BaseValue> bases = {half, quarter, eighth, sixteenth};
        int guard = 0;
        while (left.sign() > 0 && ++guard < 12) {
            const int what = static_cast<int>(rng.below(10));
            if (what == 0 && left >= rat(1, 4)) {
                out.push_back(tuplet(3, 2, nv(eighth),
                                     {chord(nv(eighth), {pitch_value()}), rest(nv(eighth)),
                                      chord(nv(eighth), {pitch_value(), pitch_value()})}));
                left = left.subtract(rat(1, 4)).value();
                continue;
            }
            if (what == 1 && left >= rat(1, 4)) {
                out.push_back(tremolo(2, chord(nv(quarter), {pitch_value()}), chord(nv(quarter), {pitch_value()})));
                left = left.subtract(rat(1, 4)).value();
                continue;
            }
            BaseValue b = rng.pick(bases);
            Rational d = plain_duration(nv(b)).value();
            while (d > left && b != BaseValue::n1024th) {
                b = static_cast<BaseValue>(static_cast<int>(b) + 1);
                d = plain_duration(nv(b)).value();
            }
            Item it = rng.chance(60) ? chord(nv(b), {pitch_value()})
                                     : (rng.chance(80) ? rest(nv(b)) : space(nv(b)));
            if (what == 2 && rng.chance(50)) {
                it = with_grace(it, rng.chance(70) ? GracePosition::before : GracePosition::after,
                                {chord(nv(eighth), {pitch_value()})});
            }
            out.push_back(std::move(it));
            left = left.subtract(d).value();
        }
        if (rng.chance(3)) {
            out.push_back(rest(nv(quarter))); // usually too long
        }
        return out;
    }
};

std::vector<Primitive> random_sequence(Rng& rng, const Score& s) {
    Gen g{rng, s, {}};
    s.for_each_object([&](const Object& o) { g.ids.push_back(o.id); });
    std::sort(g.ids.begin(), g.ids.end());
    Doc b(s); // scratch builder: its log is the sequence
    const bool big = s.object_count() > 500;
    switch (rng.below(13)) {
    case 0:
    case 1: { // new content in a random (flow, staff, bar, voice)
        const Id flow = g.pick_of(ObjectKind::flow);
        const Id staff = g.pick_of(ObjectKind::staff);
        if (!flow.is_valid() || !staff.is_valid() || b.score.children(flow, Slot::flow_bars).empty()) {
            return {AllocateIdsPrimitive{1}};
        }
        const auto bars = b.score.children(flow, Slot::flow_bars);
        const Id bar = bars[rng.below(bars.size())];
        const Id voice = b.voice(flow, staff, bar, rng.chance(80) ? 1 : rng.range(1, 3));
        const Rational length = std::get<BarData>(b.score.find(bar)->data).actual_duration;
        std::vector<Item> items = rng.chance(10) ? std::vector<Item>{bar_rest()} : g.rhythm(length);
        std::vector<Subtree> subs;
        for (const Item& i : items) {
            subs.push_back(b.make(voice, Slot::voice_items, i));
        }
        // Sometimes keep the first old item's identity (R-209 (a)).
        const auto old = b.score.children(voice, Slot::voice_items);
        if (!old.empty() && !subs.empty() && rng.chance(30)) {
            subs.front() = subtree_of(b.score, old.front()).value();
        }
        auto plan = plan_replace_items(b.score, voice, subs);
        if (plan) {
            for (Primitive& p : *plan) {
                b.log.push_back(p);
            }
        }
        return b.log;
    }
    case 2: { // a voice in an existing cell, or a content edit on an existing voice
        const Id voice = g.pick_of(ObjectKind::voice);
        if (!voice.is_valid()) {
            return {AllocateIdsPrimitive{1}};
        }
        std::vector<Subtree> subs;
        const Id cell = s.find(voice)->parent;
        const Id bar = std::get<CellData>(s.find(cell)->data).bar;
        const BarData* bd = s.find(bar) ? std::get_if<BarData>(&s.find(bar)->data) : nullptr;
        for (const Item& i : g.rhythm(bd ? bd->actual_duration : rat(1))) {
            subs.push_back(b.make(voice, Slot::voice_items, i));
        }
        auto r = make_replace_items(b.score, voice, subs);
        if (r) {
            b.log.push_back(*r); // raw: may leave dangling ties (then discarded)
        }
        return b.log;
    }
    case 3:
    case 4: { // set a property of a time or content object (or any object)
        const Id target = g.ids.empty() ? Id() : rng.pick(g.ids);
        if (!target.is_valid()) {
            return {AllocateIdsPrimitive{1}};
        }
        std::vector<Property> props;
        for (std::size_t i = 0; i < all_property_count; ++i) {
            const PropertyInfo& info = property_info(static_cast<Property>(i));
            if (!info.on_root && info.owner == s.find(target)->kind()) {
                props.push_back(info.property);
            }
        }
        if (props.empty()) {
            return {AllocateIdsPrimitive{1}};
        }
        const Property p = rng.pick(props);
        PropertyValue v = g.value(property_info(p).type);
        if (p == Property::note_tie_target && rng.chance(70)) {
            v = g.pick_of(ObjectKind::note);
        }
        auto set = make_set(s, target, p, v);
        REQUIRE(set.has_value());
        return {*set};
    }
    case 5: { // planned delete
        if (g.ids.empty()) {
            return {AllocateIdsPrimitive{1}};
        }
        auto plan = plan_delete(s, rng.pick(g.ids));
        return plan ? *plan : std::vector<Primitive>{};
    }
    case 6: { // raw delete
        if (g.ids.empty()) {
            return {AllocateIdsPrimitive{2}};
        }
        return {make_delete(s, rng.pick(g.ids)).value()};
    }
    case 7: { // move within or across owners
        if (g.ids.empty()) {
            return {AllocateIdsPrimitive{1}};
        }
        const Id id = rng.pick(g.ids);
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
    case 8: { // bars: insert or delete
        const Id flow = g.pick_of(ObjectKind::flow);
        if (!flow.is_valid()) {
            return {AllocateIdsPrimitive{1}};
        }
        const auto bars = s.children(flow, Slot::flow_bars);
        if (rng.chance(50) && !big) {
            auto plan = plan_insert_bars(s, flow, rng.below(bars.size() + 1), 1 + rng.below(2),
                                         rng.chance(80) ? rat(1) : g.rational());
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
    case 9: { // a tie between two notes
        const Id a = g.pick_of(ObjectKind::note);
        const Id c = g.pick_of(ObjectKind::note);
        if (!a.is_valid() || !c.is_valid()) {
            return {AllocateIdsPrimitive{1}};
        }
        return {make_set(s, a, Property::note_tie_target, c).value()};
    }
    case 10: { // organisation and time objects
        if (big) {
            return {AllocateIdsPrimitive{1}};
        }
        const Id flow = g.pick_of(ObjectKind::flow);
        const Id bar = g.pick_of(ObjectKind::bar);
        const Id staff = g.pick_of(ObjectKind::staff);
        const Meter m = rng.pick(std::vector<Meter>{meter(4, 4), meter(3, 4), meter(6, 8), meter(2, 2)});
        const Anchor at{bar, rng.chance(70) ? rat(0) : rat(1, 4),
                        static_cast<std::int32_t>(rng.chance(80) ? 0 : -1)};
        switch (rng.below(6)) {
        case 0:
            b.add_player("P");
            break;
        case 1:
            if (flow.is_valid() && bar.is_valid()) {
                b.add_meter(flow, bar, m);
            }
            break;
        case 2:
            if (flow.is_valid() && staff.is_valid()) {
                b.clef(flow, staff, at, Clef{ClefKind::f, 4, 0});
            }
            break;
        case 3: {
            const Id player = g.pick_of(ObjectKind::player);
            if (flow.is_valid() && player.is_valid() &&
                !s.children(player, Slot::player_instruments).empty()) {
                b.change(flow, player, s.children(player, Slot::player_instruments)[0], at);
            }
            break;
        }
        case 4:
            if (flow.is_valid() && staff.is_valid() && bar.is_valid()) {
                b.local_meter(flow, staff, bar, m);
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
    std::uint64_t content = 0; // events and notes in the final documents
};

std::string run(std::uint64_t seed, std::uint64_t cases, std::uint64_t length, Stats& stats) {
    const TimeFixture fx;
    std::string finals;
    std::uint64_t done = 0;
    for (std::uint64_t doc = 0; done < cases; ++doc) {
        Rng rng{seed * 1000003u + doc};
        Score cur = fx.d.score;
        for (std::uint64_t k = 0; k < length && done < cases; ++k, ++done) {
            ++stats.cases;
            const Score start = cur;
            const std::vector<Primitive> seq = random_sequence(rng, cur);
            auto after = apply_all(cur, seq);
            // 1 and 4: the starting value is untouched.
            REQUIRE(cur == start);
            if (!after) {
                continue;
            }
            ++stats.applied;
            // 2: exact undo.
            Score undo = *after;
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
            // 3: keep only valid results (full validator).
            if (validate_all(*after).has_value()) {
                cur = *after;
                ++stats.committed;
            }
        }
        cur.for_each_object([&](const Object& o) {
            stats.content += o.kind() == ObjectKind::event || o.kind() == ObjectKind::note;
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

TEST_CASE("SPEC-001-R-201 SPEC-001-R-200 SPEC-001-R-172 at least 100000 random sequences over "
          "the organisation, time and content primitives keep every invariant, invert exactly "
          "and leave earlier values unchanged",
          "[model][property]") {
    Stats stats;
    run(0x6C0FFEEu, configured_cases(), 25, stats);
    if (std::getenv("JUBELLE_TEST_VERBOSE") != nullptr) {
        std::cout << "property: cases " << stats.cases << ", applied " << stats.applied
                  << ", committed " << stats.committed << ", content objects in final documents "
                  << stats.content << "\n";
    }
    INFO("cases " << stats.cases << ", applied " << stats.applied << ", committed "
                  << stats.committed);
    CHECK(stats.cases >= 100000);
    CHECK(stats.applied > stats.cases / 2);
    CHECK(stats.committed > stats.cases / 10);
    CHECK(stats.committed < stats.applied);
}

TEST_CASE("SPEC-001-R-201 SPEC-002-R-115 the same seed gives the same documents, IDs included",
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
