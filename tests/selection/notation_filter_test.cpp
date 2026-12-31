#include "jubelle/selection/selection.h"
#include "jubelle/model/primitive.h"
#include "jubelle/model/validate.h"
#include "jubelle/model/dump.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <iostream>
#include <set>
#include <tuple>
#include <string>

using namespace jubelle;
using namespace jubelle::model;
using namespace jubelle::selection;
namespace {
unsigned checks{};
#define CHECK(condition) do { ++checks; if (!(condition)) { \
    std::cerr << "line " << __LINE__ << ": " << #condition << '\n'; std::exit(1); } } while (false)
template<class T> T must(core::Result<T> result) {
    CHECK(result.has_value()); return std::move(*result);
}
template<class T> T must(std::optional<T> result) {
    CHECK(result.has_value()); return std::move(*result);
}
SpelledPitch pitch(Letter l, std::int32_t o, Rational alt = {}) { return must(SpelledPitch::make(l, alt, o)); }
template<class R> bool has(const R& ids, Id id) {
    return std::find(ids.begin(), ids.end(), id) != ids.end();
}

struct Fixture {
    Score::Parts parts;
    Id flow, layout, b1,b2,p1,p2,s1,s2,t1,t2;
    std::vector<Id> events, notes;
    Id add(Id parent, Slot slot, ObjectData value) {
        const Id id = must(parts.allocator.allocate());
        if (parent.is_valid()) {
            auto it = std::find_if(parts.objects.begin(), parts.objects.end(),
                [&](const Object& o){ return o.id == parent; });
            CHECK(it != parts.objects.end());
            auto* list = children_of(it->data, slot); CHECK(list != nullptr);
            list->push_back(id);
        } else {
            parts.root_children[root_slot_index(slot)].push_back(id);
        }
        parts.objects.push_back({id, parent, slot, std::move(value)});
        return id;
    }
    template<class T> T& value(Id id) {
        for (auto& o : parts.objects) if (o.id == id) return std::get<T>(o.data);
        std::abort();
    }
    Id player(const char* name, bool trumpet, Id& instrument, Id& staff) {
        PlayerData p; p.name_full = name; p.name_short = name;
        Id id = add({}, Slot::score_players, p);
        InstrumentData i; i.type_id = trumpet ? "brass.trumpet" : "woodwind.flute";
        i.name_full = name; i.name_short = name;
        i.family = trumpet ? InstrumentFamily::brass : InstrumentFamily::woodwind;
        if (trumpet) i.transposition = SpelledInterval::make(-1, Rational::integer(-2));
        instrument = add(id, Slot::player_instruments, i);
        staff = add(instrument, Slot::instrument_staves, StaffData{});
        return id;
    }
    Id make_voice(Id timeline, Id bar, std::int64_t number) {
        Id cell;
        for (Id c : value<StaffTimelineData>(timeline).cells)
            if (value<CellData>(c).bar == bar) cell = c;
        if (!cell.is_valid()) { CellData c; c.bar = bar; cell = add(timeline, Slot::timeline_cells, c); }
        VoiceData v; v.number = number;
        return add(cell, Slot::cell_voices, v);
    }
    Id event(Id owner, Slot slot, core::BaseValue base, bool rest = false, std::int64_t dots = 0) {
        EventData e; e.variant = rest ? EventVariant::rest : EventVariant::chord;
        e.value = {base, dots};
        return add(owner, slot, e);
    }
    Id note(Id owner, SpelledPitch p) {
        NoteData n; n.pitch = p; return add(owner, Slot::event_notes, n);
    }

