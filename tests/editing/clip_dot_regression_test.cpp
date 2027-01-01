// Independent combined clipboard regressions (SPEC-021 section 10).
#include "clip_support.h"

#include <catch2/catch_test_macros.hpp>

#include <array>

using namespace ctest;
namespace {
Selection region(const Doc& d, const Score& s, std::size_t first, Rational start,
                 std::size_t last, Rational end, std::vector<std::size_t> staves) {
    return range(d, s, first, start, last, end, std::move(staves));
}
void check_valid(const Score& s) {
    const auto violations = find_document_violations(s);
    REQUIRE(violations);
    for (const auto& v : *violations) {
        INFO(v.invariant.view() << " " << v.what.view() << " object " << v.object.value());
        const auto event = s.find(v.object);
        if (event) INFO("parent " << event->parent.value());
        CHECK(false);
    }
    REQUIRE(violations->empty());
}
void check_transaction(ClipSession& s, const Score& before) {
    const auto issue = check_step(s, before);
    INFO(issue);
    REQUIRE(issue.empty());
}
std::string fragment_text(const Score& score, const Selection& sel, cl::Fragment& out) {
    const auto copied = cl::copy(score, sel);
    REQUIRE(copied);
    out = *copied;
    const auto package = cl::serialise(out);
    REQUIRE(package);
    const auto text = cl::to_text(*package);
    const auto parsed = cl::from_text(text);
    REQUIRE(parsed);
    const auto decoded = cl::deserialise(*parsed);
    REQUIRE(decoded);
    CHECK(*decoded == out);
    CHECK(cl::serialise(*decoded).value() == *package);
    return text;
}
} // namespace

TEST_CASE("SPEC-021-R-099 SPEC-021-R-100 SPEC-021-R-105 SPEC-021-R-107 three instruments partial-bar cross-document copy",
          "[clipboard][dot]") {
    auto source = multi("4/4", 4, {"trumpet", "alto", "piano"});
    auto& a = source.d;
    fill(a, 0, 0, 1, "4C5 3:2/8[ 8D5 8E5 8F5 ] 2G5~");
    fill(a, 0, 1, 1, "2G5~ 2G5");
    fill(a, 0, 0, 2, "4C4 4D4 2E4");
    fill(a, 0, 1, 2, "2F4 2G4");
    fill(a, 1, 0, 1, "4C4 4E4 2F4");
    fill(a, 1, 1, 1, "2A4 2C5");
    fill(a, 2, 0, 1, "4C3 4G3 2A3");
    fill(a, 2, 1, 1, "2F3 2C4");
    {
        check_valid(a.score);
        ClipSession edits(a.score);
        edits.selection = single(item(a, edits.score(), 1, 0, 1));
        REQUIRE(edits.cmd("grace.add", {{"pitches","F4"},{"position","after"},{"value","16"}}));
        edits.selection = single(item(a, edits.score(), 2, 0, 1));
        REQUIRE(edits.cmd("marking.add", {{"kind","accent"}}));
        a.score = edits.score();
    }
    const auto source_before = Harness::dump_of(a.score);
    cl::Fragment frag;
    const auto text = fragment_text(a.score, region(a, a.score, 0, R(1,4), 1, R(1,2), {0,1,2}), frag);
    CHECK(Harness::dump_of(a.score) == source_before);
    auto dest = multi("4/4", 5, {"alto", "piano", "trumpet"});
    auto& b = dest.d;
    SaveStamps stamps;
    std::array<std::uint8_t,16> id{};
    id[0] = 42;
    stamps.new_document_id = DocumentId::from_random_bytes(id);
    b.score = apply_save_stamps(b.score, stamps).value();
    REQUIRE(b.score.document_id() != a.score.document_id());
    for (std::size_t staff = 0; staff < 3; ++staff) {
        fill(b, staff, 2, 1, "4C4 4D4 2E4");
        fill(b, staff, 3, 1, staff == 0 ? "2F4 2G5" : "2F4 2G4");
    }
    fill(b, 1, 2, 2, "1C3"); // not present in this fragment staff
    check_valid(b.score);
    ClipSession direct(b.score), serialized(b.score);
    direct.clipboard.set(std::make_shared<const cl::Fragment>(frag));
    direct.prefs["secondaryVoiceFill"] = serialized.prefs["secondaryVoiceFill"] = "spaces";
    direct.selection = serialized.selection = region(b, b.score, 2, R(1,4), 2, R(1,2), {0});
    const auto before = direct.score();
    REQUIRE(direct.cmd("edit.paste"));
    REQUIRE(serialized.cmd("edit.paste", {{"fragment", text}}));
    CHECK(Harness::dump_of(direct.score()) == Harness::dump_of(serialized.score()));
    check_transaction(direct, before);
    check_transaction(serialized, before);
    const auto score = direct.score();
    CHECK(music(b, score, 0) == "R | R | 4C4 3:2[8D5 8E5 8F5] 2G5~ | 2G5~ 2G5 | R");
    CHECK(music(b, score, 0, 2) == "- | - | 4s 4D4 2E4 | 2F4 2s | -");
    CHECK(music(b, score, 1, 2) == music(b, before, 1, 2));
    CHECK(music(b, score, 2) == "R | R | 4C4 4G3 2A3 | 2F3 2G4 | R");
    const auto& accent = score.find(item(b, score, 2, 2, 1))->get<EventData>();
    CHECK(accent.attachments.size() == 1);
    // Compare source and destination event rendering for the after-grace host;
    // this also checks its concert pitches through different transpositions.
    CHECK(show_event(score, item(b, score, 1, 2, 1)) ==
          show_event(a.score, item(a, a.score, 1, 0, 1)));
    CHECK(Harness::dump_of(a.score) == source_before);
}

