// Independent SPEC-021 R-049 and R-219 reference-repair regression.
// The oracle uses the model's public whole-content index, not the new
// input-stage implementation or the editing-local placement routine.
#include "edit_support.h"
#include "../model/transactions/perf_support.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <iomanip>
#include <iostream>

namespace {
using namespace jubelle;
using namespace jubelle::model;
using namespace etest;
namespace input = jubelle::editing::input;

bool exact_adjacency(const Score& score,Id source,Id target) {
    const auto index=ContentIndex::build(score);
    REQUIRE(index.has_value());
    const auto* from=index->find(index->event_of_note(source));
    const auto* to=index->find(index->event_of_note(target));
    if (!from || !to || from->flow != to->flow || from->event == to->event) return false;
    if (from->flow_start.add(from->duration).value() != to->flow_start) return false;
    return score.find(from->staff)->parent == score.find(to->staff)->parent;
}

// Install a synthetic tie as a single candidate primitive. The real repair
// stage must retain or remove it in agreement with the independent model
// time oracle. The fixture gives both notes the same exact pitch.
void check_candidate(const Score& before,Id source,Id target,bool expected) {
    REQUIRE(exact_adjacency(before,source,target)==expected);
    std::vector<Primitive> ps{make_set(before,source,Property::note_tie_target,target).value()};
    const Score after=apply_all(before,ps).value();
    REQUIRE(after.find(source)->get<NoteData>().tie_target==target);
    const InputState is;
    const Selection sel;
    const std::map<std::string,std::string> none;
    const CommandContext cc{before,sel,is,none,none};
    const StageContext sc{before,after,cc};
    REQUIRE(input::tie_repair_stage()(sc,ps));
    CHECK(ps.size()==(expected?1u:2u));
    auto repaired=apply_all(before,ps);
    REQUIRE(repaired.has_value());
    CHECK(repaired->find(source)->get<NoteData>().tie_target==(expected?target:Id{}));
    CHECK(before.find(source)->get<NoteData>().tie_target==Id{});
    REQUIRE(validate_all(*repaired).has_value());
}

Id first_note(const Score& s,Id event) { return s.children(event,Slot::event_notes).front(); }

} // namespace

TEST_CASE("SPEC-021-R-049 direct note tie repair matches exact model times across bars, voices and staves") {
    auto d=rtest::doc("4/4",2,2);
    for(std::size_t staff=0;staff<2;++staff)
        for(std::size_t bar=0;bar<2;++bar)
            for(std::int64_t voice=1;voice<=2;++voice)
                rtest::fill(d,staff,bar,voice,"4C4 4C4 4C4 4C4");
    const auto& score=d.score;
    // Every possible pair spanning different events in both staves, voices,
    // and bars. Hand-derived exact ordinal quarter-time criterion.
    for(std::size_t a=0;a<8;++a) {
        const Id source=first_note(score,item(d,score,0,a/4,a%4,1));
        for(std::size_t b=0;b<8;++b) {
            for(std::size_t staff=0;staff<2;++staff) {
                for(std::int64_t voice=1;voice<=2;++voice) {
                    const Id target=first_note(score,item(d,score,staff,b/4,b%4,voice));
                    if (source==target) continue; // not a meaningful candidate primitive
                    INFO("source quarter " << a << " target quarter " << b);
                    check_candidate(score,source,target,b==a+1);
                }
            }
        }
    }
}

TEST_CASE("SPEC-021-R-049 preserves baseline tuplets, tremolo and grace tie semantics") {
    using namespace jm_test;
    TimeFixture fx;
    const auto c=pitch(Letter::C,0,5);
    auto roots=fx.d.fill(fx.flow,fx.flute_staff,fx.bar(0),
        {tuplet(3,2,nv(eighth),{chord(nv(eighth),{c}),chord(nv(eighth),{c}),chord(nv(eighth),{c})}),
         tremolo(3,chord(nv(half),{c}),chord(nv(half),{c})),
         with_grace(chord(nv(quarter),{c}),GracePosition::after,{chord(nv(eighth),{c})})});
    const auto next=fx.d.fill(fx.flow,fx.flute_staff,fx.bar(1),
        {with_grace(chord(nv(quarter),{c}),GracePosition::before,{chord(nv(eighth),{c})}),
         chord(nv(quarter),{c}),chord(nv(half),{c})});
    const Score& s=fx.d.score;
    REQUIRE(valid_all(s));
    const auto tuple=s.children(roots[0],Slot::tuplet_items);
    const auto trem=s.children(roots[1],Slot::tremolo_items);
    const Id ag=s.children(roots[2],Slot::event_grace_groups).front();
    const Id after=s.children(ag,Slot::grace_events).front();
    const Id bg=s.children(next[0],Slot::event_grace_groups).front();
    const Id before=s.children(bg,Slot::grace_events).front();
    std::vector<Id> events{tuple[0],tuple[1],tuple[2],trem[0],trem[1],roots[2],after,
                           before,next[0],next[1],next[2]};
    for(Id a:events)
        for(Id b:events) {
            if(a==b) continue;
            const Id source=first_note(s,a), target=first_note(s,b);
            check_candidate(s,source,target,exact_adjacency(s,source,target));
        }
}

