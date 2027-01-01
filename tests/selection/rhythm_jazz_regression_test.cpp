// ENV-I, independent synthetic arranging regression tests.
// Fixture construction reused from the earlier independent Dot chord-position suite.
// New synthetic fixtures and expected values derived from SPEC-001 R-041/R-052/R-067 and SPEC-023 R-65/R-68/R-166.
#include "jubelle/selection/selection.h"
#include "jubelle/model/validate.h"
#include "jubelle/model/dump.h"

#include <catch2/catch_test_macros.hpp>
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <numeric>
#include <string>
#include <tuple>
#include <unordered_map>

using namespace jubelle;
using namespace jubelle::model;
using namespace jubelle::selection;
namespace {
template<class R> auto take(R result) {
    REQUIRE(result.has_value());
    return std::move(*result);
}
Rational ratio(std::int64_t n, std::int64_t d) { return take(Rational::make(n,d)); }
SpelledPitch p(Letter letter, int oct, int alter=0) {
    return take(SpelledPitch::make(letter,Rational::integer(alter),oct));
}
using L=Letter;
using B=core::BaseValue;
struct Section { Id player, instrument, staff, timeline; };
struct Voicing { Id event; std::vector<Id> low_to_high; };
struct ScoreBuilder {
    Score::Parts parts;
    std::unordered_map<std::uint64_t,std::size_t> positions;
    Id flow, layout;
    std::array<Section,3> sections;
    std::vector<Id> bars;
    Id add(Id parent,Slot slot,ObjectData object) {
        Id id=take(parts.allocator.allocate());
        if (parent.is_valid()) {
            auto* children=children_of(parts.objects.at(positions.at(parent.value())).data,slot);
            REQUIRE(children!=nullptr); children->push_back(id);
        } else parts.root_children[root_slot_index(slot)].push_back(id);
        positions.emplace(id.value(),parts.objects.size());
        parts.objects.push_back({id,parent,slot,std::move(object)});
        return id;
    }
    template<class T> T& data(Id id) { return std::get<T>(parts.objects.at(positions.at(id.value())).data); }
    explicit ScoreBuilder(unsigned measures) {
        parts.document_id=DocumentId::from_random_bytes({});
        constexpr std::array names{"Trumpet Section","Alto Saxophone","Baritone Saxophone"};
        constexpr std::array type{"brass.trumpet","woodwind.alto_saxophone","woodwind.baritone_saxophone"};
        constexpr std::array steps{-1,-5,-12};
        constexpr std::array semis{-2,-9,-21};
        FlowData flow_data;
        for (std::size_t i=0;i<sections.size();++i) {
            PlayerData player; player.name_full=names[i]; player.name_short=names[i];
            auto& sec=sections[i]; sec.player=add({},Slot::score_players,player);
            InstrumentData instrument; instrument.type_id=type[i];
            instrument.name_full=names[i]; instrument.name_short=names[i];
            instrument.family=i==0?InstrumentFamily::brass:InstrumentFamily::woodwind;
            instrument.transposition=SpelledInterval::make(steps[i],Rational::integer(semis[i]));
            sec.instrument=add(sec.player,Slot::player_instruments,instrument);
            sec.staff=add(sec.instrument,Slot::instrument_staves,StaffData{});
            flow_data.players.push_back(sec.player);
        }
        flow=add({},Slot::score_flows,flow_data);
        for(unsigned i=0;i<measures;++i) bars.push_back(add(flow,Slot::flow_bars,BarData{}));
        MeterChangeData meter; meter.position.bar=bars.front(); add(flow,Slot::flow_meter_changes,meter);
        KeyChangeData key; key.position.bar=bars.front(); add(flow,Slot::flow_key_changes,key);
        TempoMarkData tempo; tempo.position.bar=bars.front(); add(flow,Slot::flow_tempo_marks,tempo);
        for(auto& sec:sections) {
            InstrumentChangeData change; change.player=sec.player; change.instrument=sec.instrument;
            change.position.bar=bars.front(); add(flow,Slot::flow_instrument_changes,change);
            StaffTimelineData timeline; timeline.staff=sec.staff;
            sec.timeline=add(flow,Slot::flow_staff_timelines,timeline);
        }
        LayoutData full; full.kind=LayoutKind::full_score; full.name="Score";
        for(const auto& sec:sections) full.players.push_back(sec.player);
        layout=add({},Slot::score_layouts,full);
        add(layout,Slot::layout_condensing_settings,CondensingSettingsData{});
        for(const auto& sec:sections) {
            LayoutData part; part.kind=LayoutKind::part; part.players={sec.player};
            part.name="Player "+std::to_string(sec.player.value());
            Id id=add({},Slot::score_layouts,part);
            add(id,Slot::layout_condensing_settings,CondensingSettingsData{});
        }
    }
    Id voice(std::size_t sec,std::size_t bar,std::int64_t number=1) {
        const Id timeline=sections[sec].timeline;
        Id cell;
        for(Id id:data<StaffTimelineData>(timeline).cells) if(data<CellData>(id).bar==bars[bar]) cell=id;
        if(!cell.is_valid()) { CellData c; c.bar=bars[bar]; cell=add(timeline,Slot::timeline_cells,c); }
        VoiceData v; v.number=number; return add(cell,Slot::cell_voices,v);
    }
    Id event(Id parent,Slot slot,B base,bool rest=false,std::int64_t dots=0) {
        EventData e; e.value={base,dots}; e.variant=rest?EventVariant::rest:EventVariant::chord;
        return add(parent,slot,e);
    }
    // The caller supplies the pitches in independently known low-to-high
    // order; entry is deliberately permuted. No implementation ranking helper.
    Voicing chord(Id parent,Slot slot,B base,const std::vector<SpelledPitch>& low,
                 const std::vector<unsigned>& entry) {
        REQUIRE(low.size()==entry.size());
        Voicing result{event(parent,slot,base),std::vector<Id>(low.size())};
        for(auto rank:entry) {
            REQUIRE((rank<low.size() && !result.low_to_high[rank].is_valid()));
            NoteData n; n.pitch=low[rank];
            result.low_to_high[rank]=add(result.event,Slot::event_notes,n);
        }
        return result;
    }
    void mark(Id event,ArticulationKind kind) {
        AttachmentData a; a.content=Articulation{kind}; add(event,Slot::event_attachments,a);
    }
    Score score() const {
        auto s=take(Score::from_parts(parts));
        auto violations=take(find_document_violations(s));
        for(const auto& v:violations) std::cerr<<v.invariant.view()<<" @"<<v.object.value()<<": "<<v.what.view()<<'\n';
        REQUIRE(violations.empty());
        return s;
    }
    View view(bool hide_bari=false) const {
        View v{77,layout,{},{}};
        for(const auto& sec:sections) v.staff_order.push_back(sec.staff);
        v.visible_staves=v.staff_order; if(hide_bari) v.visible_staves.pop_back(); return v;
    }
};
struct RhythmStudy {
    ScoreBuilder b{2};
    Voicing lead, following, plain, previous, next_bar;
    std::array<Voicing,5> inner;
    Voicing before_a, before_b, after_a, before_bar;
    Id turn_attachment;
    Voicing chord(Id parent, Slot slot, B value, L letter) {
        return b.chord(parent,slot,value,{p(letter,4)},{0});
    }
    Id jazz(Id event, JazzKind kind, std::optional<TurnWidth> width = {},
            std::optional<TurnStart> start = {}, std::optional<Rational> speed = {}) {
        JazzArticulation marking;
        marking.kind=kind;
        marking.turn_width=width;
        marking.turn_start=start;
        marking.turn_speed=speed;
        AttachmentData a;
        a.content=marking;
        return b.add(event,Slot::event_attachments,a);
    }
    Id grace(Id parent, GracePosition pos, GraceKind kind) {
        GraceGroupData g;
        g.position=pos;
        g.kind=kind;
        return b.add(parent,Slot::event_grace_groups,g);
    }
    RhythmStudy() {
        auto v=b.voice(0,0);
        auto outer=b.add(v,Slot::voice_items,TupletData{});
        lead=chord(outer,Slot::tuplet_items,B::eighth,L::F);
        TupletData t;
        t.actual=5; t.normal=4; t.unit={B::n16th,0};
        auto nested=b.add(outer,Slot::tuplet_items,t);
        for(auto& e:inner) e=chord(nested,Slot::tuplet_items,B::n16th,L::G);
        following=chord(v,Slot::voice_items,B::quarter,L::A);
        plain=chord(v,Slot::voice_items,B::quarter,L::B);
        previous=chord(v,Slot::voice_items,B::quarter,L::C);
        auto v2=b.voice(0,1);
        next_bar=chord(v2,Slot::voice_items,B::whole,L::C);
        auto group=grace(inner[0].event,GracePosition::before,GraceKind::acciaccatura);
        before_a=chord(group,Slot::grace_events,B::eighth,L::D);
        before_b=chord(group,Slot::grace_events,B::n16th,L::E);
        after_a=chord(grace(previous.event,GracePosition::after,GraceKind::appoggiatura),
                      Slot::grace_events,B::eighth,L::F);
        before_bar=chord(grace(next_bar.event,GracePosition::before,GraceKind::acciaccatura),
                         Slot::grace_events,B::eighth,L::G);
        turn_attachment=jazz(lead.event,JazzKind::jazz_turn,TurnWidth::half_step,
                             TurnStart::on_beat,ratio(7,2));
        jazz(inner[1].event,JazzKind::jazz_turn,TurnWidth::whole_step,
             TurnStart::before_beat,Rational::integer(5));
        jazz(inner[2].event,JazzKind::shake);
        jazz(following.event,JazzKind::valve_trill);
        jazz(before_a.event,JazzKind::shake);
        jazz(before_b.event,JazzKind::jazz_turn);
        jazz(after_a.event,JazzKind::shake);
        jazz(before_bar.event,JazzKind::jazz_turn);
        AttachmentData classic;
        Ornament ornament; ornament.kind=OrnamentKind::inverted_turn; classic.content=ornament;
        b.add(plain.event,Slot::event_attachments,classic);
    }
};
void matches(const Index& index,const Query& q,std::vector<Id> expected) {
    auto got=index.evaluate(q,index.clear());
    REQUIRE(got.valid());
    std::sort(got.matches.begin(),got.matches.end());
    std::sort(expected.begin(),expected.end());
    CHECK(got.matches==expected);
}
Id note(const Voicing& e) {return e.low_to_high.front();}
} // namespace

