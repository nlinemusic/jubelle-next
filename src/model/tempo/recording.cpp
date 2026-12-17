// jubelle_model (T-M01-06e): recording a tempo take over a range, replacing
// the parts of existing takes there in one transaction (SPEC-001-R-102;
// section 8.3 "Record tempo take"), as documented in jubelle/model/tempo.h.
#include "jubelle/model/tempo.h"

#include "../organisation/score_internal.h"
#include "jubelle/model/edit.h"
#include "jubelle/model/time.h"

#include <algorithm>

namespace jubelle::model {

using core::FlowInstant;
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
    Result<void> remove(Id id) {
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
        return emit(std::move(prim));
    }
    Result<Id> allocate(std::uint64_t n) {
        const Id first = Id::from_value(w.allocator().next_value());
        JM_TRY(emit(AllocateIdsPrimitive{n}));
        return first;
    }
};

Result<std::vector<Primitive>> record_impl(const Score& score, Id flow, TempoTakeData take,
                                           std::vector<TempoPointData> points) {
    const Object* fo = score.find(flow);
    const auto* fd = fo ? std::get_if<FlowData>(&fo->data) : nullptr;
    if (fd == nullptr) {
        return core::fail(detail::precondition_at("plan_record_take", flow));
    }
    BarMap map;
    JM_ASSIGN(map, BarMap::build(score, flow));
    FlowInstant s;
    FlowInstant e;
    JM_ASSIGN(s, map.instant(take.start));
    JM_ASSIGN(e, map.instant(take.end));
    if (!(s < e)) {
        return core::fail(detail::precondition_at("plan_record_take: empty range", flow));
    }
    std::vector<std::pair<FlowInstant, TempoPointData>> sorted;
    for (TempoPointData& p : points) {
        FlowInstant at;
        JM_ASSIGN(at, map.instant(p.position));
        if (at < s || !(at < e)) {
            return core::fail(detail::precondition_at("plan_record_take: point outside", flow));
        }
        sorted.emplace_back(at, std::move(p));
    }
    std::stable_sort(sorted.begin(), sorted.end(),
                     [](const auto& a, const auto& b) { return a.first < b.first; });

    Plan plan{score, {}};
    Id track;
    if (fd->tempo_tracks.empty()) {
        JM_ASSIGN(track, plan.allocate(1));
        TempoTrackData td;
        td.enabled = true;
        JM_TRY(plan.emit(CreatePrimitive{
            flow, Slot::flow_tempo_tracks, 0, {Object{track, flow, Slot::flow_tempo_tracks, td}}}));
    } else {
        track = fd->tempo_tracks.front();
    }
    auto instant_of = [&](Id point) -> std::optional<FlowInstant> {
        const Object* o = plan.w.find(point);
        const auto* d = o ? std::get_if<TempoPointData>(&o->data) : nullptr;
        if (d == nullptr) {
            return std::nullopt;
        }
        auto r = map.instant(d->position);
        return r ? std::optional<FlowInstant>(*r) : std::nullopt;
    };
    const std::vector<Id> takes(plan.w.children(track, Slot::track_takes).begin(),
                                plan.w.children(track, Slot::track_takes).end());
    for (Id k : takes) {
        const auto* kd = std::get_if<TempoTakeData>(&plan.w.find(k)->data);
        if (kd == nullptr) {
            continue;
        }
        const TempoTakeData old = *kd;
        FlowInstant a;
        FlowInstant b;
        JM_ASSIGN(a, map.instant(old.start));
        JM_ASSIGN(b, map.instant(old.end));
        if (!(a < e) || !(s < b)) {
            continue; // no overlap
        }
        if (!(a < s) && !(e < b)) {
            JM_TRY(plan.remove(k)); // wholly inside the range
            continue;
        }
        if (a < s && e < b) {
            // Split: [a, s) stays; [e, b) becomes a new take with the points
            // from e on moved to it.
            Id tail;
            JM_ASSIGN(tail, plan.allocate(1));
            TempoTakeData td = old;
            td.start = take.end;
            td.points.clear();
            const auto list = plan.w.children(track, Slot::track_takes);
            const auto at = static_cast<std::size_t>(
                std::find(list.begin(), list.end(), k) - list.begin());
            JM_TRY(plan.emit(CreatePrimitive{
                track, Slot::track_takes, at + 1, {Object{tail, track, Slot::track_takes, td}}}));
            for (Id p : old.points) {
                const auto pi = instant_of(p);
                if (!pi) {
                    continue;
                }
                if (!(*pi < s) && *pi < e) {
                    JM_TRY(plan.remove(p));
                } else if (!(*pi < e)) {
                    const std::size_t n = plan.w.children(tail, Slot::take_points).size();
                    MovePrimitive mv{};
                    JM_ASSIGN(mv, make_move(plan.w, p, tail, Slot::take_points, n));
                    JM_TRY(plan.emit(mv));
                }
            }
            JM_TRY(plan.set(k, Property::take_end, take.start));
            continue;
        }
        // One side overlaps: shorten, deleting the points outside.
        for (Id p : old.points) {
            const auto pi = instant_of(p);
            if (pi && !(*pi < s) && *pi < e) {
                JM_TRY(plan.remove(p));
            }
        }
        if (a < s) {
            JM_TRY(plan.set(k, Property::take_end, take.start));
        } else {
            JM_TRY(plan.set(k, Property::take_start, take.end));
        }
    }
    // The new take, in time order among the takes.
    Id first;
    JM_ASSIGN(first, plan.allocate(1 + sorted.size()));
    Subtree sub;
    take.points.clear();
    for (std::size_t i = 0; i < sorted.size(); ++i) {
        take.points.push_back(Id::from_value(first.value() + 1 + i));
    }
    std::size_t index = 0;
    for (Id k : plan.w.children(track, Slot::track_takes)) {
        const auto* kd = std::get_if<TempoTakeData>(&plan.w.find(k)->data);
        auto ka = kd ? map.instant(kd->start) : core::Result<FlowInstant>(FlowInstant{});
        if (kd != nullptr && ka && *ka < s) {
            ++index;
        }
    }
    sub.push_back(Object{first, track, Slot::track_takes, take});
    for (std::size_t i = 0; i < sorted.size(); ++i) {
        sub.push_back(Object{take.points[i], first, Slot::take_points, sorted[i].second});
    }
    JM_TRY(plan.emit(CreatePrimitive{track, Slot::track_takes, index, std::move(sub)}));
    return std::move(plan.out);
}

} // namespace

Result<std::vector<Primitive>> plan_record_take(const Score& score, Id flow, TempoTakeData take,
                                                std::vector<TempoPointData> points) noexcept {
    return detail::guarded<Result<std::vector<Primitive>>>("plan_record_take", [&]() {
        return record_impl(score, flow, std::move(take), std::move(points));
    });
}

} // namespace jubelle::model