TEST_CASE("SPEC-021-R-049 incoming tie is cleared on a changed target pitch and undo restores chain") {
    auto d=rtest::doc("4/4",2);
    rtest::fill(d,0,0,1,"2C4 2C4~");
    rtest::fill(d,0,1,1,"2C4 2C4");
    const Id tied=first_note(d.score,item(d,d.score,0,0,1));
    const Id target=first_note(d.score,item(d,d.score,0,1,0));
    REQUIRE(d.score.find(tied)->get<NoteData>().tie_target==target);
    std::vector<Primitive> ps{make_set(d.score,target,Property::note_pitch,rtest::pitch("D4")).value()};
    const Score after=apply_all(d.score,ps).value();
    const InputState is;
    const Selection sel;
    const std::map<std::string,std::string> none;
    const CommandContext cc{d.score,sel,is,none,none};
    const StageContext sc{d.score,after,cc};
    REQUIRE(input::tie_repair_stage()(sc,ps));
    REQUIRE(ps.size()==2);
    const Score repaired=apply_all(d.score,ps).value();
    CHECK_FALSE(repaired.find(tied)->get<NoteData>().tie_target.is_valid());
    REQUIRE(validate_all(repaired).has_value());
    // Actual input pipeline overwrites the tied target and its ordinary
    // history transaction restores the original snapshot and edited state.
    itest::Session session(d.score);
    session.selection=single(item(d,d.score,0,1,0));
    REQUIRE(session.cmd("input.start",{{"mode","overwrite"},{"concertView","on"}}));
    REQUIRE(session.key("d2"));
    REQUIRE(session.key("D"));
    const auto edited=session.score();
    REQUIRE(validate_all(edited).has_value());
    REQUIRE(session.run->editor->undo());
    CHECK(Harness::dump_of(session.score())==Harness::dump_of(d.score));
    REQUIRE(session.run->editor->redo());
    CHECK(Harness::dump_of(session.score())==Harness::dump_of(edited));
}

TEST_CASE("SPEC-021-R-205 R-219 dense tied-bar note entry phase timings", "[benchmark][input-tie]") {
    // Descriptive measurement, not a reference machine acceptance gate.
    const bool full=std::getenv("JUBELLE_DOT_TIE_FULL")!=nullptr;
    const std::size_t count=full?20:4;
    constexpr std::size_t warmup=2;
    auto g=jm_perf::orch_like(full?40:8,full?37:8,full?300:24);
    const auto bars=g.score.children(g.flow,Slot::flow_bars);
    const std::size_t bar=(bars.size()/2/4)*4;
    const Id voice=g.voices[0][bar];
    const Id target=g.score.children(voice,Slot::voice_items)[9];
    const auto old=first_note(g.score,target);
    const std::string letter=g.score.find(old)->get<NoteData>().pitch.letter()==Letter::C?"D":"C";
    itest::Session session(g.score);
    auto stages=input::stages();
    auto repair=stages.reference_repair;
    using Clock=std::chrono::steady_clock;
    std::vector<double> stage_us,entry_us;
    bool record=false;
    stages.reference_repair=[&](const StageContext& context,std::vector<Primitive>& ps) {
        const auto t=Clock::now();
        auto result=repair(context,ps);
        if(record) stage_us.push_back(std::chrono::duration<double,std::micro>(Clock::now()-t).count());
        return result;
    };
    session.pipeline=std::make_unique<Pipeline>(session.registry,*session.run->editor,std::move(stages));
    for(std::size_t i=0;i<count+warmup;++i) {
        session.input={};
        session.selection=single(target);
        REQUIRE(session.cmd("input.start",{{"mode","overwrite"},{"concertView","on"}}));
        REQUIRE(session.key("d8"));
        const auto before=session.run->editor->history().current();
        record=i>=warmup;
        const auto t=Clock::now();
        REQUIRE(session.key(letter));
        if(record) entry_us.push_back(std::chrono::duration<double,std::micro>(Clock::now()-t).count());
        record=false;
        REQUIRE(session.run->editor->history().current()!=before);
        const Score edited=session.score();
        CHECK(edited.find(first_note(edited,edited.children(voice,Slot::voice_items)[9]))->get<NoteData>().pitch.letter()==
              (letter=="C"?Letter::C:Letter::D));
        if(i==warmup) REQUIRE(validate_complete(edited).has_value());
        REQUIRE(session.run->editor->undo());
        if(i==warmup) {
            CHECK(canonically_equal(session.score(),g.score,CompareAllocator::no,CompareSaveStamps::no));
            REQUIRE(session.run->editor->redo());
            CHECK(canonically_equal(session.score(),edited,CompareAllocator::no,CompareSaveStamps::no));
            REQUIRE(session.run->editor->undo());
        }
    }
    REQUIRE(stage_us.size()==count);
    REQUIRE(entry_us.size()==count);
    auto report=[](const char* name,std::vector<double> values) {
        std::sort(values.begin(),values.end());
        const auto n=values.size();
        std::cout<<std::fixed<<std::setprecision(2)<<name<<" samples="<<n
                 <<" median_us="<<values[(n+1)/2-1]<<" p95_us="<<values[(95*n+99)/100-1]
                 <<" max_us="<<values.back()<<'\n';
    };
    std::cout<<"ORCH staff="<<g.staves.size()<<" bars="<<bars.size()<<" notes="<<g.notes<<'\n';
    report("reference-repair",stage_us);
    report("note-entry",entry_us);
}
