// Model performance work, gated tests (T-M01-12):
// - SPEC-001-R-183, R-194: a single-note edit shares every unchanged object
//   with the revision before, and the superseded revision holds at most
//   64 KB exclusively; snapshot acquire allocates nothing;
// - SPEC-001-R-209, R-168: ReplaceItems writes only the objects whose value
//   changes, with the same result as rewriting every object, and its exact
//   inverse shares the unchanged objects too;
// - SPEC-001-R-180: transactions that create timeline cells are decided by
//   the scoped checks, with the full validator's verdict, valid and broken
//   (a seeded property over cell creations mixed with every primitive kind).
#include "perf_support.h"

#include <catch2/catch_test_macros.hpp>

#include <cstdio>
#include <cstdlib>
#include <map>
#include <optional>
#include <set>

using namespace jm_perf;

namespace {

bool has(const std::vector<Violation>& v, std::string_view inv) {
    for (const Violation& x : v) {
        if (x.invariant.view() == inv) {
            return true;
        }
    }
    return false;
}

const RichFixture& rich_fixture() {
    static const RichFixture fx;
    return fx;
}

// Every object of `a` that `b` has under the same ID is the same stored
// object (one node), except those in `changed`.
bool shares_all_but(const Score& a, const Score& b, const std::set<Id>& changed) {
    bool ok = true;
    a.for_each_object([&](const ObjectRef& o) {
        ObjectRef other = b.find(o.id);
        if (other == nullptr) {
            return;
        }
        const bool same = other.same_storage(o);
        if (changed.count(o.id) != 0 ? same : !same) {
            ok = false;
        }
    });
    return ok;
}

Id voice_of(const Score& s, Id flow, Id staff, Id bar, std::int64_t number = 1) {
    for (Id tl : s.children(flow, Slot::flow_staff_timelines)) {
        if (s.find(tl)->get<StaffTimelineData>().staff != staff) {
            continue;
        }
        for (Id c : s.children(tl, Slot::timeline_cells)) {
            if (s.find(c)->get<CellData>().bar != bar) {
                continue;
            }
            for (Id v : s.children(c, Slot::cell_voices)) {
                if (s.find(v)->get<VoiceData>().number == number) {
                    return v;
                }
            }
        }
    }
    return Id();
}

std::vector<Subtree> item_subtrees(const Score& s, Id voice) {
    std::vector<Subtree> out;
    for (Id item : s.children(voice, Slot::voice_items)) {
        out.push_back(subtree_of(s, item).value());
    }
    return out;
}

// --- Cell creation ---------------------------------------------------------------------

// The timeline of a staff in a flow, or none.
Id timeline_of(const Score& s, Id flow, Id staff) {
    for (Id tl : s.children(flow, Slot::flow_staff_timelines)) {
        if (s.find(tl)->get<StaffTimelineData>().staff == staff) {
            return tl;
        }
    }
    return Id();
}

bool has_cell(const Score& s, Id tl, Id bar) {
    for (Id c : s.children(tl, Slot::timeline_cells)) {
        if (s.find(c)->get<CellData>().bar == bar) {
            return true;
        }
    }
    return false;
}

// A Create of a new cell (one voice holding `values`, chords and rests) for
// `bar` at position `at` of the timeline's cell list, with its ID allocation.
std::vector<Primitive> create_cell(const Score& s, Id tl, Id bar, std::size_t at, const std::vector<NoteValue>& values,
                                   std::int64_t voice_number, IncRng* rng) {
    std::size_t count = 2;
    for (std::size_t i = 0; i < values.size(); ++i) {
        count += 2; // an event and (for chords) a note
    }
    const std::uint64_t first = s.allocator().next_value();
    std::uint64_t next = first;
    auto fresh = [&]() { return Id::from_value(next++); };
    const Id cell = fresh(), voice = fresh();
    Subtree tree;
    tree.push_back(Object{cell, tl, Slot::timeline_cells, CellData{bar, {voice}}});
    VoiceData vd;
    vd.number = voice_number;
    tree.push_back(Object{voice, cell, Slot::cell_voices, vd});
    std::vector<Id> items;
    for (std::size_t i = 0; i < values.size(); ++i) {
        const Id ev = fresh();
        EventData ed;
        const bool chord = rng == nullptr || rng->chance(75);
        ed.variant = chord ? EventVariant::chord : EventVariant::rest;
        ed.value = values[i];
        if (chord) {
            const Id n = fresh();
            ed.notes = {n};
            NoteData nd;
            nd.pitch = pitch(static_cast<Letter>(rng == nullptr ? i % 7 : rng->below(7)), 0, 4);
            tree.push_back(Object{ev, voice, Slot::voice_items, ed});
            tree.push_back(Object{n, ev, Slot::event_notes, nd});
        } else {
            tree.push_back(Object{ev, voice, Slot::voice_items, ed});
        }
        items.push_back(ev);
    }
    std::get<VoiceData>(tree[1].data).items = items;
    // The subtree in pre-order: cell, voice, then each event followed by its
    // note, as built.
    return {AllocateIdsPrimitive{count}, CreatePrimitive{tl, Slot::timeline_cells, at, std::move(tree)}};
}

std::optional<Score> apply_tx(const Score& s, const std::vector<Primitive>& tx) {
    auto r = apply_all(s, tx);
    if (!r) {
        return std::nullopt;
    }
    return std::move(r).value();
}

std::uint64_t cell_sequences() {
    if (const char* env = std::getenv("JUBELLE_PROPERTY_CASES")) {
        const auto n = std::strtoull(env, nullptr, 10);
        if (n > 0) {
            return n / 4 > 0 ? n / 4 : 1;
        }
    }
#if JM_PERF_SANITIZED || JUBELLE_SINGLE_THREAD
    return 2500;
#else
    return 25000;
#endif
}

} // namespace

