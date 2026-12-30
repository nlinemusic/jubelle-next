// Fragment serialisation (SPEC-021-R-107, R-016, R-105), T-M02-06: the
// package is deterministic and versioned, deserialises to an equal
// fragment, refuses newer and damaged data in plain words, and a paste of
// the serialised fragment equals the direct paste, within a document and
// into another one.
#include "clip_support.h"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <map>
#include <random>
#include <set>
#include <string>
#include <vector>

using namespace ctest;

namespace {

Selection whole_bars(const Doc& d, const Score& s, std::size_t b0, std::size_t b1, std::vector<std::size_t> staves) {
    return range(d, s, b0, Rational(), b1, Rational(), std::move(staves));
}

// A document with most of what a fragment can hold: two voices, a tuplet,
// grace notes, ties across barlines and leaving bars, markings, a slur, a
// hairpin, staff text, a dynamic and a clef change.
Doc rich_doc() {
    Doc d = doc("4/4", 6, 2);
    fill(d, 0, 0, 1, "4C4 8D4 8E4 3:2/8[ 8F4 8G4 8A4 ] 4G4~");
    fill(d, 0, 1, 1, "4G4 2.E4~");
    fill(d, 0, 2, 1, "1E4");
    fill(d, 0, 1, 2, "2C4 2D4");
    fill(d, 1, 0, 1, "2C3 2G3");
    fill(d, 1, 1, 1, "1C3");
    ClipSession s(d.score);
    s.selection = single(item(d, s.score(), 0, 0, 0));
    REQUIRE(s.cmd("marking.add", {{"kind", "staccato"}}));
    s.selection = single(item(d, s.score(), 0, 0, 1));
    REQUIRE(s.cmd("grace.add", {{"pitches", "A4"}, {"position", "before"}, {"value", "8"}}));
    d.score = s.score();
    auto note = [&](std::size_t staff, std::size_t bar, std::size_t i) {
        return d.score.find(item(d, d.score, staff, bar, i))->get<EventData>().notes.front();
    };
    add_slur(d, note(0, 0, 0), note(0, 0, 2));
    add_hairpin(d, 1, 0, Rational(), 1, R(1, 2));
    add_staff_item(d, 0, 1, Rational(), staff_text("cantabile"));
    add_staff_item(d, 1, 0, R(1, 2), dynamic(DynamicKind::mp));
    ClefChangeData clef;
    clef.position = Anchor{d.bars[1], R(1, 2), 0};
    clef.clef = Clef{};
    const Id c = fresh_id(d.score);
    apply_all_to(d.score, {CreatePrimitive{d.timelines[1], Slot::timeline_clef_changes, 0, {{c, d.timelines[1], Slot::timeline_clef_changes, clef}}}});
    must_be_valid(d.score);
    return d;
}

} // namespace

TEST_CASE("SPEC-021-R-107 serialisation is deterministic and round-trip exact") {
    const Doc d = rich_doc();
    const Score& s = d.score;
    const Selection selections[] = {whole_bars(d, s, 0, 2, {0, 1}), whole_bars(d, s, 1, 3, {0}), range(d, s, 0, R(1, 4), 1, R(3, 4), {0, 1}),
                                    list({item(d, s, 0, 0, 0), item(d, s, 0, 1, 1)})};
    for (const Selection& sel : selections) {
        auto f = cl::copy(s, sel);
        REQUIRE(f);
        auto p1 = cl::serialise(*f);
        auto p2 = cl::serialise(*f);
        REQUIRE(p1);
        REQUIRE(p2);
        CHECK(*p1 == *p2); // deterministic
        CHECK(p1->members.count("fragment/fragment.json") == 1);
        CHECK(p1->members.count("fragment/provenance.json") == 1);
        auto back = cl::deserialise(*p1);
        REQUIRE(back);
        CHECK(*back == *f); // round trip
        auto again = cl::serialise(*back);
        REQUIRE(again);
        CHECK(*again == *p1);
        const std::string text = cl::to_text(*p1);
        auto parsed = cl::from_text(text);
        REQUIRE(parsed);
        CHECK(*parsed == *p1);
        // No user names or paths (R-107): the title and player names are not in it.
        CHECK(text.find("Piano") == std::string::npos);
        CHECK(text.find("Flow") == std::string::npos);
    }
}

