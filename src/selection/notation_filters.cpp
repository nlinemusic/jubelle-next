// Read-only structured marking/rhythm/line/text predicates (SPEC-023 R-65).
#include "notation_filter_internal.h"
#include <algorithm>
#include <string_view>
namespace jubelle::selection::detail {
namespace {
using namespace model;
template<class T> const T* data(const Score& score, Id id) {
    const auto* o=score.find(id); return o?std::get_if<T>(&o->data):nullptr;
}
template<class R,class T> bool has(const R& r,const T& v) {
    return std::find(r.begin(),r.end(),v)!=r.end();
}
template<class E> bool valid(const std::vector<E>& values,E last) {
    return !values.empty()&&std::all_of(values.begin(),values.end(),[=](E e){return static_cast<unsigned>(e)<=static_cast<unsigned>(last);});
}
bool musical(Target t) {
    return t==Target::notes||t==Target::pitched_notes||t==Target::chords||t==Target::events||t==Target::rests;
}
bool fermata(ArticulationKind k) {
    return k>=ArticulationKind::fermata_short&&k<=ArticulationKind::fermata_long_henze;
}
template<class T> const T* attachment(const Object& obj) {
    const auto* a=std::get_if<AttachmentData>(&obj.data);
    return a?std::get_if<T>(&a->content):nullptr;
}
template<class T> const T* spanner(const Object& obj) {
    const auto* s=std::get_if<SpannerData>(&obj.data);
    return s?std::get_if<T>(&s->content):nullptr;
}
template<class T,class P> std::optional<bool> event_mark(const NotationContext& ctx,P predicate) {
    if(!musical(ctx.target)) {
        const auto* mark=attachment<T>(ctx.object); return mark?std::optional{predicate(*mark)}:std::nullopt;
    }
    const auto* e=data<EventData>(ctx.score,ctx.event);
    if(!e) return {};
    for(Id id:e->attachments) {
        const auto* obj=ctx.score.find(id);
        const auto* mark=obj?attachment<T>(*obj):nullptr;
        if(mark&&predicate(*mark)) return true;
    }
    return false;
}
struct TremoloValue { TremoloForm form; std::optional<std::int64_t> strokes; };
std::optional<TremoloValue> tremolo(const Object& o) {
    if(const auto* e=std::get_if<EventData>(&o.data)) {
        if(e->tremolo.kind==TremoloKind::strokes) return TremoloValue{TremoloForm::single_strokes,e->tremolo.strokes};
        if(e->tremolo.kind==TremoloKind::buzz) return TremoloValue{TremoloForm::single_buzz,{}};
    }
    if(const auto* t=std::get_if<TremoloData>(&o.data)) return TremoloValue{TremoloForm::two_note,t->strokes};
    if(const auto* t=spanner<CrossStaffTremolo>(o)) return TremoloValue{TremoloForm::cross_staff,t->strokes};
    return {};
}
bool ascii(std::string_view s) {
    return std::all_of(s.begin(),s.end(),[](unsigned char c){return c>=32&&c<127;});
}
std::string fold(std::string s) {
    for(char& c:s) if(c>='A'&&c<='Z') c=static_cast<char>(c-'A'+'a');
    return s;
}
} // namespace
bool notation_target(Target t,const Object& o) {
    switch(t) {
    case Target::ornaments:return attachment<Ornament>(o);
    case Target::fermatas: {auto* a=attachment<Articulation>(o);return a&&fermata(a->kind);}
    case Target::breath_marks:return attachment<BreathMark>(o);
    case Target::arpeggios:return attachment<Arpeggio>(o)||spanner<StaffArpeggio>(o);
    case Target::tremolos:return tremolo(o).has_value();
    case Target::octave_lines:return spanner<OctaveLine>(o);
    case Target::pedal_marks:return spanner<Pedal>(o);
    case Target::trill_lines:return spanner<TrillLine>(o);
    case Target::lyrics:return attachment<LyricSyllable>(o);
    case Target::chord_symbols:return attachment<ChordSymbol>(o);
    case Target::rehearsal_marks:return attachment<RehearsalMark>(o);
    default:return false;
    }
}
const char* validate_notation(Target t,const OrnamentCriterion& c) {
    return (musical(t)||t==Target::ornaments||t==Target::any)&&valid(c.values,OrnamentKind::turn_with_slash)?nullptr:"ornament";
}
std::optional<bool> match_notation(const NotationContext& c,const OrnamentCriterion& v) {
    return event_mark<Ornament>(c,[&](const auto& a){return has(v.values,a.kind);});
}
const char* validate_notation(Target t,const FermataCriterion& c) {
    return (musical(t)||t==Target::fermatas||t==Target::articulations||t==Target::any)&&
        std::all_of(c.values.begin(),c.values.end(),fermata)?nullptr:"fermata";
}
std::optional<bool> match_notation(const NotationContext& c,const FermataCriterion& v) {
    return event_mark<Articulation>(c,[&](const auto& a){return fermata(a.kind)&&(v.values.empty()||has(v.values,a.kind));});
}
const char* validate_notation(Target t,const BreathCriterion& c) {
    return (t==Target::breath_marks||t==Target::any)&&valid(c.values,BreathKind::short_caesura)?nullptr:"breath mark";
}
std::optional<bool> match_notation(const NotationContext& c,const BreathCriterion& v) {
    auto* a=attachment<BreathMark>(c.object);return a?std::optional{has(v.values,a->kind)}:std::nullopt;
}
const char* validate_notation(Target t,const ArpeggioCriterion& c) {
    return (musical(t)||t==Target::arpeggios||t==Target::any)&&valid(c.values,ArpeggioDirection::non_arpeggio)?nullptr:"arpeggio";
}
std::optional<bool> match_notation(const NotationContext& c,const ArpeggioCriterion& v) {
    if(!musical(c.target)) if(auto* s=spanner<StaffArpeggio>(c.object))return has(v.values,s->direction);
    return event_mark<Arpeggio>(c,[&](const auto& a){return has(v.values,a.direction);});
}
const char* validate_notation(Target t,const TremoloCriterion& c) {
    return (musical(t)||t==Target::tremolos||t==Target::any)&&valid(c.values,TremoloForm::cross_staff)&&
        (!c.strokes||(*c.strokes>=1&&*c.strokes<=5&&
            std::any_of(c.values.begin(),c.values.end(),[](auto form){return form!=TremoloForm::single_buzz;})))?nullptr:"tremolo";
}
std::optional<bool> match_notation(const NotationContext& c,const TremoloCriterion& v) {
    const auto* event=c.score.find(c.event);
    std::optional<TremoloValue> value;
    if(musical(c.target)) {
        if(!event||!std::holds_alternative<EventData>(event->data))return {};
        value=tremolo(*event);
        if(!value)if(const auto* parent=c.score.find(event->parent);parent&&parent->kind()==ObjectKind::tremolo)value=tremolo(*parent);
    } else {
        value=tremolo(c.object);
        // Negation against a direct tremolo kind must not capture unrelated objects.
        if(!value)return {};
    }
    if(value&&has(v.values,value->form)&&(!v.strokes||value->strokes==v.strokes))return true;
    // A cross-staff tremolo is a real anchored spanner; the two endpoint
    // chords are members, never intervening events on either staff.
    if(musical(c.target)&&has(v.values,TremoloForm::cross_staff))
        return std::any_of(c.cross_staff_strokes.begin(),c.cross_staff_strokes.end(),
            [&](auto strokes){return !v.strokes||*v.strokes==strokes;});
    return false;
}
const char* validate_notation(Target t,const OctaveLineCriterion& c) {
    return (t==Target::octave_lines||t==Target::any)&&valid(c.values,OctaveKind::ventiduesima_bassa)?nullptr:"octave line";
}
std::optional<bool> match_notation(const NotationContext& c,const OctaveLineCriterion& v) {
    auto* a=spanner<OctaveLine>(c.object);return a?std::optional{has(v.values,a->kind)}:std::nullopt;
}
const char* validate_notation(Target t,const PedalCriterion& c) {
    return (t==Target::pedal_marks||t==Target::any)&&valid(c.values,PedalKind::una_corda)?nullptr:"pedal";
}
std::optional<bool> match_notation(const NotationContext& c,const PedalCriterion& v) {
    auto* a=spanner<Pedal>(c.object);return a?std::optional{has(v.values,a->kind)}:std::nullopt;
}
const char* validate_notation(Target t,const ExplicitRehearsalLabelCriterion& c) {
    return (t==Target::rehearsal_marks||t==Target::any)&&!c.value.empty()&&ascii(c.value)&&
        static_cast<unsigned>(c.relation)<=static_cast<unsigned>(LabelMatch::starts_with)?nullptr:"explicit ASCII rehearsal label";
}
std::optional<bool> match_notation(const NotationContext& c,const ExplicitRehearsalLabelCriterion& v) {
    auto* a=attachment<RehearsalMark>(c.object);
    if(!a||!a->label||!ascii(*a->label))return {};
    auto label=v.match_case?*a->label:fold(*a->label);
    auto wanted=v.match_case?v.value:fold(v.value);
    switch(v.relation) {
    case LabelMatch::equal:return label==wanted;
    case LabelMatch::contains:return label.find(wanted)!=std::string::npos;
    case LabelMatch::starts_with:return label.starts_with(wanted);
    }
    return {};
}
const char* validate_notation(Target t,const UnderLineCriterion& c) {
    return musical(t)&&valid(c.values,LineKind::trill)?nullptr:"under line";
}
void LineCoverage::add(Id flow,Id staff,std::optional<std::int64_t> voice,const SpannerData& s,
                       core::FlowInstant start,core::FlowInstant end) {
    if(!staff.is_valid()||s.ends.kind!=AnchorKind::time||end<=start)return;
    LineKind kind;
    if(std::holds_alternative<OctaveLine>(s.content))kind=LineKind::octave;
    else if(std::holds_alternative<Pedal>(s.content))kind=LineKind::pedal;
    else if(std::holds_alternative<TrillLine>(s.content))kind=LineKind::trill;
    else return;
    intervals_[{flow,staff,voice.value_or(0),kind}].emplace_back(start,end);
}
void LineCoverage::finish() {
    for(auto& [key,values]:intervals_) {
        (void)key;
        std::sort(values.begin(),values.end());
        std::size_t n=0;
        for(auto v:values) {
            if(n==0||values[n-1].second<v.first)values[n++]=v;
            else values[n-1].second=std::max(values[n-1].second,v.second);
        }
        values.resize(n);
    }
}
bool LineCoverage::matches(Id flow,Id staff,std::optional<std::int64_t> voice,core::FlowInstant onset,
                           const UnderLineCriterion& c) const {
    auto covered=[&](LineKind k,std::int64_t v) {
        auto it=intervals_.find({flow,staff,v,k});
        if(it==intervals_.end())return false;
        const auto& runs=it->second;
        auto after=std::upper_bound(runs.begin(),runs.end(),onset,[](auto t,const Interval& r){return t<r.first;});
        return after!=runs.begin()&&onset<(--after)->second;
    };
    return std::any_of(c.values.begin(),c.values.end(),[&](LineKind k){return covered(k,0)||(voice&&covered(k,*voice));});
}
} // namespace jubelle::selection::detail