TEST_CASE("SPEC-001-R-183 SPEC-001-R-194 a single-note edit shares every unchanged object; the superseded "
          "revision holds at most 64 KB") {
    Generated g = orch_like(10, 9, 40);
    const Score before = g.score;
    const Id voice = g.voices[4][20];
    const Id ev = before.children(voice, Slot::voice_items)[5];
    const Id note = before.children(ev, Slot::event_notes)[0];
    const Score after =
        apply_primitive(before, make_set(before, note, Property::note_pitch, pitch(Letter::F, 1, 4)).value()).value();
    CHECK(shares_all_but(before, after, {note}));
    CHECK(!after.find(note).same_storage(before.find(note)));
    CHECK(before.find(note)->get<NoteData>().pitch != after.find(note)->get<NoteData>().pitch);
    if (!heap_counting_active()) {
        SKIP("heap counting is not active in this build (sanitizer allocator)");
    }
    // `before` and `after` share the old revision's nodes: measure on an
    // unshared copy of the old revision (rebuilt from its parts), the only
    // holder of its nodes once the edit is applied.
    auto parts = before.to_parts();
    REQUIRE(parts.has_value());
    std::optional<Score> unshared(Score::from_parts(*parts).value());
    const Score edited =
        apply_primitive(*unshared, make_set(*unshared, note, Property::note_pitch, pitch(Letter::F, 1, 4)).value())
            .value();
    const std::int64_t both = heap_counts().live_bytes;
    unshared.reset();
    const std::int64_t one = heap_counts().live_bytes;
    INFO("superseded revision: " << (both - one) << " bytes");
    CHECK(both - one <= 64 * 1024);
    CHECK(both - one > 0);
}

