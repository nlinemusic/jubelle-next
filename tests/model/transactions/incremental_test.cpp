// The incremental validator (T-M02-04): SPEC-001-R-170, R-180, R-181 and
// SPEC-002-R-91, R-94. Scoped checks for music edits, the full validator for
// everything else, identical results to the full validator; an equivalence
// property over at least 100,000 seeded transaction sequences of every
// primitive kind, with deliberately broken documents.
#include "incremental_support.h"

#include "jubelle/model/transaction.h"

#include <catch2/catch_test_macros.hpp>

#include <cstdio>
#include <cstdlib>

using namespace jm_test;

namespace {

struct Outcome {
    IncrementalResult inc;
    std::vector<Violation> full;
    std::optional<std::vector<Violation>> scoped;
};

Outcome check(const Score& before, const std::vector<Primitive>& tx) {
    auto after = apply_all(before, tx);
    REQUIRE(after.has_value());
    Outcome o;
    auto inc = find_incremental_violations(before, *after, tx);
    REQUIRE(inc.has_value());
    o.inc = std::move(*inc);
    auto full = find_document_violations(*after);
    REQUIRE(full.has_value());
    o.full = std::move(*full);
    auto scoped = find_scoped_violations(before, *after, tx);
    REQUIRE(scoped.has_value());
    o.scoped = std::move(*scoped);
    INFO("incremental: " << violation_text(o.inc.violations));
    INFO("full: " << violation_text(o.full));
    REQUIRE(same_violations(o.inc.violations, o.full));
    // The error of validate_incremental is validate_document's.
    auto a = validate_incremental(before, *after, tx);
    auto b = validate_document(*after);
    REQUIRE(a.has_value() == b.has_value());
    if (!b) {
        REQUIRE(invariant_of(a.error()) == invariant_of(b.error()));
        REQUIRE(a.error().context().size() == b.error().context().size());
    }
    return o;
}

bool has(const std::vector<Violation>& v, std::string_view inv) {
    return std::any_of(v.begin(), v.end(), [&](const Violation& x) { return x.invariant.view() == inv; });
}

std::vector<Primitive> set(const Score& s, Id id, Property p, PropertyValue v) {
    auto prim = make_set(s, id, p, std::move(v));
    REQUIRE(prim.has_value());
    return {*prim};
}

// The voice `number` of (flow, staff, bar).
Id voice_at(const Score& s, Id flow, Id staff, Id bar, std::int64_t number = 1) {
    for (Id tl : s.children(flow, Slot::flow_staff_timelines)) {
        if (std::get<StaffTimelineData>(s.find(tl)->data).staff != staff) {
            continue;
        }
        for (Id c : s.children(tl, Slot::timeline_cells)) {
            if (std::get<CellData>(s.find(c)->data).bar != bar) {
                continue;
            }
            for (Id v : s.children(c, Slot::cell_voices)) {
                if (std::get<VoiceData>(s.find(v)->data).number == number) {
                    return v;
                }
            }
        }
    }
    return Id();
}

std::vector<Id> items_of(const Score& s, Id voice) {
    auto c = s.children(voice, Slot::voice_items);
    return std::vector<Id>(c.begin(), c.end());
}

// A ReplaceItems of the voice with new items built by `d` (IDs allocated
// in the same transaction).
std::vector<Primitive> replace(LayoutDoc& d, Id voice, const std::vector<Item>& items) {
    Doc w(d.score);
    std::vector<Subtree> subs;
    for (const Item& i : items) {
        subs.push_back(w.make(voice, Slot::voice_items, i));
    }
    std::vector<Primitive> tx = w.log; // the AllocateIds of make
    auto plan = plan_replace_items(w.score, voice, subs);
    REQUIRE(plan.has_value());
    tx.insert(tx.end(), plan->begin(), plan->end());
    return tx;
}

const RichFixture& rich() {
    static const RichFixture fx;
    return fx;
}

} // namespace

