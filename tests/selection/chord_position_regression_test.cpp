// ENV-I, independent synthetic arranging regression tests.
// SPEC-023 R-65 C18, R-59..R-72, R-81, R-87, R-166.
#include "jubelle/selection/selection.h"
#include "jubelle/model/validate.h"
#include "jubelle/model/dump.h"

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
std::size_t checks{};
#define CHECK(expr) do { ++checks; if (!(expr)) { std::cerr << __LINE__ << ": " << #expr << '\n'; std::exit(1); } } while(false)
template<class R> auto take(R result) {
    CHECK(result.has_value());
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
            CHECK(children!=nullptr); children->push_back(id);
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
        CHECK(low.size()==entry.size());
        Voicing result{event(parent,slot,base),std::vector<Id>(low.size())};
        for(auto rank:entry) {
            CHECK(rank<low.size() && !result.low_to_high[rank].is_valid());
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
        CHECK(violations.empty());
        return s;
    }
    View view(bool hide_bari=false) const {
        View v{77,layout,{},{}};
        for(const auto& sec:sections) v.staff_order.push_back(sec.staff);
        v.visible_staves=v.staff_order; if(hide_bari) v.visible_staves.pop_back(); return v;
    }
};
Query position(ChordEdge edge,std::size_t rank=1) {
    Query q; q.criteria={{ChordPositionCriterion{edge,rank}}}; return q;
}
void expect(const Evaluation& result,const std::vector<Id>& wanted,bool ordered=false) {
    CHECK(result.valid()); CHECK(result.count()==wanted.size());
    auto got=result.matches, expected=wanted;
    if(!ordered) { std::sort(got.begin(),got.end()); std::sort(expected.begin(),expected.end()); }
    CHECK(got==expected);
    CHECK(std::adjacent_find(got.begin(),got.end())==got.end());
}
std::vector<Id> inner(const Voicing& v) {
    return v.low_to_high.size()<3?std::vector<Id>{}:std::vector<Id>(v.low_to_high.begin()+1,v.low_to_high.end()-1);
}
void every_rank(const Index& idx,const Voicing& v) {
    auto seed=take(idx.single(v.event));
    for(std::size_t rank=1;rank<=v.low_to_high.size()+1;++rank) {
        for(auto edge:{ChordEdge::top,ChordEdge::bottom}) {
            auto q=position(edge,rank); q.scope.current_selection=true;
            std::vector<Id> expected;
            if(rank<=v.low_to_high.size())
                expected.push_back(v.low_to_high[edge==ChordEdge::top?v.low_to_high.size()-rank:rank-1]);
            expect(idx.evaluate(q,seed),expected);
        }
    }
    auto q=position(ChordEdge::inner); q.scope.current_selection=true;
    expect(idx.evaluate(q,seed),inner(v));
}
struct Small {
    ScoreBuilder b{3};
    Voicing trumpet, trumpet_second, trumpet_single, trumpet_double,
        alto, bari, overlapping, tied_first, tied_second, grace;
    std::array<Voicing,3> tuplets;
    Id rest;
    Small() {
        // Concert pitches: Bb trumpet reads up M2, Eb alto M6, Eb bari M13.
        auto v=b.voice(0,0);
        trumpet=b.chord(v,Slot::voice_items,B::eighth,
            {p(L::B,3,-1),p(L::D,4),p(L::F,4),p(L::A,4)},{2,0,3,1});
        b.mark(trumpet.event,ArticulationKind::staccato);
        trumpet_second=b.chord(v,Slot::voice_items,B::eighth,
            {p(L::B,3,-1),p(L::D,4),p(L::F,4),p(L::A,4)},{3,1,0,2});
        trumpet_single=b.chord(v,Slot::voice_items,B::quarter,{p(L::G,4)},{0});
        trumpet_double=b.chord(v,Slot::voice_items,B::quarter,{p(L::G,3),p(L::G,4)},{1,0});
        rest=b.event(v,Slot::voice_items,B::quarter,true);
        // A real second voice overlaps trumpet's first chord; its top must
        // never be treated as the first voice's lead.
        const auto v2=b.voice(0,0,2);
        overlapping=b.chord(v2,Slot::voice_items,B::half,{p(L::A,4),p(L::D,5)},{1,0});
        b.event(v2,Slot::voice_items,B::half,true);
        const auto av=b.voice(1,0), bv=b.voice(2,0);
        // Five-note clustered sax voicing, including a doubled pitch class.
        alto=b.chord(av,Slot::voice_items,B::whole,
            {p(L::C,3),p(L::G,3),p(L::B,3,-1),p(L::D,4),p(L::C,5)},{4,1,3,0,2});
        bari=b.chord(bv,Slot::voice_items,B::whole,
            {p(L::E,2,-1),p(L::B,2,-1),p(L::G,3),p(L::D,4),p(L::E,4,-1)},{2,4,0,3,1});
        v=b.voice(0,1);
        tied_first=b.chord(v,Slot::voice_items,B::quarter,{p(L::D,4),p(L::A,4)},{1,0});
        tied_second=b.chord(v,Slot::voice_items,B::quarter,{p(L::D,4),p(L::A,4)},{0,1});
        b.data<NoteData>(tied_first.low_to_high.back()).tie_target=tied_second.low_to_high.back();
        Id t=b.add(v,Slot::voice_items,TupletData{});
        for(auto& chord:tuplets) chord=b.chord(t,Slot::tuplet_items,B::eighth,
                {p(L::C,4),p(L::E,4),p(L::G,4)},{1,2,0});
        b.event(v,Slot::voice_items,B::quarter,true);
        Id g=b.add(tuplets.front().event,Slot::event_grace_groups,GraceGroupData{});
        grace=b.chord(g,Slot::grace_events,B::eighth,{p(L::B,4),p(L::D,5)},{1,0});
    }
};
void arranging() {
    Small f; auto score=f.b.score(); auto before=take(canonical_dump(score)); auto idx=take(Index::build(score,15,f.b.view()));
    const auto clear=idx.clear();
    for(const auto* v:{&f.trumpet,&f.trumpet_second,&f.trumpet_single,&f.trumpet_double,
                      &f.alto,&f.bari,&f.overlapping,&f.tied_first,&f.tied_second}) every_rank(idx,*v);
    for(const auto& v:f.tuplets) every_rank(idx,v);
    auto q=position(ChordEdge::top); q.scope.current_selection=true;
    expect(idx.evaluate(q,take(idx.single(f.rest))),{});
    // Scope is applied after whole-chord ranking, not by ranking selected notes.
    expect(idx.evaluate(q,take(idx.single(f.trumpet.low_to_high[1]))),{});
    q=position(ChordEdge::top); q.scope.bars={f.b.bars[0]}; q.scope.names={"trumpet section"};
    expect(idx.evaluate(q,clear),{f.trumpet.low_to_high.back(),f.overlapping.low_to_high.back(),
        f.trumpet_second.low_to_high.back(),f.trumpet_single.low_to_high.back(),f.trumpet_double.low_to_high.back()},true);
    q.criteria.push_back({VoiceCriterion{{1}}});
    expect(idx.evaluate(q,clear),{f.trumpet.low_to_high.back(),f.trumpet_second.low_to_high.back(),
        f.trumpet_single.low_to_high.back(),f.trumpet_double.low_to_high.back()},true);
    q.criteria.push_back({MarkingCriterion{{ArticulationKind::staccato}}});
    q.criteria.push_back({ValueCriterion{{{B::eighth,0}}}});
    expect(idx.evaluate(q,clear),{f.trumpet.low_to_high.back()});
    // Written lead A4 concert -> B4 trumpet. A4 sounding, B4 written.
    q.criteria.push_back({PitchCriterion{Relation::equal,{p(L::B,4)}}});
    q.pitch_basis=PitchBasis::written;
    expect(idx.evaluate(q,clear),{f.trumpet.low_to_high.back()});
    q.pitch_basis=PitchBasis::sounding;
    expect(idx.evaluate(q,clear),{});
    std::get<PitchCriterion>(q.criteria.back().value).values={p(L::A,4)};
    expect(idx.evaluate(q,clear),{f.trumpet.low_to_high.back()});
    // Eb alto C5 concert -> A5 written. Eb baritone Eb4 concert -> C6 written.
    for(auto [sec,v,sp,wp]:{std::tuple{1u,&f.alto,p(L::C,5),p(L::A,5)},
                            std::tuple{2u,&f.bari,p(L::E,4,-1),p(L::C,6)}}) {
        q=position(ChordEdge::top); q.scope.players={f.b.sections[sec].player};
        q.criteria.push_back({PitchCriterion{Relation::equal,{wp}}}); q.pitch_basis=PitchBasis::written;
        expect(idx.evaluate(q,clear),{v->low_to_high.back()});
        std::get<PitchCriterion>(q.criteria.back().value).values={sp}; q.pitch_basis=PitchBasis::sounding;
        expect(idx.evaluate(q,clear),{v->low_to_high.back()});
    }
    q=position(ChordEdge::top); q.scope.bars={f.b.bars[1]};
    expect(idx.evaluate(q,clear),{f.tied_first.low_to_high.back(),f.tied_second.low_to_high.back(),
        f.tuplets[0].low_to_high.back(),f.tuplets[1].low_to_high.back(),f.tuplets[2].low_to_high.back()},true);
    q.criteria.push_back({LengthCriterion{Relation::less,{ratio(1,8)}}});
    expect(idx.evaluate(q,clear),{f.tuplets[0].low_to_high.back(),f.tuplets[1].low_to_high.back(),f.tuplets[2].low_to_high.back()},true);
    q.criteria.push_back({ValueCriterion{{{B::eighth,0}}}});
    expect(idx.evaluate(q,clear),{f.tuplets[0].low_to_high.back(),f.tuplets[1].low_to_high.back(),f.tuplets[2].low_to_high.back()},true);
    q=position(ChordEdge::top); q.criteria.push_back({GraceCriterion{true}});
    expect(idx.evaluate(q,clear),{f.grace.low_to_high.back()});
    q.criteria.push_back({LengthCriterion{Relation::less,{ratio(1,8)}}});
    expect(idx.evaluate(q,clear),{});
    q=position(ChordEdge::bottom); q.criteria.push_back({GraceCriterion{true}});
    expect(idx.evaluate(q,clear),{f.grace.low_to_high.front()});
    q=position(ChordEdge::inner); q.criteria.push_back({GraceCriterion{true}});
    expect(idx.evaluate(q,clear),{});
    q=position(ChordEdge::top); q.criteria.push_back({GraceCriterion{true},true});
    const auto nongrace=idx.evaluate(q,clear);
    CHECK(nongrace.valid());
    CHECK(std::find(nongrace.matches.begin(),nongrace.matches.end(),f.grace.low_to_high.back())==nongrace.matches.end());
    q=position(ChordEdge::bottom); q.scope.current_selection=true;
    const auto passage=take(idx.select_bars(f.b.flow,f.b.bars[0],f.b.bars[0],
        {f.b.sections[0].staff},Filter::preset(Preset::voice_2)));
    expect(idx.evaluate(q,passage),{f.overlapping.low_to_high.front()});
    q=position(ChordEdge::top); q.scope.names={"Alto Saxophone","Baritone Saxophone"};
    q.scope.bars={f.b.bars[0]}; expect(idx.evaluate(q,clear),{f.alto.low_to_high.back(),f.bari.low_to_high.back()},true);
    q.scope.staves={f.b.sections[2].staff}; expect(idx.evaluate(q,clear),{f.bari.low_to_high.back()});
    auto hidden=take(Index::build(score,15,f.b.view(true)));
    q=position(ChordEdge::top); q.scope.bars={f.b.bars[0]};
    CHECK(hidden.evaluate(q,hidden.clear()).count()==6);
    q.scope.hidden_staves=true; CHECK(hidden.evaluate(q,hidden.clear()).hidden==1);
    q.scope.hidden_staves=false; q.scope.players={f.b.sections[2].player};
    expect(hidden.evaluate(q,hidden.clear()),{f.bari.low_to_high.back()});
    q=position(ChordEdge::top,0); CHECK(!idx.evaluate(q,clear).valid());
    q=position(ChordEdge::inner,2); CHECK(!idx.evaluate(q,clear).valid());
    q=position(ChordEdge::top); q.target=Target::rests; CHECK(!idx.evaluate(q,clear).valid());
    q=position(ChordEdge::top); q.scope.bars={f.b.bars[2]}; expect(idx.evaluate(q,clear),{});
    CHECK(before==take(canonical_dump(score)));
}
void enharmonics() {
    ScoreBuilder b(1); const auto v=b.voice(0,0);
    // F# and Gb are equal semitone pitches but distinct spelled notes;
    // actual identical spelled unison is valid across voices, not one chord.
    auto c=b.chord(v,Slot::voice_items,B::half,{p(L::C,4),p(L::F,4,1),p(L::G,4,-1),p(L::C,5)},{3,1,2,0});
    auto d=b.chord(v,Slot::voice_items,B::half,{p(L::C,4),p(L::G,4,-1),p(L::F,4,1),p(L::C,5)},{2,1,0,3});
    // Stable ties are provisional: bottom-to-top equals event order.
    std::swap(d.low_to_high[1],d.low_to_high[2]);
    auto another=b.chord(b.voice(0,0,2),Slot::voice_items,B::whole,{p(L::C,5)},{0});
    auto score=b.score(); auto idx=take(Index::build(score,1,b.view()));
    every_rank(idx,c); every_rank(idx,d); every_rank(idx,another);
    auto q=position(ChordEdge::top); expect(idx.evaluate(q,idx.clear()),{c.low_to_high.back(),another.low_to_high.back(),d.low_to_high.back()},true);
    // Exact spelling vs enharmonic pitch criterion; ranking is unaffected.
    q=position(ChordEdge::inner); q.pitch_basis=PitchBasis::sounding;
    q.criteria.push_back({PitchCriterion{Relation::equal,{p(L::F,4,1)}}});
    expect(idx.evaluate(q,idx.clear()),{c.low_to_high[1],d.low_to_high[1]});
    std::get<PitchCriterion>(q.criteria.back().value).relation=Relation::enharmonic;
    expect(idx.evaluate(q,idx.clear()),{c.low_to_high[1],c.low_to_high[2],d.low_to_high[1],d.low_to_high[2]});
    // Distinguish invalid same-spelling duplicates from allowed equal-pitch
    // enharmonics and true unison across voices. The model validator owns
    // this invariant; we never query an invalid score.
    b.data<NoteData>(c.low_to_high[2]).pitch=b.data<NoteData>(c.low_to_high[1]).pitch;
    const auto invalid=take(Score::from_parts(b.parts));
    const auto violations=take(find_document_violations(invalid));
    CHECK(std::any_of(violations.begin(),violations.end(),[&](const auto& item){
        return item.object==c.event && item.invariant.view()=="SPEC-001-INV-018";
    }));
}
void every_entry_permutation() {
    // Test every note-entry order for a four-note brass voicing and a
    // five-note sax voicing (24 + 120 permutations), not just a few shuffles.
    ScoreBuilder b(120);
    std::vector<Voicing> chords;
    for(unsigned staff=0;staff<2;++staff) {
        std::vector<SpelledPitch> pitches{p(L::C,4),p(L::E,4,-1),p(L::G,4),p(L::B,4,-1),p(L::D,5)};
        if(staff==0) pitches.pop_back();
        std::vector<unsigned> entry(pitches.size()); std::iota(entry.begin(),entry.end(),0u);
        unsigned bar=0;
        do {
            chords.push_back(b.chord(b.voice(staff,bar++),Slot::voice_items,B::whole,pitches,entry));
        } while(std::next_permutation(entry.begin(),entry.end()));
        CHECK(bar==(staff==0?24u:120u));
    }
    auto score=b.score(); const auto idx=take(Index::build(score,5,b.view()));
    for(const auto& chord:chords) every_rank(idx,chord);
    std::cout<<"144 exhaustive entry-order voicings\n";
}
void navigation() {
    Small f; auto score=f.b.score(); auto before=take(canonical_dump(score)); const auto idx=take(Index::build(score,3,f.b.view()));
    auto q=position(ChordEdge::top); q.scope.bars={f.b.bars[0]};
    const auto clear=idx.clear();
    const std::vector<Id> expected{f.trumpet.low_to_high.back(),f.overlapping.low_to_high.back(),
        f.alto.low_to_high.back(),f.bari.low_to_high.back(),f.trumpet_second.low_to_high.back(),
        f.trumpet_single.low_to_high.back(),f.trumpet_double.low_to_high.back()};
    expect(idx.evaluate(q,clear),expected,true);
    const auto prepared=idx.prepare_search(q,clear);
    expect(prepared.report(),expected,true);
    for(auto direction:{Direction::next,Direction::previous}) {
        std::optional<Id> cursor;
        for(std::size_t i=0;i<expected.size();++i) {
            const auto wanted=expected[direction==Direction::next?i:expected.size()-1-i];
            const auto live=idx.find_next(q,clear,direction,cursor);
            const auto cached=idx.step_search(prepared,direction,cursor);
            expect(live,{wanted});
            expect(cached,{wanted});
            CHECK(cached.per_player==live.per_player && cached.hidden==live.hidden);
            cursor=wanted;
        }
        expect(idx.find_next(q,clear,direction,cursor),{});
        expect(idx.step_search(prepared,direction,cursor),{});
        auto middle=f.trumpet.low_to_high.front();
        CHECK(idx.step_search(prepared,direction,middle).matches==idx.find_next(q,clear,direction,middle).matches);
    }
    CHECK(!idx.step_search(prepared,Direction::next,Id{}).valid());
    auto scoped=q;
    scoped.scope.staves={f.b.sections[0].staff,f.b.sections[2].staff,f.b.sections[2].staff};
    scoped.criteria.push_back({VoiceCriterion{{1}}});
    scoped.criteria.push_back({ValueCriterion{{{B::eighth,0}}},true});
    auto filtered=idx.prepare_search(scoped,clear);
    CHECK(filtered.report().valid() && filtered.report().count()>0);
    CHECK(filtered.report().matches==idx.evaluate(scoped,clear).matches);
    auto result=idx.apply(q,clear,Combination::replace);
    CHECK(result.report.valid());
    CHECK(std::vector<Id>(result.selection.ids().begin(),result.selection.ids().end())==expected);
    CHECK(idx.apply(q,result.selection,Combination::intersect).selection==result.selection);
    CHECK(before==take(canonical_dump(score)));
}
void large() {
    using clock=std::chrono::steady_clock;
    const auto start=clock::now();
    constexpr unsigned bars=192;
    ScoreBuilder b(bars);
    std::vector<std::array<std::vector<Id>,3>> expected(bars*4);
    for(unsigned bar=0;bar<bars;++bar) for(unsigned staff=0;staff<3;++staff) {
        const auto voice=b.voice(staff,bar);
        for(unsigned beat=0;beat<4;++beat) {
            const int oct=staff==2?3:4;
            const std::vector<SpelledPitch> pitches{p(L::C,oct),p(L::E,oct),p(L::G,oct),p(L::B,oct,-1),p(L::D,oct+1)};
            std::vector<SpelledPitch> used=pitches; if(staff==0) used.pop_back();
            std::vector<unsigned> entry(used.size()); std::iota(entry.begin(),entry.end(),0u);
            std::rotate(entry.begin(),entry.begin()+static_cast<std::ptrdiff_t>((bar+beat+staff)%entry.size()),entry.end());
            if(beat%2) std::reverse(entry.begin(),entry.end());
            auto chord=b.chord(voice,Slot::voice_items,B::quarter,used,entry);
            expected[bar*4+beat][staff]=chord.low_to_high;
        }
    }
    auto score=b.score(); const auto before=take(canonical_dump(score));
    const auto idx=take(Index::build(score,9,b.view()));
    const auto clear=idx.clear();
    std::vector<Id> tops,bottoms,inners;
    for(const auto& beat:expected) for(const auto& chord:beat) {
        tops.push_back(chord.back()); bottoms.push_back(chord.front());
        inners.insert(inners.end(),chord.begin()+1,chord.end()-1);
    }
    for(unsigned repeat=0;repeat<3;++repeat) {
        auto top=idx.evaluate(position(ChordEdge::top),clear);
        expect(top,tops,true);
        for(const auto& sec:b.sections) CHECK(top.per_player.at(sec.player)==bars*4);
        expect(idx.evaluate(position(ChordEdge::bottom),clear),bottoms,true);
        expect(idx.evaluate(position(ChordEdge::inner),clear),inners);
    }
    const auto next=take(Index::build(score,10,b.view()));
    expect(next.evaluate(position(ChordEdge::top),next.clear()),tops,true);
    CHECK(!next.evaluate(position(ChordEdge::top),clear).valid());
    auto search=position(ChordEdge::top);
    search.scope.bars.assign(b.bars.begin(),b.bars.end());
    auto prepared=idx.prepare_search(search,clear);
    CHECK(!next.step_search(prepared,Direction::next).valid());
    std::optional<Id> cursor;
    for (auto id:tops) {
        auto match=idx.step_search(prepared,Direction::next,cursor);
        CHECK(match.valid() && match.count()==1 && match.matches.front()==id);
        cursor=id;
    }
    CHECK(idx.step_search(prepared,Direction::next,cursor).matches.empty());
    CHECK(before==take(canonical_dump(score)));
    std::cout<<bars<<" bars, "<<tops.size()<<" chord events, "<<(tops.size()*2+inners.size())
             <<" notes, "<<std::chrono::duration_cast<std::chrono::milliseconds>(clock::now()-start).count()<<" ms total fixture/build/check\n";
}
int specification_order() {
    Small f; auto idx=take(Index::build(f.b.score(),1,f.b.view()));
    auto q=position(ChordEdge::inner); q.scope.current_selection=true;
    const auto expected=inner(f.trumpet);
    // The first trumpet chord enters F4, Bb3, A4, D4. Its two inner
    // notes are D4 then F4 per R-81 / SPEC-021 R-018 (pitch low to high).
    auto selected=take(idx.single(f.trumpet.event));
    auto got=idx.evaluate(q,selected);
    expect(got,expected);
    const auto first=idx.find_next(q,selected,Direction::next);
    const auto last=idx.find_next(q,selected,Direction::previous);
    if(got.matches!=expected || first.matches!=std::vector<Id>{expected.front()} ||
       last.matches!=std::vector<Id>{expected.back()}) {
        std::cerr<<"R-81 / R-87: expected inner D4,F4; actual ";
        for(auto id:got.matches) std::cerr<<(id==expected.front()?"D4 ":"F4 ");
        std::cerr<<"; next="<<(first.matches==std::vector<Id>{expected.front()}?"D4":"F4")
                 <<"; previous="<<(last.matches==std::vector<Id>{expected.back()}?"F4":"D4")<<'\n';
        return 1;
    }
    return 0;
}
}
int main(int argc,char** argv) {
    if(argc==2 && std::string_view(argv[1])=="spec-order") return specification_order();
    arranging(); enharmonics(); every_entry_permutation(); navigation(); large();
    std::cout<<"Independent chord-position regression suite passed ("<<checks<<" checks)\n";
}
