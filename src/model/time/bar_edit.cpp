// jubelle_model (T-M01-06c): inserting and deleting bars with the rules of
// SPEC-001-R-162, R-210 and R-211 (section 8.3 "Insert bars", "Delete
// bars").
#include "jubelle/model/time.h"

#include "../organisation/errors.h"
#include "../organisation/score_internal.h"
#include "extension_internal.h"
#include "../spanners/markings_internal.h"
#include "../structure/structure_internal.h"
#include "../layouts/layouts_internal.h"
#include "../jubelle/jubelle_internal.h"
#include "jubelle/model/edit.h"
#include "jubelle/model/events.h"

#include <algorithm>
#include <map>
#include <set>

namespace jubelle::model {

using core::Result;

namespace {

struct Plan {
    Score w;
    std::vector<Primitive> out;
    Result<void> emit(Primitive p) {
        JM_ASSIGN(w, apply_primitive(w, p));
        out.push_back(std::move(p));
        return {};
    }
    Result<void> emit_all(std::vector<Primitive> ps) {
        for (Primitive& p : ps) {
            JM_TRY(emit(std::move(p)));
        }
        return {};
    }
};

// The property holding an anchored object's position.
Property position_property(ObjectKind kind) {
    switch (kind) {
    case ObjectKind::instrument_change:
        return Property::change_position;
    case ObjectKind::meter_change:
        return Property::meter_position;
    case ObjectKind::local_meter_change:
        return Property::local_meter_position;
    case ObjectKind::attachment: // T-M01-06d: capo changes
        return Property::attachment_position;
    default:
        // T-M01-06e: key changes, tempo marks, swing changes, local keys.
        return detail::structure_position_property(kind).value_or(Property::clef_position);
    }
}

// The notes whose tie is valid (SPEC-001-INV-027) in a document.
std::set<Id> adjacent_ties(const Score& s, const ContentIndex& index) {
    std::set<Id> out;
    s.for_each_object([&](const Object& o) {
        const auto* n = std::get_if<NoteData>(&o.data);
        if (n == nullptr || !n->tie_target.is_valid()) {
            return;
        }
        const EventPlace* from = index.find(index.event_of_note(o.id));
        const EventPlace* to = index.find(index.event_of_note(n->tie_target));
        if (from == nullptr || to == nullptr || from->flow != to->flow) {
            return;
        }
        auto end = from->flow_start.add(from->duration);
        if (end && *end == to->flow_start) {
            out.insert(o.id);
        }
    });
    return out;
}

Result<std::vector<Primitive>> insert_impl(const Score& score, Id flow, std::size_t index,
                                           std::size_t count, Rational duration) {
    const Object* fo = score.find(flow);
    const auto* fd = fo ? std::get_if<FlowData>(&fo->data) : nullptr;
    if (fd == nullptr || index > fd->bars.size() || count == 0 || duration.sign() <= 0) {
        return core::fail(detail::precondition_at("plan_insert_bars", flow));
    }
    BarMap map;
    JM_ASSIGN(map, BarMap::build(score, flow));
    // The meter in force for the new bars: the flow's first meter at index
    // 0 (it moves to the new first bar), else the one at the bar before.
    const Meter* meter = map.size() == 0 ? nullptr : map.meter_at(index == 0 ? 0 : index - 1);
    bool irregular = false;
    if (meter != nullptr && !meter->open) {
        Rational nominal;
        JM_ASSIGN(nominal, meter_bar_duration(*meter));
        irregular = nominal != duration;
    }
    Plan plan{score, {}};
    const Id first = Id::from_value(score.allocator().next_value());
    JM_TRY(plan.emit(AllocateIdsPrimitive{count}));
    for (std::size_t k = 0; k < count; ++k) {
        BarData bar;
        bar.actual_duration = duration;
        bar.irregular = irregular;
        const Id id = Id::from_value(first.value() + k);
        JM_TRY(plan.emit(CreatePrimitive{
            flow, Slot::flow_bars, index + k, {Object{id, flow, Slot::flow_bars, bar}}}));
    }
    if (index == 0 && map.size() > 0) {
        // SPEC-001-R-210: the flow-start objects move to offset 0 of the new
        // first bar.
        const Id old_first = map.bar_at(0);
        auto at_old_start = [&](const Anchor& a) {
            return a.bar == old_first && a.offset.is_zero();
        };
        for (Id c : fd->meter_changes) {
            const auto* cd = std::get_if<MeterChangeData>(&score.find(c)->data);
            if (cd != nullptr && at_old_start(cd->position)) {
                SetPrimitive set{};
                JM_ASSIGN(set, make_set(plan.w, c, Property::meter_position,
                                        Anchor{first, Rational(), cd->position.grace_slot}));
                JM_TRY(plan.emit(std::move(set)));
            }
        }
        // T-M01-06e: the first global key and the first tempo mark
        // (SPEC-001-R-210).
        for (Id c : detail::structure_flow_start_objects(score, flow, old_first)) {
            const Object* co = plan.w.find(c);
            const Anchor* a = co ? detail::anchor_of(co->data) : nullptr;
            const auto prop = co ? detail::structure_position_property(co->kind()) : std::nullopt;
            if (a != nullptr && prop) {
                SetPrimitive set{};
                JM_ASSIGN(set, make_set(plan.w, c, *prop, Anchor{first, Rational(), a->grace_slot}));
                JM_TRY(plan.emit(std::move(set)));
            }
        }
        std::set<Id> players_done;
        for (Id c : fd->instrument_changes) {
            const auto* cd = std::get_if<InstrumentChangeData>(&score.find(c)->data);
            if (cd == nullptr || !players_done.insert(cd->player).second) {
                continue; // only each player's first entry
            }
            if (at_old_start(cd->position)) {
                SetPrimitive set{};
                JM_ASSIGN(set, make_set(plan.w, c, Property::change_position,
                                        Anchor{first, Rational(), cd->position.grace_slot}));
                JM_TRY(plan.emit(std::move(set)));
            }
        }
    }
    return std::move(plan.out);
}

Result<std::vector<Primitive>> delete_impl(const Score& score, Id flow, std::span<const Id> bars) {
    const Object* fo = score.find(flow);
    const auto* fd = fo ? std::get_if<FlowData>(&fo->data) : nullptr;
    if (fd == nullptr || bars.empty()) {
        return core::fail(detail::precondition_at("plan_delete_bars", flow));
    }
    BarMap map;
    JM_ASSIGN(map, BarMap::build(score, flow));
    std::set<std::size_t> deleted;
    for (Id b : bars) {
        auto at = map.index_of(b);
        if (!at || !deleted.insert(*at).second) {
            return core::fail(detail::precondition_at("plan_delete_bars: bar", b));
        }
    }
    if (deleted.size() == map.size()) {
        // SPEC-001-R-012: a flow keeps at least one bar.
        return core::fail(detail::precondition_at("plan_delete_bars: every bar", flow));
    }
    // The runs of consecutive deleted bars, and the bar after each run.
    std::map<std::size_t, std::optional<Id>> run_after; // bar index -> surviving bar after its run
    for (std::size_t i : deleted) {
        std::size_t j = i;
        while (deleted.count(j) != 0) {
            ++j;
        }
        run_after[i] = j < map.size() ? std::optional<Id>(map.bar_at(j)) : std::nullopt;
    }
    ContentIndex before;
    JM_ASSIGN(before, ContentIndex::build(score));
    const std::set<Id> tied_before = adjacent_ties(score, before);

    Plan plan{score, {}};

    // SPEC-001-R-211: state-carrying objects, per kind and scope. A scope's
    // objects in one run: the last moves to the bar after the run (unless
    // that bar has one of the same kind and scope at offset 0, grace 0, or
    // no bar survives after the run), the others are deleted.
    struct Scoped {
        std::vector<Id> objects; // of one kind and scope
    };
    std::vector<Scoped> scopes;
    {
        Scoped meters;
        meters.objects = fd->meter_changes;
        scopes.push_back(meters);
        std::map<Id, Scoped> per_player;
        for (Id c : fd->instrument_changes) {
            if (const auto* cd = std::get_if<InstrumentChangeData>(&score.find(c)->data)) {
                per_player[cd->player].objects.push_back(c);
            }
        }
        for (auto& [player, sc] : per_player) {
            scopes.push_back(sc);
        }
        for (Id tl : fd->staff_timelines) {
            const auto* td = std::get_if<StaffTimelineData>(&score.find(tl)->data);
            if (td != nullptr) {
                scopes.push_back(Scoped{td->local_meters});
                scopes.push_back(Scoped{td->clef_changes});
                // T-M01-06d: capo changes are state-carrying (R-211).
                scopes.push_back(Scoped{detail::capo_changes(score, td->attachments)});
            }
        }
        // T-M01-06e: global and local key changes, tempo marks, positional
        // swing changes (R-211).
        for (std::vector<Id>& objects : detail::structure_state_scopes(score, flow)) {
            scopes.push_back(Scoped{std::move(objects)});
        }
    }
    for (const Scoped& sc : scopes) {
        // Group the scope's objects in deleted bars by their run.
        std::map<std::size_t, std::vector<std::pair<core::FlowInstant, Id>>> by_run;
        std::set<Id> at_start; // surviving bars that already have one at offset 0, grace 0
        for (Id o : sc.objects) {
            const Anchor* a = detail::anchor_of(score.find(o)->data);
            auto at = a ? map.index_of(a->bar) : std::nullopt;
            if (!at) {
                continue;
            }
            if (deleted.count(*at) == 0) {
                if (a->offset.is_zero() && a->grace_slot == 0) {
                    at_start.insert(a->bar);
                }
                continue;
            }
            std::size_t run = *at;
            while (run > 0 && deleted.count(run - 1) != 0) {
                --run;
            }
            auto instant = map.instant(*a);
            by_run[run].emplace_back(instant ? *instant : core::FlowInstant{}, o);
        }
        for (auto& [run, objects] : by_run) {
            std::stable_sort(objects.begin(), objects.end(),
                             [](const auto& x, const auto& y) { return x.first < y.first; });
            const std::optional<Id> after = run_after[run];
            for (std::size_t k = 0; k < objects.size(); ++k) {
                const Id o = objects[k].second;
                const bool last = k + 1 == objects.size();
                if (last && after && at_start.count(*after) == 0) {
                    const Object* obj = plan.w.find(o);
                    SetPrimitive set{};
                    JM_ASSIGN(set, make_set(plan.w, o, position_property(obj->kind()),
                                            Anchor{*after, Rational(), 0}));
                    JM_TRY(plan.emit(std::move(set)));
                    at_start.insert(*after);
                } else {
                    std::vector<Primitive> del;
                    JM_ASSIGN(del, plan_delete(plan.w, o));
                    JM_TRY(plan.emit_all(std::move(del)));
                }
            }
        }
    }
    // T-M01-06e: structure, markers, jumps, swing markings and overrides,
    // recorded-tempo takes, bar repeats (R-162 items 2 and 4, R-094).
    {
        std::vector<Primitive> structure;
        JM_ASSIGN(structure, detail::plan_structure_in_deleted_bars(plan.w, flow, map, deleted));
        JM_TRY(plan.emit_all(std::move(structure)));
    }
    // T-M01-06f: layout data (R-119, R-162 items 2 and 3): breaks,
    // multi-bar-rest breaks, frames and point condensing changes move; bar
    // ranges and condensing changes with ranges are clipped.
    {
        std::vector<Primitive> layouts;
        JM_ASSIGN(layouts, detail::plan_layouts_in_deleted_bars(plan.w, flow, map, deleted));
        JM_TRY(plan.emit_all(std::move(layouts)));
    }
    // T-M01-06g: linked passages and generation ranges are clipped,
    // timeline markers move (R-162 items 2 and 3), dismissals anchored in
    // deleted bars go.
    {
        std::vector<Primitive> jubelle;
        JM_ASSIGN(jubelle, detail::plan_jubelle_in_deleted_bars(plan.w, flow, map, deleted));
        JM_TRY(plan.emit_all(std::move(jubelle)));
    }
    // T-M01-06d: item 1 for the other staff- and system-position
    // attachments in the deleted bars (deleted), item 2 for time-anchored
    // spanners (clipped, or deleted when wholly inside the deleted bars).
    {
        std::vector<Primitive> markings;
        JM_ASSIGN(markings, detail::plan_markings_in_deleted_bars(plan.w, flow, map, deleted));
        JM_TRY(plan.emit_all(std::move(markings)));
    }
    // Item 1: the cells of the deleted bars (ties to their notes are removed
    // by the note_tie policy), then the bars.
    for (Id tl : fd->staff_timelines) {
        const auto* td = std::get_if<StaffTimelineData>(&score.find(tl)->data);
        if (td == nullptr) {
            continue;
        }
        for (Id c : td->cells) {
            const auto* cd = std::get_if<CellData>(&score.find(c)->data);
            auto at = cd ? map.index_of(cd->bar) : std::nullopt;
            if (at && deleted.count(*at) != 0 && plan.w.find(c) != nullptr) {
                std::vector<Primitive> del;
                JM_ASSIGN(del, plan_delete(plan.w, c));
                JM_TRY(plan.emit_all(std::move(del)));
            }
        }
    }
    for (std::size_t i : deleted) {
        std::vector<Primitive> del;
        JM_ASSIGN(del, plan_delete(plan.w, map.bar_at(i)));
        JM_TRY(plan.emit_all(std::move(del)));
    }
    // Item 5: ties that were adjacent and no longer are (they crossed the
    // cut) are removed.
    ContentIndex now;
    JM_ASSIGN(now, ContentIndex::build(plan.w));
    const std::set<Id> tied_now = adjacent_ties(plan.w, now);
    for (Id n : tied_before) {
        if (plan.w.find(n) != nullptr && tied_now.count(n) == 0) {
            const auto& nd = std::get<NoteData>(plan.w.find(n)->data);
            if (nd.tie_target.is_valid()) {
                SetPrimitive set{};
                JM_ASSIGN(set, make_set(plan.w, n, Property::note_tie_target, Id()));
                JM_TRY(plan.emit(std::move(set)));
            }
        }
    }
    return std::move(plan.out);
}

} // namespace

Result<std::vector<Primitive>> plan_insert_bars(const Score& score, Id flow, std::size_t index,
                                                std::size_t count, Rational duration) noexcept {
    return detail::guarded<Result<std::vector<Primitive>>>(
        "plan_insert_bars", [&]() { return insert_impl(score, flow, index, count, duration); });
}

Result<std::vector<Primitive>> plan_delete_bars(const Score& score, Id flow,
                                                std::span<const Id> bars) noexcept {
    return detail::guarded<Result<std::vector<Primitive>>>(
        "plan_delete_bars", [&]() { return delete_impl(score, flow, bars); });
}

} // namespace jubelle::model
