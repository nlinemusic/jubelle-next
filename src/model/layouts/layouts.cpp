// jubelle_model (T-M01-06f): operations on layouts, jubelle/model/layouts.h:
// creating a layout (SPEC-001-R-112), bars-per-system ranges and width
// factors (R-117), element override lookup (R-121), the resolution order of
// presentation properties (R-115) and effective staff visibility (R-120).
#include "jubelle/model/layouts.h"

#include "../organisation/score_internal.h"
#include "jubelle/model/edit.h"
#include "jubelle/model/time.h"
#include "layouts_internal.h"

#include <algorithm>

namespace jubelle::model {

using core::Result;

namespace {

const LayoutData* layout_of(const Score& s, Id layout) {
    const Object* o = s.find(layout);
    return o ? std::get_if<LayoutData>(&o->data) : nullptr;
}

// The flow of a bar, its bar map and the bar's index.
struct BarPlace {
    Id flow;
    BarMap map;
    std::size_t index = 0;
};
Result<BarPlace> bar_place(const Score& s, Id bar, core::StaticText what) {
    const Object* b = s.find(bar);
    if (b == nullptr || b->kind() != ObjectKind::bar) {
        return core::fail(detail::precondition_at(what, bar));
    }
    BarPlace p;
    p.flow = b->parent;
    JM_ASSIGN(p.map, BarMap::build(s, b->parent));
    auto i = p.map.index_of(bar);
    if (!i) {
        return core::fail(detail::precondition_at(what, bar));
    }
    p.index = *i;
    return p;
}

struct Work {
    Score w;
    std::vector<Primitive> out;
    Result<void> emit(Primitive p) {
        JM_ASSIGN(w, apply_primitive(w, p));
        out.push_back(std::move(p));
        return {};
    }
};

Result<LayoutPlan> create_impl(const Score& score, LayoutKind kind, std::string name,
                               std::vector<Id> players) {
    LayoutPlan plan;
    const Id layout = Id::from_value(score.allocator().next_value());
    const Id settings = Id::from_value(layout.value() + 1);
    plan.primitives.push_back(AllocateIdsPrimitive{2});
    LayoutData d;
    d.name = std::move(name);
    d.kind = kind;
    d.players = std::move(players);
    d.condensing_settings = {settings};
    const std::size_t at = score.children(Id(), Slot::score_layouts).size();
    plan.primitives.push_back(CreatePrimitive{
        Id(),
        Slot::score_layouts,
        at,
        {Object{layout, Id(), Slot::score_layouts, std::move(d)},
         Object{settings, layout, Slot::layout_condensing_settings, CondensingSettingsData{}}}});
    plan.layout = layout;
    return plan;
}

Result<std::vector<Primitive>> bars_impl(const Score& score, Id layout, Id start, Id end,
                                         std::int64_t min, std::int64_t max) {
    const LayoutData* ld = layout_of(score, layout);
    if (ld == nullptr) {
        return core::fail(detail::precondition_at("plan_set_bars_per_system: layout", layout));
    }
    if (min < 0 || min > 64 || max < 0 || max > 64 || (min > 0 && max > 0 && min > max)) {
        return core::fail(detail::precondition("plan_set_bars_per_system: min or max"));
    }
    BarPlace a;
    JM_ASSIGN(a, bar_place(score, start, "plan_set_bars_per_system: start"));
    BarPlace b;
    JM_ASSIGN(b, bar_place(score, end, "plan_set_bars_per_system: end"));
    if (a.flow != b.flow || a.index > b.index) {
        return core::fail(detail::precondition("plan_set_bars_per_system: bars not in order"));
    }
    const BarMap& map = a.map;
    const std::size_t s0 = a.index;
    const std::size_t e0 = b.index;
    // The older ranges of the same flow that overlap the new one.
    struct Older {
        Id id;
        BarsPerSystem value;
        std::size_t first;
        std::size_t last;
    };
    std::vector<Older> older;
    for (Id m : ld->marks) {
        const auto* md = std::get_if<LayoutMarkData>(&score.find(m)->data);
        const auto* r = md ? std::get_if<BarsPerSystem>(&md->content) : nullptr;
        if (r == nullptr) {
            continue;
        }
        auto f = map.index_of(r->start);
        auto l = map.index_of(r->end);
        if (!f || !l || *l < s0 || *f > e0) {
            continue;
        }
        older.push_back(Older{m, *r, *f, *l});
    }
    std::size_t splits = 0;
    for (const Older& o : older) {
        if (o.first < s0 && o.last > e0) {
            ++splits;
        }
    }
    Work work{score, {}};
    const std::uint64_t first_id = score.allocator().next_value();
    JM_TRY(work.emit(AllocateIdsPrimitive{1 + splits}));
    std::uint64_t next = first_id;
    auto create = [&](BarsPerSystem value) -> Result<void> {
        const Id id = Id::from_value(next++);
        const std::size_t at = std::get<LayoutData>(work.w.find(layout)->data).marks.size();
        return work.emit(CreatePrimitive{
            layout, Slot::layout_marks, at,
            {Object{id, layout, Slot::layout_marks, LayoutMarkData{value}}}});
    };
    auto set = [&](Id id, BarsPerSystem value) -> Result<void> {
        SetPrimitive p{};
        JM_ASSIGN(p, make_set(work.w, id, Property::layout_mark_content, LayoutMarkContent(value)));
        return work.emit(std::move(p));
    };
    for (const Older& o : older) {
        if (o.first >= s0 && o.last <= e0) {
            std::vector<Primitive> del;
            JM_ASSIGN(del, plan_delete(work.w, o.id));
            for (Primitive& p : del) {
                JM_TRY(work.emit(std::move(p)));
            }
            continue;
        }
        if (o.first < s0) {
            BarsPerSystem before = o.value;
            before.end = map.bar_at(s0 - 1);
            JM_TRY(set(o.id, before));
            if (o.last > e0) {
                // OD-913: an enclosing range is split; the outer part after
                // the new range keeps the older values.
                BarsPerSystem after = o.value;
                after.start = map.bar_at(e0 + 1);
                JM_TRY(create(after));
            }
        } else {
            BarsPerSystem after = o.value;
            after.start = map.bar_at(e0 + 1);
            JM_TRY(set(o.id, after));
        }
    }
    JM_TRY(create(BarsPerSystem{start, end, min, max}));
    return std::move(work.out);
}

Result<std::vector<Primitive>> width_impl(const Score& score, Id layout, Id bar,
                                          std::int64_t thousandths) {
    const LayoutData* ld = layout_of(score, layout);
    if (ld == nullptr) {
        return core::fail(detail::precondition_at("plan_set_width_factor: layout", layout));
    }
    if (thousandths < 100 || thousandths > 10'000) {
        return core::fail(detail::precondition("plan_set_width_factor: factor"));
    }
    BarPlace place;
    JM_ASSIGN(place, bar_place(score, bar, "plan_set_width_factor: bar"));
    Id existing;
    for (Id m : ld->marks) {
        const auto* md = std::get_if<LayoutMarkData>(&score.find(m)->data);
        const auto* w = md ? std::get_if<WidthFactor>(&md->content) : nullptr;
        if (w != nullptr && w->bar == bar) {
            existing = m;
        }
    }
    std::vector<Primitive> out;
    if (thousandths == 1000) {
        // OD-913: a factor of exactly 1000 is never stored.
        if (existing.is_valid()) {
            return plan_delete(score, existing);
        }
        return out;
    }
    const LayoutMarkContent value = WidthFactor{bar, thousandths};
    if (existing.is_valid()) {
        SetPrimitive p{};
        JM_ASSIGN(p, make_set(score, existing, Property::layout_mark_content, value));
        out.push_back(std::move(p));
        return out;
    }
    const Id id = Id::from_value(score.allocator().next_value());
    out.push_back(AllocateIdsPrimitive{1});
    out.push_back(CreatePrimitive{layout, Slot::layout_marks, ld->marks.size(),
                                  {Object{id, layout, Slot::layout_marks, LayoutMarkData{value}}}});
    return out;
}

std::optional<OverridePlacement> placement_value(Placement p) {
    switch (p) {
    case Placement::above:
        return OverridePlacement::above;
    case Placement::below:
        return OverridePlacement::below;
    default:
        return std::nullopt; // auto: not set (SPEC-001-R-115 level 2)
    }
}

} // namespace

Result<LayoutPlan> plan_create_layout(const Score& score, LayoutKind kind, std::string name,
                                      std::vector<Id> players) noexcept {
    return detail::guarded<Result<LayoutPlan>>("plan_create_layout", [&]() {
        return create_impl(score, kind, std::move(name), std::move(players));
    });
}

Id condensing_settings_of(const Score& score, Id layout) noexcept {
    const LayoutData* ld = layout_of(score, layout);
    if (ld == nullptr || ld->condensing_settings.empty()) {
        return Id();
    }
    return ld->condensing_settings.front();
}

Result<std::vector<Primitive>> plan_set_bars_per_system(const Score& score, Id layout, Id start,
                                                        Id end, std::int64_t min,
                                                        std::int64_t max) noexcept {
    return detail::guarded<Result<std::vector<Primitive>>>("plan_set_bars_per_system", [&]() {
        return bars_impl(score, layout, start, end, min, max);
    });
}

Result<std::vector<Primitive>> plan_set_width_factor(const Score& score, Id layout, Id bar,
                                                     std::int64_t thousandths) noexcept {
    return detail::guarded<Result<std::vector<Primitive>>>("plan_set_width_factor", [&]() {
        return width_impl(score, layout, bar, thousandths);
    });
}

Id find_element_override(const Score& score, Id layout, const OverrideTarget& target) noexcept {
    const LayoutData* ld = layout_of(score, layout);
    if (ld == nullptr) {
        return Id();
    }
    for (Id o : ld->element_overrides) {
        const Object* oo = score.find(o);
        const auto* od = oo ? std::get_if<ElementOverrideData>(&oo->data) : nullptr;
        if (od != nullptr && od->target == target) {
            return o;
        }
    }
    return Id();
}

Result<Resolved<OverridePlacement>> resolve_placement(const Score& score, Id layout, Id element,
                                                      PresentationLevels<OverridePlacement> outer) noexcept {
    return detail::guarded<Result<Resolved<OverridePlacement>>>(
        "resolve_placement", [&]() -> Result<Resolved<OverridePlacement>> {
            const Object* e = score.find(element);
            if (layout_of(score, layout) == nullptr || e == nullptr) {
                return core::fail(detail::precondition_at("resolve_placement", element));
            }
            if (const auto* a = std::get_if<AttachmentData>(&e->data)) {
                outer.element_value = placement_value(a->placement);
            } else if (const auto* sp = std::get_if<SpannerData>(&e->data)) {
                outer.element_value = placement_value(sp->placement);
            } else {
                return core::fail(detail::precondition_at("resolve_placement: kind", element));
            }
            outer.element_override.reset();
            const Id o = find_element_override(score, layout, OverrideTarget{element, {}, 0});
            if (o.is_valid()) {
                outer.element_override =
                    std::get<ElementOverrideData>(score.find(o)->data).values.placement;
            }
            return resolve_presentation(outer);
        });
}

Result<StaffVisibility> effective_staff_visibility(const Score& score, Id layout, Id staff,
                                                   Id first_bar, Id last_bar, bool empty,
                                                   bool hide_empty) noexcept {
    return detail::guarded<Result<StaffVisibility>>(
        "effective_staff_visibility", [&]() -> Result<StaffVisibility> {
            const LayoutData* ld = layout_of(score, layout);
            const Object* st = score.find(staff);
            if (ld == nullptr || st == nullptr || st->kind() != ObjectKind::staff) {
                return core::fail(detail::precondition("effective_staff_visibility"));
            }
            BarPlace a;
            JM_ASSIGN(a, bar_place(score, first_bar, "effective_staff_visibility: first bar"));
            BarPlace b;
            JM_ASSIGN(b, bar_place(score, last_bar, "effective_staff_visibility: last bar"));
            if (a.flow != b.flow || a.index > b.index) {
                return core::fail(detail::precondition("effective_staff_visibility: bars"));
            }
            const BarMap& map = a.map;
            // (1) The system visibility override at the latest bar wins.
            std::optional<std::pair<std::size_t, SystemVisibility>> system;
            bool range_hides = false;
            for (Id m : ld->marks) {
                const auto* md = std::get_if<LayoutMarkData>(&score.find(m)->data);
                if (md == nullptr) {
                    continue;
                }
                if (const auto* o = std::get_if<SystemVisibilityOverride>(&md->content)) {
                    auto i = map.index_of(o->bar);
                    if (o->staff == staff && i && *i >= a.index && *i <= b.index &&
                        (!system || *i > system->first)) {
                        system = std::make_pair(*i, o->value);
                    }
                } else if (const auto* r = std::get_if<StaffVisibilityRange>(&md->content)) {
                    // (2) Only a range covering the whole system applies.
                    auto f = map.index_of(r->start);
                    auto l = map.index_of(r->end);
                    if (r->staff == staff && f && l && *f <= a.index && *l >= b.index) {
                        range_hides = true;
                    }
                }
            }
            if (system) {
                return StaffVisibility{system->second == SystemVisibility::shown,
                                       VisibilityLevel::system_override};
            }
            if (range_hides) {
                return StaffVisibility{false, VisibilityLevel::visibility_range};
            }
            // (3) The staff override's visibility.
            for (Id o : ld->staff_overrides) {
                const auto* od = std::get_if<StaffOverrideData>(&score.find(o)->data);
                if (od != nullptr && od->staff == staff && od->values.visibility) {
                    switch (*od->values.visibility) {
                    case StaffVisibilitySetting::hidden_always:
                        return StaffVisibility{false, VisibilityLevel::staff_override};
                    case StaffVisibilitySetting::always_shown:
                        return StaffVisibility{true, VisibilityLevel::staff_override};
                    case StaffVisibilitySetting::hide_when_empty:
                        return StaffVisibility{!empty, VisibilityLevel::staff_override};
                    }
                }
            }
            // (4) The layout's hide-empty style setting.
            return StaffVisibility{!(empty && hide_empty), VisibilityLevel::layout_style};
        });
}

} // namespace jubelle::model
