// jubelle_model (T-M01-06e): the on-delete policies of the references of
// sections 5.10 to 5.12 (SPEC-001-R-161), the flow-start and state-carrying
// objects of bar edits (R-210, R-211), and the rest of bar deletion
// (R-162 items 2 and 4, R-094).
#include "structure_internal.h"

#include "../organisation/score_internal.h"
#include "../time/extension_internal.h"
#include "jubelle/model/edit.h"

#include <algorithm>

namespace jubelle::model::detail {

using core::Result;

// --- Nullify --------------------------------------------------------------------------------

Result<NullifyPlan> structure_nullify(const Score& s, Id referrer, const std::set<Id>& gone) {
    NullifyPlan plan;
    const Object* o = s.find(referrer);
    if (o == nullptr) {
        return plan;
    }
    if (const auto* t = std::get_if<TempoMarkData>(&o->data)) {
        if (t->relative && gone.count(t->relative->mark) != 0) {
            // SPEC-001-R-211: the mark becomes absolute at the tempo of the
            // mark it named [confirm] (that mark's stored BPM and unit).
            const Object* ref = s.find(t->relative->mark);
            const auto* rd = ref ? std::get_if<TempoMarkData>(&ref->data) : nullptr;
            plan.sets.push_back(SetPrimitive{referrer, Property::tempo_relative, t->relative,
                                             std::optional<RelativeTempo>()});
            if (rd != nullptr && rd->bpm != t->bpm) {
                plan.sets.push_back(SetPrimitive{referrer, Property::tempo_bpm, t->bpm, rd->bpm});
            }
            if (rd != nullptr && !(rd->beat_unit == t->beat_unit)) {
                plan.sets.push_back(SetPrimitive{referrer, Property::tempo_beat_unit, t->beat_unit,
                                                 rd->beat_unit});
            }
        }
    } else if (const auto* c = std::get_if<SwingChangeData>(&o->data)) {
        std::vector<Id> kept;
        for (Id p : c->players) {
            if (gone.count(p) == 0) {
                kept.push_back(p);
            }
        }
        if (kept.size() != c->players.size()) {
            if (kept.empty()) {
                plan.delete_referrer = true; // an empty set would mean "all players"
            } else {
                plan.sets.push_back(
                    SetPrimitive{referrer, Property::swing_change_players, c->players, kept});
            }
        }
    } else if (const auto* k = std::get_if<KeyChangeData>(&o->data)) {
        std::vector<WrittenKeyOverride> kept;
        for (const WrittenKeyOverride& w : k->written) {
            if (gone.count(w.instrument) == 0) {
                kept.push_back(w);
            }
        }
        if (kept.size() != k->written.size()) {
            plan.sets.push_back(SetPrimitive{referrer, Property::key_written, k->written, kept});
        }
    }
    return plan;
}

// --- Bar edits ------------------------------------------------------------------------------

std::optional<Property> structure_position_property(ObjectKind kind) noexcept {
    switch (kind) {
    case ObjectKind::marker:
        return Property::marker_position;
    case ObjectKind::jump:
        return Property::jump_position;
    case ObjectKind::tempo_mark:
        return Property::tempo_position;
    case ObjectKind::tempo_point:
        return Property::point_position;
    case ObjectKind::swing_change:
        return Property::swing_change_position;
    case ObjectKind::swing_marking:
        return Property::swing_marking_position;
    case ObjectKind::key_change:
        return Property::key_position;
    case ObjectKind::local_key_change:
        return Property::local_key_position;
    default:
        return std::nullopt;
    }
}

std::vector<Id> structure_flow_start_objects(const Score& s, Id flow, Id first_bar) {
    std::vector<Id> out;
    const Object* fo = s.find(flow);
    const auto* fd = fo ? std::get_if<FlowData>(&fo->data) : nullptr;
    if (fd == nullptr) {
        return out;
    }
    for (const auto* list : {&fd->key_changes, &fd->tempo_marks}) {
        for (Id id : *list) {
            const Object* o = s.find(id);
            const Anchor* a = o ? anchor_of(o->data) : nullptr;
            if (a != nullptr && a->bar == first_bar && a->offset.is_zero()) {
                out.push_back(id);
            }
        }
    }
    return out;
}

std::vector<std::vector<Id>> structure_state_scopes(const Score& s, Id flow) {
    std::vector<std::vector<Id>> out;
    const Object* fo = s.find(flow);
    const auto* fd = fo ? std::get_if<FlowData>(&fo->data) : nullptr;
    if (fd == nullptr) {
        return out;
    }
    out.push_back(fd->key_changes);
    out.push_back(fd->tempo_marks);
    out.push_back(fd->swing_changes);
    for (Id tl : fd->staff_timelines) {
        const Object* t = s.find(tl);
        if (const auto* td = t ? std::get_if<StaffTimelineData>(&t->data) : nullptr) {
            out.push_back(td->local_keys);
        }
    }
    return out;
}

namespace {

struct Plan {
    Score w;
    std::vector<Primitive> out;
    Result<void> emit(Primitive p) {
        JM_ASSIGN(w, apply_primitive(w, p));
        out.push_back(std::move(p));
        return {};
    }
    Result<void> remove(Id id) {
        if (w.find(id) == nullptr) {
            return {};
        }
        std::vector<Primitive> plan;
        JM_ASSIGN(plan, plan_delete(w, id));
        for (Primitive& p : plan) {
            JM_TRY(emit(std::move(p)));
        }
        return {};
    }
    Result<void> set(Id id, Property p, PropertyValue v) {
        SetPrimitive prim{};
        JM_ASSIGN(prim, make_set(w, id, p, std::move(v)));
        if (!(prim.old_value == prim.new_value)) {
            JM_TRY(emit(std::move(prim)));
        }
        return {};
    }
    template <class T>
    const T* data_of(Id id) const {
        const Object* o = w.find(id);
        return o ? std::get_if<T>(&o->data) : nullptr;
    }
};

} // namespace

Result<std::vector<Primitive>> plan_structure_in_deleted_bars(const Score& s, Id flow,
                                                              const BarMap& map,
                                                              const std::set<std::size_t>& deleted) {
    const Object* fo = s.find(flow);
    const auto* fdp = fo ? std::get_if<FlowData>(&fo->data) : nullptr;
    if (fdp == nullptr) {
        return core::fail(precondition_at("plan_structure_in_deleted_bars", flow));
    }
    const FlowData fd = *fdp; // the lists before any change
    auto deleted_bar = [&](const Anchor& a) {
        const auto i = map.index_of(a.bar);
        return i && deleted.count(*i) != 0;
    };
    // The first surviving bar after the run holding bar index i.
    auto after_run = [&](std::size_t i) -> std::optional<Id> {
        while (i < map.size() && deleted.count(i) != 0) {
            ++i;
        }
        return i < map.size() ? std::optional<Id>(map.bar_at(i)) : std::nullopt;
    };
    Plan plan{s, {}};

    // Item 4: jumps in the deleted bars or naming markers in them, then the
    // markers in them.
    std::set<Id> markers_gone;
    for (Id m : fd.markers) {
        if (const auto* md = plan.data_of<MarkerData>(m); md && deleted_bar(md->position)) {
            markers_gone.insert(m);
        }
    }
    for (Id j : fd.jumps) {
        const auto* jd = plan.data_of<JumpData>(j);
        if (jd == nullptr) {
            continue;
        }
        if (deleted_bar(jd->position) || markers_gone.count(jd->target) != 0 ||
            markers_gone.count(jd->play_until) != 0 || markers_gone.count(jd->continue_at) != 0) {
            JM_TRY(plan.remove(j));
        }
    }
    for (Id m : markers_gone) {
        JM_TRY(plan.remove(m));
    }

    // Swing markings follow a surviving source change, else go.
    for (Id m : fd.swing_markings) {
        const auto* md = plan.data_of<SwingMarkingData>(m);
        if (md == nullptr || !deleted_bar(md->position)) {
            continue;
        }
        const auto* cd = plan.data_of<SwingChangeData>(md->change);
        if (cd != nullptr && !deleted_bar(cd->position)) {
            JM_TRY(plan.set(m, Property::swing_marking_position, cd->position));
        } else {
            JM_TRY(plan.remove(m));
        }
    }

    // Per-instrument overrides from a position in the deleted bars.
    for (Id o : fd.swing_overrides) {
        const auto* od = plan.data_of<SwingOverrideData>(o);
        if (od == nullptr || !od->from || !deleted_bar(*od->from)) {
            continue;
        }
        const auto next = after_run(*map.index_of(od->from->bar));
        if (next) {
            JM_TRY(plan.set(o, Property::swing_override_from,
                            std::optional<Anchor>(Anchor{*next, Rational(), 0})));
        } else {
            JM_TRY(plan.remove(o));
        }
    }

    // Item 2: recorded-tempo takes.
    for (Id track : fd.tempo_tracks) {
        const auto* td = plan.data_of<TempoTrackData>(track);
        if (td == nullptr) {
            continue;
        }
        const std::vector<Id> takes = td->takes;
        for (Id take : takes) {
            const auto* kd = plan.data_of<TempoTakeData>(take);
            if (kd == nullptr) {
                continue;
            }
            const auto si = map.index_of(kd->start.bar);
            const auto ei = map.index_of(kd->end.bar);
            if (!si || !ei) {
                continue; // already invalid; the validator reports it
            }
            Anchor start = kd->start;
            Anchor end = kd->end;
            bool gone = false;
            if (deleted.count(*si) != 0) {
                const auto next = after_run(*si);
                if (next) {
                    start = Anchor{*next, Rational(), 0};
                } else {
                    gone = true;
                }
            }
            if (!gone && deleted.count(*ei) != 0) {
                std::size_t k = *ei;
                bool found = false;
                while (k > 0) {
                    --k;
                    if (deleted.count(k) == 0) {
                        found = true;
                        break;
                    }
                }
                if (found) {
                    end = Anchor{map.bar_at(k), map.duration_of(k), 0};
                } else {
                    gone = true;
                }
            }
            if (!gone) {
                const auto a = map.instant(start);
                const auto b = map.instant(end);
                gone = !a || !b || !(*a < *b);
            }
            if (gone) {
                JM_TRY(plan.remove(take));
                continue;
            }
            const std::vector<Id> points = kd->points;
            for (Id p : points) {
                if (const auto* pd = plan.data_of<TempoPointData>(p);
                    pd && deleted_bar(pd->position)) {
                    JM_TRY(plan.remove(p));
                }
            }
            JM_TRY(plan.set(take, Property::take_start, start));
            JM_TRY(plan.set(take, Property::take_end, end));
        }
    }

    // Bar repeats (SPEC-001-R-094): clipped to the largest remaining
    // multiple of n, or deleted.
    for (Id sp : fd.spanners) {
        const auto* d = plan.data_of<SpannerData>(sp);
        const auto* br = d ? std::get_if<BarRepeat>(&d->content) : nullptr;
        if (br == nullptr || d->ends.kind != AnchorKind::time) {
            continue;
        }
        const auto a = map.index_of(d->ends.start.position.bar);
        const auto b = map.index_of(d->ends.end.position.bar);
        if (!a || !b) {
            continue;
        }
        std::size_t last = *b;
        if (d->ends.end.position.offset.is_zero()) {
            if (*b == 0) {
                continue;
            }
            last = *b - 1;
        }
        std::vector<std::size_t> surviving;
        bool touched = false;
        for (std::size_t k = *a; k <= last; ++k) {
            if (deleted.count(k) != 0) {
                touched = true;
            } else {
                surviving.push_back(k);
            }
        }
        std::size_t before = 0; // surviving bars before the first covered one
        bool before_touched = false;
        for (std::size_t k = 0; k < *a; ++k) {
            if (deleted.count(k) == 0) {
                ++before;
            } else {
                before_touched = true;
            }
        }
        const auto n = static_cast<std::size_t>(br->group_size);
        if (!touched) {
            if (before_touched && before < n) {
                JM_TRY(plan.remove(sp)); // [confirm] see below
            }
            continue;
        }
        const std::size_t keep = n == 0 ? 0 : (surviving.size() / n) * n;
        if (keep == 0 || before < n) {
            // [confirm] SPEC-001-R-094 names only "none remains"; a bar
            // repeat left with fewer than n bars before it (SPEC-001-INV-051)
            // is deleted too.
            JM_TRY(plan.remove(sp));
            continue;
        }
        SpannerEnds ends = d->ends;
        ends.start.position = Anchor{map.bar_at(surviving.front()), Rational(), 0};
        const std::size_t end_bar = surviving[keep - 1];
        ends.end.position = Anchor{map.bar_at(end_bar), map.duration_of(end_bar), 0};
        JM_TRY(plan.set(sp, Property::spanner_ends, ends));
    }
    return std::move(plan.out);
}

} // namespace jubelle::model::detail