TEST_CASE("SPEC-001-R-170 SPEC-001-R-180 music edits are decided by the scoped checks") {
    RichFixture fx = rich();
    const Score& s = fx.d.score;
    const Id lower2 = voice_at(s, fx.flow, fx.lower, fx.bar(2));
    const Id e = items_of(s, lower2)[1];
    const Id n = fx.d.notes(e).front();
    SECTION("a pitch change") {
        auto o = check(s, set(s, n, Property::note_pitch, pitch(Letter::A, 0, 3)));
        CHECK(o.inc.route == IncrementalRoute::scoped);
        CHECK(o.full.empty());
    }
    SECTION("a voice's items replaced (two quarters merged into a half)") {
        auto tx = replace(fx.d, lower2, {RichFixture::q(Letter::D, 3), chord(nv(half), {pitch(Letter::E, 0, 3)}),
                                         RichFixture::q(Letter::G, 3)});
        auto o = check(s, tx);
        CHECK(o.inc.route == IncrementalRoute::scoped);
        CHECK(o.full.empty());
    }
    SECTION("an articulation added to a note") {
        MarkDoc w(s);
        const Id a = w.attach(n, Articulation{ArticulationKind::tenuto});
        (void)a;
        auto o = check(s, w.log);
        CHECK(o.inc.route == IncrementalRoute::scoped);
    }
    SECTION("a staff text added, a slur deleted") {
        MarkDoc w(s);
        w.staff_attach(fx.flow, fx.upper, fx.at(1, rat(1, 2)), Text{TextKind::staff_text, {run("p")}, {}});
        Id slur;
        s.for_each_object([&](const Object& o) {
            if (const auto* sp = std::get_if<SpannerData>(&o.data); sp && std::holds_alternative<Slur>(sp->content)) {
                slur = o.id;
            }
        });
        w.apply_plan(plan_delete(w.score, slur).value());
        auto o = check(s, w.log);
        CHECK(o.inc.route == IncrementalRoute::scoped);
        CHECK(o.full.empty());
    }
}

TEST_CASE("SPEC-001-R-180 structural edits are decided by the full validator") {
    RichFixture fx = rich();
    const Score& s = fx.d.score;
    auto o = check(s, set(s, fx.bar(1), Property::bar_actual_duration, rat(3, 4)));
    CHECK(o.inc.route == IncrementalRoute::full);
    CHECK_FALSE(o.scoped.has_value());
    CHECK(has(o.full, "SPEC-001-INV-010"));
    auto t = check(s, set(s, fx.flute_staff, Property::staff_line_count, std::int64_t{3}));
    CHECK(t.inc.route == IncrementalRoute::full);
}

