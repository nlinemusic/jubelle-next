#pragma once
#include "jubelle/selection/selection.h"
#include <type_traits>
namespace jubelle::selection::detail {
template<class T> inline constexpr bool simple_criterion =
    std::is_same_v<T, NoteheadCriterion> || std::is_same_v<T, ParenthesizedCriterion> ||
    std::is_same_v<T, VisibilityCriterion> || std::is_same_v<T, GraceKindCriterion> ||
    std::is_same_v<T, GracePositionCriterion> || std::is_same_v<T, StringNumberCriterion> ||
    std::is_same_v<T, PercussionComponentCriterion>;
template<class T> inline constexpr bool positive_grace_criterion =
    std::is_same_v<T, GraceKindCriterion> || std::is_same_v<T, GracePositionCriterion>;

// Null error = valid query. Distinguish inapplicability (nullopt) from
// false so a negated query never captures a different kind of object.
struct FilterContext {
    const model::Score& score;
    const model::ObjectRef& object;
    const model::NoteData* note;
    Id event, staff;
};
#define JUBELLE_SIMPLE_FILTER_DECL(T) \
    const char* validate_simple(Target, const T&); \
    std::optional<bool> match_simple(const FilterContext&, const T&);
JUBELLE_SIMPLE_FILTER_DECL(NoteheadCriterion)
JUBELLE_SIMPLE_FILTER_DECL(ParenthesizedCriterion)
JUBELLE_SIMPLE_FILTER_DECL(VisibilityCriterion)
JUBELLE_SIMPLE_FILTER_DECL(GraceKindCriterion)
JUBELLE_SIMPLE_FILTER_DECL(GracePositionCriterion)
JUBELLE_SIMPLE_FILTER_DECL(StringNumberCriterion)
JUBELLE_SIMPLE_FILTER_DECL(PercussionComponentCriterion)
#undef JUBELLE_SIMPLE_FILTER_DECL
} // namespace jubelle::selection::detail
