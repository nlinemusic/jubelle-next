// Independent synthetic regression for SPEC-021 R-032, R-083, R-084
// and SPEC-001 INV-030. Run commands through the actual editing pipeline.
#include "edit_support.h"

#include <catch2/catch_test_macros.hpp>

using namespace etest;

namespace {

Id hairpin(Doc& d, Rational start, Rational end, std::int64_t voice = 1) {
    auto bm = BarMap::build(d.score,d.flow);
    REQUIRE(bm.has_value());
    SpannerData sd;
    sd.content = Hairpin{};
    sd.scope = SpannerScope::staff;
    sd.staff = d.staves[0];
    sd.voice = voice;
    sd.ends.kind = AnchorKind::time;
    sd.ends.start.position = bm->position_at(start).value();
    sd.ends.end.position = bm->position_at(end).value();
    const Id id = Id::from_value(d.score.allocator().next_value());
    apply_all_to(d.score,{AllocateIdsPrimitive{1}});
    apply_all_to(d.score,{CreatePrimitive{d.flow,Slot::flow_spanners,
        d.score.children(d.flow,Slot::flow_spanners).size(),
        {{id,d.flow,Slot::flow_spanners,sd}}}});
    return id;
}

void verify_ends(const Score& score,Id flow,Id id,Rational start,Rational end) {
    auto bm = BarMap::build(score,flow);
    REQUIRE(bm.has_value());
    const auto object = score.find(id);
    REQUIRE(object);
    const auto& sd = object->get<SpannerData>();
    CHECK(bm->flow_time(sd.ends.start.position).value() == start);
    CHECK(bm->flow_time(sd.ends.end.position).value() == end);
    CHECK(bm->instant(sd.ends.start.position).value() < bm->instant(sd.ends.end.position).value());
    auto violations = find_document_violations(score);
    REQUIRE(violations.has_value());
    CHECK(violations->empty());
}

Score insert_and_cycle(const Doc& d, Id selected, std::string value,
                       const std::string& boundary = "endOfFlow") {
    EditSession session(d.score);
    session.selection = single(selected);
    session.prefs["rippleBoundary"] = boundary;
    const auto before = session.score();
    const auto original = Harness::dump_of(before);
    const auto selection = session.selection;
    const bool ok = session.cmd("time.insert",{{"value",value}});
    if (!ok) {
        INFO(diagnose(before,selection,"time.insert",{{"value",value}},session.prefs));
        REQUIRE(ok);
    }
    REQUIRE(ok);
    auto after = session.score();
    REQUIRE(session.last_change);
    CHECK(check_moves(before,after,*session.last_change).empty());
    CHECK(check_incremental(before,after,*session.last_change).empty());
    const auto written = Harness::dump_of(after);
    REQUIRE(session.run->editor->undo());
    CHECK(Harness::dump_of(session.score()) == original);
    REQUIRE(session.run->editor->redo());
    CHECK(Harness::dump_of(session.score()) == written);
    return after;
}

} // namespace

TEST_CASE("SPEC-021-R-084 SPEC-001-INV-030 time insert preserves hairpin ending at flow end") {
    Doc d = doc("4/4",1);
    fill(d,0,0,1,"4C4 4D4 2r");
    const Id id = hairpin(d,R(1,2),R(3,4));
    must_be_valid(d.score);
    auto after = insert_and_cycle(d,item(d,d.score,0,0,1),"4");
    CHECK(after.children(d.flow,Slot::flow_bars).size() == 1);
    verify_ends(after,d.flow,id,R(3,4),R(1));
    const auto& sp = after.find(id)->get<SpannerData>();
    CHECK(sp.ends.end.position.bar == d.bars[0]);
    CHECK(sp.ends.end.position.offset == R(1));
}

TEST_CASE("SPEC-021-R-032 R-083 R-084 time insert appends for shifted hairpin tail") {
    Doc d = doc("4/4",1);
    fill(d,0,0,1,"4C4 4D4 2r");
    const Id id = hairpin(d,R(3,4),R(1));
    must_be_valid(d.score);
    auto after = insert_and_cycle(d,item(d,d.score,0,0,1),"4");
    CHECK(after.children(d.flow,Slot::flow_bars).size() == 2);
    verify_ends(after,d.flow,id,R(1),R(5,4));
}

TEST_CASE("SPEC-021-R-084 time insert stretches a crossing hairpin and leaves an unshifted voice alone") {
    Doc d = doc("4/4",2);
    fill(d,0,0,1,"4C4 4D4 2r");
    fill(d,0,0,2,"1A3");
    const Id shifted = hairpin(d,R(0),R(3,4));
    const Id stationary = hairpin(d,R(0),R(3,4),2);
    must_be_valid(d.score);
    auto after = insert_and_cycle(d,item(d,d.score,0,0,1),"4");
    CHECK(after.children(d.flow,Slot::flow_bars).size() == 2);
    verify_ends(after,d.flow,shifted,R(0),R(1));
    verify_ends(after,d.flow,stationary,R(0),R(3,4));
}

TEST_CASE("SPEC-021-R-083 R-084 next resting bar shift preserves an unchanged far endpoint at flow end") {
    Doc d = doc("4/4",3);
    fill(d,0,0,1,"4C4 4D4 2r");
    fill(d,0,2,1,"1A4");
    const Id id = hairpin(d,R(1,4),R(3));
    must_be_valid(d.score);
    auto after = insert_and_cycle(d,item(d,d.score,0,0,1),"4","nextRestingBar");
    CHECK(after.children(d.flow,Slot::flow_bars).size() == 3);
    verify_ends(after,d.flow,id,R(1,2),R(3));
}