TEST_CASE("SPEC-001-R-194 acquiring a snapshot allocates nothing") {
    if (!heap_counting_active()) {
        SKIP("heap counting is not active in this build (sanitizer allocator)");
    }
    const RichFixture& fx = rich_fixture();
    PerfServices services;
    auto doc = ModelDocument::create(fx.d.score, services);
    REQUIRE(doc.has_value());
    // The first acquire of a new document, many acquires with others held,
    // copies of a snapshot, and acquires after publications.
    std::int64_t allocations = 0;
    {
        const std::int64_t a0 = heap_counts().allocations;
        Snapshot first = (*doc)->acquire({3, 0});
        allocations += heap_counts().allocations - a0;
        REQUIRE(static_cast<bool>(first));
    }
    {
        Snapshot held = (*doc)->acquire({4, 0});
        const std::int64_t a0 = heap_counts().allocations;
        for (std::size_t i = 0; i < 5000; ++i) {
            Snapshot s = (*doc)->acquire({5, 0});
            Snapshot copy = s;
            if (!copy || copy->number != held->number) {
                FAIL("wrong snapshot");
            }
        }
        allocations += heap_counts().allocations - a0;
    }
    const Score s = fx.d.score;
    const Id lower0 = voice_of(s, fx.flow, fx.lower, fx.bar(0));
    const Id note = fx.d.notes(s.children(lower0, Slot::voice_items)[1]).front();
    for (int k = 0; k < 4; ++k) {
        const Snapshot cur = (*doc)->acquire({0, 0});
        const SpelledPitch p = k % 2 == 0 ? pitch(Letter::A, 0, 3) : pitch(Letter::B, 0, 3);
        auto change = (*doc)->submit(
            {cur->number, false, false, 0, "pitch", {make_set(cur->score, note, Property::note_pitch, p).value()}});
        REQUIRE(change.has_value());
        const std::int64_t a0 = heap_counts().allocations;
        for (std::size_t i = 0; i < 1000; ++i) {
            Snapshot snap = (*doc)->acquire({static_cast<std::size_t>(6 + k), 0});
            if (!snap) {
                FAIL("no snapshot");
            }
        }
        allocations += heap_counts().allocations - a0;
    }
    CHECK(allocations == 0);
    (*doc)->collect();
    (*doc)->close();
}

