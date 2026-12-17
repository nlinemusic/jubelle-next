// jubelle_model (T-M01-06g): the nullify policies of the Jubelle-specific
// references (SPEC-001-R-161; SPEC-141-R-08), linked-passage group repair
// (SPEC-141-R-15) and the rules for these records when bars are deleted
// (SPEC-001-R-162).
#include "jubelle_internal.h"

#include "../events/fields_internal.h"
#include "../organisation/score_internal.h"
#include "jubelle/model/edit.h"

#include <algorithm>
#include <tuple>

namespace jubelle::model::detail {

using core::Result;

namespace {

// A working document with the primitives applied so far.
struct Work {
    Score w;
    std::vector<Primitive> out;
    Result<void> emit(Primitive p) {
        JM_ASSIGN(w, apply_primitive(w, p));
        out.push_back(std::move(p));
        return {};
    }
    Result<void> set(Id id, Property p, PropertyValue v) {
        SetPrimitive s{};
        JM_ASSIGN(s, make_set(w, id, p, std::move(v)));
        if (s.old_value == s.new_value) {
            return {};
        }
        return emit(std::move(s));
    }
    Result<void> remove(Id id) {
        if (w.find(id) == nullptr) {
            return {};
        }
        std::vector<Primitive> del;
        JM_ASSIGN(del, plan_delete(w, id));
        for (Primitive& p : del) {
            JM_TRY(emit(std::move(p)));
        }
        return {};
    }
};

// The value of property p in data, if the data holds it.
std::optional<PropertyValue> read(const ObjectData& data, Property p) {
    std::optional<PropertyValue> out;
    std::visit(
        [&](const auto& d) {
            with_extended_field(d, p, [&](const auto& field) {
                out.emplace(std::in_place_type<std::remove_cvref_t<decltype(field)>>, field);
            });
        },
        data);
    return out;
}

// The score order of a staff: (player index, instrument index, staff index).
std::tuple<std::size_t, std::size_t, std::size_t> score_order(const Score& s, Id staff) {
    constexpr std::size_t far = static_cast<std::size_t>(-1);
    const Object* st = s.find(staff);
    if (st == nullptr) {
        return {far, far, far};
    }
    const Object* inst = s.find(st->parent);
    if (inst == nullptr) {
        return {far, far, far};
    }
    auto index_in = [](std::span<const Id> list, Id id) {
        auto it = std::find(list.begin(), list.end(), id);
        return it == list.end() ? far : static_cast<std::size_t>(it - list.begin());
    };
    return {index_in(s.children(Id(), Slot::score_players), inst->parent),
            index_in(s.children(inst->parent, Slot::player_instruments), inst->id),
            index_in(s.children(inst->id, Slot::instrument_staves), staff)};
}

Id passage_of_follower(const Score& s, Id follower) {
    auto list = s.children(follower, Slot::link_follower_passage);
    return list.empty() ? Id() : list.front();
}

} // namespace

Result<JubelleNullifyPlan> jubelle_nullify(const Score& s, Id referrer, const std::set<Id>& gone) {
    JubelleNullifyPlan plan;
    const Object* o = s.find(referrer);
    if (o == nullptr || !has_jubelle_refs(o->data)) {
        return plan;
    }
    bool touched = false;
    for_each_jubelle_ref(o->data, [&](RefField field, Id t) {
        if (gone.count(t) != 0) {
            touched = true;
            if (ref_field_info(field).on_delete == DeletePolicy::cascade) {
                plan.delete_referrer = true;
            }
        }
    });
    if (!touched || plan.delete_referrer) {
        return plan;
    }
    ObjectData updated = o->data;
    rewrite_jubelle_refs(updated, [&](RefField field, Id t) -> std::optional<Id> {
        if (ref_field_info(field).on_delete == DeletePolicy::nullify && gone.count(t) != 0) {
            return std::nullopt;
        }
        return t;
    });
    if (const auto* a = std::get_if<AttachmentData>(&updated)) {
        const auto& was = std::get<AttachmentData>(o->data);
        if (!(was.layout_scope == a->layout_scope)) {
            plan.sets.push_back(SetPrimitive{referrer, Property::attachment_layout_scope,
                                             was.layout_scope, a->layout_scope});
        }
        return plan;
    }
    if (const auto* sp = std::get_if<SpannerData>(&updated)) {
        const auto& was = std::get<SpannerData>(o->data);
        if (!(was.layout_scope == sp->layout_scope)) {
            plan.sets.push_back(SetPrimitive{referrer, Property::spanner_layout_scope,
                                             was.layout_scope, sp->layout_scope});
        }
        return plan;
    }
    // Every T-M01-06g property of the kind whose value changed.
    for (std::size_t i = layout_property_count; i < jubelle_property_count; ++i) {
        const auto p = static_cast<Property>(i);
        if (property_info(p).owner != o->kind()) {
            continue;
        }
        auto before = read(o->data, p);
        auto after = read(updated, p);
        if (before && after && !(*before == *after)) {
            plan.sets.push_back(SetPrimitive{referrer, p, std::move(*before), std::move(*after)});
        }
    }
    return plan;
}

// --- Group repair ----------------------------------------------------------------------------

bool is_link_passage(const Score& s, Id id) noexcept {
    const Object* o = s.find(id);
    return o != nullptr && o->kind() == ObjectKind::link_passage;
}

Id link_group_of(const Score& s, Id id) noexcept {
    const Object* o = s.find(id);
    while (o != nullptr && o->kind() != ObjectKind::link_group) {
        if (!o->parent.is_valid()) {
            return Id();
        }
        o = s.find(o->parent);
    }
    return o == nullptr ? Id() : o->id;
}

Result<std::vector<Primitive>> plan_passage_removal(const Score& s, Id passage) {
    Work work{s, {}};
    const Object* p = s.find(passage);
    if (p == nullptr || p->kind() != ObjectKind::link_passage) {
        return core::fail(precondition_at("plan_passage_removal", passage));
    }
    const Id group = link_group_of(s, passage);
    if (p->slot == Slot::link_follower_passage) {
        // A follower's passage: the follower record goes (SPEC-141-R-07),
        // and the group with it if no follower is left (R-15 item 2).
        JM_TRY(work.remove(p->parent));
        if (group.is_valid() && work.w.find(group) != nullptr &&
            work.w.children(group, Slot::link_group_followers).empty()) {
            JM_TRY(work.remove(group));
        }
        return std::move(work.out);
    }
    const std::vector<Id> followers(s.children(group, Slot::link_group_followers).begin(),
                                    s.children(group, Slot::link_group_followers).end());
    if (followers.size() <= 1) {
        // Promoting the only follower would leave none: the group goes.
        JM_TRY(work.remove(group));
        return std::move(work.out);
    }
    // R-15 item 1: the first remaining follower in score order leads.
    Id promoted;
    auto best = std::make_tuple(static_cast<std::size_t>(-1), static_cast<std::size_t>(-1),
                                static_cast<std::size_t>(-1));
    for (Id f : followers) {
        const Object* fp = s.find(passage_of_follower(s, f));
        if (fp == nullptr) {
            continue;
        }
        auto order = score_order(s, std::get<LinkPassageData>(fp->data).staff);
        if (!promoted.is_valid() || order < best) {
            promoted = f;
            best = order;
        }
    }
    if (!promoted.is_valid()) {
        JM_TRY(work.remove(group));
        return std::move(work.out);
    }
    DeletePrimitive del;
    JM_ASSIGN(del, make_delete(work.w, passage));
    JM_TRY(work.emit(std::move(del)));
    MovePrimitive move;
    JM_ASSIGN(move, make_move(work.w, passage_of_follower(work.w, promoted), group,
                              Slot::link_group_leader, 0));
    JM_TRY(work.emit(std::move(move)));
    // The promoted follower's record (its marks) goes.
    DeletePrimitive gone;
    JM_ASSIGN(gone, make_delete(work.w, promoted));
    JM_TRY(work.emit(std::move(gone)));
    // [confirm] The other followers' correspondence was defined against the
    // old leader; it is cleared here, and the editing layer rebuilds it by
    // the link-time rule (SPEC-021-R-176). Pitch relations are kept (R-15
    // item 3).
    for (Id f : followers) {
        if (f != promoted) {
            JM_TRY(work.set(f, Property::link_follower_correspondence,
                            std::vector<CorrespondenceEntry>{}));
        }
    }
    return std::move(work.out);
}

Result<std::vector<Primitive>> plan_empty_link_groups(const Score& s, const std::set<Id>& groups) {
    Work work{s, {}};
    for (Id g : groups) {
        const Object* o = work.w.find(g);
        if (o != nullptr && o->kind() == ObjectKind::link_group &&
            work.w.children(g, Slot::link_group_followers).empty()) {
            JM_TRY(work.remove(g));
        }
    }
    return std::move(work.out);
}

// --- Bar deletion ----------------------------------------------------------------------------

Result<std::vector<Primitive>>
plan_jubelle_in_deleted_bars(const Score& s, Id flow, const BarMap& map,
                             const std::set<std::size_t>& deleted) {
    Work work{s, {}};
    auto is_deleted = [&](Id bar) {
        auto i = map.index_of(bar);
        return i && deleted.count(*i) != 0;
    };
    // The first surviving bar index after the run containing i, or nullopt.
    auto after_run = [&](std::size_t i) -> std::optional<std::size_t> {
        std::size_t j = i;
        while (j < map.size() && deleted.count(j) != 0) {
            ++j;
        }
        return j < map.size() ? std::optional<std::size_t>(j) : std::nullopt;
    };
    // The last surviving bar index before the run containing i, or nullopt.
    auto before_run = [&](std::size_t i) -> std::optional<std::size_t> {
        std::size_t j = i;
        while (deleted.count(j) != 0) {
            if (j == 0) {
                return std::nullopt;
            }
            --j;
        }
        return j;
    };
    // Clips [start, end) to the surviving bars (start to the start of the
    // first surviving bar after its run, end to the end of the last
    // surviving bar before its run); nullopt when nothing is left.
    auto clip = [&](Anchor start, Anchor end) -> std::optional<std::pair<Anchor, Anchor>> {
        auto si = map.index_of(start.bar);
        auto ei = map.index_of(end.bar);
        if (!si || !ei) {
            return std::make_pair(start, end); // not this flow's bars
        }
        std::size_t a = *si;
        std::size_t b = *ei;
        if (deleted.count(a) != 0) {
            auto n = after_run(a);
            if (!n) {
                return std::nullopt;
            }
            a = *n;
            start = Anchor{map.bar_at(a), Rational(), 0};
        }
        if (deleted.count(b) != 0) {
            auto n = before_run(b);
            if (!n) {
                return std::nullopt;
            }
            b = *n;
            end = Anchor{map.bar_at(b), map.duration_of(b), 0};
        }
        if (a > b || (a == b && !(start.offset < end.offset))) {
            return std::nullopt;
        }
        return std::make_pair(start, end);
    };
    const Object* f = s.find(flow);
    if (f == nullptr) {
        return std::move(work.out);
    }
    const FlowData fd = std::get<FlowData>(f->data);

    // Linked passages (SPEC-141-R-08 `clip`).
    for (Id g : fd.link_groups) {
        std::vector<Id> passages;
        for (Id p : s.children(g, Slot::link_group_leader)) {
            passages.push_back(p);
        }
        for (Id fl : s.children(g, Slot::link_group_followers)) {
            for (Id p : s.children(fl, Slot::link_follower_passage)) {
                passages.push_back(p);
            }
        }
        for (Id p : passages) {
            const Object* po = work.w.find(p);
            if (po == nullptr) {
                continue;
            }
            const LinkPassageData pd = std::get<LinkPassageData>(po->data);
            if (!is_deleted(pd.start.bar) && !is_deleted(pd.end.bar)) {
                continue;
            }
            auto clipped = clip(pd.start, pd.end);
            if (!clipped) {
                std::vector<Primitive> steps;
                JM_ASSIGN(steps, plan_passage_removal(work.w, p));
                for (Primitive& step : steps) {
                    JM_TRY(work.emit(std::move(step)));
                }
                continue;
            }
            JM_TRY(work.set(p, Property::link_passage_start, clipped->first));
            JM_TRY(work.set(p, Property::link_passage_end, clipped->second));
        }
    }

    // Timeline markers (R-162 item 3) [confirm] (Q-10).
    for (Id m : fd.timeline_markers) {
        const Object* mo = work.w.find(m);
        if (mo == nullptr) {
            continue;
        }
        const Anchor at = std::get<TimelineMarkerData>(mo->data).position;
        auto i = map.index_of(at.bar);
        if (!i || deleted.count(*i) == 0) {
            continue;
        }
        Anchor target;
        if (auto n = after_run(*i)) {
            target = Anchor{map.bar_at(*n), Rational(), 0};
        } else if (auto b = before_run(*i)) {
            target = Anchor{map.bar_at(*b), map.duration_of(*b), 0};
        } else {
            JM_TRY(work.remove(m));
            continue;
        }
        bool taken = false;
        for (Id other : work.w.children(flow, Slot::flow_timeline_markers)) {
            const Object* oo = work.w.find(other);
            if (other != m && oo != nullptr &&
                std::get<TimelineMarkerData>(oo->data).position == target) {
                taken = true;
            }
        }
        if (taken) {
            JM_TRY(work.remove(m));
        } else {
            JM_TRY(work.set(m, Property::timeline_marker_position, target));
        }
    }

    // Generation records: ranges clipped [confirm].
    for (Id r : fd.generation_records) {
        const Object* ro = work.w.find(r);
        if (ro == nullptr) {
            continue;
        }
        GenerationRecordData g = std::get<GenerationRecordData>(ro->data);
        auto melody = clip(g.melody.start, g.melody.end);
        if (!melody) {
            JM_TRY(work.remove(r));
            continue;
        }
        GenerationRange m2 = g.melody;
        m2.start = melody->first;
        m2.end = melody->second;
        std::vector<GenerationRange> targets;
        for (const GenerationRange& t : g.targets) {
            if (auto c = clip(t.start, t.end)) {
                GenerationRange t2 = t;
                t2.start = c->first;
                t2.end = c->second;
                targets.push_back(t2);
            }
        }
        JM_TRY(work.set(r, Property::generation_melody, m2));
        JM_TRY(work.set(r, Property::generation_targets, targets));
    }

    // Dismissals anchored in deleted bars [confirm].
    std::vector<Id> dismissals(s.children(Id(), Slot::score_dismissals).begin(),
                               s.children(Id(), Slot::score_dismissals).end());
    for (Id d : dismissals) {
        const Object* o = work.w.find(d);
        if (o == nullptr) {
            continue;
        }
        const auto& data = std::get<DismissalData>(o->data);
        if (data.position && is_deleted(data.position->bar)) {
            JM_TRY(work.remove(d));
        }
    }
    return std::move(work.out);
}

} // namespace jubelle::model::detail