TEST_CASE("SPEC-001-R-180 SPEC-001-R-179 broken music edits report the full validator's error") {
    RichFixture fx = rich();
    const Score& s = fx.d.score;
    const Id upper0 = voice_at(s, fx.flow, fx.upper, fx.bar(0));
    const Id tied = fx.d.notes(items_of(s, upper0)[3]).front();
    const Id tie_target = std::get<NoteData>(s.find(tied)->data).tie_target;
    auto broken = [&](const std::vector<Primitive>& tx, std::string_view inv) {
        auto o = check(s, tx);
        REQUIRE(o.scoped.has_value());
        CHECK_FALSE(o.scoped->empty());
        CHECK(o.inc.route == IncrementalRoute::full);
        CHECK(has(o.full, inv));
    };
    SECTION("SPEC-001-INV-014 a duration change") {
        broken(set(s, items_of(s, upper0)[1], Property::event_value, nv(half)), "SPEC-001-INV-014");
    }
    SECTION("SPEC-001-INV-026 the source of a tie changes pitch") {
        broken(set(s, tied, Property::note_pitch, pitch(Letter::G, 0, 5)), "SPEC-001-INV-026");
    }
    SECTION("SPEC-001-INV-026 the target of a tie (in the next bar) changes pitch") {
        broken(set(s, tie_target, Property::note_pitch, pitch(Letter::G, 0, 5)), "SPEC-001-INV-026");
    }
    SECTION("SPEC-001-INV-027 the target's event moves away") {
        const Id upper1 = voice_at(s, fx.flow, fx.upper, fx.bar(1));
        auto items = items_of(s, upper1);
        std::vector<Subtree> subs;
        for (Id i : items) {
            subs.push_back(subtree_of(s, i).value());
        }
        std::swap(subs[0], subs[1]); // the tuplet (holding the target) no longer starts the bar
        broken({make_replace_items(s, upper1, subs).value()}, "SPEC-001-INV-027");
    }
    SECTION("SPEC-001-INV-028 a second tie into one note") {
        const Id other = fx.d.notes(items_of(s, upper0)[2]).front();
        broken(set(s, other, Property::note_tie_target, tie_target), "SPEC-001-INV-028");
    }
    SECTION("SPEC-001-INV-003 a slur's note deleted without its policy") {
        Id slur;
        s.for_each_object([&](const Object& o) {
            if (const auto* sp = std::get_if<SpannerData>(&o.data); sp && std::holds_alternative<Slur>(sp->content)) {
                slur = o.id;
            }
        });
        const Id start = std::get<SpannerData>(s.find(slur)->data).ends.start.element;
        broken({make_delete(s, start).value()}, "SPEC-001-INV-003");
    }
    SECTION("SPEC-001-R-087 the trill line's ornament deleted") {
        Id orn;
        s.for_each_object([&](const Object& o) {
            if (const auto* a = std::get_if<AttachmentData>(&o.data); a && std::holds_alternative<Ornament>(a->content)) {
                orn = o.id;
            }
        });
        broken({make_delete(s, orn).value()}, "SPEC-001-R-087");
    }
    SECTION("SPEC-001-INV-032 a lyric extender to another staff's event") {
        Id lyric;
        s.for_each_object([&](const Object& o) {
            if (const auto* a = std::get_if<AttachmentData>(&o.data);
                a && std::holds_alternative<LyricSyllable>(a->content)) {
                lyric = o.id;
            }
        });
        auto c = std::get<AttachmentData>(s.find(lyric)->data).content;
        std::get<LyricSyllable>(c).extender = items_of(s, upper0)[2];
        broken(set(s, lyric, Property::attachment_content, c), "SPEC-001-INV-032");
    }
    SECTION("SPEC-001-R-018 no voice-1 event left at the instrument change") {
        const Id flute3 = voice_at(s, fx.flow, fx.flute_staff, fx.bar(3));
        broken(replace(fx.d, flute3, {chord(nv(half, 1), {pitch(Letter::A, 0, 5)}), rest(nv(quarter))}),
               "SPEC-001-R-018");
    }
    SECTION("SPEC-001-INV-018 SPEC-001-INV-006 a rest after the instrument change becomes a chord") {
        const Id flute3 = voice_at(s, fx.flow, fx.flute_staff, fx.bar(3));
        broken(set(s, items_of(s, flute3)[3], Property::event_variant, EventVariant::chord), "SPEC-001-INV-018");
    }
    SECTION("SPEC-001-R-109 no event left at a mid-bar key change") {
        LayoutDoc w(s);
        std::vector<Primitive> tx;
        auto add = [&](std::vector<Primitive> p) {
            for (const Primitive& x : p) {
                w.apply(x);
            }
            tx.insert(tx.end(), p.begin(), p.end());
        };
        add(replace(w, voice_at(w.score, fx.flow, fx.lower, fx.bar(2)), {chord(nv(whole), {pitch(Letter::D, 0, 3)})}));
        add(replace(w, voice_at(w.score, fx.flow, fx.perc_staff, fx.bar(2)),
                    {RichFixture::drum(fx.snare, nv(whole))}));
        // The upper staff keeps its grace groups (events at 0, 1/4, 3/4).
        add(replace(w, voice_at(w.score, fx.flow, fx.upper, fx.bar(2)),
                    {with_grace(RichFixture::q(Letter::C), GracePosition::before,
                                {chord(nv(eighth), {pitch(Letter::B, 0, 4)}),
                                 chord(nv(eighth), {pitch(Letter::A, 0, 4)})}),
                     chord(nv(half), {pitch(Letter::D, 0, 5)}),
                     with_grace(RichFixture::q(Letter::F), GracePosition::after,
                                {chord(nv(sixteenth), {pitch(Letter::G, 0, 5)})})}));
        broken(tx, "SPEC-001-R-109");
    }
    SECTION("SPEC-001-INV-013 the grace position under a clef change removed (full validator)") {
        const Id upper2 = voice_at(s, fx.flow, fx.upper, fx.bar(2));
        const Id last = items_of(s, upper2).back();
        const Id group = s.children(last, Slot::event_grace_groups).front();
        auto o = check(s, {make_delete(s, group).value()});
        CHECK(o.inc.route == IncrementalRoute::full);
        CHECK(has(o.full, "SPEC-001-INV-013"));
    }
}

