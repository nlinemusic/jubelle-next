// Property-based tests (SPEC-001-R-201, QuickCheck-style; Claessen and Hughes
// 2000) for the organisation objects: seeded random primitive sequences.
//
// Each case is a short sequence of primitives (one "transaction") generated
// at random against the current document: object creation with ID
// allocation, deletion (with and without the deletion policies), property
// changes with valid and invalid values, moves, and copy/paste. For every
// case:
//  1. the document it started from is unchanged afterwards (persistence);
//  2. if every primitive applied, applying the inverses in reverse order
//     restores the start exactly (SPEC-001-R-172, R-200);
//  3. the result is kept only if the full validator passes (as a
//     transaction would be, SPEC-001-R-170); so every kept document satisfies
//     every checked invariant (R-201 item 1);
//  4. a failed sequence leaves the document unchanged (R-201 item 4);
// and the same seed gives the same final document, IDs included (R-201
// item 5, SPEC-002-R-115).
//
// The number of cases is at least 100 000 (task T-M01-06b acceptance); set
// JUBELLE_PROPERTY_CASES to run more (e.g. 1 000 000 nightly, R-201).
#include "fixture.h"
#include "jubelle/core/hash.h"

#include <catch2/catch_test_macros.hpp>
#include <cstdlib>
#include <string>

using namespace jm_test;

namespace {

// SplitMix64 (Steele, Lea and Flood 2014), as SPEC-002-R-121 recommends.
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
    std::vector<Id> ids; // live objects

    Id any_id() {
        if (ids.empty() || rng.chance(10)) {
            return rng.chance(50) ? Id()
                                  : Id::from_value(static_cast<std::uint64_t>(rng.range(1, 400)));
        }
        return rng.pick(ids);
    }
    std::vector<Id> id_list() {
        std::vector<Id> v;
        const auto n = rng.below(4);
        for (std::size_t i = 0; i < n; ++i) {
            v.push_back(any_id());
        }
        if (rng.chance(80)) {
            std::sort(v.begin(), v.end());
            v.erase(std::unique(v.begin(), v.end()), v.end());
        }
        return v;
    }
    std::string text() {
        static const std::vector<std::string> pool = {
            "", "A", "Trumpet 1", "Tpt.", "Ü\"x\\", "2026-12-15", "noteheadBlack", "S"};
        return rng.pick(pool);
    }
    Rational rational() {
        static const std::vector<std::pair<std::int64_t, std::int64_t>> pool = {
            {0, 1}, {1, 1}, {1, 2}, {-1, 2}, {3, 4}, {4, 5}, {-3, 1}, {7, 3}};
        const auto& [n, d] = rng.pick(pool);
        return rat(n, d);
    }
    SpelledPitch pitch_value() {
        return SpelledPitch::make(static_cast<Letter>(rng.below(7)), rat(rng.range(-2, 2)),
                                  static_cast<std::int32_t>(rng.range(-2, 10)))
            .value();
    }
    template <class E>
    E enumeration(E last) {
        return static_cast<E>(
            rng.range(0, static_cast<std::int64_t>(last) + (rng.chance(3) ? 1 : 0)));
    }

    // One random value of each PropertyValue alternative.
#define V(N, ...) PropertyValue(std::in_place_index<N>, __VA_ARGS__)
    PropertyValue value(std::size_t type) {
        switch (type) {
        case 0:
            return V(0, rng.chance(50));
        case 1:
            return V(1, rng.range(-2, 130));
        case 2:
            return V(2, rng.chance(30) ? std::optional<std::int64_t>()
                                       : std::optional(rng.range(-1, 40)));
        case 3:
            return V(3, text());
        case 4:
            return V(4, rng.chance(30) ? std::optional<std::string>() : std::optional(text()));
        case 5:
            return V(5, rational());
        case 6:
            return V(6, any_id());
        case 7:
            return V(7, id_list());
        case 8:
            return V(8, SpelledInterval::make(rng.range(-14, 14), rat(rng.range(-24, 24))));
        case 9:
            if (rng.chance(30)) {
                return V(9, std::optional<InstrumentRanges>());
            }
            return V(9, std::optional(InstrumentRanges{pitch_value(), pitch_value(), pitch_value(),
                                                       pitch_value()}));
        case 10:
            return V(10,
                     Clef{enumeration(ClefKind::none), static_cast<std::int32_t>(rng.range(0, 6)),
                          static_cast<std::int32_t>(rng.range(-3, 3))});
        case 11: {
            StaffTypeSpec t;
            t.kind = enumeration(StaffKind::slash);
            t.rhythm_display = enumeration(TabRhythmDisplay::full);
            return V(11, t);
        }
        case 12:
            return V(12, Anchor{any_id(), rational(), static_cast<std::int32_t>(rng.range(-2, 1))});
        case 13: {
            StemExportCategory c{enumeration(StemExportCategoryKind::user_defined), ""};
            if (c.kind == StemExportCategoryKind::user_defined || rng.chance(5)) {
                c.user_name = text();
            }
            return V(13, c);
        }
        case 14:
            return V(14, std::vector<std::string>{text(), text()});
        case 15:
            return V(15, std::vector<CustomField>{{text(), text()}});
        case 16: {
            std::vector<TuningString> v;
            const auto n = rng.below(8);
            for (std::size_t i = 0; i < n; ++i) {
                v.push_back({pitch_value(), rng.range(-1, 6)});
            }
            return V(16, v);
        }
        case 17: {
            std::vector<ImportOption> v{{"a", rng.chance(50)}, {"b", rational()}};
            if (rng.chance(20)) {
                std::swap(v[0], v[1]);
            }
            return V(17, v);
        }
        case 18:
            return V(18, enumeration(PlayerKind::percussion_multi));
        case 19:
            return V(19, rng.chance(30) ? std::optional<InstrumentFamily>()
                                        : std::optional(enumeration(InstrumentFamily::other)));
        case 20:
            return V(20, enumeration(InstrumentFamily::other));
        case 21:
            return V(21, enumeration(BracketHint::sub_bracket));
        case 22:
            return V(22, enumeration(KeySignaturePolicy::none));
        case 23:
            return V(23, enumeration(StemDirection::down));
        default:
            return V(24, enumeration(ImportSourceKind::midi_file));
        }
    }
#undef V
};

