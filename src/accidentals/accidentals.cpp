// SPEC-040 R-40..44, R-50..55, R-60..63, R-70..71, R-81..85.
#include "jubelle/accidentals/accidentals.h"
#include <algorithm>
#include <array>
#include <set>
#include <tuple>

namespace jubelle::accidentals {
namespace {
using Display=model::AccidentalDisplay;
struct Seen {
    StateValue value;
    FlowInstant instant;
    Rational beat;
    bool shown{}; // derived sign; user overrides deliberately do not propagate
    Id principal;
};
struct Reader {
    const StaffBar* input{};
    StaffResult out;
    std::vector<const NoteInput*> notes;
    std::vector<Change> changes;
    std::size_t change_index{};
    std::map<Slot,Seen> last;
    std::map<Letter,Seen> last_letter;
    std::map<Slot,Seen> last_sign;
    std::map<Letter,std::map<std::int32_t,Seen>> last_letter_signs;
    std::map<std::pair<Id,Slot>,bool> grace_sign;
    std::optional<FlowInstant> last_clef;
    struct KeyTransition {FlowInstant instant;KeySignature before,after;bool hidden;};
    std::vector<KeyTransition> key_transitions;
    int horizon{};
    bool distances{},letters{};
};
bool valid_key(const KeySignature& key){
    if(key.form==model::KeyForm::open)return key.accidentals.empty();
    if(key.form==model::KeyForm::standard)return key.fifths>=-15&&key.fifths<=15&&key.accidentals.empty();
    if(key.form!=model::KeyForm::custom||key.accidentals.empty())return false;
    std::set<std::pair<Letter,std::optional<std::int32_t>>> seen;
    for(const auto& a:key.accidentals)
        if(static_cast<unsigned>(a.letter)>6||a.alteration.absolute()>Rational::integer(3)||
           !seen.insert({a.letter,a.octave}).second)return false;
    return true;
}
bool settings_valid(const Settings& s){
    return s.next_bars>=0&&s.next_bars<=4&&s.max_beats>=0&&s.max_beats<=32&&
        static_cast<unsigned>(s.tie_restate)<=static_cast<unsigned>(TieRestate::none);
}
bool ordered_key(const NoteInput* a,const NoteInput* b){
    // Slot order is not pitch order; the exact semitone comparison is
    // canonical even for enharmonic pitches and simultaneous voices.
    const auto ap=a->displayed.semitone(),bp=b->displayed.semitone();
    return std::tuple{a->instant,a->voice,ap?*ap:Rational{},a->note}<
           std::tuple{b->instant,b->voice,bp?*bp:Rational{},b->note};
}
StateValue assumed(const Reader& r,Slot s){
    auto it=r.out.final_state.find(s);
    return it==r.out.final_state.end()?StateValue{key_alteration(r.out.final_key,s),false}:it->second;
}
bool active(const StaffBar& staff,const NoteInput& n){return staff.prints_accidentals&&n.visible&&n.pitched;}
bool init(Reader& r,const StaffBar& s){
    if(!s.staff.is_valid()||!s.bar.is_valid()||s.bar_beats.sign()<=0||s.duration.sign()<=0||
       !settings_valid(s.settings)||!valid_key(s.initial_key))return false;
    auto valid_deviation=[](const Deviation& d){
        return d.age>=1&&d.age<=4&&(!d.distance||d.distance->sign()>=0)&&d.value.alteration.absolute()<=Rational::integer(3);
    };
    for(const auto& [slot,d]:s.entry.slots)if(static_cast<unsigned>(slot.letter)>6||!valid_deviation(d))return false;
    for(const auto& [l,d]:s.entry.letters)if(static_cast<unsigned>(l)>6||!valid_deviation(d.record))return false;
    r.input=&s;r.out.staff=s.staff;r.out.bar=s.bar;r.out.final_key=s.initial_key;
    r.horizon=s.settings.enabled?s.settings.next_bars:0;
    r.distances=s.settings.enabled&&s.settings.max_beats>0;
    r.letters=s.settings.enabled&&s.settings.other_octaves;
    r.changes=s.changes;
    std::stable_sort(r.changes.begin(),r.changes.end(),[](const Change& a,const Change& b){
        return std::tuple{a.instant,a.kind}<std::tuple{b.instant,b.kind};
    });
    for(const auto& c:r.changes)if(c.instant.flow_time.sign()<0||c.instant.flow_time>s.duration||
       static_cast<unsigned>(c.kind)>static_cast<unsigned>(ChangeKind::octave_boundary)||
       (c.kind==ChangeKind::key&&!valid_key(c.key)))return false;
    std::set<Id> ids;
    for(const auto& n:s.notes){
        if(!n.note.is_valid()||!ids.insert(n.note).second||n.voice<1||n.voice>8||
           n.instant.flow_time.sign()<0||n.instant.flow_time>s.duration||n.beat.sign()<0||n.beat>s.bar_beats||
           !n.displayed.semitone()||!n.concert.semitone()||
           static_cast<unsigned>(n.override_display)>static_cast<unsigned>(Display::courtesy_brackets))return false;
        r.notes.push_back(&n);
    }
    std::sort(r.notes.begin(),r.notes.end(),ordered_key);
    return true;
}
void change_to(Reader& r,const Change& c){
    if(c.kind==ChangeKind::key){
        r.key_transitions.push_back({c.instant,r.out.final_key,c.key,!c.cancellation_shown});
        r.out.final_state.clear();r.out.final_key=c.key;
    }else if(c.kind==ChangeKind::clef)r.last_clef=c.instant;
    else for(auto& [slot,state]:r.out.final_state)
        if(state.alteration!=key_alteration(r.out.final_key,slot))state.conflicted=true;
}
void controls(Reader& r,FlowInstant t){
    while(r.change_index<r.changes.size()&&r.changes[r.change_index].instant<=t)
        change_to(r,r.changes[r.change_index++]);
}
bool different(StateValue a,Rational b){return a.conflicted||a.alteration!=b;}
bool beat_ok(const Settings& settings,std::optional<Rational> previous,Rational now){
    if(settings.max_beats==0)return true;
    if(!previous)return false;
    auto distance=previous->add(now);
    return distance&&*distance<=Rational::integer(settings.max_beats);
}
bool record_ok(const Reader& r,const Deviation& d,const NoteInput& n){
    const auto& s=r.input->settings;
    return d.age>=1&&d.age<=s.next_bars&&different(d.value,n.displayed.alteration())&&beat_ok(s,d.distance,n.beat);
}
bool earlier_ok(const Reader& r,const Seen& seen,const NoteInput& n){
    if(seen.instant>=n.instant||!seen.shown||!different(seen.value,n.displayed.alteration()))return false;
    const auto it=r.last.find(slot_of(n.displayed));
    if(it!=r.last.end()&&it->second.instant>=seen.instant)return false;
    if(r.input->settings.max_beats==0)return true;
    auto difference=n.beat.subtract(seen.beat);
    return difference&&difference->sign()>=0&&*difference<=Rational::integer(r.input->settings.max_beats);
}
Reason courtesy(const Reader& r,const NoteInput& n,std::span<const Reader> readers,
                std::span<const std::pair<std::size_t,const NoteInput*>> simultaneous){
    const auto& s=r.input->settings;const auto slot=slot_of(n.displayed);
    if(!s.enabled)return Reason::none;
    const bool first=!r.last.contains(slot);
    const auto record=[&](const Reader& partner,Slot p){
        auto it=partner.input->entry.slots.find(p);
        return first&&it!=partner.input->entry.slots.end()&&record_ok(r,it->second,n);
    };
    const auto letter_record=[&](const Reader& partner){
        auto it=partner.input->entry.letters.find(slot.letter);
        return first&&it!=partner.input->entry.letters.end()&&it->second.octave!=slot.octave&&record_ok(r,it->second.record,n);
    };
    auto other_octaves=[&](const Reader& partner){
        auto it=partner.last_letter_signs.find(slot.letter);
        if(it==partner.last_letter_signs.end())return false;
        return std::any_of(it->second.begin(),it->second.end(),[&](const auto& entry){
            return entry.first!=slot.octave&&earlier_ok(r,entry.second,n);
        });
    };
    if(record(r,slot))return Reason::next_bars;
    if(s.other_octaves&&(letter_record(r)||other_octaves(r)))return Reason::other_octaves;
    if(s.other_staves&&r.input->instrument.is_valid())for(const auto& partner:readers){
        if(&partner==&r||partner.input->instrument!=r.input->instrument)continue;
        if(record(partner,slot)||(s.other_octaves&&(letter_record(partner)||other_octaves(partner))))return Reason::other_staves;
        auto sign=partner.last_sign.find(slot);if(sign!=partner.last_sign.end()&&earlier_ok(r,sign->second,n))return Reason::other_staves;
    }
    if(s.after_grace&&n.instant.grace_slot==0&&r.grace_sign.contains({n.event,slot}))return Reason::after_grace;
    if(s.after_clef&&r.last_clef){
        auto sign=r.last_sign.find(slot);
        if(sign!=r.last_sign.end()&&sign->second.instant<*r.last_clef&&*r.last_clef<=n.instant){
            auto last=r.last.find(slot);
            if(last!=r.last.end()&&last->second.instant<*r.last_clef)return Reason::after_clef;
        }
    }
    if(s.after_key)for(auto it=r.key_transitions.rbegin();it!=r.key_transitions.rend();++it){
        if(key_alteration(it->before,slot)==key_alteration(it->after,slot))continue;
        if(it->hidden&&(first||r.last.at(slot).instant<it->instant))return Reason::after_key;
        break;
    }
    if(s.other_instruments&&first)for(const auto& [index,other]:simultaneous){
        const auto& partner=readers[index];
        if(&partner==&r||partner.input->instrument==r.input->instrument||!active(*partner.input,*other))continue;
        if(other->concert.letter()==n.concert.letter()&&other->concert.alteration()!=n.concert.alteration())return Reason::other_instruments;
    }
    return Reason::none;
}
ResolvedNote output(const Reader& r,const NoteInput& n,StateValue prior,bool required,Reason reason,bool first){
    ResolvedNote out;out.note=n.note;out.staff=r.input->staff;out.displayed=n.displayed;out.assumed=prior;
    if(!active(*r.input,n))return out;
    out.required=required;
    out.would_show=required||reason!=Reason::none;
    out.tie_candidate=n.tie_continuation&&first&&n.displayed.alteration()!=key_alteration(r.out.final_key,slot_of(n.displayed));
    auto glyph=accidental_glyph(n.displayed.alteration(),n.explicit_glyph);
    if(out.tie_candidate){out.tie_glyph=glyph.name;out.glyph_fallback=glyph.fallback;}
    out.reason=required?Reason::required:reason;
    out.shown=out.would_show;
    if(reason!=Reason::none&&!required&&r.input->settings.parentheses)out.enclosure=Enclosure::parentheses;
    switch(n.override_display){
    case Display::automatic:break;
    case Display::force_hide:out.hidden_required=required;out.shown=false;out.reason=Reason::none;out.enclosure=Enclosure::none;break;
    case Display::force_show:out.shown=true;out.reason=Reason::override_display;out.enclosure=Enclosure::none;break;
    case Display::courtesy_parentheses:out.shown=true;out.reason=Reason::override_display;out.enclosure=Enclosure::parentheses;out.enclosed_required=required;break;
    case Display::courtesy_brackets:out.shown=true;out.reason=Reason::override_display;out.enclosure=Enclosure::brackets;out.enclosed_required=required;break;
    }
    out.stale_override=out.reason==Reason::override_display&&!out.would_show&&!out.tie_candidate;
    if(out.shown){
        out.glyph=std::move(glyph.name);out.glyph_fallback=glyph.fallback;
        out.natural_prefix=r.input->settings.natural_prefix&&!prior.conflicted&&
            prior.alteration.absolute()==Rational::integer(2)&&
            n.displayed.alteration().absolute()==Rational::integer(1)&&prior.alteration.sign()==n.displayed.alteration().sign()&&!n.explicit_glyph;
    }
    return out;
}
bool exit_context(Reader& r){
    auto& out=r.out.exit;
    if(!r.horizon)return true;
    bool arithmetic_ok=true;
    auto age=[&](Deviation d)->std::optional<Deviation>{
        if(d.age<1||d.age>=r.horizon)return {};
        ++d.age;
        if(r.distances&&d.distance){auto v=d.distance->add(r.input->bar_beats);if(!v){arithmetic_ok=false;return {};}d.distance=*v;}
        else d.distance.reset();
        return d;
    };
    for(const auto& [slot,d]:r.input->entry.slots)if(auto a=age(d))out.slots[slot]=*a;
    if(r.letters)for(const auto& [letter,d]:r.input->entry.letters)if(auto a=age(d.record))out.letters[letter]={d.octave,*a};
    auto last_record=[&](Slot slot,const Seen& seen)->std::optional<Deviation>{
        if(!different(seen.value,key_alteration(r.out.final_key,slot)))return {};
        Deviation d{seen.value,1,{}};
        if(r.distances){auto delta=r.input->bar_beats.subtract(seen.beat);if(!delta){arithmetic_ok=false;return {};}d.distance=*delta;}
        return d;
    };
    for(const auto& [slot,seen]:r.last){
        out.slots.erase(slot);
        if(auto d=last_record(slot,seen))out.slots[slot]=*d;
    }
    if(r.letters)for(const auto& [l,seen]:r.last_letter){
        out.letters.erase(l);
        // locate the canonical most recent slot; identical onset chooses
        // lowest octave. Conflicting same-onset octave records are marked.
        std::optional<Slot> found;
        for(const auto& [slot,last]:r.last)if(slot.letter==l&&last.instant==seen.instant){
            if(!found||slot.octave<found->octave)found=slot;
        }
        if(found)if(auto d=last_record(*found,seen))out.letters[l]={found->octave,*d};
    }
    return arithmetic_ok;
}
std::optional<std::vector<StaffResult>> run(std::span<const StaffBar> staff_bars,
    std::optional<FlowInstant> stop={}){
    std::vector<Reader> readers(staff_bars.size());
    std::set<Id> unique;
    for(std::size_t i=0;i<staff_bars.size();++i){
        if(!init(readers[i],staff_bars[i])||!unique.insert(staff_bars[i].staff).second||
           staff_bars[i].bar!=staff_bars.front().bar)return {};
    }
    // A partner with courtesy disabled still supplies the bounded facts an
    // enabled same-instrument reader requests. Never read unrelated bars.
    for(auto& r:readers)for(const auto& p:readers)if(p.input->instrument.is_valid()&&
        r.input->instrument==p.input->instrument&&p.input->settings.enabled&&p.input->settings.other_staves){
        r.horizon=std::max(r.horizon,p.input->settings.next_bars);
        r.distances=r.distances||p.input->settings.max_beats>0;
        r.letters=r.letters||p.input->settings.other_octaves;
    }
    std::vector<std::pair<std::size_t,const NoteInput*>> timeline;
    for(std::size_t i=0;i<readers.size();++i)for(auto n:readers[i].notes)timeline.emplace_back(i,n);
    std::sort(timeline.begin(),timeline.end(),[&](auto a,auto b){
        if(a.second->instant!=b.second->instant)return a.second->instant<b.second->instant;
        if(readers[a.first].input->staff!=readers[b.first].input->staff)return readers[a.first].input->staff<readers[b.first].input->staff;
        return ordered_key(a.second,b.second);
    });
    for(std::size_t first=0;first<timeline.size();){
        std::size_t end=first+1;const auto instant=timeline[first].second->instant;
        if(stop&&instant>=*stop)break;
        while(end<timeline.size()&&timeline[end].second->instant==instant)++end;
        for(auto& r:readers)controls(r,instant);
        const auto sim=std::span(timeline).subspan(first,end-first);
        std::map<std::pair<std::size_t,Slot>,std::vector<const NoteInput*>> groups;
        for(auto [i,n]:sim){
            if(active(*readers[i].input,*n))groups[{i,slot_of(n->displayed)}].push_back(n);
            else readers[i].out.notes.push_back(output(readers[i],*n,{},false,Reason::none,false));
        }
        struct Update {std::size_t reader;Slot slot;Seen seen;bool sets_state;std::vector<std::pair<const NoteInput*,bool>> signs;};
        std::vector<Update> updates;
        for(const auto& [key,members]:groups){
            const auto [i,slot]=key;auto& r=readers[i];auto prior=assumed(r,slot);
            StateValue sounding{members.front()->displayed.alteration(),false};
            for(auto n:members)if(n->displayed.alteration()!=sounding.alteration)sounding.conflicted=true;
            bool has_attack=false,any_sign=false;
            Update update{i,slot,{sounding,instant,members.front()->beat,false,{}},false,{}};
            StateValue read_state=prior;
            bool courtesy_consumed=false;
            bool first_in_slot=!r.last.contains(slot);
            for(auto n:members){
                // A clash of simultaneous attacks needs every sign. An
                // ordinary tied continuation alone never sets reader state.
                const auto before=sounding.conflicted?prior:read_state;
                const bool required=!n->tie_continuation&&(sounding.conflicted||different(read_state,n->displayed.alteration()));
                has_attack=has_attack||!n->tie_continuation;
                const auto reason=!required&&!n->tie_continuation&&!courtesy_consumed?courtesy(r,*n,readers,sim):Reason::none;
                if(!n->tie_continuation){read_state={n->displayed.alteration(),false};courtesy_consumed=true;}
                const bool sign=required||reason!=Reason::none;
                any_sign=any_sign||sign;update.signs.emplace_back(n,sign);
                r.out.notes.push_back(output(r,*n,before,required,reason,first_in_slot));
                first_in_slot=false;
            }
            update.sets_state=has_attack;update.seen.shown=any_sign;
            updates.push_back(std::move(update));
        }
        for(auto& u:updates){
            auto& r=readers[u.reader];auto seen=u.seen;
            if(u.sets_state)r.out.final_state[u.slot]=seen.value;
            r.last[u.slot]=seen;
            auto letter=r.last_letter.find(u.slot.letter);
            if(letter==r.last_letter.end()||letter->second.instant<seen.instant)r.last_letter[u.slot.letter]=seen;
            else if (letter->second.instant == seen.instant &&
                     (seen.value.conflicted || different(letter->second.value, seen.value.alteration))) {
                // A simultaneous clash on another octave remains ambiguous,
                // even when its representative alteration equals this one.
                // R-81.2 carries the conflict into the letter deviation.
                letter->second.value.conflicted = true;
            }
            if(seen.shown){
                r.last_sign[u.slot]=seen;r.last_letter_signs[u.slot.letter][u.slot.octave]=seen;
            }
            for(auto [n,sign]:u.signs)if(sign&&n->principal.is_valid())r.grace_sign[{n->principal,u.slot}]=true;
        }
        first=end;
    }
    std::vector<StaffResult> out;out.reserve(readers.size());
    for(auto& r:readers){
        if(stop)controls(r,*stop);
        else while(r.change_index<r.changes.size())change_to(r,r.changes[r.change_index++]);
        if(!stop&&!exit_context(r))return {};
        // Per-staff output in canonical onset, voice, pitch, ID order.
        std::map<Id,std::size_t> order;for(std::size_t i=0;i<r.notes.size();++i)order[r.notes[i]->note]=i;
        std::sort(r.out.notes.begin(),r.out.notes.end(),[&](const auto& a,const auto& b){return order.at(a.note)<order.at(b.note);});
        out.push_back(std::move(r.out));
    }
    std::sort(out.begin(),out.end(),[](const StaffResult& a,const StaffResult& b){return a.staff<b.staff;});
    return out;
}
} // namespace
Settings Settings::preset(Preset p,bool enabled){
    Settings s;s.enabled=enabled;
    if(p==Preset::off){s.next_bars=0;s.after_grace=false;s.after_key=false;}
    if(p==Preset::thorough){s.next_bars=2;s.other_octaves=true;s.other_staves=true;s.after_clef=true;}
    return s;
}
Glyph accidental_glyph(Rational a,std::optional<std::string> explicit_name){
    if(explicit_name&&!explicit_name->empty())return {*explicit_name,false};
    static constexpr std::array<int,11> halves{-6,-4,-3,-2,-1,0,1,2,3,4,6};
    static constexpr std::array<const char*,11> names{
        "accidentalTripleFlat","accidentalDoubleFlat","accidentalThreeQuarterTonesFlatZimmermann",
        "accidentalFlat","accidentalQuarterToneFlatStein","accidentalNatural","accidentalQuarterToneSharpStein",
        "accidentalSharp","accidentalThreeQuarterTonesSharpStein","accidentalDoubleSharp","accidentalTripleSharp"};
    std::size_t i=0;
    for(;i+1<halves.size();++i){
        auto mid=*Rational::make(halves[i]+halves[i+1],4);
        if(a<mid||(a==mid&&std::abs(halves[i])<std::abs(halves[i+1])))break;
    }
    return {names[i],a!=*Rational::make(halves[i],2)};
}
Context merge_contexts(std::span<const Context> contexts){
    Context out;if(contexts.empty())return out;
    std::set<Slot> slots;std::set<Letter> letters;
    for(const auto& c:contexts){for(const auto& [slot,d]:c.slots){(void)d;slots.insert(slot);}for(const auto& [l,d]:c.letters){(void)d;letters.insert(l);}}
    for(auto slot:slots){
        std::optional<Deviation> d;bool missing=false;
        for(const auto& c:contexts){auto it=c.slots.find(slot);if(it==c.slots.end()){missing=true;continue;}
            if(!d)d=it->second;else if(*d!=it->second){d->value.conflicted=true;d->value.alteration=std::min(d->value.alteration,it->second.value.alteration);d->age=std::min(d->age,it->second.age);if(it->second.distance&&(!d->distance||*it->second.distance<*d->distance))d->distance=it->second.distance;}}
        if(d){d->value.conflicted=d->value.conflicted||missing;out.slots[slot]=*d;}
    }
    for(auto l:letters){
        std::optional<LetterDeviation> d;bool missing=false;
        for(const auto& c:contexts){auto it=c.letters.find(l);if(it==c.letters.end()){missing=true;continue;}
            if(!d)d=it->second;else if(*d!=it->second){d->record.value.conflicted=true;d->record.value.alteration=std::min(d->record.value.alteration,it->second.record.value.alteration);d->record.age=std::min(d->record.age,it->second.record.age);d->octave=std::min(d->octave,it->second.octave);if(it->second.record.distance&&(!d->record.distance||*it->second.record.distance<*d->record.distance))d->record.distance=it->second.record.distance;}}
        if(d){d->record.value.conflicted=d->record.value.conflicted||missing;out.letters[l]=*d;}
    }
    return out;
}
std::optional<std::vector<StaffResult>> resolve_bar(std::span<const StaffBar> bars){return run(bars);}
std::optional<StateAt> state_at(const StaffBar& bar,FlowInstant position){
    if(position.flow_time.sign()<0||position.flow_time>bar.duration)return {};
    auto r=run(std::span(&bar,1),position);if(!r||r->empty())return {};
    return StateAt{std::move(r->front().final_key),std::move(r->front().final_state)};
}
ResolvedNote at_system_start(ResolvedNote n,Display display,TieRestate mode){
    if(n.tie_candidate&&display==Display::automatic&&mode!=TieRestate::none){
        n.shown=true;n.reason=Reason::tie_restate;n.glyph=n.tie_glyph;n.enclosure=mode==TieRestate::parentheses?Enclosure::parentheses:Enclosure::none;
    }
    return n;
}
std::string resolved_dump(std::span<const StaffResult> results){
    constexpr std::array<const char*,11> reasons{"none","required","courtesy:nextBars",
        "courtesy:otherOctaves","courtesy:otherStaves","courtesy:afterGrace","courtesy:afterClefChange",
        "courtesy:afterKeyChange","courtesy:otherInstruments","override","tieRestate"};
    constexpr std::array<const char*,3> enclosures{"none","parentheses","brackets"};
    constexpr std::array<char,7> letters{'C','D','E','F','G','A','B'};
    std::string out="Jubelle G10 accidentals v1\n";
    auto token=[&](std::uint64_t v){out+=std::to_string(v);out+=' ';};
    for(const auto& staff:results){
        out+="bar ";token(staff.bar.value());out+="staff ";out+=std::to_string(staff.staff.value());out+='\n';
        for(const auto& note:staff.notes){
            token(note.note.value());out+=letters[static_cast<std::size_t>(note.displayed.letter())];
            out+=std::to_string(note.displayed.octave());out+=' ';
            auto a=note.displayed.alteration();out+=std::to_string(a.num());out+='/';out+=std::to_string(a.den());out+=' ';
            out+=note.shown?"shown ":"hidden ";
            auto reason=static_cast<std::size_t>(note.reason);auto enclosure=static_cast<std::size_t>(note.enclosure);
            out+=reason<reasons.size()?reasons[reason]:"invalid";out+=' ';
            out+=enclosure<enclosures.size()?enclosures[enclosure]:"invalid";out+=' ';
            out+=std::to_string(note.glyph.size());out+=':';out+=note.glyph;out+=' ';
            out+=note.natural_prefix?"prefix ":"plain ";out+=note.tie_candidate?"tieCandidate ":"noTie ";
            out+=note.glyph_fallback?"fallback":"exact";out+='\n';
        }
    }
    return out;
}
} // namespace jubelle::accidentals
