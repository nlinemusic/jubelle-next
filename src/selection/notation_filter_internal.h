#pragma once
#include "jubelle/selection/selection.h"
#include "jubelle/model/spanners.h"
#include <tuple>
#include <type_traits>
namespace jubelle::selection::detail {
template<class T> inline constexpr bool notation_criterion =
    std::is_same_v<T, OrnamentCriterion> || std::is_same_v<T, FermataCriterion> ||
    std::is_same_v<T, BreathCriterion> || std::is_same_v<T, ArpeggioCriterion> ||
    std::is_same_v<T, TremoloCriterion> || std::is_same_v<T, OctaveLineCriterion> ||
    std::is_same_v<T, PedalCriterion> || std::is_same_v<T, ExplicitRehearsalLabelCriterion>;
struct NotationContext {
    const model::Score& score;
    const model::Object& object;
    Id event;
    Target target;
    std::span<const std::int64_t> cross_staff_strokes{};
};
bool notation_target(Target, const model::Object&);
#define JUBELLE_NOTATION_DECL(T) \
    const char* validate_notation(Target, const T&); \
    std::optional<bool> match_notation(const NotationContext&, const T&);
JUBELLE_NOTATION_DECL(OrnamentCriterion)
JUBELLE_NOTATION_DECL(FermataCriterion)
JUBELLE_NOTATION_DECL(BreathCriterion)
JUBELLE_NOTATION_DECL(ArpeggioCriterion)
JUBELLE_NOTATION_DECL(TremoloCriterion)
JUBELLE_NOTATION_DECL(OctaveLineCriterion)
JUBELLE_NOTATION_DECL(PedalCriterion)
JUBELLE_NOTATION_DECL(ExplicitRehearsalLabelCriterion)
#undef JUBELLE_NOTATION_DECL
const char* validate_notation(Target, const UnderLineCriterion&);
class LineCoverage {
public:
    void add(Id flow, Id staff, std::optional<std::int64_t> voice, const model::SpannerData&,
             core::FlowInstant start, core::FlowInstant end);
    void finish();
    bool matches(Id flow, Id staff, std::optional<std::int64_t> voice, core::FlowInstant,
                 const UnderLineCriterion&) const;
private:
    using Key = std::tuple<Id,Id,std::int64_t,LineKind>;
    using Interval = std::pair<core::FlowInstant,core::FlowInstant>;
    std::map<Key,std::vector<Interval>> intervals_;
};
} // namespace jubelle::selection::detail
