// SPEC-040 R-01/R-30..35/R-40/R-51/R-80..82: immutable model adapter.
#include "jubelle/accidentals/score_resolver.h"
#include "jubelle/model/events.h"
#include "jubelle/model/spanners.h"
#include "jubelle/model/time.h"
#include <algorithm>
#include <limits>
#include <set>
#include <tuple>

namespace jubelle::accidentals {
namespace {
using namespace model;
template<class T> const T* data(const Score& score,Id id){return score.find(id).get_if<T>();}
template<class R> bool has(const R& r,Id id){return std::find(r.begin(),r.end(),id)!=r.end();}
using Position=std::tuple<std::size_t,Rational,std::int32_t>;
struct DomainAt {Position at;WrittenKey domain;bool cancellation;};
struct OctaveSpan {FlowInstant start,end;std::int32_t shift;};
struct Staff {
    Id id,instrument,timeline,source;
    const InstrumentData* inst{};
    const StaffData* stored{};
    Settings settings;
    std::vector<DomainAt> domains;
    std::vector<std::pair<Position,Clef>> clefs;
    std::vector<std::pair<Position,Meter>> meters;
    std::vector<OctaveSpan> octaves;
};
std::optional<Position> place(const BarMap& map,Anchor a,bool beginning=false){
    auto i=map.index_of(a.bar);if(!i||a.offset.sign()<0||a.offset>map.duration_of(*i))return {};
    return Position{*i,a.offset,beginning&&a.offset.is_zero()&&a.grace_slot==0?std::numeric_limits<std::int32_t>::min():a.grace_slot};
}
bool shown(const LayoutScope& scope,const LayoutData& layout,Id id){
    switch(scope.kind){
    case LayoutScopeKind::all:return true;
    case LayoutScopeKind::score_only:return layout.kind==LayoutKind::full_score;
    case LayoutScopeKind::parts_only:return layout.kind==LayoutKind::part;
    case LayoutScopeKind::explicit_set:return has(scope.layouts,id);
    }
    return false;
}
const DomainAt* domain_at(const Staff& staff,Position at){
    auto it=std::upper_bound(staff.domains.begin(),staff.domains.end(),at,[](const Position& p,const DomainAt& d){return p<d.at;});
    return it==staff.domains.begin()?nullptr:&*--it;
}
std::optional<WrittenKey> derive(const Score& score,const Staff& staff,const KeyInForce& key,bool concert){
    bool suppress=staff.inst->key_signature_policy==KeySignaturePolicy::none;
    if(concert)return WrittenKey{key.key,staff.inst->transposition,0,0,suppress};
    std::optional<KeySignature> override_key;
    if(key.local){if(auto* k=data<LocalKeyChangeData>(score,key.source);k&&k->written)override_key=*k->written;}
    else if(auto* k=data<KeyChangeData>(score,key.source))
        for(const auto& over:k->written)if(over.instrument==staff.instrument)override_key=over.key;
    return accidentals::written_key(key.key,staff.inst->transposition,override_key,suppress);
}
bool cancellation(const Score& score,const KeyInForce& key,bool style){
    CancellationDisplay c=CancellationDisplay::style_default;
    if(key.local){if(auto* k=data<LocalKeyChangeData>(score,key.source))c=k->cancellation;}
    else if(auto* k=data<KeyChangeData>(score,key.source))c=k->cancellation;
    return c==CancellationDisplay::show||(c==CancellationDisplay::style_default&&style);
}
std::optional<Rational> coordinate(std::span<const Rational> beats,Rational offset){
    if(beats.empty()||offset.sign()<0)return {};
    Rational result;
    // Real bar lengths are limited by the validated model. Fail safely for
    // malformed oversized irregular bars instead of unbounded iteration.
    for(std::size_t j=0;j<100000;++j){
        auto beat=beats[j%beats.size()];if(beat.sign()<=0)return {};
        if(offset<=beat){auto fraction=offset.divide(beat);if(!fraction)return {};auto value=result.add(*fraction);return value?std::optional{*value}:std::nullopt;}
        auto rest=offset.subtract(beat),next=result.add(Rational::integer(1));
        if(!rest||!next)return {};
        offset=*rest;result=*next;
    }
    return {};
}
struct BeatDomain {std::vector<Rational> beats;Rational trim,start,total;};
std::optional<BeatDomain> beat_domain(const BarMap& map,const Staff& staff,std::size_t b){
    const Meter* meter=map.meter_at(b);
    for(const auto& [at,m]:staff.meters)if(at<=Position{b,Rational{},0})meter=&m;else break;
    if(!meter)return {};
    auto beats=meter_beats(*meter);if(!beats||beats->empty())return {};
    Rational trim;
    if(map.is_pickup(b)){
        auto nominal=meter_bar_duration(*meter);if(!nominal)return {};
        if(*nominal>map.duration_of(b)){auto d=nominal->subtract(map.duration_of(b));if(!d)return {};trim=*d;}
    }
    auto end=trim.add(map.duration_of(b));if(!end)return {};
    auto start=coordinate(*beats,trim),finish=coordinate(*beats,*end);
    if(!start||!finish)return {};
    auto total=finish->subtract(*start);if(!total||total->sign()<=0)return {};
    return BeatDomain{std::move(*beats),trim,*start,*total};
}
std::optional<Rational> beat_at(const BeatDomain& domain,Rational offset){
    auto pos=domain.trim.add(offset);if(!pos)return {};
    auto c=coordinate(domain.beats,*pos);if(!c)return {};
    auto relative=c->subtract(domain.start);return relative?std::optional{*relative}:std::nullopt;
}
std::optional<std::int32_t> octave_at(const Staff& s,const EventPlace& p){
    const FlowInstant when{p.flow_start,p.grace_slot};
    std::int64_t octave=0;
    for(const auto& span:s.octaves)if(span.start<=when&&when<span.end)octave+=span.shift;
    // Clef octave describes written staff position. When the instrument has
    // an octave transposition, don't apply the same octave twice.
    if(s.inst->transposition.steps()/7==0){
        Clef clef=s.stored->initial_clef;
        for(const auto& [at,c]:s.clefs)if(at<=Position{p.bar_index,p.offset,p.grace_slot})clef=c;else break;
        octave-=clef.octave;
    }
    if(octave<std::numeric_limits<std::int32_t>::min()||octave>std::numeric_limits<std::int32_t>::max())return {};
    return static_cast<std::int32_t>(octave);
}
} // namespace
std::optional<std::vector<StaffResult>> resolve_flow(const model::Score& score,Id flow,Id layout_id,const LayoutOptions& options){
    const auto* fd=data<FlowData>(score,flow);const auto* layout=data<LayoutData>(score,layout_id);
    auto map=BarMap::build(score,flow);auto content=ContentIndex::build(score);
    if(!fd||!layout||!map||!content)return {};
    if(has(layout->hidden_flows,flow)||map->size()==0)return std::vector<StaffResult>{};
    const bool concert=layout->concert_pitch;
    std::map<Id,Id> timelines;
    for(Id id:fd->staff_timelines){const auto* t=data<StaffTimelineData>(score,id);if(!t)return {};timelines[t->staff]=id;}
    std::vector<Staff> staves;
    std::map<Id,std::size_t> index;
    for(Id player:layout->players){
        if(!has(fd->players,player))continue;
        const auto* p=data<PlayerData>(score,player);if(!p)return {};
        for(Id inst:p->instruments){
            const auto* ins=data<InstrumentData>(score,inst);if(!ins)return {};
            for(Id id:ins->staves){
                const auto* staff=data<StaffData>(score,id);if(!staff)return {};
                auto setting=options.per_staff.find(id);
                Staff s;s.id=id;s.instrument=inst;s.inst=ins;s.stored=staff;
                s.source=staff->mirror_source;s.settings=setting==options.per_staff.end()?options.defaults:setting->second;
                if(auto t=timelines.find(id);t!=timelines.end())s.timeline=t->second;
                index[id]=staves.size();staves.push_back(std::move(s));
            }
        }
    }
    for(auto& staff:staves){
        std::vector<std::pair<Position,Anchor>> positions;
        Anchor start;start.bar=map->bar_at(0);
        positions.emplace_back(Position{0,Rational{},std::numeric_limits<std::int32_t>::min()},start);
        auto add_key=[&](Anchor anchor){
            auto pos=place(*map,anchor,true);if(pos)positions.emplace_back(*pos,anchor);
            return pos.has_value();
        };
        for(Id id:fd->key_changes){auto* k=data<KeyChangeData>(score,id);if(!k||!add_key(k->position))return {};}
        const auto* timeline=data<StaffTimelineData>(score,staff.timeline);
        const auto* source_timeline=staff.source.is_valid()&&timelines.contains(staff.source)?
            data<StaffTimelineData>(score,timelines.at(staff.source)):nullptr;
        const auto* key_timeline=timeline&& !timeline->local_keys.empty()?timeline:source_timeline?source_timeline:timeline;
        Id key_staff=key_timeline==source_timeline&&source_timeline?staff.source:staff.id;
        if(key_timeline)for(Id id:key_timeline->local_keys){auto* k=data<LocalKeyChangeData>(score,id);if(!k||!add_key(k->position))return {};}
        if(timeline){
            for(Id id:timeline->clef_changes){
                auto* c=data<ClefChangeData>(score,id);if(!c)return {};
                if((c->applies_to==ClefAppliesTo::concert_only&&!concert)||(c->applies_to==ClefAppliesTo::transposed_only&&concert))continue;
                auto at=place(*map,c->position,true);if(!at)return {};staff.clefs.emplace_back(*at,c->clef);
            }
        }
        const auto* meter_timeline=timeline&&!timeline->local_meters.empty()?timeline:source_timeline?source_timeline:timeline;
        if(meter_timeline)for(Id id:meter_timeline->local_meters){auto* m=data<LocalMeterChangeData>(score,id);if(!m)return {};auto at=place(*map,m->position,true);if(!at)return {};staff.meters.emplace_back(*at,m->meter);}
        std::sort(positions.begin(),positions.end(),[](const auto& a,const auto& b){return a.first<b.first;});
        positions.erase(std::unique(positions.begin(),positions.end(),[](const auto& a,const auto& b){return a.first==b.first;}),positions.end());
        std::sort(staff.clefs.begin(),staff.clefs.end(),[](const auto& a,const auto& b){return a.first<b.first;});
        std::sort(staff.meters.begin(),staff.meters.end(),[](const auto& a,const auto& b){return a.first<b.first;});
        for(const auto& [pos,anchor]:positions){
            auto key=key_at(score,flow,key_staff,anchor);if(!key)return {};
            auto domain=derive(score,staff,*key,concert);if(!domain)return {};
            staff.domains.push_back({pos,std::move(*domain),cancellation(score,*key,options.cancellation_naturals)});
        }
        for(Id id:fd->spanners){
            auto* span=data<SpannerData>(score,id);if(!span)return {};
            auto* line=std::get_if<OctaveLine>(&span->content);
            if(!line||span->staff!=staff.id||!shown(span->layout_scope,*layout,layout_id))continue;
            auto extent=spanner_extent(score,id,*map,*content);if(!extent)return {};
            // An 8va line sounds an octave higher than the glyph; the
            // stored concert pitch therefore displays an octave lower.
            staff.octaves.push_back({extent->start,extent->end,-octave_shift(line->kind)});
        }
    }
    std::vector<std::vector<StaffBar>> frames(map->size(),std::vector<StaffBar>(staves.size()));
    std::vector<std::vector<BeatDomain>> beat_maps(map->size(),std::vector<BeatDomain>(staves.size()));
    for(std::size_t i=0;i<staves.size();++i){
        const auto& s=staves[i];
        for(std::size_t b=0;b<map->size();++b){
            auto& frame=frames[b][i];frame.staff=s.id;frame.instrument=s.instrument;frame.bar=map->bar_at(b);
            frame.prints_accidentals=s.stored->type.kind==StaffKind::standard;frame.settings=s.settings;frame.duration=map->duration_of(b);
            auto beats=beat_domain(*map,s,b);if(!beats)return {};frame.bar_beats=beats->total;beat_maps[b][i]=std::move(*beats);
            const Position begin{b,Rational{},std::numeric_limits<std::int32_t>::min()};
            auto at=domain_at(s,begin);if(!at)return {};
            frame.initial_key=at->domain.printed_key();
            // At a bar boundary, preserve the previous displayed key solely
            // to detect cancellation-hidden courtesy. Reader state resets.
            if(b){
                const Position previous{b-1,map->duration_of(b-1),std::numeric_limits<std::int32_t>::max()};
                const auto* old=domain_at(s,previous);if(!old)return {};
                auto key=old->domain.printed_key();
                if(key!=frame.initial_key){
                    frame.changes.push_back({{Rational{},std::numeric_limits<std::int32_t>::min()},ChangeKind::key,frame.initial_key,at->cancellation});
                    frame.initial_key=std::move(key);
                }
            }
            auto current=at->domain.printed_key();
            for(const auto& key:s.domains)if(std::get<0>(key.at)==b&&key.at>begin){
                auto printed=key.domain.printed_key();
                if(printed!=current)frame.changes.push_back({{std::get<1>(key.at),std::get<2>(key.at)},ChangeKind::key,printed,key.cancellation});
                current=std::move(printed);
            }
            for(const auto& [pos,c]:s.clefs)if(std::get<0>(pos)==b&&std::get<1>(pos).sign()>0){
                (void)c;frame.changes.push_back({{std::get<1>(pos),std::get<2>(pos)},ChangeKind::clef,{},true});
            }
            auto finish=map->start_of(b).add(map->duration_of(b));if(!finish)return {};
            for(const auto& line:s.octaves)for(auto when:{line.start,line.end})if(when.flow_time>map->start_of(b)&&when.flow_time<*finish){
                auto offset=when.flow_time.subtract(map->start_of(b));if(!offset)return {};
                frame.changes.push_back({{*offset,when.grace_slot},ChangeKind::octave_boundary,{},true});
            }
        }
    }
    std::map<Id,Id> incoming;
    score.for_each_object([&](ObjectRef o){if(auto* n=o.get_if<NoteData>();n&&n->tie_target.is_valid())incoming[n->tie_target]=o.id;});
    auto destinations=[&](const EventPlace& p,const EventData& event){
        std::vector<std::size_t> out;
        auto home=index.find(p.staff);if(home==index.end())return out;
        const auto& staff=staves[home->second];
        auto it=std::find(staff.inst->staves.begin(),staff.inst->staves.end(),p.staff);
        if(it!=staff.inst->staves.end()){
            auto dest=static_cast<std::int64_t>(it-staff.inst->staves.begin())+event.staff_shift;
            if(dest>=0&&static_cast<std::size_t>(dest)<staff.inst->staves.size()){
                auto found=index.find(staff.inst->staves[static_cast<std::size_t>(dest)]);
                if(found!=index.end())out.push_back(found->second);
            }
        }
        for(std::size_t i=0;i<staves.size();++i)if(staves[i].source==p.staff&&std::find(out.begin(),out.end(),i)==out.end())out.push_back(i);
        return out;
    };
    std::map<std::pair<Id,Id>,SpelledPitch> tie_roots;
    for(const auto& p:content->places()){
        if(p.flow!=flow||p.bar_index>=frames.size())continue;
        const auto* event=data<EventData>(score,p.event);if(!event)return {};
        for(auto target:destinations(p,*event)){
            auto& s=staves[target];auto& frame=frames[p.bar_index][target];
            auto domain=domain_at(s,{p.bar_index,p.offset,p.grace_slot});if(!domain)return {};
            auto octave=octave_at(s,p);auto beat=beat_at(beat_maps[p.bar_index][target],p.offset);
            if(!octave||!beat)return {};
            for(Id id:event->notes){
                auto* n=data<NoteData>(score,id);if(!n)return {};
                NoteInput input;input.note=id;input.event=p.event;input.principal=p.principal;
                input.concert=n->pitch;input.displayed=n->pitch;
                input.instant={p.offset,p.grace_slot};input.beat=*beat;input.voice=p.voice_number;
                input.visible=n->visible&&event->visible;input.pitched=n->kind==PitchKind::pitched;
                input.tie_continuation=incoming.contains(id)||n->tie_from_elsewhere;
                input.override_display=n->accidental;if(n->accidental_glyph)input.explicit_glyph=*n->accidental_glyph;
                if(input.pitched){
                    std::optional<SpelledPitch> displayed;
                    if(concert)displayed=concert_display_pitch(n->pitch,s.inst->transposition,s.inst->keep_octave_in_concert,*octave);
                    else{
                        std::optional<SpelledPitch> root;
                        if(incoming.contains(id)){
                            Id first=id;std::set<Id> chain;
                            while(incoming.contains(first)){if(!chain.insert(first).second)return {};first=incoming.at(first);}
                            auto cached=tie_roots.find({first,s.instrument});
                            if(cached!=tie_roots.end())root=cached->second;
                            else {
                                auto* original=data<NoteData>(score,first);
                                const auto* original_place=content->find(content->event_of_note(first));
                                if(!original||!original_place)return {};
                                auto* original_event=data<EventData>(score,original_place->event);if(!original_event)return {};
                                auto original_targets=destinations(*original_place,*original_event);
                                if(original_targets.empty())return {};
                                auto original_staff=original_targets.front();
                                if(std::find(original_targets.begin(),original_targets.end(),target)!=original_targets.end())original_staff=target;
                                auto* original_domain=domain_at(staves[original_staff],{original_place->bar_index,original_place->offset,original_place->grace_slot});
                                if(!original_domain)return {};
                                root=written_pitch(original->pitch,original_domain->domain,
                                    original->written_override?std::optional{*original->written_override}:std::nullopt,{},
                                    staves[original_staff].settings.keyless_written_simplify);
                                if(!root)return {};
                                tie_roots[{first,s.instrument}]=*root;
                            }
                        }
                        displayed=written_pitch(n->pitch,domain->domain,
                            n->written_override?std::optional{*n->written_override}:std::nullopt,root,s.settings.keyless_written_simplify,*octave);
                    }
                    if(!displayed)return {};
                    input.displayed=*displayed;
                }
                frame.notes.push_back(std::move(input));
            }
        }
    }
    std::map<Id,Context> contexts;std::vector<StaffResult> result;
    for(auto& bar:frames){
        for(auto& frame:bar)frame.entry=contexts[frame.staff];
        auto resolved=resolve_bar(bar);if(!resolved)return {};
        for(auto& staff:*resolved){contexts[staff.staff]=staff.exit;result.push_back(std::move(staff));}
    }
    return result;
}
} // namespace jubelle::accidentals