TEST_CASE("SPEC-021-R-099 multi-staff destination tuplet refusal changes neither earlier staff nor clipboard",
          "[clipboard][dot]") {
    auto multi_doc = multi("4/4", 4, {"trumpet","alto","piano"});
    auto& d = multi_doc.d;
    for (std::size_t staff = 0; staff < 3; ++staff)
        fill(d, staff, 0, 1, "4C4 4E4 2G4");
    fill(d, 0, 2, 1, "1C5");
    fill(d, 1, 2, 1, "1D5");
    fill(d, 2, 2, 1, "3:2/4[ 4E4 4F4 4G4 ] 2A4");
    ClipSession session(d.score);
    session.selection = region(d, session.score(), 0, Rational(), 0, R(1,4), {0,1,2});
    REQUIRE(session.copy());
    const auto before = session.score();
    cl::Fragment initial;
    const auto expected = fragment_text(before, session.selection, initial);
    session.selection = region(d, before, 2, R(1,4), 2, R(1,2), {0});
    REQUIRE_FALSE(session.cmd("edit.paste"));
    CHECK(session.last_failure.reason == Reason::splits_atomic);
    CHECK(Harness::dump_of(session.score()) == Harness::dump_of(before));
    session.selection = region(d, before, 3, Rational(), 3, R(1,4), {0});
    REQUIRE(session.cmd("edit.paste"));
    check_transaction(session, before);
    ClipSession serialized(before);
    serialized.selection = region(d, before, 3, Rational(), 3, R(1,4), {0});
    REQUIRE(serialized.cmd("edit.paste", {{"fragment",expected}}));
    CHECK(Harness::dump_of(serialized.score()) == Harness::dump_of(session.score()));
}

TEST_CASE("SPEC-021-R-099 SPEC-021-R-107 large synthetic fragment direct versus serialized command",
          "[clipboard][dot]") {
    auto m = multi("4/4", 26, {"trumpet","alto","piano","trumpet","alto","piano"});
    auto& d = m.d;
    constexpr std::size_t num_staff = 6, num_bars = 12;
    for (std::size_t staff = 0; staff < num_staff; ++staff) {
        for (std::size_t bar = 0; bar < num_bars; ++bar) {
            fill(d, staff, bar, 1, (staff + bar) % 2 == 0 ? "4C4 4E4 4G4 4A4" : "4D4 4F4 4A4 4C5");
            fill(d, staff, bar, 2, "2C3 2G3");
        }
    }
    const auto before = d.score;
    check_valid(before);
    cl::Fragment frag;
    const auto text = fragment_text(before, region(d, before, 0, Rational(), num_bars, Rational(), {0,1,2,3,4,5}), frag);
    ClipSession direct(before), serialized(before);
    direct.clipboard.set(std::make_shared<const cl::Fragment>(frag));
    direct.selection = serialized.selection = region(d, before, 13, Rational(), 14, Rational(), {0});
    REQUIRE(direct.cmd("edit.paste"));
    REQUIRE(serialized.cmd("edit.paste", {{"fragment",text}}));
    CHECK(Harness::dump_of(direct.score()) == Harness::dump_of(serialized.score()));
    check_transaction(direct, before);
    check_transaction(serialized, before);
    const auto score = direct.score();
    for (std::size_t staff = 0; staff < num_staff; ++staff) {
        for (std::size_t bar = 0; bar < num_bars; ++bar) {
            for (auto voice : {1,2}) {
                const auto source = items(d, before, staff, bar, voice);
                const auto pasted = items(d, score, staff, 13 + bar, voice);
                REQUIRE(source.size() == pasted.size());
                CHECK(show_with_pitches(before, source) == show_with_pitches(score, pasted));
                for (auto id : pasted) CHECK(id.value() >= before.allocator().next_value());
            }
        }
    }
}