TEST_CASE("SPEC-001-R-209 SPEC-001-R-168 ReplaceItems writes only the objects that change, with the same result") {
    const RichFixture& fx = rich_fixture();
    const Score s = fx.d.score;
    // Piano lower staff, bar 2: four quarters; the second becomes an eighth
    // followed by a new eighth.
    const Id voice = voice_of(s, fx.flow, fx.lower, fx.bar(2));
    REQUIRE(voice.is_valid());
    std::vector<Subtree> items = item_subtrees(s, voice);
    REQUIRE(items.size() == 4);
    std::get<EventData>(items[1].front().data).value = nv(eighth);
    const Id fresh_event = Id::from_value(s.allocator().next_value());
    Score base = apply_primitive(s, AllocateIdsPrimitive{1}).value();
    EventData rest_data;
    rest_data.variant = EventVariant::rest;
    rest_data.value = nv(eighth);
    items.insert(items.begin() + 2, Subtree{Object{fresh_event, voice, Slot::voice_items, rest_data}});
    const auto replace = make_replace_items(base, voice, items);
    REQUIRE(replace.has_value());
    const Score after = apply_primitive(base, *replace).value();
    // Only the voice (new item list) and the shortened event are new nodes.
    const Id changed_event = items[1].front().id;
    CHECK(shares_all_but(base, after, {voice, changed_event}));
    REQUIRE(after.find(fresh_event) != nullptr);
    // The same document as the one rebuilt from parts with those values
    // (every object written), and valid (the reverse index included,
    // INV-004).
    auto parts = base.to_parts().value();
    for (Object& o : parts.objects) {
        if (o.id == changed_event) {
            o = items[1].front();
        } else if (o.id == voice) {
            auto& list = std::get<VoiceData>(o.data).items;
            list.insert(list.begin() + 2, fresh_event);
        }
    }
    parts.objects.push_back(items[2].front());
    const Score expected = Score::from_parts(parts).value();
    CHECK(canonical_dump(after).value() == canonical_dump(expected).value());
    CHECK(canonically_equal(after, expected, CompareAllocator::yes, CompareSaveStamps::yes));
    auto violations = find_document_violations(after);
    REQUIRE(violations.has_value());
    CHECK(violations->empty());
    // The exact inverse restores the document and again writes only the two
    // changed objects (the new event is deleted).
    const auto inv = inverse(*replace).value();
    REQUIRE(inv.has_value());
    const Score undone = apply_primitive(after, *inv).value();
    CHECK(canonically_equal(undone, base, CompareAllocator::yes, CompareSaveStamps::yes));
    CHECK(canonical_dump(undone).value() == canonical_dump(base).value());
    CHECK(undone.find(fresh_event) == nullptr);
    CHECK(shares_all_but(after, undone, {voice, changed_event}));
    // An unchanged rewrite writes nothing.
    const auto same = make_replace_items(base, voice, item_subtrees(base, voice)).value();
    const Score unchanged = apply_primitive(base, same).value();
    CHECK(shares_all_but(base, unchanged, {}));
    CHECK(canonically_equal(unchanged, base, CompareAllocator::yes, CompareSaveStamps::yes));
    // Stale old items are still refused.
    ReplaceItemsPrimitive stale = *replace;
    std::get<EventData>(stale.old_items[0].front().data).value = nv(half);
    auto refused = apply_primitive(base, stale);
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().code() == jubelle::core::ErrorCode::model_precondition);
    ReplaceItemsPrimitive shorter = *replace;
    shorter.old_items[0].pop_back();
    CHECK_FALSE(apply_primitive(base, shorter).has_value());
}

TEST_CASE("SPEC-001-R-180 cell-creating edits are decided by the scoped checks with the full validator's verdict") {
    const RichFixture& fx = rich_fixture();
    const Score s = fx.d.score;
    // The flute staff has no cell in bar 2 (the flute is the player's
    // active instrument there).
    const Id tl = timeline_of(s, fx.flow, fx.flute_staff);
    REQUIRE(tl.is_valid());
    REQUIRE_FALSE(has_cell(s, tl, fx.bar(2)));
    const std::size_t n = s.children(tl, Slot::timeline_cells).size();
    const std::vector<NoteValue> four{nv(quarter), nv(quarter), nv(quarter), nv(quarter)};
    auto verdict = [&](const std::vector<Primitive>& tx) {
        const Score after = apply_tx(s, tx).value();
        auto inc = find_incremental_violations(s, after, tx);
        REQUIRE(inc.has_value());
        auto full = find_document_violations(after);
        REQUIRE(full.has_value());
        INFO(violation_text(*full));
        CHECK(same_violations(inc->violations, *full));
        return std::make_pair(inc->route, *full);
    };
    SECTION("a valid cell, appended or inserted") {
        for (std::size_t at : {n, std::size_t{0}}) {
            auto [route, full] = verdict(create_cell(s, tl, fx.bar(2), at, four, 1, nullptr));
            CHECK(full.empty());
            CHECK(route == IncrementalRoute::scoped);
        }
    }
    SECTION("broken: a second cell for a bar") {
        auto [route, full] = verdict(create_cell(s, tl, fx.bar(3), n, four, 1, nullptr));
        CHECK(has(full, "SPEC-001-R-045"));
        CHECK(route == IncrementalRoute::full);
    }
    SECTION("broken: a cell of a bar of another flow") {
        auto [route, full] = verdict(create_cell(s, tl, fx.d.bar(fx.flow_b, 0), n, four, 1, nullptr));
        CHECK(!full.empty());
        CHECK(route == IncrementalRoute::full);
    }
    SECTION("broken: durations that do not fill the bar") {
        auto [route, full] = verdict(create_cell(s, tl, fx.bar(2), n, {nv(quarter), nv(half)}, 1, nullptr));
        CHECK(has(full, "SPEC-001-INV-014"));
        CHECK(route == IncrementalRoute::full);
    }
    SECTION("through the document: the cache follows the new cell") {
        PerfServices services;
        auto doc = ModelDocument::create(s, services);
        REQUIRE(doc.has_value());
        auto c1 = (*doc)->submit({0, false, false, 0, "cell", create_cell(s, tl, fx.bar(2), n, four, 1, nullptr)});
        REQUIRE(c1.has_value());
        // A second cell for the same bar is refused afterwards (R-045).
        const Score cur = (*doc)->acquire({0, 0})->score;
        auto c2 = (*doc)->submit({1, false, false, 0, "cell",
                                  create_cell(cur, tl, fx.bar(2), n + 1, four, 1, nullptr)});
        REQUIRE_FALSE(c2.has_value());
        CHECK(invariant_of(c2.error()) == "SPEC-001-R-045");
        // Undo removes the cell; creating it again then succeeds.
        REQUIRE((*doc)->undo(**c1).has_value());
        const Score back = (*doc)->acquire({0, 0})->score;
        auto c3 = (*doc)->submit({2, false, false, 0, "cell", create_cell(back, tl, fx.bar(2), 0, four, 1, nullptr)});
        CHECK(c3.has_value());
        (*doc)->close();
    }
}

