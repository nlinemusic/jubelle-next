#include "jubelle/selection/selection.h"
#include "jubelle/model/primitive.h"
#include "jubelle/model/validate.h"
#include "jubelle/model/dump.h"

#include <algorithm>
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

    Fixture() {
        parts.document_id = DocumentId::from_random_bytes({});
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
void run() {
    Fixture f;
    auto jazz=[&](int n,JazzKind kind) { JazzArticulation a; a.kind=kind; if(kind==JazzKind::jazz_turn) {a.turn_width=TurnWidth::whole_step; a.turn_start=TurnStart::before_beat; a.turn_speed=Rational::integer(5);} f.mark(f.events[static_cast<std::size_t>(n)],a); };
    jazz(0,JazzKind::jazz_turn); jazz(1,JazzKind::shake); jazz(2,JazzKind::valve_trill);
    jazz(4,JazzKind::shake); jazz(7,JazzKind::shake); jazz(7,JazzKind::jazz_turn); jazz(8,JazzKind::jazz_turn); jazz(12,JazzKind::shake);
    Ornament classic; classic.kind=OrnamentKind::turn; f.mark(f.events[3],classic);
    Ornament trill; trill.kind=OrnamentKind::trill; f.mark(f.events[6],trill);
    f.value<EventData>(f.events[5]).tremolo={TremoloKind::strokes,3};
    Text vibrato; vibrato.kind=TextKind::expression; TextRun word; word.value="vibrato"; vibrato.runs={word};
    AttachmentData expression; expression.content=vibrato; expression.position.bar=f.b1; expression.position.offset=must(Rational::make(1,2)); f.add(f.t1,Slot::timeline_attachments,expression);
    f.mark(f.events[1],Articulation{ArticulationKind::accent});
    Id lower=f.note(f.events[0],pitch(Letter::D,4));
    Id upper=f.note(f.events[1],pitch(Letter::C,5));
    auto score=f.score(); auto before=must(canonical_dump(score)); auto idx=must(Index::build(score,7,f.view()));
    auto none=idx.clear(); Query q;
    auto check=[&](const std::vector<Id>& expected,const Selection& sel) {
        auto ev=idx.evaluate(q,sel); CHECK(ev.valid()); CHECK(ev.matches==expected);
        CHECK(idx.evaluate(q,sel).matches==expected);
        std::optional<Id> from;
        for(Id id:expected) {auto r=idx.find_next(q,sel,Direction::next,from); CHECK(r.valid()); CHECK(r.matches==std::vector<Id>{id}); from=id;}
        CHECK(idx.find_next(q,sel,Direction::next,from).matches.empty());
        from.reset();
        for(auto it=expected.rbegin();it!=expected.rend();++it) {auto r=idx.find_next(q,sel,Direction::previous,from); CHECK(r.valid()); CHECK(r.matches==std::vector<Id>{*it});from=*it;}
        CHECK(idx.find_next(q,sel,Direction::previous,from).matches.empty());
    };
    q.criteria={{JazzMarkingCriterion{{JazzKind::jazz_turn}}}};
    check({lower,f.notes[0],f.notes[8],f.notes[7]},none);
    q.target=Target::events; check({f.events[0],f.events[8],f.events[7]},none);
    q.target=Target::notes; q.criteria={{JazzMarkingCriterion{{JazzKind::shake}}}};
    check({f.notes[4],f.notes[1],upper,f.notes[7],f.notes[12]},none);
    q.target=Target::chords; check({f.events[4],f.events[1],f.events[7],f.events[12]},none);
    q.target=Target::notes;
    q.scope.players={f.p1}; check({f.notes[4],f.notes[1],upper,f.notes[7],f.notes[12]},none);
    q.scope.bars={f.b1}; check({f.notes[4],f.notes[1],upper,f.notes[7]},none);
    q.criteria.push_back({VoiceCriterion{{1}}}); check({f.notes[1],upper},none);
    q.criteria.pop_back(); q.criteria.push_back({MarkingCriterion{{ArticulationKind::accent}}}); check({f.notes[1],upper},none);
    q.criteria.back().negated=true; check({f.notes[4],f.notes[7]},none);
    q.criteria.pop_back(); q.scope={}; q.scope.current_selection=true;
    check({f.notes[1],upper},must(idx.single(f.events[1])));
    check({},must(idx.single(f.events[3])));
    q.scope={}; q.criteria={{JazzMarkingCriterion{{JazzKind::jazz_turn,JazzKind::shake}}}};
    check({lower,f.notes[0],f.notes[4],f.notes[8],f.notes[1],upper,f.notes[7],f.notes[12]},none);
    auto both=idx.evaluate(q,none); q.criteria.front().negated=true;
    auto neg=idx.evaluate(q,none); CHECK(neg.valid());
    CHECK(neg.count()+both.count()==18);
    for(Id id:both.matches) CHECK(!has(neg.matches,id));
    CHECK(has(neg.matches,f.notes[2])&&has(neg.matches,f.notes[3])&&has(neg.matches,f.notes[5])&&has(neg.matches,f.notes[6]));
    q.criteria={{JazzMarkingCriterion{{JazzKind::jazz_turn}}},{JazzMarkingCriterion{{JazzKind::shake}}}};
    check({f.notes[7]},none);
    CHECK(must(canonical_dump(score))==before);
}
} // namespace
int main(){run();std::cout<<checks<<" jazz notation checks passed\n";}
