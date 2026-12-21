// jubelle_model: deletion policies (SPEC-001-R-161) and copy semantics
// (SPEC-001-R-164, R-165, R-217) for the organisation objects.
#include "jubelle/model/edit.h"

#include "score_internal.h"
#include "../transactions/remap_internal.h"
#include "../time/extension_internal.h"
#include "../spanners/markings_internal.h"
#include "../structure/structure_internal.h"
#include "../layouts/layouts_internal.h"
#include "../jubelle/jubelle_internal.h"

#include <algorithm>
#include <map>
#include <set>

namespace jubelle::model {

using core::Result;

namespace {

// Rewrites every reference of data: f(field, target) returns the new target,
// or std::nullopt to drop the reference (single fields become Id(), list
// entries are removed).
template <class F>
void rewrite_refs(ObjectData& data, F&& f) {
    auto one = [&](RefField field, Id& ref) {
        if (ref.is_valid()) {
            ref = f(field, ref).value_or(Id());
        }
    };
    auto list = [&](RefField field, std::vector<Id>& refs) {
        std::vector<Id> out;
        for (Id r : refs) {
            if (auto n = f(field, r)) {
                out.push_back(*n);
            }
        }
        refs = std::move(out);
    };
    std::visit(
        [&](auto& d) {
            using T = std::remove_cvref_t<decltype(d)>;
            if constexpr (std::is_same_v<T, PlayerGroupData>) {
                list(RefField::group_members, d.members);
            } else if constexpr (std::is_same_v<T, InstrumentData>) {
                one(RefField::instrument_drum_kit, d.drum_kit);
                one(RefField::instrument_tuning, d.tuning);
            } else if constexpr (std::is_same_v<T, StaffData>) {
                one(RefField::staff_mirror_source, d.mirror_source);
            } else if constexpr (std::is_same_v<T, FlowData>) {
                list(RefField::flow_players, d.players);
                std::sort(d.players.begin(), d.players.end());
                d.players.erase(std::unique(d.players.begin(), d.players.end()), d.players.end());
            } else if constexpr (std::is_same_v<T, InstrumentChangeData>) {
                one(RefField::change_player, d.player);
                one(RefField::change_instrument, d.instrument);
            } else if constexpr (std::is_same_v<T, StaffTimelineData>) {
                one(RefField::timeline_staff, d.staff);
            } else if constexpr (std::is_same_v<T, CellData>) {
                one(RefField::cell_bar, d.bar);
            } else if constexpr (std::is_same_v<T, NoteData>) {
                one(RefField::note_tie, d.tie_target);
                one(RefField::note_component, d.component);
                one(RefField::note_variant, d.variant);
            } else if constexpr (std::is_same_v<T, AttachmentData> ||
                                 std::is_same_v<T, SpannerData>) {
                detail::rewrite_marking_refs(d, one); // T-M01-06d
            }
        },
        data);
    detail::rewrite_structure_refs(data, f); // T-M01-06e (nothing for other kinds)
    detail::rewrite_layout_refs(data, f);    // T-M01-06f (nothing for other kinds)
    detail::rewrite_jubelle_refs(data, f);   // T-M01-06g (nothing for other kinds)
}

PropertyValue list_value(const ObjectData& data) {
    if (const auto* g = std::get_if<PlayerGroupData>(&data)) {
        return g->members;
    }
    return std::get<FlowData>(data).players;
}

Result<std::vector<Primitive>> plan_delete_impl(const Score& score, Id id) {
    if (score.find(id) == nullptr) {
        return core::fail(detail::precondition_at("plan_delete", id));
    }
    Score w = score;
    std::vector<Primitive> out;
    std::vector<Id> pending{id};
    auto emit = [&](Primitive p) -> Result<void> {
        JM_ASSIGN(w, apply_primitive(w, p));
        out.push_back(std::move(p));
        return {};
    };
    std::set<Id> link_groups; // T-M01-06g: groups that lost a follower
    while (!pending.empty()) {
        const Id x = pending.front();
        pending.erase(pending.begin());
        if (w.find(x) == nullptr) {
            continue; // already deleted with another subtree
        }
        if (detail::is_link_passage(w, x)) {
            // T-M01-06g: a removed passage removes its follower record, or
            // promotes a follower when it leads (SPEC-141-R-08, R-15).
            std::vector<Primitive> steps;
            JM_ASSIGN(steps, detail::plan_passage_removal(w, x));
            for (Primitive& p : steps) {
                JM_TRY(emit(std::move(p)));
            }
            continue;
        }
        if (w.find(x)->kind() == ObjectKind::link_follower) {
            link_groups.insert(w.find(x)->parent); // T-M01-06g
        }
        Subtree sub;
        JM_ASSIGN(sub, subtree_of(w, x));
        std::set<Id> inside;
        for (const Object& o : sub) {
            inside.insert(o.id);
        }
        // Referrers outside the subtree, each handled once, in ID order.
        std::set<Id> referrers;
        for (const Object& o : sub) {
            w.for_each_referrer(o.id, [&](Id r, std::uint32_t) {
                if (inside.count(r) == 0) {
                    referrers.insert(r);
                }
            });
        }
        for (Id r : referrers) {
            const Object* ro = w.find(r);
            if (ro == nullptr) {
                continue;
            }
            bool cascade = false;
            bool nullify = false;
            bool retarget = false; // T-M01-06d
            for (const OutgoingRef& ref : references_of(ro->data)) {
                if (inside.count(ref.target) == 0) {
                    continue;
                }
                switch (ref_field_info(ref.field).on_delete) {
                case DeletePolicy::forbid:
                    return core::fail(detail::referenced("plan_delete", ref.target, r));
                case DeletePolicy::cascade:
                    cascade = true;
                    break;
                case DeletePolicy::nullify:
                    nullify = true;
                    break;
                case DeletePolicy::retarget_nearest: // T-M01-06d
                    retarget = true;
                    break;
                }
            }
            if (cascade) {
                pending.push_back(r);
                continue;
            }
            if (retarget) {
                // T-M01-06d: a spanner end moves to the nearest surviving
                // event (SPEC-001-R-161 retarget-nearest), else the spanner
                // is deleted (cascade).
                std::optional<SetPrimitive> moved;
                JM_ASSIGN(moved, detail::spanner_retarget(w, w, r, inside));
                if (moved) {
                    JM_TRY(emit(std::move(*moved)));
                } else {
                    pending.push_back(r);
                }
                continue;
            }
            if (nullify && detail::has_jubelle_refs(ro->data)) {
                // T-M01-06g: correspondence entries, own marks, guessed
                // notes, generation targets, stem-group components and
                // explicit layout-set entries that name a gone object are
                // removed (SPEC-141-R-08, SPEC-001-R-064, R-145).
                detail::JubelleNullifyPlan plan;
                JM_ASSIGN(plan, detail::jubelle_nullify(w, r, inside));
                if (plan.delete_referrer) {
                    pending.push_back(r);
                    continue;
                }
                for (SetPrimitive& set : plan.sets) {
                    JM_TRY(emit(std::move(set)));
                }
                ro = w.find(r);
                // Attachments and spanners go on to their own nullify
                // policies (lyric extenders, fretboard links).
                if (ro == nullptr || !detail::is_marking(ro->data)) {
                    continue;
                }
            }
            if (nullify && detail::is_layout(ro->data)) {
                // T-M01-06f: a layout's player, flow and system-item lists
                // lose the entry; a condensing group left with fewer than 2
                // players, or a change left with no player, is deleted.
                detail::LayoutNullifyPlan plan;
                JM_ASSIGN(plan, detail::layout_nullify(w, r, inside));
                if (plan.delete_referrer) {
                    pending.push_back(r);
                    continue;
                }
                for (SetPrimitive& set : plan.sets) {
                    JM_TRY(emit(std::move(set)));
                }
                continue;
            }
            if (nullify && detail::is_structure(ro->data)) {
                // T-M01-06e: a relative tempo mark becomes absolute, a
                // swing change loses the player (and is deleted when it
                // loses its last one), a written-key override is removed.
                detail::NullifyPlan plan;
                JM_ASSIGN(plan, detail::structure_nullify(w, r, inside));
                if (plan.delete_referrer) {
                    pending.push_back(r);
                    continue;
                }
                for (SetPrimitive& set : plan.sets) {
                    JM_TRY(emit(std::move(set)));
                }
                continue;
            }
            if (nullify && detail::is_marking(ro->data)) {
                // T-M01-06d: an attachment's lyric extender or fretboard
                // link to a deleted object is cleared.
                std::vector<SetPrimitive> sets;
                JM_ASSIGN(sets, detail::marking_nullify(w, r, inside));
                for (SetPrimitive& set : sets) {
                    JM_TRY(emit(std::move(set)));
                }
                continue;
            }
            if (nullify) {
                ObjectData updated = ro->data;
                rewrite_refs(updated, [&](RefField, Id t) -> std::optional<Id> {
                    if (inside.count(t) != 0) {
                        return std::nullopt;
                    }
                    return t;
                });
                if (const auto* note = std::get_if<NoteData>(&updated)) {
                    // T-M01-06c: a tie to a deleted note is removed
                    // (SPEC-001-R-161, note_tie).
                    JM_TRY(emit(SetPrimitive{r, Property::note_tie_target,
                                             std::get<NoteData>(ro->data).tie_target,
                                             note->tie_target}));
                    continue;
                }
                const Property prop = std::holds_alternative<PlayerGroupData>(updated)
                                          ? Property::group_members
                                          : Property::flow_players;
                SetPrimitive set{r, prop, list_value(ro->data), list_value(updated)};
                JM_TRY(emit(std::move(set)));
                // [confirm] A group left with no members and no subgroups is
                // deleted (cascade).
                if (const auto* g = std::get_if<PlayerGroupData>(&updated)) {
                    if (g->members.empty() && g->subgroups.empty()) {
                        pending.push_back(r);
                    }
                }
            }
        }
        DeletePrimitive del;
        JM_ASSIGN(del, make_delete(w, x));
        JM_TRY(emit(std::move(del)));
    }
    if (!link_groups.empty()) {
        // T-M01-06g: a group left without followers is deleted
        // (SPEC-141-R-15 item 2).
        std::vector<Primitive> steps;
        JM_ASSIGN(steps, detail::plan_empty_link_groups(w, link_groups));
        for (Primitive& p : steps) {
            JM_TRY(emit(std::move(p)));
        }
    }
    return out;
}

bool is_inside(const Score& s, Id id, Id ancestor) {
    for (const Object* o = s.find(id); o != nullptr && o->parent.is_valid();
         o = s.find(o->parent)) {
        if (o->parent == ancestor) {
            return true;
        }
    }
    return false;
}

Result<Fragment> copy_impl(const Score& score, std::span<const Id> roots) {
    if (roots.empty()) {
        return core::fail(detail::precondition("copy_fragment: no roots"));
    }
    Fragment f;
    std::set<Id> members;
    std::optional<ObjectKind> kind;
    for (Id r : roots) {
        const Object* o = score.find(r);
        if (o == nullptr || (kind && *kind != o->kind())) {
            return core::fail(detail::precondition_at("copy_fragment: root", r));
        }
        kind = o->kind();
        for (Id other : roots) {
            if (other != r && is_inside(score, r, other)) {
                return core::fail(detail::precondition_at("copy_fragment: nested root", r));
            }
        }
        Subtree sub;
        JM_ASSIGN(sub, subtree_of(score, r));
        for (const Object& o2 : sub) {
            if (!members.insert(o2.id).second) {
                return core::fail(detail::precondition_at("copy_fragment: repeated root", r));
            }
        }
        f.roots.push_back(std::move(sub));
    }
    // Library values carried for `keep` references (SPEC-001-R-217).
    std::set<Id> carried;
    for (const Subtree& sub : f.roots) {
        for (const Object& o : sub) {
            for (const OutgoingRef& ref : references_of(o.data)) {
                if (ref_field_info(ref.field).on_copy != CopyPolicy::keep ||
                    members.count(ref.target) != 0 || !carried.insert(ref.target).second ||
                    score.find(ref.target) == nullptr) {
                    continue;
                }
                Subtree lib;
                JM_ASSIGN(lib, subtree_of(score, ref.target));
                f.library.push_back(std::move(lib));
            }
        }
    }
    return f;
}

Result<PasteResult> paste_impl(const Score& destination, const Fragment& fragment,
                               const PasteTarget& target, const RebindMap& rebind) {
    if (fragment.roots.empty()) {
        return core::fail(detail::precondition("paste_fragment: empty fragment"));
    }
    for (const Subtree& sub : fragment.roots) {
        if (sub.empty() || !slot_accepts(target.slot, sub.front().kind())) {
            return core::fail(detail::precondition("paste_fragment: kind does not fit the slot"));
        }
    }
    std::map<Id, const Subtree*> library;
    for (const Subtree& lib : fragment.library) {
        if (!lib.empty()) {
            library.emplace(lib.front().id, &lib);
        }
    }
    std::map<Id, Id> rebound(rebind.begin(), rebind.end());

    // Library objects to keep, and those to copy by value (SPEC-001-R-217).
    std::set<Id> fragment_ids;
    for (const Subtree& sub : fragment.roots) {
        for (const Object& o : sub) {
            fragment_ids.insert(o.id);
        }
    }
    std::set<Id> keep;
    std::vector<const Subtree*> copy_by_value;
    for (const auto& [lib_id, lib] : library) {
        const Object* live = destination.find(lib_id);
        bool same = false;
        if (live != nullptr && live->kind() == lib->front().kind()) {
            auto current = subtree_of(destination, lib_id);
            same = current && *current == *lib;
        }
        if (same) {
            keep.insert(lib_id);
        } else {
            copy_by_value.push_back(lib);
        }
    }

    // Fresh IDs, in a deterministic order: fragment roots in order, then
    // library copies, each in pre-order.
    std::map<Id, Id> fresh;
    std::uint64_t needed = 0;
    for (const Subtree& sub : fragment.roots) {
        needed += sub.size();
    }
    for (const Subtree* lib : copy_by_value) {
        needed += lib->size();
    }
    Allocated alloc{destination, Id()};
    JM_ASSIGN(alloc, allocate_ids(destination, needed));
    std::uint64_t next = alloc.first.value();
    for (const Subtree& sub : fragment.roots) {
        for (const Object& o : sub) {
            fresh.emplace(o.id, Id::from_value(next++));
        }
    }
    for (const Subtree* lib : copy_by_value) {
        for (const Object& o : *lib) {
            fresh.emplace(o.id, Id::from_value(next++));
        }
    }

    auto resolve = [&](RefField field, Id t) -> std::optional<Id> {
        if (auto it = fresh.find(t); it != fresh.end() && fragment_ids.count(t) != 0) {
            return it->second; // inside the fragment
        }
        const RefFieldInfo& info = ref_field_info(field);
        switch (info.on_copy) {
        case CopyPolicy::keep:
            if (keep.count(t) != 0) {
                return t;
            }
            if (auto it = fresh.find(t); it != fresh.end()) {
                return it->second; // the library copy made by value
            }
            return std::nullopt; // [confirm] no carried value: dropped
        case CopyPolicy::rebind: {
            // Only the paste command knows the equivalent object; an ID
            // alone does not tell whether source and destination are the
            // same document (SPEC-001-R-217), so nothing is kept implicitly.
            if (auto it = rebound.find(t); it != rebound.end()) {
                const Object* live = destination.find(it->second);
                if (live != nullptr && ref_target_accepts(field, live->kind())) { // T-M01-06f
                    return it->second;
                }
            }
            return std::nullopt;
        }
        case CopyPolicy::drop:
            return std::nullopt;
        }
        return std::nullopt;
    };

    // Rewrites one subtree with new IDs; objects that cannot be pasted
    // (instrument changes losing their player or instrument) are left out.
    auto rewrite = [&](const Subtree& sub, Id new_parent, Slot new_slot) -> Subtree {
        Subtree out;
        std::set<Id> skipped;
        for (const Object& o : sub) {
            Object c = o;
            c.id = fresh.at(o.id);
            c.parent = (&o == &sub.front()) ? new_parent : fresh.at(o.parent);
            c.slot = (&o == &sub.front()) ? new_slot : o.slot;
            for (Slot slot : slots_of(c.kind())) {
                for (Id& child : *children_of(c.data, slot)) {
                    child = fresh.at(child);
                }
            }
            rewrite_refs(c.data, resolve);
            // T-M01-06c: an anchor on a bar inside the fragment follows the
            // pasted bar; an anchor on a bar outside it is left unchanged
            // (the paste command re-anchors it) [confirm].
            auto remap_anchor = [&](Anchor& anchor) {
                if (auto it = fresh.find(anchor.bar);
                    it != fresh.end() && fragment_ids.count(anchor.bar) != 0) {
                    anchor.bar = it->second;
                }
            };
            if (Anchor* anchor = detail::anchor_of(c.data)) {
                remap_anchor(*anchor);
            }
            // T-M01-06d: a spanner's time anchors and pedal change points
            // follow the same rule; a spanner that lost an anchored note or
            // event, and everything it owns, is not pasted [confirm].
            detail::for_each_extra_anchor(c.data, remap_anchor);
            // T-M01-06e: takes' ranges and swing overrides' positions
            // likewise; objects that lost a reference they need are not
            // pasted [confirm].
            detail::for_each_structure_anchor(c.data, remap_anchor);
            // T-M01-06f: condensing changes' Positions likewise; layout
            // objects that lost a reference they need are not pasted.
            detail::for_each_layout_anchor(c.data, remap_anchor);
            // T-M01-06g: passages', markers', dismissals' and generation
            // records' anchors likewise.
            detail::for_each_jubelle_anchor(c.data, remap_anchor);
            if (skipped.count(c.parent) != 0 || !detail::marking_pastable(c.data) ||
                !detail::structure_pastable(o.data, c.data) || !detail::layout_pastable(c.data) ||
                !detail::jubelle_pastable(o.data, c.data)) {
                skipped.insert(c.id);
                continue;
            }
            if (const auto* ch = std::get_if<InstrumentChangeData>(&c.data)) {
                if (!ch->player.is_valid() || !ch->instrument.is_valid()) {
                    skipped.insert(c.id);
                    continue;
                }
            }
            out.push_back(std::move(c));
        }
        for (Object& c : out) {
            for (Slot slot : slots_of(c.kind())) {
                std::vector<Id>& list = *children_of(c.data, slot);
                list.erase(std::remove_if(list.begin(), list.end(),
                                          [&](Id x) { return skipped.count(x) != 0; }),
                           list.end());
            }
        }
        return out;
    };

    PasteResult result{alloc.score, {}, {}};
    result.primitives.push_back(AllocateIdsPrimitive{needed});
    auto emit = [&](Primitive p) -> Result<void> {
        JM_ASSIGN(result.score, apply_primitive(result.score, p));
        result.primitives.push_back(std::move(p));
        return {};
    };
    for (const Subtree* lib : copy_by_value) {
        // T-M01-06e: swing feels too (library_slot).
        const Slot slot = detail::library_slot(lib->front().kind());
        const std::size_t at = result.score.children(Id(), slot).size();
        JM_TRY(emit(CreatePrimitive{Id(), slot, at, rewrite(*lib, Id(), slot)}));
    }
    std::size_t index = target.index;
    for (const Subtree& sub : fragment.roots) {
        Subtree pasted = rewrite(sub, target.parent, target.slot);
        if (pasted.empty() || pasted.front().id != fresh.at(sub.front().id)) {
            continue; // the root itself could not be pasted
        }
        result.pasted_roots.push_back(pasted.front().id);
        JM_TRY(emit(CreatePrimitive{target.parent, target.slot, index++, std::move(pasted)}));
    }
    return result;
}

} // namespace

Result<std::vector<Primitive>> plan_delete(const Score& score, Id id) noexcept {
    return detail::guarded<Result<std::vector<Primitive>>>(
        "plan_delete", [&]() { return plan_delete_impl(score, id); });
}

Result<Fragment> copy_fragment(const Score& score, std::span<const Id> roots) noexcept {
    return detail::guarded<Result<Fragment>>("copy_fragment",
                                             [&]() { return copy_impl(score, roots); });
}

Result<PasteResult> paste_fragment(const Score& destination, const Fragment& fragment,
                                   const PasteTarget& target, const RebindMap& rebind) noexcept {
    return detail::guarded<Result<PasteResult>>(
        "paste_fragment", [&]() { return paste_impl(destination, fragment, target, rebind); });
}

// Transaction-local IDs use the same reference and anchor traversal as paste.
// Unlike paste, every mapped ID is replaced and no unrelated reference is dropped.
void detail::remap_object(Object& object, const IdRemap& map) {
    auto remap = [&map](Id value) {
        const auto it = map.find(value);
        return it == map.end() ? value : it->second;
    };
    object.id = remap(object.id);
    object.parent = remap(object.parent);
    for (Slot slot : slots_of(object.kind())) {
        for (Id& child : *children_of(object.data, slot)) child = remap(child);
    }
    rewrite_refs(object.data, [&](RefField, Id id) -> std::optional<Id> {
        return remap(id);
    });
    auto anchor = [&](Anchor& a) { a.bar = remap(a.bar); };
    if (auto* a = detail::anchor_of(object.data)) anchor(*a);
    detail::for_each_extra_anchor(object.data, anchor);
    detail::for_each_structure_anchor(object.data, anchor);
    detail::for_each_layout_anchor(object.data, anchor);
    detail::for_each_jubelle_anchor(object.data, anchor);
}

} // namespace jubelle::model
