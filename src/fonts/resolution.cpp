#include "jubelle/fonts/resolution.h"
#include <utility>

namespace jubelle::fonts {
std::optional<CheckedText> check_text(std::u32string_view text,bool importing) {
    CheckedText result;
    result.content.reserve(text.size());
    for (auto c:text) {
        if (c>0x10ffff || (c>=0xd800 && c<=0xdfff) || (c>=0xfdd0 && c<=0xfdef) ||
            (c&0xffff)>=0xfffe) {
            if (!importing) return {};
            result.replacements.push_back(result.content.size());
            c=0xfffd;
        }
        result.content.push_back(c==0x2028 || c==0x2029 ? U'\n' : c);
    }
    return result;
}

std::optional<Aligned> align_line(std::u32string_view visual,int available,int measured,
                                  Align mode,bool rtl,bool last) {
    if (available<0 || measured<0) return {};
    const auto gap=std::int64_t(available)-measured;
    Aligned line;
    line.extra.resize(visual.size());
    if (mode==Align::justified) {
        mode=Align::start;
        if (!last && gap>0) {
            std::vector<std::size_t> spaces;
            bool word=false;
            std::size_t pending=0;
            for (std::size_t i=0; i<visual.size(); ++i) {
                if (visual[i]==U' ' || visual[i]==0xa0) {
                    if (word) spaces.push_back(i);
                } else { word=true; pending=spaces.size(); }
            }
            spaces.resize(pending);
            if (!spaces.empty()) {
                auto count=static_cast<std::int64_t>(spaces.size());
                auto remainder=gap%count;
                for (auto i:spaces) line.extra[i]=gap/count+(remainder-->0);
                return line;
            }
        }
    }
    if (mode==Align::centre) {
        line.origin=gap/2;
        if (gap%2 && line.origin%2) line.origin+=gap<0 ? -1 : 1;
    } else if (mode==Align::right || (mode==Align::start && rtl) || (mode==Align::end && !rtl))
        line.origin=gap;
    return line;
}

std::optional<std::vector<MeasuredLine>> measure_lines(const TextMeasurer& service,
        const TextStyle& style,std::u32string_view input) {
    auto checked=check_text(input,false);
    if (!checked || style.points.sign()<=0 || style.face.family.empty()) return {};
    const std::u32string_view text=checked->content;
    std::vector<MeasuredLine> lines;
    for (std::size_t start=0;;) {
        auto end=text.find(U'\n',start);
        auto run=text.substr(start,end==text.npos ? text.npos : end-start);
        auto m=service.measure(style,run);
        if (!m || m->advance.sign()<0 || m->ascent.sign()<0 || m->descent.sign()<0) return {};
        lines.push_back({start,run.size(),*m});
        if (end==text.npos) return lines;
        start=end+1;
    }
}

Resolution record(const Reference& request,std::vector<std::string> roles,std::string hint,
                  std::string category,const std::optional<std::pair<FaceKey,FaceInfo>>& exact,
                  std::string standIn,const Stamp* previous) {
    if (previous && previous->request!=request) previous=nullptr;
    Stamp stamp{request,std::move(roles),std::move(hint),std::move(category),{},{}};
    if (!exact) return {previous ? *previous : stamp,true,false,std::move(standIn)};
    stamp.resolved=exact->second;
    constexpr char hex[]="0123456789abcdef";
    for (std::size_t i=0; i<8; ++i) {
        auto byte=exact->first.sha256[i];
        stamp.hashPrefix+=hex[byte>>4];
        stamp.hashPrefix+=hex[byte&15];
    }
    bool differs=previous && previous->resolved &&
        (previous->hashPrefix!=stamp.hashPrefix || previous->resolved->version!=exact->second.version ||
         previous->resolved->metadataVersion!=exact->second.metadataVersion);
    return {std::move(stamp),false,differs,{}};
}

Catalogue::Catalogue(const Registry& registry,const DrawingFace& primary,
                     const DrawingFace* fallback,const DrawingFace* reference,
                     std::string_view style,std::span<const std::string> names) {
    entries.reserve(names.size());
    for (auto& name:names) {
        auto [it,added]=entries.try_emplace(name);
        if (!added) continue;
        auto& e=it->second;
        e.hit=registry.lookup(name,primary.face,fallback ? &fallback->face : nullptr,
                              reference ? &reference->face : nullptr,style);
        if (!e.hit.face) continue;
        auto* draw=e.hit.source==Source::primary ? &primary :
                   e.hit.source==Source::fallback ? fallback : reference;
        if (!draw) continue;
        auto metrics=[&](const Hit& h) {
            const auto found=draw->outlines.find(h.glyph);
            const Metrics empty;
            return resolve_metrics(h,draw->face,found==draw->outlines.end() ? empty : found->second,
                                   draw->defaults);
        };
        if (e.hit.components.empty()) e.metrics=metrics(e.hit);
        for (auto& part:e.hit.components) {
            Hit single{e.hit.source,e.hit.face,part.name,part.name,part.code,part.glyph,false};
            auto value=metrics(single);
            if (value) e.components.push_back(std::move(*value));
        }
    }
}

const Entry* Catalogue::find(const std::string& name) const {
    auto it=entries.find(name);
    return it==entries.end() ? nullptr : &it->second;
}

std::optional<std::vector<Issue>> Catalogue::report(std::span<const Use> uses) const {
    std::vector<Issue> out;
    std::unordered_map<std::string,std::size_t> indices;
    for (auto& use:uses) {
        auto entry=find(use.name);
        if (!entry) return {};
        if (entry->hit.source==Source::primary) continue;
        auto [it,fresh]=indices.emplace(use.name,out.size());
        if (fresh) out.push_back({use.name,entry->hit.source,{}});
        out[it->second].locations.push_back(use.where);
    }
    return out;
}
}