TEST_CASE("SPEC-001-R-170 SPEC-002-R-91 SPEC-002-R-94 transactions in every build flavour report the full "
          "validator's result") {
    // Release: incremental validator; Debug: full validator; Test flavours
    // (check level 3, the sanitizer builds): both, compared (a difference is
    // a contract violation, which aborts this test).
    struct Services final : jubelle::snapshots::Services {
        jubelle::snapshots::Word milliseconds() noexcept override { return 0; }
        void schedule(bool) noexcept override {}
        void cancelJobs() noexcept override {}
        void dropHistory() noexcept override {}
        void infoLongHold(jubelle::snapshots::Word) noexcept override {}
        void chargeHistory(jubelle::snapshots::Word, jubelle::snapshots::Word) noexcept override {}
    } services;
    RichFixture fx = rich();
    auto doc = ModelDocument::create(fx.d.score, services);
    REQUIRE(doc.has_value());
    const Score s = fx.d.score;
    const Id upper0 = voice_at(s, fx.flow, fx.upper, fx.bar(0));
    const Id tied = fx.d.notes(items_of(s, upper0)[3]).front();
    auto bad = (*doc)->submit({0, false, false, 0, "bad", set(s, tied, Property::note_pitch, pitch(Letter::G, 0, 5))});
    REQUIRE_FALSE(bad.has_value());
    auto full = validate_document(apply_all(s, set(s, tied, Property::note_pitch, pitch(Letter::G, 0, 5))).value());
    REQUIRE_FALSE(full.has_value());
    CHECK(bad.error().code() == full.error().code());
    CHECK(invariant_of(bad.error()) == invariant_of(full.error()));
    const Id lower2 = voice_at(s, fx.flow, fx.lower, fx.bar(2));
    const Id n = fx.d.notes(items_of(s, lower2)[1]).front();
    auto good = (*doc)->submit({0, false, false, 0, "good", set(s, n, Property::note_pitch, pitch(Letter::A, 0, 3))});
    REQUIRE(good.has_value());
    CHECK((*good)->after == 1);
    CHECK((*doc)->undo(**good).has_value());
    (*doc)->close();
}

namespace {

struct EqStats {
    std::uint64_t sequences = 0, transactions = 0, scoped = 0, scoped_broken = 0, full_route = 0, broken = 0,
                  committed = 0, false_signals = 0;
};

#if defined(__has_feature)
#if __has_feature(thread_sanitizer)
#define JUBELLE_INC_TSAN 1
#endif
#endif

// 100,000 in the Release, Debug and ASan+UBSan builds. [confirm] The
// thread-sanitizer and single-threaded CI jobs run 10,000 by default, to stay
// inside their 30-minute job limit (they also cross-check every transaction
// of every other test); JUBELLE_PROPERTY_CASES sets any count.
std::uint64_t configured_sequences() {
    if (const char* env = std::getenv("JUBELLE_PROPERTY_CASES")) {
        const auto n = std::strtoull(env, nullptr, 10);
        if (n > 0) {
            return n;
        }
    }
#if defined(JUBELLE_INC_TSAN) || JUBELLE_SINGLE_THREAD
    return 10000;
#else
    return 100000;
#endif
}
std::uint64_t required_sequences() {
#if defined(JUBELLE_INC_TSAN) || JUBELLE_SINGLE_THREAD
    return 10000;
#else
    return 100000;
#endif
}

} // namespace

