// SPEC-040 T-040-20..24 and T-040-11. Original seeded fixtures, reader
// oracle independent of the resolver. No protected musical source.
#include "jubelle/accidentals/accidentals.h"
#include <algorithm>
#include <array>
#include <cstdlib>
#include <iostream>
#include <map>
#include <random>
#include <tuple>
using namespace jubelle;
using namespace jubelle::accidentals;
namespace {
std::uint64_t case_no{},checks{};
constexpr std::uint64_t seed=0x40acc1de2026ULL;
#define CHECK(x) do{++checks;if(!(x)){std::cerr<<"seed "<<seed<<" case "<<case_no<<" line "<<__LINE__<<": "<<#x<<'\n';std::exit(1);}}while(false)
template<class T>T must(std::optional<T> r){CHECK(r);return std::move(*r);}
template<class T>T must(core::Result<T> r){CHECK(r);return std::move(*r);}
Rational frac(int n,int d){return must(Rational::make(n,d));}
Id id(std::uint64_t n){return Id::from_value(n);}
std::mt19937_64 rng(seed);
int random(int n){return static_cast<int>(rng()%static_cast<std::uint64_t>(n));}
KeySignature key(int k){KeySignature r;r.fifths=k;r.mode=model::KeyMode::major;return r;}
SpelledPitch pitch(){
    return must(SpelledPitch::make(static_cast<Letter>(random(7)),frac(random(9)-4,2),3+random(3)));
}
StaffBar bar(std::uint64_t n){
    StaffBar b;b.staff=id(1);b.instrument=id(2);b.bar=id(n);b.initial_key=key(random(15)-7);
    b.settings.enabled=false;
    for(unsigned i=0;i<8;++i){
        NoteInput note;note.note=id(100+n*20+i);note.event=id(200+n*20+i);
        note.displayed=pitch();note.concert=note.displayed;
        const int beat=static_cast<int>(i/2);
        note.instant={frac(beat,4),0};note.beat=Rational::integer(beat);note.voice=i%2+1;
        note.visible=random(9)!=0;note.pitched=random(12)!=0;
        // Deliberately vary duplicate slots and simultaneous clash.
        if(i%2&&random(3)==0){
            auto prev=b.notes.back().displayed;
            note.displayed=must(SpelledPitch::make(prev.letter(),random(2)?prev.alteration():frac(random(9)-4,2),prev.octave()));
            note.concert=note.displayed;
        }
        b.notes.push_back(note);
    }
    if(random(3)==0)b.changes.push_back({{frac(1,2),0},ChangeKind::key,key(random(15)-7),true});
    if(random(4)==0)b.changes.push_back({{frac(3,4),0},ChangeKind::octave_boundary,{},true});
    if(random(4)==0){b.notes[2].instant.grace_slot=-1;b.notes[2].principal=b.notes[3].event;}
    return b;
}
// Oracle: reconstruct what a reader can infer independently. Key alterations
// use repeated conventional order, not fifths_position or key_alteration.
Rational signature(const KeySignature& k,Letter l){
    const int f=static_cast<int>(k.fifths);
    constexpr Letter up[]{Letter::F,Letter::C,Letter::G,Letter::D,Letter::A,Letter::E,Letter::B};
    constexpr Letter down[]{Letter::B,Letter::E,Letter::A,Letter::D,Letter::G,Letter::C,Letter::F};
    int a=0;for(int i=0;i<std::abs(f);++i)if((f<0?down:up)[i%7]==l)a+=f<0?-1:1;
    return Rational::integer(a);
}
Rational decode(const std::string& glyph){
    if(glyph=="accidentalNatural")return {};
    if(glyph=="accidentalFlat")return Rational::integer(-1);
    if(glyph=="accidentalSharp")return Rational::integer(1);
    if(glyph=="accidentalDoubleFlat")return Rational::integer(-2);
    if(glyph=="accidentalDoubleSharp")return Rational::integer(2);
    if(glyph=="accidentalQuarterToneFlatStein")return frac(-1,2);
    if(glyph=="accidentalQuarterToneSharpStein")return frac(1,2);
    if(glyph=="accidentalThreeQuarterTonesFlatZimmermann")return frac(-3,2);
    if(glyph=="accidentalThreeQuarterTonesSharpStein")return frac(3,2);
    CHECK(false);return {};
}
void oracle(const StaffBar& b,const StaffResult& r){
    using PitchSlot=std::pair<Letter,int>;
    std::map<PitchSlot,std::optional<Rational>> state; // null = clash
    KeySignature k=b.initial_key;std::size_t change=0;
    std::map<Id,const ResolvedNote*> outputs;for(const auto& n:r.notes)outputs[n.note]=&n;
    auto notes=b.notes;
    std::sort(notes.begin(),notes.end(),[](auto a,auto c){return std::tuple{a.instant,a.voice,a.note}<std::tuple{c.instant,c.voice,c.note};});
    for(std::size_t first=0;first<notes.size();){
        std::size_t end=first+1;while(end<notes.size()&&notes[end].instant==notes[first].instant)++end;
        while(change<b.changes.size()&&b.changes[change].instant<=notes[first].instant){
            const auto& c=b.changes[change++];
            if(c.kind==ChangeKind::key){k=c.key;state.clear();}
            else if(c.kind==ChangeKind::octave_boundary)
                for(auto& [slot,value]:state)if(value&&*value!=signature(k,slot.first))value.reset();
        }
        std::map<PitchSlot,std::vector<const NoteInput*>> simultaneous;
        for(auto i=first;i<end;++i){
            const auto& n=notes[i];const auto* o=outputs.at(n.note);
            CHECK(o->displayed==n.displayed);
            if(!n.visible||!n.pitched){CHECK(!o->shown);continue;}
            simultaneous[{n.displayed.letter(),n.displayed.octave()}].push_back(&n);
        }
        for(const auto& [slot,group]:simultaneous){
            const auto it=state.find(slot);
            auto inferred=it==state.end()?std::optional{signature(k,slot.first)}:it->second;
            bool clash=false;auto a=group.front()->displayed.alteration();
            for(auto n:group)if(n->displayed.alteration()!=a)clash=true;
            bool attacked=false;
            for(auto n:group){
                const auto* o=outputs.at(n->note);
                if(n->tie_continuation){CHECK(!o->required&&!o->shown);continue;}
                attacked=true;
                if(o->shown){
                    CHECK(decode(o->glyph)==n->displayed.alteration());
                    if(!b.settings.enabled&&!clash)CHECK(!inferred||*inferred!=n->displayed.alteration());
                    if(!clash)inferred=decode(o->glyph);
                } else CHECK(!clash&&inferred&&*inferred==n->displayed.alteration());
                if(clash)CHECK(o->required&&o->shown);
            }
            if(attacked)state[slot]=clash?std::nullopt:std::optional{a};
        }
        first=end;
    }
}
StaffResult result(const StaffBar& b){return must(resolve_bar(std::span(&b,1))).front();}
void property(){
    auto first=bar(10),second=bar(11);
    if(random(3)==0&&first.notes.back().pitched&&first.notes.back().visible){
        auto& tied=second.notes.front();tied.displayed=first.notes.back().displayed;tied.concert=tied.displayed;
        tied.tie_continuation=true;tied.pitched=true;tied.visible=true;
    }
    auto a=result(first);auto d=result(second);oracle(first,a);oracle(second,d);
    first.settings=Settings::preset(Preset::thorough);
    auto with=result(first);second.entry=with.exit;second.settings=first.settings;
    auto with2=result(second);oracle(first,with);oracle(second,with2);
    CHECK(a.notes.size()==with.notes.size()&&d.notes.size()==with2.notes.size());
    auto addition=[&](const StaffResult& off,const StaffResult& on){
        for(std::size_t i=0;i<off.notes.size();++i){
            const auto& n=off.notes[i];const auto& m=on.notes[i];CHECK(n.note==m.note&&n.required==m.required&&n.tie_candidate==m.tie_candidate);
            if(n.shown)CHECK(m.shown&&n.glyph==m.glyph&&n.reason==m.reason);
        }
    };
    addition(a,with);addition(d,with2);
    // One user override cannot affect any other output.
    auto copy=second;auto selected=static_cast<std::size_t>(random(static_cast<int>(copy.notes.size())));
    auto chosen=copy.notes[selected].note;copy.notes[selected].override_display=static_cast<model::AccidentalDisplay>(1+random(4));
    auto altered=result(copy);
    for(std::size_t i=0;i<with2.notes.size();++i)if(with2.notes[i].note!=chosen)CHECK(with2.notes[i]==altered.notes[i]);
    // Pure deterministic result independent of stored input order.
    std::reverse(second.notes.begin(),second.notes.end());CHECK(result(second)==with2);
    // Exact pitch preservation for automatic spelling in supplied key domain.
    auto concert=pitch();
    const std::array<SpelledInterval,7> transpositions{
        SpelledInterval::make(-1,Rational::integer(-2)),SpelledInterval::make(-5,Rational::integer(-9)),
        SpelledInterval::make(-4,Rational::integer(-7)),SpelledInterval::make(-2,Rational::integer(-3)),
        SpelledInterval::make(1,Rational::integer(2)),SpelledInterval::make(4,Rational::integer(7)),
        SpelledInterval::make(-7,Rational::integer(-12))};
    auto tr=transpositions[static_cast<std::size_t>(random(7))];
    auto domain=must(written_key(key(random(15)-7),tr));
    auto written=must(written_pitch(concert,domain));
    CHECK(must(written.semitone())==must(must(concert.semitone()).subtract(tr.semitones())));
    auto entered=must(concert_from_written(written,domain));
    CHECK(must(written_pitch(entered.concert,domain,entered.written_override))==written);
    CHECK(must(entered.concert.semitone())==must(concert.semitone()));
    if(!concert.alteration().is_integer())return;
    auto value=must(concert.semitone());
    SpellOnset onset{{},key(random(15)-7),{{id(1),value.num(),1,Rational::integer(1)}}};
    auto spelled=must(spell(std::span(&onset,1),SpellMode::batch));CHECK(spelled.size()==1&&must(spelled[0].pitch.semitone())==value);
}
} // namespace
int main(int argc,char** argv){
#ifdef NDEBUG
    std::uint64_t count=100000;
#else
    std::uint64_t count=10000;
#endif
    if(argc==2)count=std::strtoull(argv[1],nullptr,10);
    CHECK(count>0);
    for(case_no=0;case_no<count;++case_no)property();
    std::cout<<count<<" seeded reader/property cases, "<<checks<<" checks, seed "<<seed<<" passed\n";
}