TEST_CASE("SPEC-001-R-180 SPEC-002-R-94 seeded cell creations mixed with every primitive kind: the incremental "
          "validator equals the full validator after every step, broken documents included") {
    const RichFixture& fx = rich_fixture();
    // The rich document with some cells removed (with their on-delete
    // policies), so that there are empty staff-bars to fill: one bar of the
    // flute, the piano's staves and the second flow's piano.
    Score base = fx.d.score;
    auto drop_cell = [&](Id flow, Id staff, Id bar) {
        const Id tl = timeline_of(base, flow, staff);
        for (Id c : base.children(tl, Slot::timeline_cells)) {
            if (base.find(c)->get<CellData>().bar == bar) {
                base = apply_all(base, plan_delete(base, c).value()).value();
                return;
            }
        }
    };
    drop_cell(fx.flow, fx.flute_staff, fx.bar(1));
    drop_cell(fx.flow, fx.upper, fx.bar(0));
    drop_cell(fx.flow, fx.lower, fx.bar(0));
    drop_cell(fx.flow, fx.lower, fx.bar(2));
    drop_cell(fx.flow_b, fx.upper, fx.d.bar(fx.flow_b, 1));
    {
        auto v = find_document_violations(base);
        REQUIRE(v.has_value());
        INFO(violation_text(*v));
        REQUIRE(v->empty());
    }
    const std::uint64_t sequences = cell_sequences();
    std::uint64_t transactions = 0, creations = 0, scoped_creations = 0, broken = 0;
    Score cur = base;
    IncrementalCache cache;
    for (std::uint64_t seq = 0; seq < sequences; ++seq) {
        IncRng rng{0xCE110000u + seq};
        if (seq % 4 == 0) {
            cur = base; // reopen the empty staff-bars
            cache.clear();
        }
        const std::size_t length = 1 + rng.below(4);
        for (std::size_t k = 0; k < length; ++k) {
            std::vector<Primitive> tx;
            std::optional<Score> after;
            bool creation = false;
            if (rng.chance(60)) {
                // A cell creation in a random timeline and bar.
                const Id flow = rng.chance(80) ? fx.flow : fx.flow_b;
                const auto timelines = cur.children(flow, Slot::flow_staff_timelines);
                const auto bars = cur.children(rng.chance(97) ? flow : fx.flow_b, Slot::flow_bars);
                if (timelines.empty() || bars.empty()) {
                    continue; // the generator's edits removed them
                }
                // Mostly an empty staff-bar (a few tries), sometimes a
                // second cell for a bar.
                Id tl, bar;
                for (int attempt = 0; attempt < 6; ++attempt) {
                    tl = timelines[rng.below(timelines.size())];
                    bar = bars[rng.below(bars.size())];
                    // The piccolo is not active before bar 3 (INV-006) and the
                    // percussion staff takes unpitched notes only: mostly
                    // the other staves.
                    const Id staff = cur.find(tl)->get<StaffTimelineData>().staff;
                    if ((staff == fx.piccolo_staff || staff == fx.perc_staff) && rng.chance(90)) {
                        continue;
                    }
                    if (!has_cell(cur, tl, bar) || rng.chance(10)) {
                        break;
                    }
                }
                if (has_cell(cur, tl, bar) && !rng.chance(15)) {
                    continue; // no empty staff-bar found: mostly none created
                }
                const bool three = flow == fx.flow_b;
                std::vector<NoteValue> values = three ? std::vector<NoteValue>{nv(quarter), nv(quarter), nv(quarter)}
                                                      : std::vector<NoteValue>{nv(half), nv(quarter), nv(eighth), nv(eighth)};
                if (rng.chance(10)) {
                    values.pop_back(); // does not fill the bar
                }
                const std::int64_t number = rng.chance(94) ? 1 : (rng.chance(50) ? 2 : 9);
                const std::size_t at = rng.below(cur.children(tl, Slot::timeline_cells).size() + 1);
                tx = create_cell(cur, tl, bar, at, values, number, &rng);
                // Sometimes more in the same transaction: a further edit.
                if (rng.chance(30)) {
                    if (auto mid = apply_tx(cur, tx)) {
                        TransactionGenerator g(rng, *mid);
                        const auto more = g.transaction();
                        tx.insert(tx.end(), more.begin(), more.end());
                    }
                }
                after = apply_tx(cur, tx);
                creation = true;
            } else {
                TransactionGenerator g(rng, cur);
                tx = g.transaction();
                after = g.working;
            }
            if (tx.empty() || !after) {
                continue;
            }
            ++transactions;
            auto inc = find_incremental_violations(cur, *after, tx, k % 8 == 7 ? nullptr : &cache);
            REQUIRE(inc.has_value());
            auto full = find_document_violations(*after);
            REQUIRE(full.has_value());
            if (!same_violations(inc->violations, *full)) {
                INFO("sequence " << seq << " step " << k);
                INFO("incremental: " << violation_text(inc->violations));
                INFO("full: " << violation_text(*full));
                REQUIRE(same_violations(inc->violations, *full));
            }
            if (creation) {
                ++creations;
                scoped_creations += inc->route == IncrementalRoute::scoped ? 1 : 0;
            }
            if (full->empty()) {
                cur = *after;
                if (inc->route != IncrementalRoute::scoped) {
                    cache.clear();
                }
            } else {
                ++broken;
            }
        }
    }
    std::printf("[T-M01-12] cell-creation equivalence: %llu sequences, %llu transactions, %llu creating a cell "
                "(%llu decided by the scoped checks), %llu broken\n",
                static_cast<unsigned long long>(sequences), static_cast<unsigned long long>(transactions),
                static_cast<unsigned long long>(creations), static_cast<unsigned long long>(scoped_creations),
                static_cast<unsigned long long>(broken));
    // Both valid and broken creations occur often.
    CHECK(creations * 4 > transactions);
    CHECK(scoped_creations * 5 > creations);
    CHECK(broken * 10 > transactions);
}

