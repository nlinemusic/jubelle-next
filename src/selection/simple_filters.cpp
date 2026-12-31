// SPEC-023 R-65 C10, C11, C13, C19, C22. Independent read-only predicates.
#include "simple_filter_internal.h"
#include <algorithm>
#include <array>
#include <string_view>

namespace jubelle::selection::detail {
namespace {
using namespace model;
template<class T> const T* data(const Score& score, Id id) {
    const auto* object = score.find(id);
    return object ? std::get_if<T>(&object->data) : nullptr;
}
template<class R, class T> bool contains(const R& range, const T& value) {
    return std::find(range.begin(), range.end(), value) != range.end();
}
bool notes(Target target) { return target == Target::notes || target == Target::pitched_notes; }
bool grace_target(Target target) {
    return notes(target) || target == Target::chords || target == Target::events;
}
const InstrumentData* instrument(const FilterContext& ctx) {
    const auto* staff = ctx.score.find(ctx.staff);
    return staff ? data<InstrumentData>(ctx.score, staff->parent) : nullptr;
}
const GraceGroupData* grace_group(const FilterContext& ctx) {
    const auto* event = ctx.score.find(ctx.event);
    return event ? data<GraceGroupData>(ctx.score, event->parent) : nullptr;
}
const DrumComponentData* component(const FilterContext& ctx) {
    if (!ctx.note || ctx.note->kind != PitchKind::unpitched) return nullptr;
    const auto* inst = instrument(ctx);
    const auto* object = ctx.score.find(ctx.note->component);
    if (!inst || !object || !inst->drum_kit.is_valid() || object->parent != inst->drum_kit)
        return nullptr;
    return std::get_if<DrumComponentData>(&object->data);
}
constexpr std::array<std::string_view,8> head_kinds{
    "auto", "normal", "x", "diamond", "slash", "triangle", "square", "circle-x"};
bool glyph_name(std::string_view value) {
    return value.starts_with("notehead") && value.size() > 8 &&
        std::all_of(value.begin(), value.end(), [](unsigned char c) {
            return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
        });
}
bool valid_head(std::string_view name) { return contains(head_kinds, name) || glyph_name(name); }
// Only compare a named family when it is unambiguous from the model glyph.
// Exact glyph queries can select other shape-note and editorial heads.
bool head_matches(std::string_view wanted, std::string_view actual) {
    if (wanted == actual) return true;
    if (wanted == "normal")
        return actual == "noteheadBlack" || actual == "noteheadHalf" ||
               actual == "noteheadWhole" || actual == "noteheadDoubleWhole" ||
               actual == "noteheadDoubleWholeSquare";
    if (wanted == "x") return actual.starts_with("noteheadX");
    if (wanted == "diamond") return actual.starts_with("noteheadDiamond");
    if (wanted == "slash") return actual.starts_with("noteheadSlash");
    if (wanted == "triangle") return actual.starts_with("noteheadTriangle");
    if (wanted == "square") return actual.starts_with("noteheadSquare");
    if (wanted == "circle-x") return actual.starts_with("noteheadCircleX");
    return false;
}
// Text values are literal component names. Validate UTF-8 and reject
// embedded controls; exact non-ASCII byte spelling is deliberately preserved.
bool component_name(std::string_view value) {
    if (value.empty()) return false;
    for (std::size_t i=0; i<value.size();) {
        const auto lead = static_cast<unsigned char>(value[i++]);
        if (lead < 0x80) {
            if (lead < 0x20 || lead == 0x7f) return false;
            continue;
        }
        unsigned count; std::uint32_t code;
        if (lead >= 0xc2 && lead <= 0xdf) { count=1; code=lead & 0x1fu; }
        else if (lead >= 0xe0 && lead <= 0xef) { count=2; code=lead & 0x0fu; }
        else if (lead >= 0xf0 && lead <= 0xf4) { count=3; code=lead & 0x07u; }
        else return false;
        if (value.size()-i < count) return false;
        for (unsigned j=0; j<count; ++j) {
            const auto next = static_cast<unsigned char>(value[i++]);
            if ((next & 0xc0u)!=0x80u) return false;
            code=(code<<6u)|(next&0x3fu);
        }
        if ((count==2 && code<0x800) || (count==3 && code<0x10000) ||
            (code>=0xd800 && code<=0xdfff) || code>0x10ffff) return false;
    }
    return true;
}
} // namespace

const char* validate_simple(Target t, const NoteheadCriterion& c) {
    return notes(t) && !c.values.empty() &&
        std::all_of(c.values.begin(), c.values.end(), valid_head) ? nullptr : "notehead";
}
std::optional<bool> match_simple(const FilterContext& ctx, const NoteheadCriterion& c) {
    if (!ctx.note) return {};
    const auto& n = *ctx.note;
    if (!n.notehead && contains(c.values, std::string_view{"auto"})) return true;
    std::string_view actual;
    if (n.notehead) actual=*n.notehead;
    else if (n.kind == PitchKind::slash) actual="slash";
    else if (n.kind == PitchKind::unpitched) {
        const auto* comp=component(ctx);
        if (!comp) return {};
        if (n.variant.is_valid()) {
            const auto* v=ctx.score.find(n.variant);
            const auto* variant=v && v->parent==n.component ? std::get_if<DrumVariantData>(&v->data) : nullptr;
            if (!variant) return {};
            actual=variant->notehead;
        } else actual=comp->notehead;
    } else if (n.kind==PitchKind::pitched) actual="normal";
    else return {};
    return std::any_of(c.values.begin(), c.values.end(), [&](const std::string& value) {
        return head_matches(value, actual);
    });
}
const char* validate_simple(Target t, const ParenthesizedCriterion&) {
    return notes(t) ? nullptr : "parenthesized note";
}
std::optional<bool> match_simple(const FilterContext& ctx, const ParenthesizedCriterion& c) {
    return ctx.note ? std::optional{ctx.note->parenthesised==c.parenthesized} : std::nullopt;
}
const char* validate_simple(Target, const VisibilityCriterion&) { return nullptr; }
std::optional<bool> match_simple(const FilterContext& ctx, const VisibilityCriterion& c) {
    // These are model flags, not resolved layout presentation attributes.
    return std::visit([&](const auto& v) -> std::optional<bool> {
        if constexpr (requires { v.visible; }) return v.visible==c.visible;
        else return {};
    }, ctx.object.data);
}
const char* validate_simple(Target t, const GraceKindCriterion& c) {
    return grace_target(t) && !c.values.empty() &&
        std::all_of(c.values.begin(), c.values.end(), [](GraceKind k) {
            return k==GraceKind::acciaccatura || k==GraceKind::appoggiatura;
        }) ? nullptr : "grace kind";
}
std::optional<bool> match_simple(const FilterContext& ctx, const GraceKindCriterion& c) {
    const auto* group=grace_group(ctx);
    return group ? std::optional{contains(c.values,group->kind)} : std::nullopt;
}
const char* validate_simple(Target t, const GracePositionCriterion& c) {
    return grace_target(t) && (c.position==GracePosition::before || c.position==GracePosition::after)
        ? nullptr : "grace position";
}
std::optional<bool> match_simple(const FilterContext& ctx, const GracePositionCriterion& c) {
    const auto* group=grace_group(ctx);
    return group ? std::optional{group->position==c.position} : std::nullopt;
}
const char* validate_simple(Target t, const StringNumberCriterion& c) {
    return notes(t) && !c.values.empty() &&
        std::all_of(c.values.begin(), c.values.end(), [](auto n) { return n>=1 && n<=16; })
        ? nullptr : "string number";
}
std::optional<bool> match_simple(const FilterContext& ctx, const StringNumberCriterion& c) {
    const auto* inst=instrument(ctx);
    const auto* tuning=inst ? data<TuningData>(ctx.score,inst->tuning) : nullptr;
    if (!ctx.note || ctx.note->kind!=PitchKind::pitched || !ctx.note->string_index || !tuning) return {};
    const auto index=*ctx.note->string_index;
    if (index<0 || static_cast<std::uint64_t>(index)>=tuning->strings.size()) return {};
    return contains(c.values,index+1);
}
const char* validate_simple(Target t, const PercussionComponentCriterion& c) {
    return t==Target::notes && !c.values.empty() &&
        std::all_of(c.values.begin(),c.values.end(),component_name) ? nullptr : "percussion component";
}
std::optional<bool> match_simple(const FilterContext& ctx, const PercussionComponentCriterion& c) {
    const auto* comp=component(ctx);
    return comp ? std::optional{contains(c.values,comp->name)} : std::nullopt;
}
} // namespace jubelle::selection::detail