// One random sequence of primitives against s. Some sequences are built by
// the deletion-policy and paste helpers, which apply them themselves; those
// return the primitives they applied.
std::vector<Primitive> random_sequence(Rng& rng, const Score& s) {
    Gen g{rng, s, {}};
    s.for_each_object([&](const Object& o) { g.ids.push_back(o.id); });
    std::sort(g.ids.begin(), g.ids.end());
    Builder b(s); // to build creations; its score is a scratch copy
    std::vector<Primitive> out;
    auto pick_of = [&](ObjectKind k) {
        std::vector<Id> v;
        for (Id id : g.ids) {
            if (s.find(id)->kind() == k) {
                v.push_back(id);
            }
        }
        return v.empty() ? Id() : rng.pick(v);
    };
    switch (rng.below(10)) {
    case 0: { // a new player (allocate + create)
        b.add_player("P", rng.chance(20) ? PlayerKind::percussion_multi : PlayerKind::individual);
        return b.log;
    }
    case 1: { // a new instrument or staff
        const Id p = pick_of(ObjectKind::player);
        const Id i = pick_of(ObjectKind::instrument);
        if (p.is_valid() && rng.chance(50)) {
            b.add_instrument(p, "I");
        } else if (i.is_valid()) {
            StaffData d;
            d.line_count = rng.range(0, 6);
            b.add_staff(i, d);
        } else {
            b.add_kit();
        }
        return b.log;
    }
    case 2: { // a flow, a change, a group, a tuning or a kit
        const Id f = pick_of(ObjectKind::flow);
        const Id p = pick_of(ObjectKind::player);
        switch (rng.below(5)) {
        case 0:
            b.add_flow(p.is_valid() ? std::vector<Id>{p} : std::vector<Id>{});
            break;
        case 1:
            if (f.is_valid() && p.is_valid() && !s.children(p, Slot::player_instruments).empty()) {
                b.add_change(f, p, s.children(p, Slot::player_instruments)[0]);
            } else {
                b.add_tuning();
            }
            break;
        case 2:
            b.add_group(p.is_valid() ? std::vector<Id>{p} : std::vector<Id>{});
            break;
        case 3:
            b.add_tuning();
            break;
        default:
            b.add_kit();
            break;
        }
        return b.log;
    }
    case 3: { // delete with policies
        if (g.ids.empty()) {
            return {AllocateIdsPrimitive{1}};
        }
        auto plan = plan_delete(s, rng.pick(g.ids));
        if (plan) {
            return *plan;
        }
        return {}; // forbidden: nothing to apply
    }
    case 4: { // raw delete (may break invariants: then the case is discarded)
        if (g.ids.empty()) {
            return {AllocateIdsPrimitive{2}};
        }
        auto d = make_delete(s, rng.pick(g.ids));
        REQUIRE(d.has_value());
        out.push_back(*d);
        return out;
    }
    case 5:
    case 6: { // set a property (valid or not)
        const Id target = g.ids.empty() || rng.chance(15) ? Id() : rng.pick(g.ids);
        std::vector<Property> props;
        for (std::size_t i = 0; i < property_count; ++i) {
            const PropertyInfo& info = property_info(static_cast<Property>(i));
            if (target.is_valid() ? (!info.on_root && info.owner == s.find(target)->kind())
                                  : info.on_root) {
                props.push_back(info.property);
            }
        }
        if (props.empty()) {
            return {AllocateIdsPrimitive{1}};
        }
        const Property p = rng.pick(props);
        auto set = make_set(s, target, p, g.value(property_info(p).type));
        REQUIRE(set.has_value());
        if (rng.chance(5)) {
            set->old_value = g.value(property_info(p).type); // usually stale
        }
        out.push_back(*set);
        return out;
    }
    case 7: { // move
        if (g.ids.empty()) {
            return {AllocateIdsPrimitive{1}};
        }
        const Id id = rng.pick(g.ids);
        const Object* o = s.find(id);
        Id parent = o->parent;
        Slot slot = o->slot;
        if (!slot_is_root(o->slot) && rng.chance(50)) {
            const Id other = pick_of(slot_owner_kind(o->slot));
            if (other.is_valid()) {
                parent = other;
            }
        }
        if (o->kind() == ObjectKind::player_group && rng.chance(30)) {
            const Id other = pick_of(ObjectKind::player_group);
            parent = other;
            slot = other.is_valid() ? Slot::group_subgroups : Slot::score_player_groups;
        }
        const std::size_t size = s.children(parent, slot).size();
        auto m = make_move(s, id, parent, slot, rng.below(size + 2));
        REQUIRE(m.has_value());
        out.push_back(*m);
        return out;
    }
    case 8: { // copy and paste a player, flow or kit
        const ObjectKind kinds[] = {ObjectKind::player, ObjectKind::flow, ObjectKind::drum_kit};
        const ObjectKind k = kinds[rng.below(3)];
        const Id root = pick_of(k);
        if (!root.is_valid()) {
            return {AllocateIdsPrimitive{1}};
        }
        const Id roots[] = {root};
        auto frag = copy_fragment(s, roots);
        REQUIRE(frag.has_value());
        const Slot slot = k == ObjectKind::player ? Slot::score_players
                          : k == ObjectKind::flow ? Slot::score_flows
                                                  : Slot::score_drum_kits;
        auto pasted =
            paste_fragment(s, *frag, PasteTarget{Id(), slot, s.children(Id(), slot).size()}, {});
        REQUIRE(pasted.has_value());
        return pasted->primitives;
    }
    default:
        return {AllocateIdsPrimitive{static_cast<std::uint64_t>(rng.range(0, 3))}};
    }
}

