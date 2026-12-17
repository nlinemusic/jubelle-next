// jubelle_model (T-M01-06f): operations on layouts (SPEC-001 section 5.13)
// that the model owns: creating a layout with its condensing settings,
// storing a bars-per-system range over older ones and setting a width factor
// (SPEC-001-R-117), finding an element override, the presentation-property
// resolution order (SPEC-001-R-115) and the effective visibility of a staff
// in a system (SPEC-001-R-120).
//
// The layout data are in jubelle/model/layout_data.h (included by
// organisation.h). Layout results (positions, systems, pages) are derived by
// the layout engine and are never stored (SPEC-001-R-187).
#pragma once

#include "jubelle/core/result.h"
#include "jubelle/model/primitive.h"
#include "jubelle/model/score.h"

#include <optional>
#include <span>
#include <string>
#include <vector>

namespace jubelle::model {

// --- Creating layouts (SPEC-001-R-112, R-126) -------------------------------------------

// The primitives that create a layout of `kind` named `name` showing
// `players` (in order) as the last child of the Score's layouts, with its
// condensing settings (enabled false, the options' defaults), and the ID of
// the new layout: AllocateIds(2), Create(layout subtree). The values are not
// validated beyond check_object_values (run the validator afterwards).
// [confirm] SPEC-001-R-112: creating the part layout when a player is added
// (and adding the player to the full score) is the Add Player command's
// (SPEC-02x), built from this; removing it with the player is the
// layout_part_player cascade (jubelle/model/references.h).
struct LayoutPlan {
    std::vector<Primitive> primitives;
    Id layout;
};
[[nodiscard]] core::Result<LayoutPlan> plan_create_layout(const Score& score, LayoutKind kind,
                                                          std::string name,
                                                          std::vector<Id> players) noexcept;

// The layout's condensing settings object, or Id() if it has none.
Id condensing_settings_of(const Score& score, Id layout) noexcept;

// --- Bars per system and width factors (SPEC-001-R-117) ---------------------------------

// The primitives that store a bars-per-system range (start..end, min, max)
// in `layout`, newest instruction winning (SPEC-001-R-117): older ranges of
// the layout are clipped to their bars outside the new range (deleted when
// none remain), and an older range that encloses the new one on both sides
// is split into two ranges, each keeping its values (OD-913). start and end
// are bars of one flow, start not after end. "Measures per system N" is
// min = max = N. model.E-PRECONDITION if the layout or the bars do not
// exist, the bars are not in one flow in order, or the values are out of
// range.
[[nodiscard]] core::Result<std::vector<Primitive>>
plan_set_bars_per_system(const Score& score, Id layout, Id start, Id end, std::int64_t min,
                         std::int64_t max) noexcept;

// The primitives that set the width factor of `bar` in `layout` to
// `thousandths` (100 to 10 000): creating, changing or, for exactly 1000,
// removing the record (absence means 1000, SPEC-001-R-117, R-122; OD-913).
// model.E-PRECONDITION if the layout or bar does not exist or the factor is
// out of range.
[[nodiscard]] core::Result<std::vector<Primitive>>
plan_set_width_factor(const Score& score, Id layout, Id bar, std::int64_t thousandths) noexcept;

// --- Element overrides (SPEC-001-R-121, R-213) --------------------------------------------

// The element override of `layout` for `target`, or Id().
Id find_element_override(const Score& score, Id layout, const OverrideTarget& target) noexcept;

// --- Resolution of presentation properties (SPEC-001-R-115) -------------------------------

// The levels of SPEC-001-R-115, highest first.
enum class PresentationLevel : std::uint8_t {
    element_override, // (1) the element override in this layout
    element_value,    // (2) the value stored on the element itself
    layout_style,     // (3) the layout style override
    engraving_rule,   // (4) engraving rules, most specific scope first
    score_style,      // (5) the score style
    built_in,         // (6) the built-in default
};

// A resolved value and the level it came from (P6, "where a value comes
// from").
template <class T>
struct Resolved {
    T value;
    PresentationLevel level;
    friend bool operator==(const Resolved&, const Resolved&) = default;
};

// The candidate values of one presentation property at levels 1 to 5
// (absent = not set at that level; `auto` must be passed as absent) and the
// built-in default.
template <class T>
struct PresentationLevels {
    std::optional<T> element_override;
    std::optional<T> element_value;
    std::optional<T> layout_style;
    std::optional<T> engraving_rule; // the most specific matching rule's value
    std::optional<T> score_style;
    T built_in{};
};

// Resolves a presentation property (SPEC-001-R-115): the first level that
// sets a value wins; the built-in default otherwise.
template <class T>
Resolved<T> resolve_presentation(const PresentationLevels<T>& levels) {
    if (levels.element_override) {
        return {*levels.element_override, PresentationLevel::element_override};
    }
    if (levels.element_value) {
        return {*levels.element_value, PresentationLevel::element_value};
    }
    if (levels.layout_style) {
        return {*levels.layout_style, PresentationLevel::layout_style};
    }
    if (levels.engraving_rule) {
        return {*levels.engraving_rule, PresentationLevel::engraving_rule};
    }
    if (levels.score_style) {
        return {*levels.score_style, PresentationLevel::score_style};
    }
    return {levels.built_in, PresentationLevel::built_in};
}

// The placement of an attachment or spanner `element` in `layout`
// (SPEC-001-R-115 with R-064, R-121): level 1 from the layout's element
// override, level 2 from the element's own placement (`auto` = not set);
// levels 3 to 5 and the built-in default are the caller's (the style and the
// engraving rules are section 5.15.6, a later task) [confirm].
// model.E-PRECONDITION if the layout or element does not exist or the
// element is not an attachment or spanner.
[[nodiscard]] core::Result<Resolved<OverridePlacement>>
resolve_placement(const Score& score, Id layout, Id element,
                  PresentationLevels<OverridePlacement> outer) noexcept;

// --- Effective staff visibility (SPEC-001-R-120) -------------------------------------------

// The levels of SPEC-001-R-120, highest first.
enum class VisibilityLevel : std::uint8_t {
    system_override,  // (1) a system visibility override in the system
    visibility_range, // (2) a staff visibility range covering the system
    staff_override,   // (3) the per-staff visibility override
    layout_style,     // (4) the layout's hide-empty style setting
};

// The effective visibility of `staff` in the system of `layout` that spans
// the bars first..last of one flow (in bar order) (SPEC-001-R-120, OD-912):
// (1) of the system visibility overrides of the staff anchored in the
// system's bars, the one at the latest bar wins; (2) a staff visibility range
// hides the staff only when it covers the system wholly; (3) the staff
// override's visibility (hide when empty: hidden exactly when `empty`); (4)
// the layout's hide-empty setting `hide_empty` (SPEC-035-R-51): hidden
// exactly when `empty` and `hide_empty`. `empty` (the staff has no music in
// the system) is the layout engine's. Returns true for shown.
// model.E-PRECONDITION if the layout, staff or bars do not exist or the bars
// are not in one flow in order.
struct StaffVisibility {
    bool shown = true;
    VisibilityLevel level = VisibilityLevel::layout_style;
    friend bool operator==(const StaffVisibility&, const StaffVisibility&) = default;
};
[[nodiscard]] core::Result<StaffVisibility>
effective_staff_visibility(const Score& score, Id layout, Id staff, Id first_bar, Id last_bar,
                           bool empty, bool hide_empty) noexcept;

} // namespace jubelle::model
