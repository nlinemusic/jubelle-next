// Integer line-of-fifths service; SPEC-040 R-01/R-03/R-11..15/R-30..35/R-72.
#include "jubelle/accidentals/spelling.h"
#include <algorithm>
#include <array>
#include <cstdlib>
#include <limits>
#include <map>
#include <set>
#include <tuple>

namespace jubelle::accidentals {
namespace {
constexpr std::array<int,7> naturals{0,2,4,-1,1,3,5};
constexpr std::array<Letter,7> letter_by_fifths{Letter::F,Letter::C,Letter::G,Letter::D,Letter::A,Letter::E,Letter::B};
int mod(int n,int d){int r=n%d;return r<0?r+d:r;}
int floor_div(int n,int d){return (n-mod(n,d))/d;}
int alteration(int p){return floor_div(p+1,7);}
Letter letter(int p){return letter_by_fifths[static_cast<std::size_t>(mod(p+1,7))];}
int natural(Letter l){const auto i=static_cast<std::size_t>(l);return i<naturals.size()?naturals[i]:0;}
bool unusual(int p){
    const auto l=letter(p);const auto a=alteration(p);
    return std::abs(a)>=2||(a==1&&(l==Letter::B||l==Letter::E))||
        (a==-1&&(l==Letter::C||l==Letter::F));
}
struct Window {int low,high,k;};
std::optional<Window> window(const KeySignature& key){
    if(key.form==model::KeyForm::custom)return {};
    if(key.form!=model::KeyForm::standard&&key.form!=model::KeyForm::open)return {};
    if(key.form==model::KeyForm::standard&&(key.fifths < -15||key.fifths>15))return {};
    const int k=key.form==model::KeyForm::standard?static_cast<int>(key.fifths):0;
    const bool minor=key.form==model::KeyForm::standard&&key.mode==model::KeyMode::minor;
    return minor?Window{k-2,k+9,k}:Window{k-4,k+7,k};
}
bool within(int p,Window w){return p>=w.low&&p<=w.high;}
bool avoided(int p,Window w){return unusual(p)&&!within(p,w);}
auto rank(int p,Window w){return std::tuple{!within(p,w),std::abs(alteration(p)),p};}
std::vector<int> candidates(std::int64_t semitone){
    std::vector<int> c;int cls=static_cast<int>(semitone%12);if(cls<0)cls+=12;
    for(int p=-15;p<=19;++p)if(mod(7*p,12)==cls)c.push_back(p);
    return c;
}
std::optional<int> key_candidate(const std::vector<int>& c,Window w){
    for(int p:c)if(within(p,w))return p;
    // Theoretical keys beyond ordinary signatures can have a window outside
    // the permitted double-accidental candidate range; use nearest window.
    if(c.empty())return {};
    const int middle=w.low+w.high;
    return *std::min_element(c.begin(),c.end(),[&](int a,int b){
        return std::tuple{std::abs(2*a-middle),rank(a,w)}<std::tuple{std::abs(2*b-middle),rank(b,w)};
    });
}
int nearest(const std::vector<int>& c,Rational centre,Window w){
    // candidates and centre within finite fifths domain: subtraction safe.
    return *std::min_element(c.begin(),c.end(),[&](int a,int b){
        const auto da=Rational::integer(a).subtract(centre),db=Rational::integer(b).subtract(centre);
        return std::tuple{da->absolute(),rank(a,w)}<std::tuple{db->absolute(),rank(b,w)};
    });
}
std::optional<SpelledPitch> shift_octave(SpelledPitch p,std::int64_t shift){
    const auto o=static_cast<std::int64_t>(p.octave())+shift;
    if(o<std::numeric_limits<std::int32_t>::min()||o>std::numeric_limits<std::int32_t>::max())return {};
    auto result=SpelledPitch::make(p.letter(),p.alteration(),static_cast<std::int32_t>(o));
    return result?std::optional{*result}:std::nullopt;
}
struct PitchParts {int fifths;std::int64_t integer_midi;Rational fraction;};
std::optional<PitchParts> split(SpelledPitch p){
    const auto a=p.alteration();
    const auto whole=a.num()/a.den();
    auto fraction=a.subtract(Rational::integer(static_cast<int>(whole)));
    const auto midi=12*(static_cast<std::int64_t>(p.octave())+1)+model::letter_semitone(p.letter())+whole;
    if(!fraction)return {};
    return PitchParts{fifths_position(p),midi,*fraction};
}
std::optional<SpelledPitch> with_fraction(int p,std::int64_t midi,Rational fraction){
    auto base=pitch_at_fifths(p,midi);if(!base)return {};
    auto a=base->alteration().add(fraction);if(!a)return {};
    auto pitch=SpelledPitch::make(base->letter(),*a,base->octave());
    return pitch?std::optional{*pitch}:std::nullopt;
}
// Add a valid small instrument interval to the semitone coordinate.
std::optional<std::int64_t> add_midi(std::int64_t n,std::int64_t d){
    if((d>0&&n>std::numeric_limits<std::int64_t>::max()-d)||
       (d<0&&n<std::numeric_limits<std::int64_t>::min()-d))return {};
    return n+d;
}
bool valid_domain(const WrittenKey& k){
    return k.shift_fifths>=-30&&k.shift_fifths<=30&&
        (k.adjustment==-12||k.adjustment==0||k.adjustment==12)&&
        k.transposition.semitones().is_integer()&&k.transposition.semitones()>=Rational::integer(-120)&&
        k.transposition.semitones()<=Rational::integer(120);
}
std::optional<int> fit(int p,int max_alt){
    if(std::abs(alteration(p))<=max_alt)return p;
    for(int offset:{-12,12})if(std::abs(alteration(p+offset))<=max_alt)return p+offset;
    return {};
}
} // namespace

Slot slot_of(SpelledPitch p){return {p.letter(),p.octave()};}
int fifths_position(SpelledPitch p) noexcept {
    return natural(p.letter())+7*static_cast<int>(p.alteration().num()/p.alteration().den());
}
std::optional<SpelledPitch> pitch_at_fifths(int p,std::int64_t midi){
    // Guard even malformed API callers; the model permits at most triple accidentals.
    if(p < -22||p>26||midi < -30000000000LL||midi>30000000000LL)return {};
    const auto l=letter(p);const auto a=alteration(p);
    if(std::abs(a)>3)return {};
    const auto base=midi-model::letter_semitone(l)-a;
    if(base%12!=0)return {};
    const auto octave=base/12-1;
    if(octave<std::numeric_limits<std::int32_t>::min()||octave>std::numeric_limits<std::int32_t>::max())return {};
    auto result=SpelledPitch::make(l,Rational::integer(a),static_cast<std::int32_t>(octave));
    return result?std::optional{*result}:std::nullopt;
}
Rational key_alteration(const KeySignature& key,Slot s){
    if(key.form==model::KeyForm::standard&&key.fifths>=-15&&key.fifths<=15) {
        const int k=static_cast<int>(key.fifths);
        const int p=k-1+mod(natural(s.letter)-(k-1),7);
        return Rational::integer(alteration(p));
    }
    if(key.form==model::KeyForm::custom){
        Rational generic;
        for(const auto& a:key.accidentals)if(a.letter==s.letter){
            if(a.octave&&*a.octave==s.octave)return a.alteration;
            if(!a.octave)generic=a.alteration;
        }
        return generic;
    }
    return {};
}
bool unusual_spelling(SpelledPitch p,const KeySignature& key){
    auto w=window(key);return unusual(fifths_position(p))&&(!w||!within(fifths_position(p),*w));
}
KeySignature WrittenKey::printed_key() const{
    if(!suppress_signature)return key;
    KeySignature result;result.form=model::KeyForm::open;return result;
}
std::optional<WrittenKey> written_key(const KeySignature& concert,SpelledInterval interval,
    const std::optional<KeySignature>& override_key,bool suppress){
    auto f=model::interval_fifths(interval);
    // Catalogue transpositions are small; reject unrepresentable/non-integral domains.
    if(!f||*f < -30||*f>30||interval.steps() < -100||interval.steps()>100||
       interval.semitones()<Rational::integer(-120)||interval.semitones()>Rational::integer(120))return {};
    const int t=-static_cast<int>(*f);
    WrittenKey result{concert,interval,t,0,suppress};
    if(concert.form==model::KeyForm::open){
        if(override_key&&override_key->form!=model::KeyForm::open)return {};
        return result;
    }
    if(concert.form==model::KeyForm::custom){
        if(override_key){result.key=*override_key;return result;}
        auto k=model::written_key(concert,interval,model::EnharmonicPolicy::as_transposed);
        if(!k)return {};
        result.key=*k;return result;
    }
    if(concert.fifths < -15||concert.fifths>15)return {};
    const int exact=static_cast<int>(concert.fifths)+t;
    int choice=0;
    if(override_key){
        if(override_key->form!=model::KeyForm::standard||
           override_key->fifths<-15||override_key->fifths>15)return {};
        choice=static_cast<int>(override_key->fifths);
        if(choice-exact != 0&&std::abs(choice-exact)!=12)return {};
        result.key=*override_key;
    }else{
        std::vector<int> viable;
        for(int p:{exact-12,exact,exact+12})if(p>=-7&&p<=7)viable.push_back(p);
        if(viable.empty())return {};
        const bool flats=t>0||(t==0&&concert.fifths<0);
        choice=*std::min_element(viable.begin(),viable.end(),[&](int a,int b){
            return std::tuple{std::abs(a),flats?a>0:a<0,a}<std::tuple{std::abs(b),flats?b>0:b<0,b};
        });
        result.key.fifths=choice;
    }
    result.adjustment=choice-exact;
    return result;
}
std::optional<SpelledPitch> written_pitch(SpelledPitch concert,const WrittenKey& key,
    std::optional<SpelledPitch> override_pitch,std::optional<SpelledPitch> tie_first,
    bool simplify_open,std::int32_t octave){
    if(!valid_domain(key))return {};
    if(override_pitch){
        auto a=concert.semitone(),b=override_pitch->semitone();if(!a||!b)return {};
        auto expected=a->subtract(key.transposition.semitones());
        if(!expected||*expected!=*b)return {};
        return shift_octave(*override_pitch,octave);
    }
    const auto part=split(concert);if(!part||!key.transposition.semitones().is_integer())return {};
    const auto midi=add_midi(part->integer_midi,-key.transposition.semitones().num());if(!midi)return {};
    int p=part->fifths+key.shift_fifths+key.adjustment;
    auto fitted=fit(p,2);if(!fitted)return {};p=*fitted;
    if(key.key.form==model::KeyForm::open&&simplify_open&&unusual(p)&&!unusual(part->fifths)){
        for(int d:{-12,12})if(!unusual(p+d)&&std::abs(alteration(p+d))<=std::abs(alteration(p))){p+=d;break;}
    }
    if(tie_first){
        // Microtonal written alterations may cross zero (the fractional
        // part rounded toward zero can change sign); compare total pitch,
        // not the split fraction of the two spellings.
        auto a=concert.semitone(),b=tie_first->semitone();if(!a||!b)return {};
        auto expected=a->subtract(key.transposition.semitones());
        if(!expected||*expected!=*b)return {};
        return shift_octave(*tie_first,octave);
    }
    auto written=with_fraction(p,*midi,part->fraction);
    if(!written)return {};
    return shift_octave(*written,octave);
}
std::optional<SpelledPitch> concert_display_pitch(SpelledPitch pitch,SpelledInterval interval,
    bool keep,std::int32_t octave){
    const auto extra=keep?-(interval.steps()/7):0;
    if(extra < -1000||extra>1000)return {};
    return shift_octave(pitch,extra+octave);
}
std::optional<EnteredPitch> concert_from_written(SpelledPitch written,const WrittenKey& key,bool simplify){
    if(!valid_domain(key))return {};
    auto parts=split(written);if(!parts)return {};
    auto midi=add_midi(parts->integer_midi,key.transposition.semitones().num());if(!midi)return {};
    auto position=fit(parts->fifths-key.shift_fifths-key.adjustment,
        written.alteration().absolute()<=Rational::integer(2)?2:3);if(!position)return {};
    auto concert=with_fraction(*position,*midi,parts->fraction);
    if(!concert)return {};
    auto derived=written_pitch(*concert,key,{}, {},simplify);
    if(!derived)return {};
    return EnteredPitch{*concert,*derived==written?std::nullopt:std::optional{written}};
}

std::optional<std::vector<Spelling>> spell(std::span<const SpellOnset> onsets,SpellMode mode){
    if(mode!=SpellMode::step_time&&mode!=SpellMode::batch)return {};
    struct Work {UnspelledNote note;std::vector<int> candidates;int p{};bool fixed{};};
    struct Prior {std::int64_t midi,voice;int p;Rational end;};
    for(std::size_t i=0;i<onsets.size();++i){
        if(i&&onsets[i].beat<=onsets[i-1].beat)return {};
        if(onsets[i].notes.size()>1000000||!window(onsets[i].key))return {};
        for(const auto& n:onsets[i].notes)
            if(n.midi<-30000000000LL||n.midi>30000000000LL||n.end_beat<onsets[i].beat)return {};
    }
    std::vector<Prior> history;
    std::map<std::int64_t,std::vector<Prior>> previous;
    std::vector<Spelling> result;std::set<Id> ids;
    for(std::size_t i=0;i<onsets.size();++i){
        const auto& onset=onsets[i];if(i&&onset.beat<=onsets[i-1].beat)return {};
        if(onset.notes.empty())continue;
        auto w=window(onset.key);if(!w)return {};
        auto lower=onset.beat.subtract(Rational::integer(2));if(!lower)return {};
        std::erase_if(history,[&](const Prior& p){return p.end<=*lower;});
        std::int64_t sum=0;
        for(const auto& p:history)sum+=p.p;
        auto centre=history.empty()?std::optional<Rational>{}:std::optional<Rational>{*Rational::make(sum,static_cast<std::int64_t>(history.size()))};
        auto window_centre=*Rational::make(w->low+w->high,2);
        std::vector<Work> work;work.reserve(onset.notes.size());
        for(const auto& n:onset.notes){
            if(!n.id.is_valid()||!ids.insert(n.id).second||n.voice<1||n.voice>8||
               n.end_beat<onset.beat||n.midi<-30000000000LL||n.midi>30000000000LL)return {};
            auto c=candidates(n.midi);auto kp=key_candidate(c,*w);if(!kp)return {};
            Work v{n,std::move(c),*kp,false};
            const bool diatonic=v.p>=w->k-1&&v.p<=w->k+5;
            v.fixed=diatonic;
            if(!diatonic){
                std::optional<int> chromatic;
                if(mode==SpellMode::batch){
                    for(std::size_t j=i+1;j<onsets.size();++j){
                        bool exists=false;
                        auto nextw=window(onsets[j].key);if(!nextw)return {};
                        for(const auto& next:onsets[j].notes)if(next.voice==n.voice){
                            exists=true;const auto delta=next.midi-n.midi;
                            if(delta!=1&&delta!=-1)continue;
                            auto q=key_candidate(candidates(next.midi),*nextw);
                            if(q&&*q>=nextw->k-1&&*q<=nextw->k+5){
                                int candidate=*q+(delta==1?5:-5);
                                if(std::find(v.candidates.begin(),v.candidates.end(),candidate)!=v.candidates.end()&&
                                   (!chromatic||rank(candidate,*w)<rank(*chromatic,*w)))chromatic=candidate;
                            }
                        }
                        if(exists)break;
                    }
                }
                if(!chromatic)for(const auto& prior:previous[n.voice]){
                    const auto delta=n.midi-prior.midi;if(delta!=1&&delta!=-1)continue;
                    int p=prior.p+(delta==1?7:-7);
                    if(std::find(v.candidates.begin(),v.candidates.end(),p)!=v.candidates.end()&&
                       (!chromatic||rank(p,*w)<rank(*chromatic,*w)))chromatic=p;
                }
                bool context=false;
                if(chromatic){v.p=*chromatic;v.fixed=true;}
                else if(centre&&Rational::integer(v.p).subtract(*centre)->absolute()>Rational::integer(6)){
                    v.p=nearest(v.candidates,*centre,*w);context=true;
                }
                if(avoided(v.p,*w)){
                    auto viable=v.candidates;std::erase_if(viable,[&](int p){return avoided(p,*w);});
                    if(!viable.empty())v.p=nearest(viable,context?*centre:window_centre,*w);
                }
            }
            work.push_back(std::move(v));
        }
        std::sort(work.begin(),work.end(),[](const Work& a,const Work& b){return std::tuple{a.note.midi,a.note.voice,a.note.id}<std::tuple{b.note.midi,b.note.voice,b.note.id};});
        if(work.size()>1&&std::any_of(work.begin(),work.end(),[](const Work& a){return !a.fixed;})){
            // R-12: score candidate sets with scaled exact mean absolute deviation.
            // Use bounded integer operations; candidate range [-15,19] and <=1e6 notes.
            if(work.size()>1000000)return {};
            const auto n=static_cast<std::int64_t>(work.size());
            struct Set {std::vector<int> p;std::int64_t spread{};std::size_t inside{};bool avoids{};};
            std::vector<Set> sets;
            std::set<int> anchors;for(const auto& v:work)for(int p:v.candidates)anchors.insert(p);
            for(int anchor:anchors){
                Set s;std::int64_t total=0;
                for(const auto& v:work){
                    const int p=v.fixed?v.p:nearest(v.candidates,Rational::integer(anchor),*w);
                    s.p.push_back(p);total+=p;s.inside+=within(p,*w);s.avoids=s.avoids||avoided(p,*w);
                }
                for(int p:s.p)s.spread+=std::abs(n*p-total);
                sets.push_back(std::move(s));
            }
            const auto less=[&](const Set& a,const Set& b){
                if(a.spread!=b.spread)return a.spread<b.spread;
                if(a.inside!=b.inside)return a.inside>b.inside;
                for(std::size_t j=0;j<a.p.size();++j)if(a.p[j]!=b.p[j])return rank(a.p[j],*w)<rank(b.p[j],*w);
                return false;
            };
            auto best=std::min_element(sets.begin(),sets.end(),less);
            if(best->avoids){
                auto clean=best;
                for(auto it=sets.begin();it!=sets.end();++it)if(!it->avoids&&it->spread<=best->spread+3*n&&
                    (clean==best||less(*it,*clean)))clean=it;
                best=clean;
            }
            for(std::size_t j=0;j<work.size();++j)work[j].p=best->p[j];
        }
        std::set<std::int64_t> voices;for(const auto& v:work)voices.insert(v.note.voice);
        for(auto voice:voices)previous[voice].clear();
        std::sort(work.begin(),work.end(),[](const Work& a,const Work& b){return std::tuple{a.note.voice,a.note.midi,a.note.id}<std::tuple{b.note.voice,b.note.midi,b.note.id};});
        for(const auto& v:work){
            auto p=pitch_at_fifths(v.p,v.note.midi);if(!p)return {};
            result.push_back({v.note.id,*p,avoided(v.p,*w)});
            Prior prior{v.note.midi,v.note.voice,v.p,v.note.end_beat};if(v.note.end_beat>onset.beat)history.push_back(prior);
            previous[v.note.voice].push_back(prior);
        }
    }
    return result;
}
} // namespace jubelle::accidentals