TEST_CASE("SPEC-021-R-107 a fragment from a newer version or with an unknown feature is refused in plain words") {
    const Doc d = rich_doc();
    auto f = cl::copy(d.score, whole_bars(d, d.score, 0, 1, {0}));
    REQUIRE(f);
    auto p = cl::serialise(*f);
    REQUIRE(p);
    auto newer = *p;
    for (auto& [name, bytes] : newer.members) {
        const auto at = bytes.find("\"formatVersion\":1");
        REQUIRE(at != std::string::npos);
        bytes.replace(at, 17, "\"formatVersion\":2");
    }
    auto r = cl::deserialise(newer);
    REQUIRE_FALSE(r);
    CHECK(r.error() == cl::Refusal::newer_version);
    CHECK(cl::refusal_message(r.error()) == "This music was copied from a newer Jubelle; update to paste it.");
    auto feature = *p;
    {
        auto& bytes = feature.members["fragment/provenance.json"];
        const auto at = bytes.find("\"features\":[]");
        REQUIRE(at != std::string::npos);
        bytes.replace(at, 13, "\"features\":[\"stretchy-beams\"]");
    }
    auto r2 = cl::deserialise(feature);
    REQUIRE_FALSE(r2);
    CHECK(r2.error() == cl::Refusal::newer_version);
    // Pasting it changes nothing.
    ClipSession s(d.score);
    s.selection = whole_bars(d, s.score(), 3, 4, {0});
    const std::string dump = Harness::dump_of(s.score());
    CHECK_FALSE(s.cmd("edit.paste", {{"fragment", cl::to_text(newer)}}));
    CHECK(s.last_failure.code == ErrorCode::model_unsupported);
    CHECK(Harness::dump_of(s.score()) == dump);
}

TEST_CASE("SPEC-021-R-107 damaged packages are refused") {
    const Doc d = rich_doc();
    auto f = cl::copy(d.score, whole_bars(d, d.score, 0, 2, {0, 1}));
    REQUIRE(f);
    auto p = cl::serialise(*f);
    REQUIRE(p);
    std::mt19937_64 rng(2026123006);
    int refused = 0;
    for (int i = 0; i < 200; ++i) {
        auto bad = *p;
        auto& bytes = (i % 2 ? bad.members["fragment/fragment.json"] : bad.members["fragment/provenance.json"]);
        const std::size_t at = static_cast<std::size_t>(rng() % bytes.size());
        if (i % 3 == 0) bytes.resize(at);
        else bytes[at] = static_cast<char>("0123456789[]{},\"x"[rng() % 17]);
        auto r = cl::deserialise(bad);
        if (!r) {
            ++refused;
            continue;
        }
        // A change that still parses must still be a structurally sound fragment.
        for (const auto& piece : r->pieces)
            if (piece.role != cl::PieceRole::fill) CHECK_FALSE(piece.tree.empty());
    }
    CHECK(refused > 100);
    CHECK_FALSE(cl::deserialise(cl::Package{}));
    CHECK_FALSE(cl::from_text("not a package"));
}

TEST_CASE("SPEC-021-R-016 SPEC-021-R-107 copy, serialise, deserialise and paste equals the direct paste") {
    const Doc d = rich_doc();
    const Selection sources[] = {whole_bars(d, d.score, 0, 2, {0, 1}), range(d, d.score, 0, R(1, 2), 1, R(1, 2), {0}),
                                 whole_bars(d, d.score, 1, 2, {1})};
    for (const Selection& src : sources) {
        auto f = cl::copy(d.score, src);
        REQUIRE(f);
        const std::string text = cl::to_text(*cl::serialise(*f));
        ClipSession direct(d.score), through(d.score);
        direct.clipboard.set(std::make_shared<const cl::Fragment>(*f));
        direct.selection = through.selection = whole_bars(d, d.score, 3, 4, {0});
        const Score before = direct.score();
        REQUIRE(direct.cmd("edit.paste"));
        REQUIRE(through.cmd("edit.paste", {{"fragment", text}}));
        CHECK(Harness::dump_of(direct.score()) == Harness::dump_of(through.score()));
        CHECK(check_step(direct, before).empty());
    }
}