    explicit Fixture(std::uint8_t seed=0) {
        std::array<std::uint8_t,16> bytes{};bytes.front()=seed;
        parts.document_id = DocumentId::from_random_bytes(bytes);
        for(unsigned k=0;k<seed;++k)(void)must(parts.allocator.allocate());
        Id i1,i2;
        p1=player("Lead Brass",true,i1,s1); p2=player("Second Woodwind",false,i2,s2);
        FlowData f; f.players={p1,p2}; flow=add({},Slot::score_flows,f);
        b1=add(flow,Slot::flow_bars,BarData{}); b2=add(flow,Slot::flow_bars,BarData{});
        MeterChangeData m; m.position.bar=b1; add(flow,Slot::flow_meter_changes,m);
        KeyChangeData k; k.position.bar=b1; add(flow,Slot::flow_key_changes,k);
        TempoMarkData tempo; tempo.position.bar=b1; add(flow,Slot::flow_tempo_marks,tempo);
        for(auto [p,i]: {std::pair{p1,i1},std::pair{p2,i2}}) {
            InstrumentChangeData c; c.position.bar=b1; c.player=p; c.instrument=i; add(flow,Slot::flow_instrument_changes,c);
        }
        StaffTimelineData t; t.staff=s1; t1=add(flow,Slot::flow_staff_timelines,t);
        t.staff=s2; t2=add(flow,Slot::flow_staff_timelines,t);
        for(auto p:f.players) {
            LayoutData l; l.kind=LayoutKind::part; l.players={p}; l.name="Part "+std::to_string(p.value());
            auto id=add({},Slot::score_layouts,l); add(id,Slot::layout_condensing_settings,CondensingSettingsData{});
        }
        LayoutData l; l.kind=LayoutKind::full_score; l.name="Score"; l.players=f.players;
        layout=add({},Slot::score_layouts,l); add(layout,Slot::layout_condensing_settings,CondensingSettingsData{});
        for(auto [timeline,bar,voice] : {std::tuple{t1,b1,1},std::tuple{t1,b1,2},std::tuple{t2,b1,1},std::tuple{t1,b2,1}}) {
            Id v=make_voice(timeline,bar,voice);
            for(int j=0;j<4;++j) {
                Id e=event(v,Slot::voice_items,core::BaseValue::quarter);
                events.push_back(e); notes.push_back(note(e,pitch(Letter::G,4)));
            }
        }
    }
    template<class Mark> Id mark(Id event, Mark m) {
        AttachmentData a; a.content=std::move(m); return add(event,Slot::event_attachments,a);
    }
    Score score() const {
        auto score=must(Score::from_parts(parts)); auto violations=must(find_document_violations(score));
        for(const auto& v:violations) std::cerr<<v.invariant.view()<<": "<<v.what.view()<<'\n';
        CHECK(violations.empty()); return score;
    }
    View view() const { return {5,layout,{s1,s2},{s1,s2}}; }
};

void check(const Index& idx, const Query& q, const std::vector<Id>& expected,
           const Selection& scope) {
    auto result=idx.evaluate(q,scope);
    if(result.matches!=expected) {
        std::cerr<<"expected IDs:";for(Id id:expected)std::cerr<<' '<<id.value();
        std::cerr<<" actual:";for(Id id:result.matches)std::cerr<<' '<<id.value();std::cerr<<'\n';
    }
    CHECK(result.valid()); CHECK(result.matches==expected);
    CHECK(idx.evaluate(q,scope).matches==expected);
    std::optional<Id> from;
    for(Id id:expected) {auto r=idx.find_next(q,scope,Direction::next,from);CHECK(r.valid());CHECK(r.matches==std::vector<Id>{id});from=id;}
    CHECK(idx.find_next(q,scope,Direction::next,from).matches.empty());
    from.reset();
    for(auto it=expected.rbegin();it!=expected.rend();++it){auto r=idx.find_next(q,scope,Direction::previous,from);CHECK(r.valid());CHECK(r.matches==std::vector<Id>{*it});from=*it;}
    CHECK(idx.find_next(q,scope,Direction::previous,from).matches.empty());
}
Rational frac(int n,int d){return must(Rational::make(n,d));}
void notation() {
    Fixture f;
    auto o1=f.mark(f.events[0],Ornament{});
    Ornament turn;turn.kind=OrnamentKind::turn;auto o2=f.mark(f.events[1],turn);
    Ornament mordent;mordent.kind=OrnamentKind::mordent;auto o3=f.mark(f.events[4],mordent);
    auto a1=f.mark(f.events[0],Articulation{ArticulationKind::fermata_long});
    auto a2=f.mark(f.events[2],Articulation{ArticulationKind::fermata_short_henze});
    auto accent=f.mark(f.events[3],Articulation{ArticulationKind::soft_accent});
    auto arp=f.mark(f.events[1],Arpeggio{ArpeggioDirection::down});
    auto low=f.note(f.events[1],pitch(Letter::D,4));
    AttachmentData a;a.content=BreathMark{};a.position.bar=f.b1;a.position.offset=frac(1,4);
    auto breath=f.add(f.t1,Slot::timeline_attachments,a);
    a.content=BreathMark{BreathKind::caesura,{}};a.position.offset=frac(3,4);
    auto caesura=f.add(f.t1,Slot::timeline_attachments,a);
    // Single-stroke and buzz are event properties, not independently selectable notes.
    f.value<EventData>(f.events[3]).tremolo={TremoloKind::strokes,2};
    f.value<EventData>(f.events[4]).tremolo={TremoloKind::buzz,0};
    Id v; // actual owning voice
    for(const auto& obj:f.parts.objects)if(obj.id==f.events[9])v=obj.parent;
    CHECK(v.is_valid());
    Id pair=f.add(v,Slot::voice_items,TremoloData{4,{}});
    auto& items=f.value<VoiceData>(v).items;
    // First quarter, then two half-value chords taking a half overall, last quarter.
    items={f.events[8],pair,f.events[11]};
    f.value<TremoloData>(pair).items={f.events[9],f.events[10]};
    for(auto& obj:f.parts.objects)if(obj.id==f.events[9]||obj.id==f.events[10]){
        obj.parent=pair;obj.slot=Slot::tremolo_items;std::get<EventData>(obj.data).value={core::BaseValue::half,0};
    }
    SpannerData line;line.staff=f.s1;line.ends.start.position.bar=f.b1;
    line.ends.end.position.bar=f.b1;line.ends.end.position.offset=frac(1,2);
    line.content=OctaveLine{};auto octave=f.add(f.flow,Slot::flow_spanners,line);
    line.content=Pedal{PedalKind::sostenuto,PedalStyle::lines,{}};
    line.ends.start.position.offset=frac(1,4);line.ends.end.position.bar=f.b2;line.ends.end.position.offset=frac(1,4);
    auto pedal=f.add(f.flow,Slot::flow_spanners,line);
    line.content=TrillLine{true};line.scope=SpannerScope::voice;line.voice=2;
    line.ends.start.position.offset=frac(1,4);line.ends.end.position.bar=f.b1;line.ends.end.position.offset=frac(3,4);
    auto trill=f.add(f.flow,Slot::flow_spanners,line);
    // Overlapping same-kind line, across barline, adds no duplicated match.
    SpannerData overlap;overlap.staff=f.s1;overlap.content=OctaveLine{OctaveKind::ottava_bassa};
    overlap.ends.start.position.bar=f.b1;overlap.ends.start.position.offset=frac(1,4);
    overlap.ends.end.position.bar=f.b1;overlap.ends.end.position.offset=frac(1,2);
    auto second_octave=f.add(f.flow,Slot::flow_spanners,overlap);

    LyricSyllable lyric;TextRun word;word.value="Blue";lyric.text={word};
    auto l1=f.mark(f.events[0],lyric);word.value="Sky";lyric.text={word};auto l2=f.mark(f.events[1],lyric);
    AttachmentData chord;ChordSymbol symbol;symbol.harmony.root=ChordStep{Letter::G,{}};symbol.typed="G7";symbol.harmony.quality=ChordQuality::dominant;symbol.harmony.extension=ChordExtension::seventh;
    chord.content=symbol;chord.position.bar=f.b1;
    auto harmony=f.add(f.t1,Slot::timeline_attachments,chord);
    AttachmentData rehearsal;rehearsal.content=RehearsalMark{std::string("Intro"),Enclosure::box};rehearsal.position.bar=f.b1;
    auto r1=f.add(f.flow,Slot::flow_attachments,rehearsal);
    rehearsal.content=RehearsalMark{};rehearsal.position.bar=f.b2;
    auto r2=f.add(f.flow,Slot::flow_attachments,rehearsal);
    const auto score=f.score();const auto snapshot=must(canonical_dump(score));
    const auto idx=must(Index::build(score,8,f.view()));const auto empty=idx.clear();
    Query q;
    auto run=[&](Target t,std::vector<Criterion> c,std::vector<Id> expected){q.target=t;q.criteria=std::move(c);check(idx,q,expected,empty);};
    run(Target::ornaments,{}, {o1,o3,o2});
    run(Target::ornaments,{{OrnamentCriterion{{OrnamentKind::turn,OrnamentKind::mordent}}}}, {o3,o2});
    run(Target::notes,{{OrnamentCriterion{{OrnamentKind::turn}}}}, {low,f.notes[1]});
    run(Target::chords,{{OrnamentCriterion{{OrnamentKind::trill}}}}, {f.events[0]});
    run(Target::fermatas,{}, {a1,a2});
    run(Target::fermatas,{{FermataCriterion{{ArticulationKind::fermata_short_henze}}}}, {a2});
    run(Target::notes,{{FermataCriterion{}}}, {f.notes[0],f.notes[2]});
    run(Target::articulations,{{ArticulationCriterion{{ArticulationKind::soft_accent}}}}, {accent});
    run(Target::articulations,{{FermataCriterion{},true}}, {accent});
    run(Target::breath_marks,{}, {breath,caesura});
    run(Target::breath_marks,{{BreathCriterion{{BreathKind::comma}},true}}, {caesura});
    run(Target::arpeggios,{}, {arp});
    run(Target::notes,{{ArpeggioCriterion{{ArpeggioDirection::down}}}}, {low,f.notes[1]});
    run(Target::tremolos,{{TremoloCriterion{{TremoloForm::single_strokes},2}}},{f.events[3]});
    run(Target::tremolos,{{TremoloCriterion{{TremoloForm::single_buzz},{}}}},{f.events[4]});
    run(Target::tremolos,{{TremoloCriterion{{TremoloForm::two_note},4}}},{pair});
    run(Target::notes,{{TremoloCriterion{{TremoloForm::two_note},4}}},{f.notes[9],f.notes[10]});
    run(Target::events,{{TremoloCriterion{{TremoloForm::single_strokes,TremoloForm::single_buzz},{}}}},{f.events[4],f.events[3]});
    run(Target::octave_lines,{{OctaveLineCriterion{{OctaveKind::ottava_alta}}}},{octave});
    run(Target::octave_lines,{}, {octave,second_octave});
    run(Target::pedal_marks,{{PedalCriterion{{PedalKind::sostenuto}}}},{pedal});
    run(Target::trill_lines,{}, {trill});
    run(Target::notes,{{UnderLineCriterion{{LineKind::octave}}}},{f.notes[0],f.notes[4],low,f.notes[1],f.notes[5]});
    run(Target::notes,{{UnderLineCriterion{{LineKind::trill}}}},{f.notes[5],f.notes[6]});
    q.scope.bars={f.b2};run(Target::notes,{{UnderLineCriterion{{LineKind::pedal}}}},{f.notes[12]});q.scope={};
    run(Target::lyrics,{}, {l1,l2});
    run(Target::chord_symbols,{}, {harmony});
    run(Target::rehearsal_marks,{}, {r1,r2});
    run(Target::rehearsal_marks,{{ExplicitRehearsalLabelCriterion{LabelMatch::starts_with,"in",false}}},{r1});
    run(Target::rehearsal_marks,{{ExplicitRehearsalLabelCriterion{LabelMatch::equal,"intro",true}}},{});
    run(Target::rehearsal_marks,{{ExplicitRehearsalLabelCriterion{LabelMatch::contains,"xyz",false},true}},{r1});
    run(Target::notes,{{OrnamentCriterion{{OrnamentKind::turn}}},{NoteheadCriterion{{"normal"}}},{VoiceCriterion{{1}}}},{low,f.notes[1]});
    q.target=Target::notes;q.criteria={{UnderLineCriterion{{LineKind::trill}},true}};auto neg=idx.evaluate(q,empty);CHECK(neg.valid());CHECK(!has(neg.matches,f.notes[5])&&!has(neg.matches,f.notes[6]));
    q.criteria={{TremoloCriterion{{TremoloForm::two_note},6}}};CHECK(!idx.evaluate(q,empty).valid());
    q.criteria={{TremoloCriterion{{TremoloForm::single_buzz},1}}};CHECK(!idx.evaluate(q,empty).valid());
    q.criteria={{BreathCriterion{{BreathKind::comma}}}};CHECK(!idx.evaluate(q,empty).valid());
    q.criteria={{OrnamentCriterion{{static_cast<OrnamentKind>(255)}}}};CHECK(!idx.evaluate(q,empty).valid());
    q.criteria={{FermataCriterion{{ArticulationKind::accent}}}};CHECK(!idx.evaluate(q,empty).valid());
    q.criteria={{UnderLineCriterion{}}};CHECK(!idx.evaluate(q,empty).valid());
    // Direct bar scope follows starts. Current range follows the
    // existing enumeration (R-38/R-62) and requires full containment.
    q.target=Target::pedal_marks;q.criteria={};q.scope.bars={f.b1};
    check(idx,q,{pedal},empty);
    auto chosen=must(idx.select_bars(f.flow,f.b1,f.b1,{f.s1}));
    q.scope={};q.scope.current_selection=true;check(idx,q,{},chosen);
    q.target=Target::octave_lines;check(idx,q,{octave,second_octave},chosen);
    Range half=*chosen.range();half.end.offset=frac(1,2);half.anchor_end=half.end;
    auto half_range=must(idx.make_range(half));check(idx,q,{octave,second_octave},half_range);
    half.end.offset=frac(1,4);half.anchor_end=half.end;
    auto quarter_range=must(idx.make_range(half));check(idx,q,{},quarter_range);
    q.target=Target::trill_lines;check(idx,q,{trill},chosen);
    q.scope={};q.target=Target::notes;q.criteria={{UnderLineCriterion{{LineKind::trill}}}};
    q.scope.current_selection=true;check(idx,q,{f.notes[5]},must(idx.single(f.events[5])));
    q.scope={};q.scope.staves={f.s2};check(idx,q,{},empty);
    View hidden=f.view();hidden.visible_staves={f.s2};auto hidden_index=must(Index::build(score,8,hidden));
    q.scope={};CHECK(hidden_index.evaluate(q,hidden_index.clear()).matches.empty());
    q.scope.players={f.p1};auto hidden_matches=hidden_index.evaluate(q,hidden_index.clear());
    CHECK(hidden_matches.valid()&&hidden_matches.hidden==2&&hidden_matches.matches==std::vector<Id>({f.notes[5],f.notes[6]}));
    CHECK(must(canonical_dump(score))==snapshot);
}

void cross_staff() {
    Fixture f;
    // Additional staff belongs to lead instrument, not another player.
    Id inst; for(const auto& obj:f.parts.objects)if(obj.id==f.s1)inst=obj.parent;
    Id lower=f.add(inst,Slot::instrument_staves,StaffData{});
    StaffTimelineData t;t.staff=lower;Id tl=f.add(f.flow,Slot::flow_staff_timelines,t);
    Id v=f.make_voice(tl,f.b1,1);
    std::vector<Id> below;
    for(int k=0;k<4;++k){auto e=f.event(v,Slot::voice_items,core::BaseValue::quarter);f.note(e,pitch(Letter::C,3));below.push_back(e);}
    SpannerData s;s.scope=SpannerScope::instrument;s.ends.kind=AnchorKind::event;
    s.ends.start.element=f.events[0];s.ends.end.element=below[0];s.content=StaffArpeggio{ArpeggioDirection::up};
    auto arpeggio=f.add(f.flow,Slot::flow_spanners,s);
    s.content=CrossStaffTremolo{5};s.ends.start.element=f.events[1];s.ends.end.element=below[2];
    auto tremolo=f.add(f.flow,Slot::flow_spanners,s);
    auto score=f.score();auto view=f.view();view.staff_order={f.s1,lower,f.s2};view.visible_staves=view.staff_order;
    auto idx=must(Index::build(score,1,view));Query q;q.target=Target::arpeggios;
    q.criteria={{ArpeggioCriterion{{ArpeggioDirection::up}}}};check(idx,q,{arpeggio},idx.clear());
    q.target=Target::tremolos;q.criteria={{TremoloCriterion{{TremoloForm::cross_staff},5}}};check(idx,q,{tremolo},idx.clear());
    q.scope.players={f.p2};check(idx,q,{},idx.clear());
    q.scope={};q.target=Target::events;check(idx,q,{f.events[1],below[2]},idx.clear());
    q.target=Target::notes;const auto endpoint=f.value<EventData>(below[2]).notes.front();
    check(idx,q,{f.notes[1],endpoint},idx.clear());
    q.scope.staves={lower};check(idx,q,{endpoint},idx.clear());
}
void enumeration() {
    Fixture f;
    // Exercise every enum member using distinct event attachments. The
    // exact existing ArticulationCriterion already supports the full range.
    std::vector<std::pair<ArticulationKind,Id>> marks;
    for(unsigned k=0;k<=static_cast<unsigned>(ArticulationKind::left_hand_pizzicato);++k) {
        auto kind=static_cast<ArticulationKind>(k);
        marks.emplace_back(kind,f.mark(f.events[k%f.events.size()],Articulation{kind}));
    }
    std::vector<std::pair<OrnamentKind,Id>> ornaments;
    for(unsigned k=0;k<=static_cast<unsigned>(OrnamentKind::turn_with_slash);++k){
        Ornament o;o.kind=static_cast<OrnamentKind>(k);ornaments.emplace_back(o.kind,f.mark(f.events[k],o));
    }
    std::vector<std::pair<BreathKind,Id>> breaths;
    for(unsigned k=0;k<=static_cast<unsigned>(BreathKind::short_caesura);++k) {
        AttachmentData a;a.content=BreathMark{static_cast<BreathKind>(k),{}};a.position.bar=f.b1;a.position.offset=frac(static_cast<int>(k),8);
        breaths.emplace_back(static_cast<BreathKind>(k),f.add(f.t1,Slot::timeline_attachments,a));
    }
    std::vector<std::pair<ArpeggioDirection,Id>> arpeggios;
    for(unsigned k=0;k<=static_cast<unsigned>(ArpeggioDirection::non_arpeggio);++k){
        f.note(f.events[k],pitch(Letter::C,3));arpeggios.emplace_back(static_cast<ArpeggioDirection>(k),f.mark(f.events[k],Arpeggio{static_cast<ArpeggioDirection>(k)}));
    }
    auto idx=must(Index::build(f.score(),1,f.view()));Query q;
    q.target=Target::articulations;
    for(auto [k,id]:marks){q.criteria={{ArticulationCriterion{{k}}}};check(idx,q,{id},idx.clear());}
    q.target=Target::ornaments;
    for(auto [k,id]:ornaments){q.criteria={{OrnamentCriterion{{k}}}};check(idx,q,{id},idx.clear());}
    q.target=Target::breath_marks;
    for(auto [k,id]:breaths){q.criteria={{BreathCriterion{{k}}}};check(idx,q,{id},idx.clear());}
    q.target=Target::arpeggios;
    for(auto [k,id]:arpeggios){q.criteria={{ArpeggioCriterion{{k}}}};check(idx,q,{id},idx.clear());}
}
void large() {
    Fixture f;
    std::vector<Id> expected;
    for(int b=0;b<256;++b) {
        const Id bar=f.add(f.flow,Slot::flow_bars,BarData{});
        for(auto t:{f.t1,f.t2}) {
            const Id v=f.make_voice(t,bar,1);
            for(int k=0;k<4;++k) {
                Id e=f.event(v,Slot::voice_items,core::BaseValue::quarter);
                auto n=f.note(e,pitch(Letter::E,5)); f.note(e,pitch(Letter::C,4)); f.note(e,pitch(Letter::A,4));
                if(k%2==0){f.mark(e,Ornament{});if(t==f.t1)expected.push_back(n);}
            }
        }
    }
    auto score=f.score();auto before=must(canonical_dump(score));auto idx=must(Index::build(score,4,f.view()));
    // Name-based reusable structured saved-search fixture; no document IDs.
    Query saved;saved.scope.names={"lead brass"};saved.criteria={{OrnamentCriterion{{OrnamentKind::trill}}},{ChordPositionCriterion{ChordEdge::top,1}}};
    auto r=idx.evaluate(saved,idx.clear());CHECK(r.valid());CHECK(r.matches==expected);CHECK(r.count()==512);
    for(int repeat=0;repeat<8;++repeat)CHECK(idx.evaluate(saved,idx.clear()).matches==expected);
    auto applied=idx.apply(saved,idx.clear(),Combination::replace);CHECK(applied.selection.ids().size()==expected.size());
    saved.scope.names={"LEAD BRASS"};CHECK(idx.evaluate(saved,idx.clear()).matches==expected);
    saved.scope.names={"Missing brass"};CHECK(idx.evaluate(saved,idx.clear()).matches.empty());
    saved.scope.names={"Lead Brass"};saved.format_version=999;CHECK(!idx.evaluate(saved,idx.clear()).valid());
    CHECK(must(canonical_dump(score))==before);
    // Same saved object resolves by name in another document whose IDs
    // intentionally differ. A foreign selection cannot be used to run it.
    Fixture second(9);second.mark(second.events[0],Ornament{});
    second.mark(second.events[8],Ornament{});
    Id inst;for(const auto& obj:second.parts.objects)if(obj.id==second.s1)inst=obj.parent;
    second.value<InstrumentData>(inst).name_short="LB";
    auto other=must(Index::build(second.score(),4,second.view()));
    saved.format_version=1;saved.scope.names={"lead brass"};
    check(other,saved,{second.notes[0]},other.clear());
    saved.scope.names={"lb"};check(other,saved,{second.notes[0]},other.clear());
    saved.scope.names={"LB","Second Woodwind"};check(other,saved,{second.notes[0],second.notes[8]},other.clear());
    saved.scope.names={"Lead"};auto missing=other.evaluate(saved,other.clear());
    CHECK(missing.valid()&&missing.count()==0&&missing.unmatched_names==std::vector<std::string>{"Lead"});
    saved.scope.names={"Lead Brass","Missing"};CHECK(other.evaluate(saved,other.clear()).count()==0);
    saved.scope.names={"Léad Brass"};CHECK(!other.evaluate(saved,other.clear()).valid());
    saved.scope.names={"Lead Brass"};CHECK(!other.evaluate(saved,idx.clear()).valid());
}
} // namespace
int main(){notation();cross_staff();enumeration();large();std::cout<<checks<<" notation filter checks passed\n";}