TEST_CASE("SPEC-001-R-067 SPEC-023-R-65 C7 jazz markings retain modifiers and distinguish nested rhythmic owners") {
    RhythmStudy f;
    auto score=f.b.score();
    auto dump=take(canonical_dump(score));
    auto idx=take(Index::build(score,12,f.b.view()));
    auto obj=score.find(f.turn_attachment);
    REQUIRE(obj);
    const auto& mark=alt_get<JazzArticulation>(obj->get<AttachmentData>().content);
    CHECK(mark.kind==JazzKind::jazz_turn);
    CHECK(mark.turn_width==TurnWidth::half_step);
    CHECK(mark.turn_start==TurnStart::on_beat);
    CHECK(mark.turn_speed==ratio(7,2));
    Query q;
    q.criteria={{JazzMarkingCriterion{{JazzKind::jazz_turn}}}};
    matches(idx,q,{note(f.lead),note(f.inner[1])});
    q.criteria.push_back({TupletCriterion{std::pair<std::int64_t,std::int64_t>{5,4}}});
    matches(idx,q,{note(f.inner[1])});
    q.criteria[0]={JazzMarkingCriterion{{JazzKind::shake}}};
    matches(idx,q,{note(f.inner[2])});
    q.criteria[1].negated=true;
    matches(idx,q,{});
    q.criteria={{JazzMarkingCriterion{{JazzKind::jazz_turn}}},{GraceCriterion{true}}};
    matches(idx,q,{note(f.before_b),note(f.before_bar)});
    q.criteria[0]={JazzMarkingCriterion{{JazzKind::shake}}};
    matches(idx,q,{note(f.before_a),note(f.after_a)});
    q.criteria.push_back({GracePositionCriterion{GracePosition::after}});
    matches(idx,q,{note(f.after_a)});
    q.scope.bars={f.b.bars[1]};
    matches(idx,q,{});
    q.scope.bars={f.b.bars[0]};
    matches(idx,q,{note(f.after_a)});
    CHECK(take(canonical_dump(score))==dump);
}

