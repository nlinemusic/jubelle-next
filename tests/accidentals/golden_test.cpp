// Independently authored SPEC-040 golden vectors, ENV-I GPT.
// Expected key tables computed from the cycle of fifths and explicitly
// recorded; each row/column case cites its rule. No external scores.
#include "jubelle/accidentals/score_resolver.h"
#include "jubelle/model/dump.h"
#include "jubelle/model/validate.h"
#include <array>
#include <cstdlib>
#include <iostream>
#include <fstream>
#include <iterator>
#include <algorithm>
#include <tuple>
using namespace jubelle;
using namespace jubelle::accidentals;
namespace {
unsigned checks{},cases{};
#define CHECK(x) do{++checks;if(!(x)){std::cerr<<"line "<<__LINE__<<": "<<#x<<'\n';std::exit(1);}}while(false)
void golden(const char* requirement,bool correct){
    ++cases;++checks;
    if(!correct){std::cerr<<requirement<<" golden case "<<cases<<" failed\n";std::exit(1);}
}
template<class T>T must(std::optional<T> r){CHECK(r);return std::move(*r);}
template<class T>T must(core::Result<T> r){CHECK(r);return std::move(*r);}
Rational frac(int n,int d){return must(Rational::make(n,d));}
Id id(std::uint64_t n){return Id::from_value(n);}
SpelledPitch pitch(Letter l,int a=0,int octave=4){return must(SpelledPitch::make(l,Rational::integer(a),octave));}
KeySignature key(int k,bool minor=false){KeySignature result;result.fifths=k;result.mode=minor?model::KeyMode::minor:model::KeyMode::major;return result;}
SpelledInterval interval(int s,int c){return SpelledInterval::make(s,Rational::integer(c));}
void tables(){
    constexpr int expected[7][15]={
        {-5,-4,-3,-2,-1,0,1,2,3,4,5,-6,-5,-4,-3},
        {-4,-3,-2,-1,0,1,2,3,4,5,-6,-5,-4,-3,-2},
        {-6,-5,-4,-3,-2,-1,0,1,2,3,4,5,-6,-5,-4},
        {2,3,4,5,6,-5,-4,-3,-2,-1,0,1,2,3,4},
        {3,4,5,6,-5,-4,-3,-2,-1,0,1,2,3,4,5},
        {4,5,6,-5,-4,-3,-2,-1,0,1,2,3,4,5,6},
        {5,-6,-5,-4,-3,-2,-1,0,1,2,3,4,5,6,-5}
    };
    const std::array<SpelledInterval,7> transpositions{
        interval(-1,-2),interval(-5,-9),interval(-4,-7),interval(-2,-3),
        interval(1,2),interval(4,7),interval(-7,-12)};
    for(unsigned t=0;t<transpositions.size();++t)for(bool minor:{false,true})for(int k=-7;k<=7;++k){
        auto result=must(written_key(key(k,minor),transpositions[t]));
        golden("SPEC-040-R-31 T-040-10",result.key.fifths==expected[t][k+7]&&result.key.mode==key(k,minor).mode);
    }
    // C,D,E,F,G,A,B. Explicit signature alterations, not the engine's
    // fifths arithmetic. 15 rows x seven letters = 105 goldens.
    constexpr int signatures[15][7]={
        {-1,-1,-1,-1,-1,-1,-1},
        {-1,-1,-1,0,-1,-1,-1},
        {0,-1,-1,0,-1,-1,-1},
        {0,-1,-1,0,0,-1,-1},
        {0,0,-1,0,0,-1,-1},
        {0,0,-1,0,0,0,-1},
        {0,0,0,0,0,0,-1},
        {0,0,0,0,0,0,0},
        {0,0,0,1,0,0,0},
        {1,0,0,1,0,0,0},
        {1,0,0,1,1,0,0},
        {1,1,0,1,1,0,0},
        {1,1,0,1,1,1,0},
        {1,1,1,1,1,1,0},
        {1,1,1,1,1,1,1}
    };
    for(int k=-7;k<=7;++k)for(int l=0;l<7;++l)
        golden("SPEC-040-R-40.3 T-040-01",key_alteration(key(k),{static_cast<Letter>(l),5})==Rational::integer(signatures[k+7][l]));
    // Theoretical signatures: alter each letter twice in cycle order.
    for(int k=-15;k<=15;++k)for(int l=0;l<7;++l){
        constexpr std::array<int,7> sharps{3,0,4,1,5,2,6},flats{6,2,5,1,4,0,3};
        int expected_alt=0;
        for(int i=0;i<std::abs(k);++i)if((k<0?flats:sharps)[static_cast<std::size_t>(i%7)]==l)expected_alt+=k<0?-1:1;
        golden("SPEC-040-R-40.3 T-040-01 theoretical",key_alteration(key(k),{static_cast<Letter>(l),3})==Rational::integer(expected_alt));
    }
    // 35 explicit line-of-fifths values, independent pitch letters by
    // repeating the named order F,C,G,D,A,E,B in conventional notation.
    const std::array<Letter,7> order{Letter::F,Letter::C,Letter::G,Letter::D,Letter::A,Letter::E,Letter::B};
    for(int a=-2;a<=2;++a)for(int i=0;i<7;++i){
        auto p=pitch(order[static_cast<std::size_t>(i)],a);
        int pos=i-1+7*a;
        golden("SPEC-040-R-11.1 T-040-01",fifths_position(p)==pos&&must(pitch_at_fifths(pos,must(p.semitone()).num()))==p);
    }
    auto bb=must(written_key(key(5),transpositions[0]));
    golden("SPEC-040-R-31 concert B to Db",bb.key.fifths==-5&&bb.adjustment==-12);
    auto forced=must(written_key(key(5),transpositions[0],key(7)));
    golden("SPEC-040-R-31 override",forced.key.fifths==7&&forced.adjustment==0);
    auto entered=must(concert_from_written(pitch(Letter::F),bb));
    golden("SPEC-040-R-03 R-33",entered.concert==pitch(Letter::D,1)&&!entered.written_override);
    golden("SPEC-040-R-32",must(written_pitch(entered.concert,bb))==pitch(Letter::F));
    KeySignature open;open.form=model::KeyForm::open;
    auto horn=must(written_key(open,transpositions[2]));
    golden("SPEC-040-R-32 keyless",must(written_pitch(pitch(Letter::A,1,3),horn))==pitch(Letter::F));
    golden("SPEC-040-R-32 keyless off",must(written_pitch(pitch(Letter::A,1,3),horn,{}, {},false))==pitch(Letter::E,1));
    auto suppressed=must(written_key(key(0),transpositions[2],{},true));
    golden("SPEC-040-R-32 suppressed key",suppressed.printed_key().form==model::KeyForm::open&&must(written_pitch(pitch(Letter::A,1,3),suppressed))==pitch(Letter::E,1));
    golden("SPEC-040-R-30 octave guitar",must(concert_display_pitch(pitch(Letter::E,0,3),transpositions[6],true))==pitch(Letter::E,0,4));
    golden("SPEC-040-R-30 concert toggle",must(concert_display_pitch(pitch(Letter::E,0,3),transpositions[6],false))==pitch(Letter::E,0,3));
    // Round-trip every written spelling (including doubles) across all 210
    // standard key/instrument combos. Independent semitone preservation.
    for(const auto& tr:transpositions)for(int k=-7;k<=7;++k)for(auto l:order)for(int a=-2;a<=2;++a){
        auto domain=must(written_key(key(k),tr));auto p=pitch(l,a);
        auto q=must(concert_from_written(p,domain));
        CHECK(must(written_pitch(q.concert,domain,q.written_override))==p);
        CHECK(must(q.concert.semitone())==must(must(p.semitone()).add(tr.semitones())));
        CHECK(q.concert.alteration().absolute()<=Rational::integer(2));
        auto f=fifths_position(p);
        if(f>=k-4&&f<=k+7){
            auto shown=must(written_pitch(p,domain));
            CHECK(fifths_position(shown)==f+domain.shift_fifths+domain.adjustment);
        }
    }
}
std::vector<Spelling> sequence(std::vector<int> midi,KeySignature k,SpellMode mode){
    std::vector<SpellOnset> onsets;for(std::size_t i=0;i<midi.size();++i){
        onsets.push_back({Rational::integer(static_cast<int>(i)),k,{{id(i+1),midi[i],1,Rational::integer(static_cast<int>(i+1))}}});
    }
    return must(spell(onsets,mode));
}
void spelling_cases(){
    const std::vector<SpelledPitch> ascending{pitch(Letter::C),pitch(Letter::C,1),pitch(Letter::D),pitch(Letter::D,1),pitch(Letter::E),
        pitch(Letter::F),pitch(Letter::F,1),pitch(Letter::G),pitch(Letter::G,1),pitch(Letter::A),pitch(Letter::A,1),pitch(Letter::B),pitch(Letter::C,0,5)};
    const std::vector<SpelledPitch> descending{pitch(Letter::C,0,5),pitch(Letter::B),pitch(Letter::B,-1),pitch(Letter::A),pitch(Letter::A,-1),
        pitch(Letter::G),pitch(Letter::G,-1),pitch(Letter::F),pitch(Letter::E),pitch(Letter::E,-1),pitch(Letter::D),pitch(Letter::D,-1),pitch(Letter::C)};
    std::vector<int> up,down;for(int i=60;i<=72;++i)up.push_back(i);for(int i=72;i>=60;--i)down.push_back(i);
    auto su=sequence(up,key(0),SpellMode::batch);auto sd=sequence(down,key(0),SpellMode::batch);
    for(std::size_t i=0;i<su.size();++i){golden("SPEC-040-R-11 chromatic ascending",su[i].pitch==ascending[i]);golden("SPEC-040-R-11 chromatic descending",sd[i].pitch==descending[i]);}
    auto lower=sequence({62,61,62},key(0),SpellMode::batch),upper=sequence({60,61,60},key(0),SpellMode::batch);
    golden("SPEC-040-R-11.3 resolution lower",lower[1].pitch==pitch(Letter::C,1));
    golden("SPEC-040-R-11.3 resolution upper",upper[1].pitch==pitch(Letter::D,-1));
    auto g=sequence({64,65,66,67},key(1),SpellMode::batch);
    golden("SPEC-040-R-11 G major avoids E sharp",g[1].pitch==pitch(Letter::F)&&g[2].pitch==pitch(Letter::F,1));
    auto eb=sequence({63,65,66,67},key(-3),SpellMode::batch);
    golden("SPEC-040-R-11 Eb upward",eb[0].pitch==pitch(Letter::E,-1)&&eb[2].pitch==pitch(Letter::F,1));
    auto eb_down=sequence({67,66,65,63},key(-3),SpellMode::batch);
    golden("SPEC-040-R-11 Eb downward",eb_down[1].pitch==pitch(Letter::G,-1));
    auto melodic=sequence({64,66,68,69},key(0,true),SpellMode::batch);
    golden("SPEC-040-R-11 A melodic minor",melodic[1].pitch==pitch(Letter::F,1)&&melodic[2].pitch==pitch(Letter::G,1));
    auto context=sequence({66,61,66,70},key(0),SpellMode::batch);
    golden("SPEC-040-R-11 moving centre",context.back().pitch==pitch(Letter::A,1));
    auto ab=sequence({68,72,75},key(-4),SpellMode::batch);
    golden("SPEC-040-R-11 Ab major arpeggio",ab[0].pitch==pitch(Letter::A,-1)&&ab[1].pitch==pitch(Letter::C,0,5)&&ab[2].pitch==pitch(Letter::E,-1,5));
    auto step=sequence({62,61,62},key(0),SpellMode::step_time);
    golden("SPEC-040-R-11 step-time approach",step[1].pitch==pitch(Letter::D,-1));
    SpellOnset chord{Rational{},key(0),{{id(1),60,1,Rational::integer(1)},{id(2),64,1,Rational::integer(1)},
        {id(3),67,1,Rational::integer(1)},{id(4),70,1,Rational::integer(1)}}};
    auto triad=must(spell(std::span(&chord,1),SpellMode::batch));
    golden("SPEC-040-R-12 dominant seventh",triad.back().pitch==pitch(Letter::B,-1));
}
StaffBar staff(std::uint64_t s=1,std::uint64_t instrument=10,std::uint64_t bar=100){
    StaffBar r;r.staff=id(s);r.instrument=id(instrument);r.bar=id(bar);r.initial_key=key(0);return r;
}
NoteInput note(unsigned n,SpelledPitch p,int beat,int voice=1){
    NoteInput r;r.note=id(n);r.event=id(n+1000);r.displayed=p;r.concert=p;r.beat=Rational::integer(beat);r.instant={frac(beat,4),0};r.voice=voice;return r;
}
StaffResult resolve(StaffBar bar){return must(resolve_bar(std::span(&bar,1))).front();}
const ResolvedNote& find(const StaffResult& r,Id note_id){
    auto it=std::find_if(r.notes.begin(),r.notes.end(),[&](const auto& n){return n.note==note_id;});CHECK(it!=r.notes.end());return *it;
}
void bar_cases(){
    auto b=staff();b.notes={note(1,pitch(Letter::F,1),0),note(2,pitch(Letter::F,1),1,2),note(3,pitch(Letter::F,0,5),2),note(4,pitch(Letter::F),3)};
    auto r=resolve(b);
    golden("SPEC-040-R-40 duration/voices/octave",r.notes[0].required&&!r.notes[1].shown&&!r.notes[2].shown&&r.notes[3].required&&r.notes[3].glyph=="accidentalNatural");
    // Shared-slot unison: canonical first sign; conflicting alterations both.
    b.notes={note(1,pitch(Letter::F,1),0,2),note(2,pitch(Letter::F,1),0,1),note(3,pitch(Letter::F),1,1),note(4,pitch(Letter::F,1),1,2),note(5,pitch(Letter::F),2)};
    r=resolve(b);
    golden("SPEC-040-R-40.5 unison",find(r,id(2)).shown&&!find(r,id(1)).shown);
    golden("SPEC-040-R-40.6 clash",find(r,id(3)).shown&&find(r,id(4)).shown&&find(r,id(5)).shown);
    b=staff();b.notes={note(1,pitch(Letter::F,2),0),note(2,pitch(Letter::F,1),1)};
    r=resolve(b);golden("SPEC-040-R-43 plain",r.notes[1].glyph=="accidentalSharp"&&!r.notes[1].natural_prefix);
    b.settings.natural_prefix=true;r=resolve(b);golden("SPEC-040-R-43 prefix",r.notes[1].natural_prefix);
    b.notes[0].visible=false;r=resolve(b);golden("SPEC-040-R-40 hidden",r.notes[1].required&&!r.notes[1].natural_prefix);
    b=staff();b.notes={note(1,pitch(Letter::F,1),0),note(2,pitch(Letter::F,1),1),note(3,pitch(Letter::F),2)};
    b.changes={{{frac(1,4),0},ChangeKind::clef,{},true}};r=resolve(b);
    golden("SPEC-040-R-40 clef preserves state",!r.notes[1].shown&&r.notes[2].required);
    b.settings=Settings::preset(Preset::thorough);r=resolve(b);golden("SPEC-040-R-51 after clef",r.notes[1].reason==Reason::after_clef);
    b.changes={{{frac(1,4),0},ChangeKind::octave_boundary,{},true}};r=resolve(b);
    golden("SPEC-040-R-40.8 octave line",r.notes[1].required);
    auto altered=b;altered.notes[1].displayed=pitch(Letter::F);altered.notes[1].concert=altered.notes[1].displayed;
    golden("SPEC-040-R-40.8 octave boundary natural",resolve(altered).notes[1].required);
    b.changes={{{frac(1,4),0},ChangeKind::key,key(1),true}};r=resolve(b);
    golden("SPEC-040-R-40.8 key reset",!r.notes[1].shown&&r.notes[2].shown);
    auto state=must(state_at(b,{frac(1,4),0}));golden("SPEC-040-R-82 state query",state.slots.empty()&&state.key.fifths==1);
    b=staff();auto sharp=pitch(Letter::F,1);b.notes={note(1,sharp,0),note(2,sharp,1),note(3,pitch(Letter::F),2)};
    b.notes[0].override_display=model::AccidentalDisplay::force_hide;
    b.notes[1].override_display=model::AccidentalDisplay::courtesy_parentheses;
    b.notes[2].override_display=model::AccidentalDisplay::courtesy_brackets;
    r=resolve(b);golden("SPEC-040-R-60 force hide",r.notes[0].hidden_required&&!r.notes[0].shown);
    golden("SPEC-040-R-61 override local",!r.notes[1].required&&r.notes[1].stale_override&&r.notes[1].enclosure==Enclosure::parentheses);
    golden("SPEC-040-R-60 required bracket",r.notes[2].required&&r.notes[2].enclosed_required&&r.notes[2].enclosure==Enclosure::brackets);
    b.prints_accidentals=false;r=resolve(b);golden("SPEC-040-R-40.9 no signs",std::none_of(r.notes.begin(),r.notes.end(),[](auto n){return n.shown;}));
    b=staff();b.notes={note(1,must(SpelledPitch::make(Letter::F,frac(1,2),4)),0),note(2,pitch(Letter::F),1)};
    r=resolve(b);golden("SPEC-040-R-70 quarter tones",r.notes[0].glyph=="accidentalQuarterToneSharpStein"&&r.notes[1].glyph=="accidentalNatural");
    golden("SPEC-040-R-71 nearest tie zero",accidental_glyph(frac(1,4)).name=="accidentalNatural"&&accidental_glyph(frac(1,4)).fallback);
    golden("SPEC-040-R-71 explicit",accidental_glyph(frac(1,4),"customGlyph").name=="customGlyph");
}
void courtesy_cases(){
    auto b=staff();b.settings=Settings::preset(Preset::standard);
    b.notes={note(1,pitch(Letter::F,1),0)};auto first=resolve(b);golden("SPEC-040-R-81 deviation",first.exit.slots.size()==1);
    auto next=staff(1,10,101);next.settings=b.settings;next.entry=first.exit;next.notes={note(2,pitch(Letter::F),0)};
    auto r=resolve(next);golden("SPEC-040-R-51 next bars",r.notes[0].reason==Reason::next_bars);
    next.settings.enabled=false;r=resolve(next);golden("SPEC-040-R-53 pure off",!r.notes[0].shown&&r.exit.slots.empty());
    next.settings.enabled=true;next.settings.parentheses=true;r=resolve(next);golden("SPEC-040-R-52 enclosure",r.notes[0].enclosure==Enclosure::parentheses);
    next.settings=b.settings;next.notes[0]=note(2,pitch(Letter::F,0,5),0);r=resolve(next);
    golden("SPEC-040-R-51 other octaves off",!r.notes[0].shown);
    b.settings=Settings::preset(Preset::thorough);first=resolve(b);next.settings=b.settings;next.entry=first.exit;r=resolve(next);
    golden("SPEC-040-R-51 other octaves next bar",r.notes[0].reason==Reason::other_octaves);
    b.settings.max_beats=2;first=resolve(b);next.settings=b.settings;next.entry=first.exit;r=resolve(next);
    golden("SPEC-040-R-51 max beats",!r.notes[0].shown);
    b.settings.max_beats=4;first=resolve(b);next.settings=b.settings;next.entry=first.exit;r=resolve(next);
    golden("SPEC-040-R-51 max beats inclusive",r.notes[0].shown);
    b.settings=Settings::preset(Preset::thorough);first=resolve(b);
    auto rest=staff(1,10,101);rest.settings=b.settings;rest.entry=first.exit;auto aged=resolve(rest);
    next=staff(1,10,102);next.settings=b.settings;next.entry=aged.exit;next.notes={note(2,pitch(Letter::F),0)};r=resolve(next);
    golden("SPEC-040-R-54 rest bar age",r.notes[0].reason==Reason::next_bars&&aged.exit.slots.begin()->second.age==2);
    next.settings.next_bars=1;r=resolve(next);golden("SPEC-040-R-54 horizon",!r.notes[0].shown);
    // A tie continuation leaves a sounding end-of-bar deviation, but does
    // not change the reader state so a fresh sharp later must be restated.
    next=staff(1,10,101);next.settings=Settings::preset(Preset::standard);next.entry=first.exit;
    next.notes={note(2,pitch(Letter::F,1),0),note(3,pitch(Letter::F,1),1)};next.notes[0].tie_continuation=true;
    r=resolve(next);golden("SPEC-040-R-40.7 tie",!r.notes[0].shown&&r.notes[0].tie_candidate&&r.notes[1].required);
    golden("SPEC-040-R-42 tie restate",at_system_start(r.notes[0],model::AccidentalDisplay::automatic,TieRestate::plain).glyph=="accidentalSharp");
    golden("SPEC-040-R-42 parentheses",at_system_start(r.notes[0],model::AccidentalDisplay::automatic,TieRestate::parentheses).enclosure==Enclosure::parentheses);
    next.notes.pop_back();r=resolve(next);golden("SPEC-040-R-81 tie deviation",r.exit.slots.size()==1&&r.exit.slots.begin()->second.age==1);
    auto third=staff(1,10,102);third.settings=next.settings;third.entry=r.exit;third.notes={note(4,pitch(Letter::F),0)};
    golden("SPEC-040-R-51 tied deviation",resolve(third).notes[0].reason==Reason::next_bars);
    b=staff();b.settings=Settings::preset(Preset::standard);b.notes={note(1,pitch(Letter::F,1),0),note(2,pitch(Letter::F,1),0)};
    b.notes[0].instant.grace_slot=-1;b.notes[0].principal=b.notes[1].event;r=resolve(b);
    golden("SPEC-040-R-51 grace",r.notes[0].required&&r.notes[1].reason==Reason::after_grace);
    b=staff();b.settings=Settings::preset(Preset::standard);b.initial_key=key(2);b.changes={{{},ChangeKind::key,key(0),false}};b.notes={note(1,pitch(Letter::F),0)};
    golden("SPEC-040-R-51 cancellation hidden",resolve(b).notes[0].reason==Reason::after_key);
    b.changes[0].cancellation_shown=true;golden("SPEC-040-R-51 cancellation visible",!resolve(b).notes[0].shown);
    // Same instrument partner, plus concert-letter clash in another instrument.
    b=staff(1,10);b.settings=Settings::preset(Preset::thorough);b.notes={note(1,pitch(Letter::C,1),0)};
    auto partner=staff(2,10);partner.settings=b.settings;partner.notes={note(2,pitch(Letter::C),1)};
    auto together=must(resolve_bar(std::vector{b,partner}));golden("SPEC-040-R-51 other staves",together[1].notes[0].reason==Reason::other_staves);
    auto upper_next=staff(1,10,101),lower_next=staff(2,10,101);
    upper_next.settings=lower_next.settings=b.settings;upper_next.entry=together[0].exit;lower_next.entry=together[1].exit;
    lower_next.notes={note(3,pitch(Letter::C),0)};
    auto partner_next=must(resolve_bar(std::vector{upper_next,lower_next}));
    golden("SPEC-040-R-51 other staves previous bar",partner_next[1].notes[0].reason==Reason::other_staves);
    partner.instrument=id(11);partner.settings.other_instruments=true;partner.notes={note(2,pitch(Letter::D),0)};partner.notes[0].concert=pitch(Letter::C);
    together=must(resolve_bar(std::vector{b,partner}));golden("SPEC-040-R-51 concert clash",together[1].notes[0].reason==Reason::other_instruments);
    auto merged=merge_contexts(std::vector{together[0].exit,together[1].exit});golden("SPEC-040-R-55 merge",merged.slots.begin()->second.value.conflicted);
    golden("SPEC-040-R-55 deterministic merge",merged==merge_contexts(std::vector{together[1].exit,together[0].exit}));
    // After the bounded horizon, changed prior history no longer affects
    // an empty staff-bar's context; later recomputation equals from scratch.
    auto edited=staff();edited.settings=Settings::preset(Preset::standard);edited.notes={note(1,pitch(Letter::G,1),0)};
    auto original=edited;original.notes[0].displayed=pitch(Letter::G);original.notes[0].concert=original.notes[0].displayed;
    auto old_exit=resolve(original).exit,new_exit=resolve(edited).exit;
    CHECK(old_exit!=new_exit);
    auto empty=staff(1,10,101);empty.settings=edited.settings;empty.entry=old_exit;auto old_rest=resolve(empty);empty.entry=new_exit;auto new_rest=resolve(empty);
    golden("SPEC-040-R-81 bounded horizon cutoff",old_rest.exit==new_rest.exit);

}
// Minimal real model fixture with two transposing layouts; immutable ObjectRef
// access on cand/m01. All music is original synthetic data.
struct Fixture {
    model::Score::Parts parts;Id flow,staff_id,transposed,concert;
    std::vector<Id> note_ids;
    std::vector<Id> event_ids;
    Id add(Id parent,model::Slot slot,model::ObjectData value){
        auto n=must(parts.allocator.allocate());
        if(parent.is_valid()){
            auto it=std::find_if(parts.objects.begin(),parts.objects.end(),[&](const auto& o){return o.id==parent;});
            CHECK(it!=parts.objects.end());auto* children=model::children_of(it->data,slot);CHECK(children);children->push_back(n);
        }else parts.root_children[model::root_slot_index(slot)].push_back(n);
        parts.objects.push_back({n,parent,slot,std::move(value)});return n;
    }
    Fixture(){
        using namespace model;
        parts.document_id=DocumentId::from_random_bytes({});
        PlayerData p;p.name_full="Test Brass";p.name_short="TB";auto player=add({},model::Slot::score_players,p);
        InstrumentData i;i.type_id="brass.trumpet";i.name_full="Test Brass";i.name_short="TB";i.family=InstrumentFamily::brass;i.transposition=interval(-1,-2);
        auto inst=add(player,model::Slot::player_instruments,i);staff_id=add(inst,model::Slot::instrument_staves,StaffData{});
        FlowData f;f.players={player};flow=add({},model::Slot::score_flows,f);
        auto b1=add(flow,model::Slot::flow_bars,BarData{}),b2=add(flow,model::Slot::flow_bars,BarData{});
        MeterChangeData meter;meter.position.bar=b1;add(flow,model::Slot::flow_meter_changes,meter);
        TempoMarkData tempo;tempo.position.bar=b1;add(flow,model::Slot::flow_tempo_marks,tempo);
        KeyChangeData k;k.position.bar=b1;k.key=key(5);add(flow,model::Slot::flow_key_changes,k);
        k.position.bar=b2;k.key=key(0);k.cancellation=CancellationDisplay::hide;add(flow,model::Slot::flow_key_changes,k);
        InstrumentChangeData change;change.position.bar=b1;change.player=player;change.instrument=inst;add(flow,model::Slot::flow_instrument_changes,change);
        StaffTimelineData t;t.staff=staff_id;auto timeline=add(flow,model::Slot::flow_staff_timelines,t);
        for(Id b:{b1,b2}){
            CellData c;c.bar=b;auto cell=add(timeline,model::Slot::timeline_cells,c);auto voice=add(cell,model::Slot::cell_voices,VoiceData{});
            for(int j=0;j<4;++j){EventData e;e.variant=EventVariant::chord;e.value={core::BaseValue::quarter,0};auto event=add(voice,model::Slot::voice_items,e);
                NoteData n;n.pitch=pitch(Letter::D,j<2||j==3?1:0);event_ids.push_back(event);note_ids.push_back(add(event,model::Slot::event_notes,n));}
        }
        for(auto& obj:parts.objects)if(obj.id==note_ids[3])std::get<NoteData>(obj.data).tie_target=note_ids[4];
        LayoutData l;l.kind=LayoutKind::full_score;l.name="Transposed";l.players={player};
        transposed=add({},model::Slot::score_layouts,l);add(transposed,model::Slot::layout_condensing_settings,CondensingSettingsData{});
        l.kind=LayoutKind::part;l.name="Concert";l.concert_pitch=true;concert=add({},model::Slot::score_layouts,l);add(concert,model::Slot::layout_condensing_settings,CondensingSettingsData{});
    }
};
void adapter(){
    Fixture fixture;auto score=must(model::Score::from_parts(fixture.parts));
    auto bad=must(model::find_document_violations(score));for(const auto& v:bad)std::cerr<<v.invariant.view()<<": "<<v.what.view()<<'\n';
    CHECK(bad.empty());
    auto before=must(model::canonical_dump(score));
    auto transposed=must(resolve_flow(score,fixture.flow,fixture.transposed));
    auto concert=must(resolve_flow(score,fixture.flow,fixture.concert));
    CHECK(transposed.size()==2&&concert.size()==2);
    golden("SPEC-040-R-32 transposed model",transposed[0].notes[0].displayed==pitch(Letter::F)&&!transposed[0].notes[0].shown);
    golden("SPEC-040-R-30 concert model",concert[0].notes[0].displayed==pitch(Letter::D,1)&&!concert[0].notes[0].shown);
    golden("SPEC-040-R-32 tie across written key change",transposed[1].notes[0].displayed==transposed[0].notes[3].displayed&&
        !transposed[1].notes[0].shown);
    golden("SPEC-040-R-40.7 following attack",transposed[1].notes[1].required);

    golden("SPEC-040-R-01 immutable",must(model::canonical_dump(score))==before&&must(resolve_flow(score,fixture.flow,fixture.transposed))==transposed);
}

void cross_staff_adapter(){
    using namespace model;
    Fixture f;
    // Remove tie for this separate fixture, use a concert layout with C key.
    Id inst,timeline,player,bar;
    for(auto& o:f.parts.objects){
        if(o.id==f.staff_id)inst=o.parent;
        if(o.id==f.note_ids[3])std::get<NoteData>(o.data).tie_target={};
        if(o.id==f.event_ids[0])std::get<EventData>(o.data).staff_shift=1;
        if(auto* k=std::get_if<KeyChangeData>(&o.data))k->key=key(0);
        if(auto* t=std::get_if<StaffTimelineData>(&o.data);t&&t->staff==f.staff_id)timeline=o.id;
    }
    for(auto& o:f.parts.objects){
        if(o.id==inst){auto& data=std::get<InstrumentData>(o.data);data.transposition=interval(0,0);player=o.parent;}
        if(o.id==timeline){auto& data=std::get<StaffTimelineData>(o.data);
            auto cell=data.cells.front();
            for(auto& c:f.parts.objects)if(c.id==cell)bar=std::get<CellData>(c.data).bar;}
    }
    CHECK(player.is_valid()&&bar.is_valid());
    auto lower=f.add(inst,model::Slot::instrument_staves,StaffData{});
    StaffData mirror;mirror.mirror_source=f.staff_id;auto mirror_id=f.add(inst,model::Slot::instrument_staves,mirror);
    StaffTimelineData t;t.staff=lower;auto tl=f.add(f.flow,model::Slot::flow_staff_timelines,t);
    CellData c;c.bar=bar;auto cell=f.add(tl,model::Slot::timeline_cells,c);auto voice=f.add(cell,model::Slot::cell_voices,VoiceData{});
    std::vector<Id> lower_notes;
    for(int j=0;j<4;++j){
        EventData e;e.variant=EventVariant::chord;e.value={core::BaseValue::quarter,0};
        auto event=f.add(voice,model::Slot::voice_items,e);
        NoteData n;n.pitch=pitch(Letter::D,1);lower_notes.push_back(f.add(event,model::Slot::event_notes,n));
    }
    // Keep a distinct natural E in the lower staff's simultaneous chord.
    for(auto& o:f.parts.objects)if(o.id==lower_notes[0])std::get<NoteData>(o.data).pitch=pitch(Letter::E);
    auto score=must(Score::from_parts(f.parts));auto bad=must(find_document_violations(score));
    for(const auto& v:bad)std::cerr<<v.invariant.view()<<": "<<v.what.view()<<'\n';
    CHECK(bad.empty());
    auto r=must(resolve_flow(score,f.flow,f.concert));
    auto find_staff=[&](Id s)->const StaffResult&{auto it=std::find_if(r.begin(),r.end(),[&](const auto& x){return x.staff==s&&x.bar==bar;});CHECK(it!=r.end());return *it;};
    const auto& up=find_staff(f.staff_id);const auto& bottom=find_staff(lower);const auto& mirrored=find_staff(mirror_id);
    golden("SPEC-040-R-40.1 cross-staff destination",find(bottom,f.note_ids[0]).required&&!find(bottom,lower_notes[1]).shown);
    golden("SPEC-040-R-40.1 separate staff",find(up,f.note_ids[1]).required);
    golden("SPEC-040-R-40.9 standard mirror",find(mirrored,f.note_ids[0]).required&&!find(mirrored,f.note_ids[1]).shown);
}
} // namespace
int main(int argc,char** argv){
    CHECK(argc==2);
    std::ifstream file(argv[1]);CHECK(file.good());
    std::string expected((std::istreambuf_iterator<char>(file)),{});
    auto b=staff();b.notes={note(1,pitch(Letter::C,1),0)};
    golden("SPEC-040 G10 resolved text",resolved_dump(std::vector{resolve(b)})==expected);
    tables();spelling_cases();bar_cases();courtesy_cases();adapter();cross_staff_adapter();
    std::cout<<cases<<" SPEC-040 golden cases, "<<checks<<" checks passed\n";
}
