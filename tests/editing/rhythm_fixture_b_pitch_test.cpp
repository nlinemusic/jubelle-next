// Independent regression for the test-fixture text lexer only.
// SPEC-001 R-035, R-041, R-054 and R-057 model expectations.
#include "edit_support.h"

#include <catch2/catch_test_macros.hpp>

using namespace etest;

namespace {

void expect_pitch(const Score& score,Id event,std::size_t n,const char* expected) {
    const auto notes=score.children(event,Slot::event_notes);
    REQUIRE(notes.size()>n);
    CHECK(score.find(notes[n])->get<NoteData>().pitch==rtest::pitch(expected));
}

} // namespace

TEST_CASE("SPEC-001-R-035 R-054 rhythm fixture numeric duration does not consume B pitch") {
    auto d=doc("4/4",1);
    fill(d,0,0,1,"4B4 4C5 2r");
    const auto e=item(d,d.score,0,0,0);
    CHECK(d.score.find(e)->get<EventData>().value==NoteValue{BaseValue::quarter,0});
    expect_pitch(d.score,e,0,"B4");
    REQUIRE(validate_document(d.score).has_value());
}

TEST_CASE("SPEC-001-R-054 rhythm fixture keeps B accidental and octave spelling") {
    auto d=doc("4/4",1);
    fill(d,0,0,1,"4Bb3 4B#4 4B2 4C5");
    expect_pitch(d.score,item(d,d.score,0,0,0),0,"Bb3");
    expect_pitch(d.score,item(d,d.score,0,0,1),0,"B#4");
    expect_pitch(d.score,item(d,d.score,0,0,2),0,"B2");
    expect_pitch(d.score,item(d,d.score,0,0,3),0,"C5");
    REQUIRE(validate_document(d.score).has_value());
}

TEST_CASE("SPEC-001-R-035 R-057 rhythm fixture dotted and tied chords beginning in B") {
    auto d=doc("4/4",1);
    fill(d,0,0,1,"4.B4,D5~ 8B4,D5 2r");
    const auto a=item(d,d.score,0,0,0);
    const auto b=item(d,d.score,0,0,1);
    CHECK(d.score.find(a)->get<EventData>().value==NoteValue{BaseValue::quarter,1});
    CHECK(d.score.find(b)->get<EventData>().value==NoteValue{BaseValue::eighth,0});
    const auto na=d.score.children(a,Slot::event_notes);
    const auto nb=d.score.children(b,Slot::event_notes);
    REQUIRE(na.size()==2);
    REQUIRE(nb.size()==2);
    for(std::size_t i=0;i<2;++i) {
        expect_pitch(d.score,a,i,i==0?"B4":"D5");
        expect_pitch(d.score,b,i,i==0?"B4":"D5");
        CHECK(d.score.find(na[i])->get<NoteData>().tie_target==nb[i]);
    }
    REQUIRE(validate_document(d.score).has_value());
}

TEST_CASE("SPEC-001-R-035 rhythm fixture breve duration consumes one B, not a B pitch") {
    {
        auto d=doc("2/1",1);
        fill(d,0,0,1,"BB4");
        const auto e=item(d,d.score,0,0,0);
        CHECK(d.score.find(e)->get<EventData>().value==NoteValue{BaseValue::breve,0});
        expect_pitch(d.score,e,0,"B4");
        REQUIRE(validate_document(d.score).has_value());
    }
    {
        auto d=doc("3/1",1);
        fill(d,0,0,1,"B.Bb3");
        const auto e=item(d,d.score,0,0,0);
        CHECK(d.score.find(e)->get<EventData>().value==NoteValue{BaseValue::breve,1});
        expect_pitch(d.score,e,0,"Bb3");
        REQUIRE(validate_document(d.score).has_value());
    }
}

TEST_CASE("SPEC-001-R-041 R-054 fixture tuplet duration and B notes remain independent") {
    auto d=doc("4/4",1);
    fill(d,0,0,1,"3:2/8[ 8B4 8C5 8B4 ] 2.C4");
    const auto t=item(d,d.score,0,0,0);
    const auto& tuplet=d.score.find(t)->get<TupletData>();
    CHECK(tuplet.actual==3);
    CHECK(tuplet.normal==2);
    CHECK(tuplet.unit==NoteValue{BaseValue::eighth,0});
    const auto events=d.score.children(t,Slot::tuplet_items);
    REQUIRE(events.size()==3);
    expect_pitch(d.score,events[0],0,"B4");
    expect_pitch(d.score,events[1],0,"C5");
    expect_pitch(d.score,events[2],0,"B4");
    auto index=ContentIndex::build(d.score);
    REQUIRE(index.has_value());
    CHECK(index->find(events[0])->duration==R(1,12));
    CHECK(index->find(events[2])->flow_start==R(1,6));
    REQUIRE(validate_document(d.score).has_value());
}