TEST_CASE("SPEC-001-R-041 SPEC-001-R-052 SPEC-023-R-68 R-166 nested tuplet time and grace boundary search") {
    RhythmStudy f;
    auto score=f.b.score();
    auto content=take(ContentIndex::build(score));
    auto place=[&](const Voicing& v) {
        auto result=content.find(v.event);
        REQUIRE(result);
        return *result;
    };
    CHECK(place(f.lead).duration==ratio(1,12));
    for(std::size_t i=0;i<f.inner.size();++i) {
        CHECK(place(f.inner[i]).duration==ratio(1,30));
        CHECK(place(f.inner[i]).flow_start==ratio(5+2*static_cast<std::int64_t>(i),60));
    }
    CHECK(place(f.following).flow_start==ratio(1,4));
    CHECK(place(f.before_a).duration==Rational{});
    CHECK(place(f.before_b).duration==Rational{});
    CHECK(place(f.before_a).flow_start==ratio(1,12));
    CHECK(place(f.before_b).flow_start==ratio(1,12));
    CHECK(place(f.before_a).grace_slot<place(f.before_b).grace_slot);
    CHECK(place(f.after_a).flow_start==Rational::integer(1));
    CHECK(place(f.before_bar).flow_start==Rational::integer(1));
    CHECK(place(f.after_a).grace_slot<place(f.before_bar).grace_slot);
    auto idx=take(Index::build(score,13,f.b.view()));
    Query q;
    q.criteria={{ValueCriterion{{{B::eighth,0}}}}};
    matches(idx,q,{note(f.lead)});
    q.criteria={{LengthCriterion{Relation::less,{ratio(1,8)}}}};
    std::vector<Id> short_notes{note(f.lead)};
    std::vector<Id> inner_notes;
    for(auto& e:f.inner) {short_notes.push_back(note(e)); inner_notes.push_back(note(e));}
    matches(idx,q,short_notes);
    q.criteria={{LengthCriterion{Relation::equal,{ratio(1,30)}}}};
    matches(idx,q,inner_notes);
    q.criteria={{TupletCriterion{std::pair<std::int64_t,std::int64_t>{3,2}}}};
    matches(idx,q,short_notes);
    q.criteria={{TupletCriterion{std::pair<std::int64_t,std::int64_t>{5,4}}}};
    matches(idx,q,inner_notes);
    q.criteria={{GraceCriterion{true}},{LengthCriterion{Relation::greater,{ratio(1,8)}},true}};
    matches(idx,q,{});
    q.criteria={{GraceCriterion{true}},{ValueCriterion{{{B::eighth,0}}}}};
    matches(idx,q,{note(f.before_a),note(f.after_a),note(f.before_bar)});
    q.criteria={{GraceCriterion{true}}};
    auto first=idx.find_next(q,idx.clear(),Direction::next,{});
    REQUIRE(first.valid());
    REQUIRE(first.matches==std::vector<Id>{note(f.before_a)});
    auto second=idx.find_next(q,idx.clear(),Direction::next,note(f.before_a));
    REQUIRE(second.valid());
    CHECK(second.matches==std::vector<Id>{note(f.before_b)});
}

