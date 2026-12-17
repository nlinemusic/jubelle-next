// jubelle_model (T-M01-06f): per-object value checks of layouts, layout marks,
// staff overrides, element overrides, frames and frame items, as documented
// in layout_data.h (the rules that involve no other object; the invariants
// of SPEC-001 section 7 are the validator's, checks.cpp); the named page
// sizes; the paste helper of these kinds.
#include "layouts_internal.h"

#include "../attachments/values_internal.h"
#include "../organisation/score_internal.h"
#include "../time/extension_internal.h"

#include <algorithm>

namespace jubelle::model {

PageSize page_class_size(PageClass page_class) noexcept {
    switch (page_class) {
    case PageClass::letter:
        return {215'900, 279'400};
    case PageClass::nine_by_twelve:
        return {228'600, 304'800};
    case PageClass::tabloid:
        return {279'400, 431'800};
    case PageClass::a4:
        return {210'000, 297'000};
    case PageClass::a3:
        return {297'000, 420'000};
    case PageClass::b4:
        return {250'000, 353'000};
    case PageClass::custom:
        break;
    }
    return {0, 0};
}

namespace detail {

using core::Result;

namespace {

Result<void> bad(core::StaticText what) {
    return core::fail(precondition(what));
}

template <class E>
bool enum_le(E value, E last) noexcept {
    return static_cast<std::uint32_t>(value) <= static_cast<std::uint32_t>(last);
}

bool sorted_set(const std::vector<Id>& ids) {
    for (std::size_t i = 0; i < ids.size(); ++i) {
        if (!ids[i].is_valid() || (i > 0 && !(ids[i - 1] < ids[i]))) {
            return false;
        }
    }
    return true;
}

bool margins_ok(const PageMargins& m) {
    auto ok = [](std::int64_t v) { return v >= 0 && v <= 60'000; };
    return ok(m.top) && ok(m.bottom) && ok(m.inner) && ok(m.outer);
}

Result<void> check_page_setup(const PageSetup& p) {
    if (!enum_le(p.page_class, PageClass::custom) ||
        !enum_le(p.orientation, Orientation::landscape)) {
        return bad("layout.page_setup: enumeration");
    }
    if (p.page_class == PageClass::custom) {
        auto ok = [](std::int64_t v) { return v >= 50'000 && v <= 1'189'000; };
        if (!ok(p.width) || !ok(p.height)) {
            return bad("layout.page_setup: custom size out of range");
        }
    } else {
        // SPEC-035-R-10: the class fixes the size; landscape swaps it.
        const PageSize size = page_class_size(p.page_class);
        const bool portrait = p.orientation == Orientation::portrait;
        const std::int64_t w = portrait ? size.width : size.height;
        const std::int64_t h = portrait ? size.height : size.width;
        if (p.width != w || p.height != h) {
            return bad("layout.page_setup: size differs from the page class");
        }
    }
    if (!margins_ok(p.odd) || !margins_ok(p.even)) {
        return bad("layout.page_setup: margins out of range");
    }
    if (p.staff_height < 2'000 || p.staff_height > 12'000) {
        return bad("layout.page_setup: staff height out of range");
    }
    return {};
}

Result<void> check_template(const PageTemplate& t) {
    JM_TRY(check_runs(t.header_left));
    JM_TRY(check_runs(t.header_centre));
    JM_TRY(check_runs(t.header_right));
    JM_TRY(check_runs(t.footer_left));
    JM_TRY(check_runs(t.footer_centre));
    return check_runs(t.footer_right);
}

bool role_ok(const std::string& role) {
    if (role.empty() || role[0] < 'a' || role[0] > 'z') {
        return false;
    }
    return std::all_of(role.begin(), role.end(), [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
    });
}

bool size_ok(const std::optional<std::int64_t>& v) {
    return v && *v >= 1 && *v <= 1'189'000;
}

} // namespace

Result<void> check_extended_values(const LayoutData& d) {
    if (d.name.empty() || !enum_le(d.kind, LayoutKind::custom) ||
        !enum_le(d.bar_numbers, BarNumberShow::none) ||
        !enum_le(d.instrument_names.first, InstrumentNameKind::none) ||
        !enum_le(d.instrument_names.later, InstrumentNameKind::none)) {
        return bad("layout: name or enumeration");
    }
    if (!sorted_set(d.hidden_flows) || !sorted_set(d.new_page_flows) ||
        !sorted_set(d.system_item_players)) {
        return bad("layout: flow or system-item sets not sorted and unique");
    }
    JM_TRY(check_page_setup(d.page_setup));
    JM_TRY(check_template(d.page_templates.first));
    JM_TRY(check_template(d.page_templates.odd));
    return check_template(d.page_templates.even);
}

Result<void> check_extended_values(const LayoutMarkData& d) {
    // Bar ranges, the bars-per-system values and width factors are
    // SPEC-001-INV-052's (checks.cpp), so that a document breaking them is
    // reported by the validator.
    return std::visit(
        [](const auto& c) -> Result<void> {
            using C = std::remove_cvref_t<decltype(c)>;
            if constexpr (std::is_same_v<C, LayoutBreak>) {
                if (!enum_le(c.kind, BreakKind::no_break) ||
                    !enum_le(c.origin, BreakOrigin::import)) {
                    return bad("layout_mark.break: enumeration");
                }
            } else if constexpr (std::is_same_v<C, StaffSpacer>) {
                if (!enum_le(c.kind, SpacerKind::fixed) || c.distance.sign() < 0) {
                    return bad("layout_mark.spacer: kind or distance");
                }
            } else if constexpr (std::is_same_v<C, SystemVisibilityOverride>) {
                if (!enum_le(c.value, SystemVisibility::hidden)) {
                    return bad("layout_mark.system_visibility: value");
                }
            }
            return {};
        },
        d.content);
}

Result<void> check_extended_values(const StaffOverrideData& d) {
    const StaffOverrideValues& v = d.values;
    if (v == StaffOverrideValues{}) {
        return bad("staff_override: nothing overridden (remove the record)");
    }
    if ((v.visibility && !enum_le(*v.visibility, StaffVisibilitySetting::always_shown)) ||
        (v.size_factor && v.size_factor->sign() <= 0) ||
        (v.line_count && (*v.line_count < 1 || *v.line_count > 5)) ||
        (v.name && v.name->empty()) || (v.bracket && !enum_le(*v.bracket, BracketHint::sub_bracket)) ||
        (v.distance_to_next && v.distance_to_next->sign() < 0)) {
        return bad("staff_override: value out of range");
    }
    return {};
}

Result<void> check_extended_values(const ElementOverrideData& d) {
    const OverrideTarget& t = d.target;
    if (t.role.empty() ? t.ordinal != 0 : (!role_ok(t.role) || t.ordinal < 0)) {
        return bad("element_override.target: role or ordinal");
    }
    const OverrideValues& v = d.values;
    if (v == OverrideValues{}) {
        return bad("element_override: nothing set (remove the record)");
    }
    if ((v.placement && !enum_le(*v.placement, OverridePlacement::below)) ||
        (v.alignment && !enum_le(*v.alignment, TextAlignment::right)) || v.curve.size() > 4 ||
        (v.stem_length && v.stem_length->sign() <= 0)) {
        return bad("element_override: value out of range");
    }
    return {};
}

Result<void> check_extended_values(const FrameData& d) {
    if (!enum_le(d.kind, FrameKind::image) ||
        !enum_le(d.placement.position, FramePosition::after_flow_end)) {
        return bad("frame: enumeration");
    }
    const bool before_bar = d.placement.position == FramePosition::before_bar;
    if (before_bar != d.placement.bar.is_valid() || before_bar == d.placement.flow.is_valid()) {
        return bad("frame.placement: bar or flow");
    }
    if (d.kind == FrameKind::horizontal_spacer) {
        if (!size_ok(d.size.width) || d.size.height) {
            return bad("frame.size: a horizontal spacer has a width only");
        }
    } else if (d.size.width || (d.size.height && !size_ok(d.size.height))) {
        return bad("frame.size: height auto or in range, no width");
    }
    return {};
}

Result<void> check_extended_values(const FrameItemData& d) {
    if (!enum_le(d.placement.horizontal, HorizontalAlign::right) ||
        !enum_le(d.placement.vertical, VerticalAlign::bottom)) {
        return bad("frame_item.placement: enumeration");
    }
    if (const auto* text = std::get_if<FrameText>(&d.content)) {
        if (text->runs.empty()) {
            return bad("frame_item: text without runs");
        }
        return check_runs(text->runs);
    }
    if (std::get<FrameImage>(d.content).asset.empty()) {
        return bad("frame_item: image without asset");
    }
    return {};
}

bool is_layout(const ObjectData& data) noexcept {
    const auto k = static_cast<std::size_t>(kind_of(data));
    return k >= static_cast<std::size_t>(ObjectKind::layout) && k < layout_object_kind_count;
}

bool layout_pastable(const ObjectData& d) noexcept {
    return std::visit(
        [](const auto& x) -> bool {
            using T = std::remove_cvref_t<decltype(x)>;
            if constexpr (std::is_same_v<T, LayoutData>) {
                return x.kind != LayoutKind::part || x.players.size() == 1;
            } else if constexpr (std::is_same_v<T, LayoutMarkData>) {
                bool ok = true;
                const ObjectData whole = x;
                visit_layout_refs(
                    whole, [&](RefField, const Id& id) { ok = ok && id.is_valid(); },
                    [](RefField, const std::vector<Id>&) {});
                return ok;
            } else if constexpr (std::is_same_v<T, StaffOverrideData>) {
                return x.staff.is_valid();
            } else if constexpr (std::is_same_v<T, ElementOverrideData>) {
                return x.target.element.is_valid();
            } else if constexpr (std::is_same_v<T, FrameData>) {
                return x.placement.bar.is_valid() || x.placement.flow.is_valid();
            } else if constexpr (std::is_same_v<T, CondensingGroupData>) {
                return x.players.size() >= 2;
            } else if constexpr (std::is_same_v<T, CondensingChangeData>) {
                return x.group.is_valid() || !x.players.empty();
            } else {
                return true;
            }
        },
        d);
}

} // namespace detail
} // namespace jubelle::model
