// Synthetic independent C10/C11/C13/C19/C22 regression fixtures.
#include "jubelle/selection/selection.h"
#include "jubelle/model/validate.h"
#include "jubelle/model/dump.h"
#include <algorithm>
#include <array>
#include <cstdlib>
#include <iostream>
#include <map>
#include <string>

using namespace jubelle;
using namespace jubelle::model;
using namespace jubelle::selection;
namespace {
std::size_t checks{};
#define CHECK(x) do { ++checks; if (!(x)) { std::cerr<<__LINE__<<": "<<#x<<'\n'; std::exit(1); } } while(false)
template<class R> auto take(R x) { CHECK(x.has_value()); return std::move(*x); }
using L=Letter;
using B=core::BaseValue;
SpelledPitch pitch(L letter,int octave) { return take(SpelledPitch::make(letter,{},octave)); }
struct Fixture {
    Score::Parts parts;
    std::map<Id,std::size_t> locations;
    std::array<Id,3> players,staves,timelines;
    Id flow,bar,layout;
    Id tr1,tr2,tr3,tr4,normal,x,diamond,normal_hidden,mark,dynamic,slur,swing;
    Id before_a,before_b,after_a,after_b;
    Id before_event,after_event;
    Id guitar_high,guitar_low,guitar_middle,guitar_unknown,guitar_rest;
    Id snare,hat,kick,rim,custom,override_head;
    Id add(Id parent,Slot slot,ObjectData object) {
        Id id=take(parts.allocator.allocate());
        if(parent.is_valid()) {
            auto* list=children_of(parts.objects.at(locations.at(parent)).data,slot);
            CHECK(list); list->push_back(id);
        } else parts.root_children[root_slot_index(slot)].push_back(id);
        locations.emplace(id,parts.objects.size());
        parts.objects.push_back({id,parent,slot,std::move(object)});
        return id;
    }
    template<class T> T& data(Id id) { return std::get<T>(parts.objects.at(locations.at(id)).data); }
    Id event(Id parent,Slot slot=Slot::voice_items,B base=B::quarter,bool rest=false) {
        EventData e; e.variant=rest?EventVariant::rest:EventVariant::chord; e.value={base,0};
        return add(parent,slot,e);
    }
    Id note(Id e,SpelledPitch pitch_value,std::optional<std::string> head={},bool parentheses=false,
            std::optional<std::int64_t> string={}) {
        NoteData n; n.pitch=pitch_value; n.notehead=std::move(head);
        n.parenthesised=parentheses; n.string_index=string;
        return add(e,Slot::event_notes,n);
    }
    std::pair<Id,Id> grace(Id principal,GraceKind kind,GracePosition pos) {
        GraceGroupData group; group.kind=kind; group.position=pos;
        Id g=add(principal,Slot::event_grace_groups,group);
        Id ge=event(g,Slot::grace_events,B::eighth);
        return {ge,note(ge,pitch(L::A,4))};
    }
    Id drum(Id e,Id component,Id variant={},std::optional<std::string> head={}) {
        NoteData n; n.kind=PitchKind::unpitched; n.component=component; n.variant=variant;
        n.notehead=std::move(head); return add(e,Slot::event_notes,n);
    }
    Fixture() {
        parts.document_id=DocumentId::from_random_bytes({});
        TuningData tuning; tuning.strings={{pitch(L::E,4),0},{pitch(L::B,3),0},
            {pitch(L::G,3),0},{pitch(L::D,3),0},{pitch(L::A,2),0},{pitch(L::E,2),0}};
        const Id tuning_id=add({},Slot::score_tunings,tuning);
        const Id kit=add({},Slot::score_drum_kits,DrumKitData{});
        const auto component=[&](const std::string& name,const std::string& glyph,int midi) {
            DrumComponentData c; c.name=name; c.short_name=name; c.notehead=glyph; c.midi_note=midi;
            return add(kit,Slot::kit_components,c);
        };
        const Id s=component("Snare","noteheadBlack",38);
        const Id h=component("Closed hi-hat","noteheadXBlack",42);
        const Id k=component("Kick","noteheadBlack",36);
        const Id other=component("Clav\xc3\xa9","noteheadDiamondBlack",38); // same MIDI as snare, distinct name
        DrumVariantData variant; variant.name="Rim"; variant.notehead="noteheadCircleX"; variant.midi_note=37;
        const Id rim_variant=add(s,Slot::component_variants,variant);
        std::array<Id,3> instruments;
        constexpr std::array names{"Trumpet","Guitar","Drums"};
        constexpr std::array types{"brass.trumpet","plucked.guitar","percussion.drumkit"};
        constexpr std::array families{InstrumentFamily::brass,InstrumentFamily::plucked,InstrumentFamily::percussion};
        for(std::size_t i=0;i<3;++i) {
            PlayerData player; player.name_full=names[i]; player.name_short=names[i];
            players[i]=add({},Slot::score_players,player);
            InstrumentData inst; inst.name_full=names[i]; inst.name_short=names[i]; inst.type_id=types[i]; inst.family=families[i];
            if(i==1) inst.tuning=tuning_id;
            if(i==2) inst.drum_kit=kit;
            instruments[i]=add(players[i],Slot::player_instruments,inst);
            StaffData staff;
            if(i==1) { staff.type.kind=StaffKind::tablature; staff.line_count=6; staff.initial_clef.kind=ClefKind::tab; }
            if(i==2) { staff.type.kind=StaffKind::percussion; staff.initial_clef.kind=ClefKind::percussion; }
            staves[i]=add(instruments[i],Slot::instrument_staves,staff);
        }
        FlowData f; f.players={players.begin(),players.end()};
        flow=add({},Slot::score_flows,f);
        bar=add(flow,Slot::flow_bars,BarData{});
        MeterChangeData meter; meter.position.bar=bar; add(flow,Slot::flow_meter_changes,meter);
        KeyChangeData key; key.position.bar=bar; add(flow,Slot::flow_key_changes,key);
        TempoMarkData tempo; tempo.position.bar=bar; add(flow,Slot::flow_tempo_marks,tempo);
        std::array<Id,3> voices;
        for(std::size_t i=0;i<3;++i) {
            InstrumentChangeData change; change.player=players[i]; change.instrument=instruments[i]; change.position.bar=bar;
            add(flow,Slot::flow_instrument_changes,change);
            StaffTimelineData time; time.staff=staves[i]; timelines[i]=add(flow,Slot::flow_staff_timelines,time);
            CellData cell; cell.bar=bar; Id c=add(timelines[i],Slot::timeline_cells,cell);
            voices[i]=add(c,Slot::cell_voices,VoiceData{});
        }
        tr1=event(voices[0]); normal=note(tr1,pitch(L::C,4));
        tr2=event(voices[0]); x=note(tr2,pitch(L::D,4),"noteheadXBlack",true);
        tr3=event(voices[0]); diamond=note(tr3,pitch(L::E,4),"noteheadDiamondHalf");
        tr4=event(voices[0]); normal_hidden=note(tr4,pitch(L::F,4),"noteheadBlack");
        data<NoteData>(normal_hidden).visible=false; data<EventData>(tr3).visible=false;
        data<NoteData>(diamond).accidental=AccidentalDisplay::courtesy_parentheses; // not a parenthesized note
        AttachmentData a; a.content=Articulation{ArticulationKind::staccato}; a.visible=false;
        mark=add(tr2,Slot::event_attachments,a);
        AttachmentData d; d.content=Dynamic{DynamicKind::mf,{},{},{},{}}; d.position.bar=bar;
        dynamic=add(timelines[0],Slot::timeline_attachments,d);
        SpannerData span; span.content=Slur{}; span.scope=SpannerScope::instrument;
        span.ends.kind=AnchorKind::note; span.ends.start.element=normal; span.ends.end.element=diamond;
        span.visible=false; slur=add(flow,Slot::flow_spanners,span);
        SwingMarkingData sw; sw.position.bar=bar; sw.visible=false;
        swing=add(flow,Slot::flow_swing_markings,sw);
        auto ba=grace(tr1,GraceKind::acciaccatura,GracePosition::before); before_event=ba.first; before_a=ba.second;
        auto aa=grace(tr1,GraceKind::appoggiatura,GracePosition::after); after_event=aa.first; after_a=aa.second;
        before_b=grace(tr2,GraceKind::appoggiatura,GracePosition::before).second;
        after_b=grace(tr2,GraceKind::acciaccatura,GracePosition::after).second;
        // after(tr1) and before(tr2) share exactly the same time.
        auto g=event(voices[1]); guitar_low=note(g,pitch(L::E,2),{},false,5);
        guitar_high=note(g,pitch(L::E,4),{},false,0);
        guitar_unknown=note(event(voices[1]),pitch(L::D,4));
        guitar_middle=note(event(voices[1]),pitch(L::B,3),"noteheadXBlack",false,1);
        guitar_rest=event(voices[1],Slot::voice_items,B::quarter,true);
        data<EventData>(guitar_rest).visible=false;
        auto first=event(voices[2]); kick=drum(first,k); hat=drum(first,h);
        auto second=event(voices[2]); snare=drum(second,s); custom=drum(second,other);
        rim=drum(event(voices[2]),s,rim_variant);
        override_head=drum(event(voices[2]),h,{},"noteheadBlack");
        LayoutData full; full.kind=LayoutKind::full_score; full.name="Full"; full.players={players.begin(),players.end()};
        layout=add({},Slot::score_layouts,full);
        add(layout,Slot::layout_condensing_settings,CondensingSettingsData{});
        for(auto p:players) {
            LayoutData part; part.kind=LayoutKind::part; part.players={p}; part.name="Part "+std::to_string(p.value());
            const auto l=add({},Slot::score_layouts,part);
            add(l,Slot::layout_condensing_settings,CondensingSettingsData{});
        }
    }
    Score score() const {
        auto result=take(Score::from_parts(parts));
        auto issues=take(find_document_violations(result));
        for(const auto& issue:issues) std::cerr<<issue.invariant.view()<<": "<<issue.what.view()<<'\n';
        CHECK(issues.empty()); return result;
    }
    View view(bool hidden=false) const {
        View v{3,layout,{staves.begin(),staves.end()},{staves.begin(),staves.end()}};
        if(hidden) v.visible_staves.pop_back();
        return v;
    }
};
Query query(CriterionValue c,bool negated=false,Target t=Target::notes) {
    Query q; q.target=t; q.criteria={{std::move(c),negated}}; return q;
}
void expect(const Index& index,const Query& q,std::vector<Id> expected) {
    auto result=index.evaluate(q,index.clear());
    CHECK(result.valid());
    std::sort(expected.begin(),expected.end()); std::sort(result.matches.begin(),result.matches.end());
    CHECK(result.matches==expected);
}
void invalid(const Index& index,const Query& q) {
    auto r=index.evaluate(q,index.clear()); CHECK(!r.valid()); CHECK(r.matches.empty());
}
void head_and_visibility(const Fixture& f,const Index& idx) {
    expect(idx,query(NoteheadCriterion{{"x"}}),{f.x,f.guitar_middle,f.hat});
    expect(idx,query(NoteheadCriterion{{"noteheadXBlack"}}),{f.x,f.guitar_middle,f.hat});
    expect(idx,query(NoteheadCriterion{{"diamond","circle-x"}}),{f.diamond,f.custom,f.rim});
    expect(idx,query(NoteheadCriterion{{"normal"}}),{f.normal,f.normal_hidden,f.guitar_high,f.guitar_low,
        f.guitar_unknown,f.kick,f.snare,f.override_head});
    expect(idx,query(NoteheadCriterion{{"auto"}}),{f.normal,f.guitar_high,f.guitar_low,f.guitar_unknown,
        f.kick,f.hat,f.snare,f.custom,f.rim});
    expect(idx,query(ParenthesizedCriterion{}),{f.x}); // courtesy accidental is not this flag
    auto q=query(NoteheadCriterion{{"x"}}); q.criteria.push_back({ParenthesizedCriterion{false}});
    expect(idx,q,{f.guitar_middle,f.hat});
    q=query(NoteheadCriterion{{"diamond"}},true); q.scope.players={f.players[0]};
    expect(idx,q,{f.normal,f.x,f.normal_hidden});
    invalid(idx,query(NoteheadCriterion{{}}));
    invalid(idx,query(NoteheadCriterion{{"not-a-kind"}}));
    invalid(idx,query(NoteheadCriterion{{"normal"}},false,Target::rests));
    invalid(idx,query(ParenthesizedCriterion{},false,Target::chords));
    expect(idx,query(VisibilityCriterion{false}),{f.normal_hidden});
    // Own flag: hidden event does not alter the note's stored visible flag.
    q=query(VisibilityCriterion{true}); q.scope.players={f.players[0]};
    expect(idx,q,{f.normal,f.x,f.diamond});
    expect(idx,query(VisibilityCriterion{false},false,Target::chords),{f.tr3});
    expect(idx,query(VisibilityCriterion{false},false,Target::articulations),{f.mark});
    expect(idx,query(VisibilityCriterion{true},true,Target::any),{f.normal_hidden,f.tr3,f.mark,f.slur,f.swing,f.guitar_rest});
    expect(idx,query(VisibilityCriterion{false},false,Target::rests),{f.guitar_rest});
    expect(idx,query(VisibilityCriterion{true},false,Target::dynamics),{f.dynamic});
    auto hidden=take(Index::build(f.score(),1,f.view(true)));
    q=query(VisibilityCriterion{true}); q.scope.players={f.players[2]};
    auto r=hidden.evaluate(q,hidden.clear()); CHECK(r.valid()&&r.count()==6&&r.hidden==6);
    // Ordinary visible flag does not grant permission to enter hidden staff.
    q.scope.players.clear(); expect(hidden,q,{f.normal,f.x,f.diamond,f.guitar_low,f.guitar_high,f.guitar_middle,f.guitar_unknown});
    q=query(VisibilityCriterion{false}); q.scope.current_selection=true;
    expect(idx,q,{}); // no selection
}
void grace_filters(const Fixture& f,const Index& idx) {
    expect(idx,query(GraceKindCriterion{{GraceKind::acciaccatura}}),{f.before_a,f.after_b});
    expect(idx,query(GraceKindCriterion{{GraceKind::appoggiatura}}),{f.after_a,f.before_b});
    expect(idx,query(GraceKindCriterion{{GraceKind::acciaccatura,GraceKind::appoggiatura}}),
        {f.before_a,f.after_a,f.before_b,f.after_b});
    expect(idx,query(GracePositionCriterion{GracePosition::before}),{f.before_a,f.before_b});
    expect(idx,query(GracePositionCriterion{GracePosition::after}),{f.after_a,f.after_b});
    auto q=query(GracePositionCriterion{GracePosition::after},false,Target::chords);
    q.criteria.push_back({GraceKindCriterion{{GraceKind::appoggiatura}}});
    expect(idx,q,{f.after_event});
    q=query(GraceCriterion{true}); q.criteria.push_back({GracePositionCriterion{GracePosition::after},true});
    expect(idx,q,{f.before_a,f.before_b});
    expect(idx,query(GracePositionCriterion{GracePosition::before},true),{});
    q=query(GracePositionCriterion{GracePosition::before});
    q.criteria.push_back({LengthCriterion{Relation::less,{take(Rational::make(1,8))}}});
    expect(idx,q,{});
    q.criteria.back().negated=true; expect(idx,q,{});
    q=query(GraceKindCriterion{{GraceKind::acciaccatura}}); q.criteria.push_back({ValueCriterion{{{B::eighth,0}}}});
    expect(idx,q,{f.before_a,f.after_b});
    invalid(idx,query(GraceKindCriterion{{}}));
    invalid(idx,query(GracePositionCriterion{static_cast<GracePosition>(99)}));
    invalid(idx,query(GraceKindCriterion{{static_cast<GraceKind>(99)}}));
    invalid(idx,query(GracePositionCriterion{GracePosition::before},false,Target::rests));
}
void grace_bar_boundary() {
    Fixture f;
    const Id bar2=f.add(f.flow,Slot::flow_bars,BarData{});
    const auto after=f.grace(f.tr4,GraceKind::acciaccatura,GracePosition::after).second;
    CellData cell; cell.bar=bar2;
    const Id c=f.add(f.timelines[0],Slot::timeline_cells,cell);
    const Id voice=f.add(c,Slot::cell_voices,VoiceData{});
    const Id event=f.event(voice,Slot::voice_items,B::whole);
    f.note(event,pitch(L::G,4));
    const auto before=f.grace(event,GraceKind::appoggiatura,GracePosition::before).second;
    auto index=take(Index::build(f.score(),1,f.view()));
    auto q=query(GracePositionCriterion{GracePosition::after});
    q.scope.bars={f.bar};
    expect(index,q,{f.after_a,f.after_b,after});
    q.scope.bars={bar2}; expect(index,q,{});
    q=query(GracePositionCriterion{GracePosition::before});
    q.scope.bars={bar2}; expect(index,q,{before});
}
void strings_and_percussion(const Fixture& f,const Index& idx) {
    expect(idx,query(StringNumberCriterion{{1}}),{f.guitar_high});
    expect(idx,query(StringNumberCriterion{{1,6}}),{f.guitar_high,f.guitar_low});
    expect(idx,query(StringNumberCriterion{{1}},true),{f.guitar_low,f.guitar_middle});
    expect(idx,query(StringNumberCriterion{{16}}),{}); // valid number, absent in this tuning
    auto q=query(StringNumberCriterion{{2}}); q.criteria.push_back({NoteheadCriterion{{"x"}}});
    expect(idx,q,{f.guitar_middle});
    invalid(idx,query(StringNumberCriterion{{0}}));
    invalid(idx,query(StringNumberCriterion{{17}}));
    invalid(idx,query(StringNumberCriterion{{}}));
    invalid(idx,query(StringNumberCriterion{{1}},false,Target::chords));
    expect(idx,query(PercussionComponentCriterion{{"Snare"}}),{f.snare,f.rim});
    expect(idx,query(PercussionComponentCriterion{{"Closed hi-hat","Kick"}}),{f.hat,f.kick,f.override_head});
    expect(idx,query(PercussionComponentCriterion{{"Clav\xc3\xa9"}}),{f.custom});
    expect(idx,query(PercussionComponentCriterion{{"Snare"}},true),{f.hat,f.kick,f.custom,f.override_head});
    expect(idx,query(PercussionComponentCriterion{{"Rim"}}),{}); // variant name is not component
    expect(idx,query(PercussionComponentCriterion{{"snare"}}),{}); // literal names (provisional)
    expect(idx,query(PercussionComponentCriterion{{"Missing"}}),{});
    q=query(PercussionComponentCriterion{{"Snare"}}); q.criteria.push_back({NoteheadCriterion{{"circle-x"}}});
    expect(idx,q,{f.rim});
    q=query(PercussionComponentCriterion{{"Snare"}}); q.scope.players={f.players[0]}; expect(idx,q,{});
    invalid(idx,query(PercussionComponentCriterion{{""}}));
    invalid(idx,query(PercussionComponentCriterion{{"\xc0\xaf"}})); // invalid UTF-8
    invalid(idx,query(PercussionComponentCriterion{{std::string("a\0b",3)}}));
    invalid(idx,query(PercussionComponentCriterion{{"Snare"}},false,Target::pitched_notes));
    q=query(PercussionComponentCriterion{{"Snare"}});
    auto first=idx.find_next(q,idx.clear(),Direction::next);
    CHECK(first.valid()&&first.matches==std::vector<Id>{f.snare});
    auto next=idx.find_next(q,idx.clear(),Direction::next,f.snare);
    CHECK(next.matches==std::vector<Id>{f.rim});
    CHECK(idx.find_next(q,idx.clear(),Direction::previous,f.rim).matches==std::vector<Id>{f.snare});
    auto sel=idx.apply(q,idx.clear(),Combination::replace);
    CHECK(sel.report.valid()&&sel.selection.ids().size()==2);
    q.scope.current_selection=true;
    auto only=take(idx.single(f.rim));
    CHECK(idx.evaluate(q,only).matches==std::vector<Id>{f.rim});
}
}
int main() {
    Fixture f; auto score=f.score(); const auto original=take(canonical_dump(score));
    const auto index=take(Index::build(score,1,f.view()));
    head_and_visibility(f,index); grace_filters(f,index); strings_and_percussion(f,index); grace_bar_boundary();
    CHECK(original==take(canonical_dump(score)));
    std::cout<<"Five selection filters passed ("<<checks<<" assertions)\n";
}