TEST_CASE("SPEC-001-R-042 SPEC-023-R-68 four nested tuplet levels use exact logical time") {
    ScoreBuilder b{1};
    const Id voice=b.voice(0,0);
    Id outer=b.add(voice,Slot::voice_items,TupletData{});
    std::vector<Voicing> chords;
    for(int level=0;level<3;++level) {
        chords.push_back(b.chord(outer,Slot::tuplet_items,B::eighth,{p(L::A,4)},{0}));
        outer=b.add(outer,Slot::tuplet_items,TupletData{});
    }
    for(int n=0;n<3;++n)
        chords.push_back(b.chord(outer,Slot::tuplet_items,B::eighth,{p(L::B,4)},{0}));
    b.event(voice,Slot::voice_items,B::half,true,1);
    auto score=b.score();
    auto content=take(ContentIndex::build(score));
    const std::array<Rational,6> durations{
        ratio(1,12),ratio(1,18),ratio(1,27),ratio(2,81),ratio(2,81),ratio(2,81)};
    Rational offset;
    for(std::size_t i=0;i<chords.size();++i) {
        const auto* place=content.find(chords[i].event);
        REQUIRE(place);
        CHECK(place->flow_start==offset);
        CHECK(place->duration==durations[i]);
        offset=take(offset.add(durations[i]));
    }
    CHECK(offset==ratio(1,4));
    auto idx=take(Index::build(score,14,b.view()));
    Query q;
    q.criteria={{LengthCriterion{Relation::equal,{ratio(2,81)}}}};
    matches(idx,q,{note(chords[3]),note(chords[4]),note(chords[5])});
    q.criteria={{ValueCriterion{{{B::eighth,0}}}}};
    std::vector<Id> expected;
    for(auto& c:chords) expected.push_back(note(c));
    matches(idx,q,expected);
}