// Standard-library modes that add data to the containers, so that object
// sizes are not the Release ones (T-M01-14).
#if defined(_ITERATOR_DEBUG_LEVEL) && _ITERATOR_DEBUG_LEVEL != 0
#define JM_STD_DEBUG_CONTAINERS "MSVC iterator debugging (_ITERATOR_DEBUG_LEVEL != 0) enlarges the standard containers; the size budget is a Release measurement"
#elif defined(_GLIBCXX_DEBUG)
#define JM_STD_DEBUG_CONTAINERS "libstdc++ debug mode (_GLIBCXX_DEBUG) enlarges the standard containers; the size budget is a Release measurement"
#elif defined(_LIBCPP_ABI_BOUNDED_ITERATORS) || defined(_LIBCPP_ABI_BOUNDED_ITERATORS_IN_STRING) || \
    defined(_LIBCPP_ABI_BOUNDED_ITERATORS_IN_VECTOR) || defined(_LIBCPP_ABI_BOUNDED_UNIQUE_PTR)
#define JM_STD_DEBUG_CONTAINERS "libc++ bounded-iterator ABI enlarges the standard containers; the size budget is a Release measurement"
#endif

// T-M01-13 (SPEC-001-R-190, SPEC-900 PB-113): per-kind storage. Each object
// is stored at the size of its own kind's data, read through ObjectRef as
// it was written; values held out of line keep value semantics.
TEST_CASE("SPEC-001-R-190 SPEC-900-PB-113 objects are stored at the size of their own kind and read back unchanged") {
    using jubelle::model::detail::StoredObject;
    // The common content kinds take far less than the largest kind.
    CHECK(StoredObject::node_bytes(ObjectData(NoteData{})) == 24 + sizeof(NoteData));
    CHECK(StoredObject::node_bytes(ObjectData(EventData{})) == 24 + sizeof(EventData));
    CHECK(StoredObject::node_bytes(ObjectData(AttachmentData{})) == 24 + sizeof(AttachmentData));
    CHECK(StoredObject::node_bytes(ObjectData(LayoutData{})) == 24 + sizeof(LayoutData));
    CHECK(StoredObject::node_bytes(ObjectData(NoteData{})) < sizeof(Object) / 4);

    // Every object of a generated document reads back equal to its parts.
    Generated g = orch_like(4, 3, 6);
    auto parts = g.score.to_parts();
    REQUIRE(parts.has_value());
    std::size_t checked = 0;
    for (const Object& o : parts->objects) {
        const ObjectRef r = g.score.find(o.id);
        REQUIRE(r);
        CHECK(r.kind() == o.kind());
        CHECK(r == ObjectRef(o));
        CHECK(r.to_object() == o);
        ++checked;
    }
    CHECK(checked == g.score.object_count());
    CHECK(g.score.find(Id::from_value(999999999)) == nullptr);

    // Out-of-line values: a copy is independent of the original.
    AttachmentData a;
    a.content = Dynamic{DynamicKind::ff, "", {}, {}, {}};
    AttachmentData b = a;
    alt_get<Dynamic>(b.content).kind = DynamicKind::pp;
    CHECK(alt_get<Dynamic>(a.content).kind == DynamicKind::ff);
    CHECK(alt_get<Dynamic>(b.content).kind == DynamicKind::pp);
    CHECK_FALSE(a == b);
    NoteData n;
    n.notehead = std::string("noteheadXBlack");
    NoteData m = n;
    CHECK(m == n);
    m.notehead.reset();
    CHECK(n.notehead == std::optional<std::string>("noteheadXBlack"));
    CHECK_FALSE(m.notehead.has_value());

    // The size budget is a Release measurement (SPEC-900 PB-113): checked
    // only when the standard library adds no debug data to its containers
    // (T-M01-14, OD-919); otherwise the case is reported skipped, after
    // every check above has run.
#if defined(JM_STD_DEBUG_CONTAINERS)
    SKIP(JM_STD_DEBUG_CONTAINERS);
#else
    CHECK(sizeof(NoteData) <= 160);
    CHECK(sizeof(EventData) <= 176);
    CHECK(sizeof(AttachmentData) <= 160);
#endif
}