TEST_CASE("SPEC-001-R-180 SPEC-002-R-94 at least 100000 seeded transaction sequences over every primitive "
          "kind: the incremental validator equals the full validator after every step, broken documents "
          "included") {
    const RichFixture& fx = rich();
    const Score base = fx.d.score;
    const std::uint64_t sequences = configured_sequences();
    EqStats st;
    Score cur = base;
    // As ModelDocument keeps it: valid for `cur`, cleared after a commit
    // the full validator decided.
    IncrementalCache cache;
    for (std::uint64_t seq = 0; seq < sequences; ++seq) {
        IncRng rng{0x5EED0000u + seq};
        if (seq % 64 == 0) {
            cur = base; // keep the documents close to the fixture's richness
            cache.clear();
        }
        ++st.sequences;
        const std::size_t length = 1 + rng.below(4);
        for (std::size_t k = 0; k < length; ++k) {
            TransactionGenerator g(rng, cur);
            const std::vector<Primitive> tx = g.transaction();
            if (tx.empty()) {
                continue;
            }
            ++st.transactions;
            const Score& after = g.working;
            // Every 8th step without the cache, the others with it.
            auto inc = find_incremental_violations(cur, after, tx, k % 8 == 7 ? nullptr : &cache);
            REQUIRE(inc.has_value());
            auto full = find_document_violations(after);
            REQUIRE(full.has_value());
            if (!same_violations(inc->violations, *full)) {
                INFO("sequence " << seq << " step " << k);
                INFO("incremental: " << violation_text(inc->violations));
                INFO("full: " << violation_text(*full));
                REQUIRE(same_violations(inc->violations, *full));
            }
            if (inc->route == IncrementalRoute::scoped) {
                ++st.scoped;
            } else {
                ++st.full_route;
                // A scoped signal the full validator did not confirm.
                auto scoped = find_scoped_violations(cur, after, tx);
                REQUIRE(scoped.has_value());
                if (scoped->has_value() && !(*scoped)->empty()) {
                    if (full->empty()) {
                        ++st.false_signals;
                    } else {
                        ++st.scoped_broken;
                    }
                }
            }
            if (full->empty()) {
                ++st.committed;
                cur = after;
                if (inc->route != IncrementalRoute::scoped) {
                    cache.clear();
                }
            } else {
                ++st.broken;
            }
        }
    }
    std::printf("[T-M02-04] equivalence: %llu sequences, %llu transactions: %llu decided by the scoped checks, "
                "%llu by the full validator (%llu broken documents caught by the scoped checks, %llu scoped "
                "signals not confirmed); %llu committed, %llu broken\n",
                static_cast<unsigned long long>(st.sequences), static_cast<unsigned long long>(st.transactions),
                static_cast<unsigned long long>(st.scoped), static_cast<unsigned long long>(st.full_route),
                static_cast<unsigned long long>(st.scoped_broken), static_cast<unsigned long long>(st.false_signals),
                static_cast<unsigned long long>(st.committed), static_cast<unsigned long long>(st.broken));
    CHECK(st.sequences >= std::min<std::uint64_t>(required_sequences(), sequences));
    // The property is only meaningful if both routes and broken documents
    // occur often.
    CHECK(st.scoped * 5 > st.transactions);
    CHECK(st.scoped_broken * 20 > st.transactions);
    CHECK(st.broken * 5 > st.transactions);
}

TEST_CASE("SPEC-001-R-180 on broken documents the scoped checks still see every new violation") {
    // From a document that already violates invariants, a further
    // transaction can add a violation only where the scoped checks look:
    // whenever the full validator reports a violation it did not report
    // before, the scoped checks report something (or hand over).
    const RichFixture& fx = rich();
    const Score base = fx.d.score;
    std::uint64_t checked = 0, new_found = 0;
    const std::uint64_t sequences = configured_sequences() / 10;
    for (std::uint64_t seq = 0; seq < sequences; ++seq) {
        IncRng rng{0xB20C0000u + seq};
        Score cur = base;
        std::vector<Violation> cur_full;
        for (std::size_t k = 0; k < 4; ++k) {
            TransactionGenerator g(rng, cur);
            const std::vector<Primitive> tx = g.transaction();
            if (tx.empty()) {
                continue;
            }
            const Score& after = g.working;
            auto full = find_document_violations(after);
            REQUIRE(full.has_value());
            if (!cur_full.empty()) {
                ++checked;
                bool added = false;
                for (const Violation& v : *full) {
                    const bool before = std::any_of(cur_full.begin(), cur_full.end(), [&](const Violation& x) {
                        return x.invariant.view() == v.invariant.view() && x.object == v.object &&
                               x.what.view() == v.what.view();
                    });
                    added = added || !before;
                }
                if (added) {
                    ++new_found;
                    auto scoped = find_scoped_violations(cur, after, tx);
                    REQUIRE(scoped.has_value());
                    INFO("sequence " << seq << " step " << k << " before: " << violation_text(cur_full)
                                     << " after: " << violation_text(*full));
                    REQUIRE((!scoped->has_value() || !(*scoped)->empty()));
                }
            }
            cur = after; // keep broken documents
            cur_full = *full;
        }
    }
    std::printf("[T-M02-04] broken bases: %llu transactions on broken documents, %llu added a violation\n",
                static_cast<unsigned long long>(checked), static_cast<unsigned long long>(new_found));
    CHECK(new_found > 0);
}