struct Stats {
    std::uint64_t cases = 0;
    std::uint64_t applied = 0;
    std::uint64_t committed = 0;
};

// Runs `cases` random sequences in documents of `length` sequences each.
// Returns the canonical dumps of the final documents, joined.
std::string run(std::uint64_t seed, std::uint64_t cases, std::uint64_t length, Stats& stats) {
    const Fixture fx;
    std::string finals;
    std::uint64_t done = 0;
    for (std::uint64_t doc = 0; done < cases; ++doc) {
        Rng rng{seed * 1000003u + doc};
        Score cur = rng.chance(70) ? fx.b.score : Score::create(doc_id(3)).value();
        for (std::uint64_t k = 0; k < length && done < cases; ++k, ++done) {
            ++stats.cases;
            const std::string before = dump(cur);
            const std::vector<Primitive> seq = random_sequence(rng, cur);
            auto after = apply_all(cur, seq);
            // 1 and 4: the starting value is untouched, whatever happened.
            REQUIRE(dump(cur) == before);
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
            // 3: keep only valid results.
            if (validate(*after).has_value()) {
                cur = *after;
                ++stats.committed;
            }
        }
        // Every kept document satisfies the invariants.
        auto v = find_violations(cur);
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

TEST_CASE("SPEC-001-R-201 SPEC-001-R-200 SPEC-001-R-172 at least 100000 random primitive "
          "sequences keep every invariant, invert exactly and leave earlier values unchanged",
          "[model][property]") {
    Stats stats;
    run(0x5EEDu, configured_cases(), 20, stats);
    INFO("cases " << stats.cases << ", applied " << stats.applied << ", committed "
                  << stats.committed);
    CHECK(stats.cases >= 100000);
    // The generator must exercise both outcomes.
    CHECK(stats.applied > stats.cases / 2);
    CHECK(stats.committed > stats.cases / 5);
    CHECK(stats.committed < stats.applied);
}

TEST_CASE("SPEC-001-R-201 SPEC-002-R-115 the same seed gives the same documents, IDs included",
          "[model][property]") {
    Stats a;
    Stats b;
    const std::string first = run(77, 3000, 30, a);
    const std::string second = run(77, 3000, 30, b);
    CHECK(first == second);
    CHECK(a.committed == b.committed);
    Stats c;
    CHECK(run(78, 3000, 30, c) != first);
}