TEST_CASE("SPEC-021-R-105 paste into another document: same music, fresh IDs, instruments by staff position, kits by name") {
    Doc a = rich_doc();
    auto f = cl::copy(a.score, whole_bars(a, a.score, 0, 2, {0, 1}));
    REQUIRE(f);
    const std::string text = cl::to_text(*cl::serialise(*f));
    Doc b = doc("4/4", 4, 2);
    SaveStamps stamps;
    std::array<std::uint8_t, 16> bytes{};
    bytes[0] = 7;
    stamps.new_document_id = DocumentId::from_random_bytes(bytes);
    b.score = apply_save_stamps(b.score, stamps).value();
    REQUIRE(b.score.document_id() != a.score.document_id());
    ClipSession s(b.score);
    s.selection = whole_bars(b, s.score(), 1, 2, {0});
    const Score before = s.score();
    REQUIRE(s.cmd("edit.paste", {{"fragment", text}}));
    CHECK(check_step(s, before).empty());
    std::vector<std::string> bars_a;
    {
        const std::string ma = music(a, a.score, 0);
        for (std::size_t at = 0;;) {
            const auto bar = ma.find(" | ", at);
            bars_a.push_back(ma.substr(at, bar == std::string::npos ? std::string::npos : bar - at));
            if (bar == std::string::npos) break;
            at = bar + 3;
        }
    }
    // The tie leaving the fragment finds no E in the next bar: untied (R-100).
    CHECK(music(b, s.score(), 0) == "R | " + bars_a[0] + " | " + bars_a[1].substr(0, bars_a[1].size() - 1) + " | R");
    // Every pasted object has a fresh ID of this document (M R-164, R-165).
    for (Id e : items(b, s.score(), 0, 1)) CHECK(e.value() >= before.allocator().next_value());

    // Drums into another document whose kit has the same component names.
    Multi m1 = multi("4/4", 3, {"drums"});
    Multi m2 = multi("4/4", 3, {"drums"});
    m2.d.score = apply_save_stamps(m2.d.score, stamps).value();
    // An unpitched snare note on m1's staff.
    {
        Score& sc = m1.d.score;
        const Id comp = sc.find(m1.kit)->get<DrumKitData>().components.front();
        fill(m1.d, 0, 0, 1, "1C4");
        const Id ev = item(m1.d, sc, 0, 0, 0);
        Subtree t = subtree_of(sc, ev).value();
        auto& nd = std::get<NoteData>(t[1].data);
        nd.kind = PitchKind::unpitched;
        nd.component = comp;
        const Id voice = sc.find(ev)->parent;
        apply_all_to(sc, {make_replace_items(sc, voice, {t}).value()});
        must_be_valid(sc);
    }
    auto fd = cl::copy(m1.d.score, whole_bars(m1.d, m1.d.score, 0, 1, {0}));
    REQUIRE(fd);
    ClipSession t(m2.d.score);
    t.selection = whole_bars(m2.d, t.score(), 1, 2, {0});
    const Score before2 = t.score();
    const bool drums = t.cmd("edit.paste", {{"fragment", cl::to_text(*cl::serialise(*fd))}});
    INFO(reason_id(t.last_failure.reason) << " code " << static_cast<int>(t.last_failure.code));
    REQUIRE(drums);
    CHECK(check_step(t, before2).empty());
    const Score after = t.score();
    const auto& pasted = after.find(after.find(item(m2.d, after, 0, 1, 0))->get<EventData>().notes.front())->get<NoteData>();
    CHECK(pasted.kind == PitchKind::unpitched);
    CHECK(pasted.component == after.find(m2.kit)->get<DrumKitData>().components.front());
    CHECK_FALSE(t.last_partial);
}
