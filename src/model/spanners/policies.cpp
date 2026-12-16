// jubelle_model (T-M01-06d): the on-delete and copy policies of attachments
// and spanners (SPEC-001-R-161, R-164) and their part of bar deletion
// (SPEC-001-R-162 items 1 and 2, R-211 for capo changes).
#include "markings_internal.h"

#include "../organisation/score_internal.h"
#include "jubelle/model/edit.h"
#include "jubelle/model/spanners.h"

#include <algorithm>
#include <tuple>

namespace jubelle::model::detail {

using core::FlowInstant;
using core::Result;

// --- Copy ---------------------------------------------------------------------------------

bool marking_pastable(const ObjectData& data) noexcept {
    const auto* d = std::get_if<SpannerData>(&data);
    if (d == nullptr) {
        return true;
    }
    if (d->ends.kind != AnchorKind::time &&
        (!d->ends.start.element.is_valid() || !d->ends.end.element.is_valid())) {
        return false;
    }
    const bool staff_scoped = d->scope == SpannerScope::staff || d->scope == SpannerScope::voice;
    if (d->ends.kind == AnchorKind::time && staff_scoped && !d->staff.is_valid()) {
        return false;
    }
    if (const auto* cue = std::get_if<Cue>(&d->content)) {
        return cue->player.is_valid() && cue->instrument.is_valid() && cue->staff.is_valid();
    }
    return true;
}

// --- Nullify ------------------------------------------------------------------------------

namespace {

// Clears the references of an attachment's content to objects in `gone`;
// returns whether anything changed.
bool clear_refs(AttachmentData& d, const std::set<Id>& gone) {
    bool changed = false;
    rewrite_marking_refs(d, [&](RefField, Id& ref) {
        if (ref.is_valid() && gone.count(ref) != 0) {
            ref = Id();
            changed = true;
        }
    });
    return changed;
}

} // namespace

Result<std::vector<SetPrimitive>> marking_nullify(const Score& s, Id referrer,
                                                  const std::set<Id>& gone) {
    std::vector<SetPrimitive> out;
    const Object* o = s.find(referrer);
    const auto* d = o ? std::get_if<AttachmentData>(&o->data) : nullptr;
    if (d == nullptr) {
        return out;
    }
    AttachmentData updated = *d;
    if (clear_refs(updated, gone)) {
        out.push_back(SetPrimitive{referrer, Property::attachment_content, d->content,
                                   updated.content});
    }
    return out;
}

void clear_marking_refs(std::vector<Subtree>& items, const std::set<Id>& gone) {
    for (Subtree& sub : items) {
        for (Object& o : sub) {
            if (auto* d = std::get_if<AttachmentData>(&o.data)) {
                clear_refs(*d, gone);
            }
        }
    }
}

// --- Retarget-nearest ---------------------------------------------------------------------

namespace {

struct Retargeter {
    const Score& before;
    const Score& after;
    const ContentIndex& ib;
    const ContentIndex& ia;
    const SpannerData& sp;
    const std::set<Id>& gone;
    SpannerRules rules;

    Id event_of(const ContentIndex& idx, Id element) const {
        return sp.ends.kind == AnchorKind::note ? idx.event_of_note(element) : element;
    }

    // A surviving note of the candidate event for a note anchor: the one
    // with the deleted note's semitone pitch if any, else the first
    // (pitched, for hammer-ons and pull-offs) [confirm].
    Id note_of(Id event, Id deleted_note) const {
        std::optional<Rational> want;
        if (const Object* dn = before.find(deleted_note)) {
            if (const auto* nd = std::get_if<NoteData>(&dn->data);
                nd != nullptr && nd->kind == PitchKind::pitched) {
                if (auto st = nd->pitch.semitone()) {
                    want = *st;
                }
            }
        }
        Id first;
        for (Id n : after.children(event, Slot::event_notes)) {
            if (gone.count(n) != 0) {
                continue;
            }
            const auto* nd = std::get_if<NoteData>(&after.find(n)->data);
            if (rules.pitched && nd->kind != PitchKind::pitched) {
                continue;
            }
            if (!first.is_valid()) {
                first = n;
            }
            if (want && nd->kind == PitchKind::pitched) {
                auto st = nd->pitch.semitone();
                if (st && *st == *want) {
                    return n;
                }
            }
        }
        return first;
    }

    // The new element for the deleted end `which` (true: start), or none.
    Id candidate(bool which, FlowInstant span_start, FlowInstant span_end,
                 FlowInstant other_end) const {
        const SpannerEnd& end = which ? sp.ends.start : sp.ends.end;
        const SpannerEnd& other = which ? sp.ends.end : sp.ends.start;
        const EventPlace* p = ib.find(event_of(ib, end.element));
        if (p == nullptr) {
            return Id();
        }
        const Id other_event = event_of(ib, other.element);
        const FlowInstant at{p->flow_start, p->grace_slot};
        std::optional<std::tuple<Rational, FlowInstant, Id>> best;
        Id best_element;
        for (const EventPlace& c : ia.places()) {
            if (c.flow != p->flow || c.staff != p->staff || c.voice_number != p->voice_number ||
                gone.count(c.event) != 0 || c.event == other_event) {
                continue;
            }
            const FlowInstant ci{c.flow_start, c.grace_slot};
            if (ci < span_start || span_end < ci) {
                continue; // outside the original span
            }
            const bool ordered = which ? (rules.strict ? ci < other_end : !(other_end < ci))
                                       : (rules.strict ? other_end < ci : !(ci < other_end));
            if (!ordered) {
                continue;
            }
            Id element = c.event;
            if (sp.ends.kind == AnchorKind::note) {
                const auto* ed = std::get_if<EventData>(&after.find(c.event)->data);
                if (ed == nullptr || ed->variant != EventVariant::chord) {
                    continue;
                }
                element = note_of(c.event, end.element);
                if (!element.is_valid()) {
                    continue;
                }
            }
            auto distance = c.flow_start.subtract(at.flow_time);
            if (!distance) {
                continue;
            }
            const Rational d = distance->sign() < 0 ? distance->negated() : *distance;
            auto key = std::make_tuple(d, ci, c.event);
            if (!best || key < *best) {
                best = key;
                best_element = element;
            }
        }
        return best_element;
    }
};

} // namespace

Result<std::optional<SetPrimitive>> spanner_retarget(const Score& before, const Score& after,
                                                     Id spanner, const std::set<Id>& gone) {
    const Object* o = after.find(spanner);
    const auto* sp = o ? std::get_if<SpannerData>(&o->data) : nullptr;
    if (sp == nullptr || sp->ends.kind == AnchorKind::time) {
        return std::optional<SetPrimitive>();
    }
    const bool start_gone = gone.count(sp->ends.start.element) != 0;
    const bool end_gone = gone.count(sp->ends.end.element) != 0;
    if (!start_gone && !end_gone) {
        return std::optional<SetPrimitive>();
    }
    if (start_gone && end_gone) {
        return std::optional<SetPrimitive>(); // both ends deleted: cascade
    }
    ContentIndex ib;
    JM_ASSIGN(ib, ContentIndex::build(before));
    ContentIndex ia_storage;
    const ContentIndex* ia = &ib;
    if (&before != &after) {
        JM_ASSIGN(ia_storage, ContentIndex::build(after));
        ia = &ia_storage;
    }
    Retargeter r{before, after, ib, *ia, *sp, gone, spanner_rules(kind_of(sp->content))};
    const EventPlace* a = ib.find(r.event_of(ib, sp->ends.start.element));
    const EventPlace* b = ib.find(r.event_of(ib, sp->ends.end.element));
    if (a == nullptr || b == nullptr) {
        return std::optional<SetPrimitive>();
    }
    const FlowInstant span_start{a->flow_start, a->grace_slot};
    const FlowInstant span_end{b->flow_start, b->grace_slot};
    SpannerEnds ends = sp->ends;
    if (start_gone) {
        ends.start.element = r.candidate(true, span_start, span_end, span_end);
        if (!ends.start.element.is_valid()) {
            return std::optional<SetPrimitive>();
        }
    } else {
        ends.end.element = r.candidate(false, span_start, span_end, span_start);
        if (!ends.end.element.is_valid()) {
            return std::optional<SetPrimitive>();
        }
    }
    return std::optional<SetPrimitive>(
        SetPrimitive{spanner, Property::spanner_ends, sp->ends, ends});
}

// --- Bar deletion -------------------------------------------------------------------------

std::vector<Id> capo_changes(const Score& s, std::span<const Id> attachments) {
    std::vector<Id> out;
    for (Id a : attachments) {
        const Object* o = s.find(a);
        const auto* d = o ? std::get_if<AttachmentData>(&o->data) : nullptr;
        if (d != nullptr && std::holds_alternative<CapoChange>(d->content)) {
            out.push_back(a);
        }
    }
    return out;
}

namespace {

struct BarPlan {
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
};

} // namespace

Result<std::vector<Primitive>> plan_markings_in_deleted_bars(const Score& s, Id flow,
                                                             const BarMap& map,
                                                             const std::set<std::size_t>& deleted) {
    const Object* fo = s.find(flow);
    const auto* fd = fo ? std::get_if<FlowData>(&fo->data) : nullptr;
    if (fd == nullptr) {
        return core::fail(precondition_at("plan_markings_in_deleted_bars", flow));
    }
    auto deleted_bar = [&](const Anchor& a) {
        const auto i = map.index_of(a.bar);
        return i && deleted.count(*i) != 0;
    };
    BarPlan plan{s, {}};
    // Item 1: staff- and system-position attachments (capo changes were
    // moved or deleted by R-211 before this).
    std::vector<Id> attachments(fd->system_attachments.begin(), fd->system_attachments.end());
    for (Id tl : fd->staff_timelines) {
        if (const auto* td = std::get_if<StaffTimelineData>(&s.find(tl)->data)) {
            for (Id a : td->attachments) {
                attachments.push_back(a);
            }
        }
    }
    for (Id a : attachments) {
        const Object* o = plan.w.find(a);
        const auto* d = o ? std::get_if<AttachmentData>(&o->data) : nullptr;
        if (d != nullptr && !std::holds_alternative<CapoChange>(d->content) &&
            deleted_bar(d->position)) {
            JM_TRY(plan.remove(a));
        }
    }
    // Item 2: time-anchored spanners are clipped to the surviving bars, or
    // deleted when nothing of them survives.
    for (Id id : fd->spanners) {
        const Object* o = plan.w.find(id);
        if (o == nullptr || !std::holds_alternative<SpannerData>(o->data)) {
            continue;
        }
        // A copy: emitting a primitive replaces plan.w and its objects.
        const SpannerData original = std::get<SpannerData>(o->data);
        const SpannerData* d = &original;
        if (d->ends.kind != AnchorKind::time) {
            continue;
        }
        const auto si = map.index_of(d->ends.start.position.bar);
        const auto ei = map.index_of(d->ends.end.position.bar);
        if (!si || !ei) {
            continue; // already invalid; the validator reports it
        }
        SpannerData updated = *d;
        // The start moves to the start of the first surviving bar after its
        // run of deleted bars.
        std::size_t new_si = *si;
        if (deleted.count(*si) != 0) {
            while (new_si < map.size() && deleted.count(new_si) != 0) {
                ++new_si;
            }
            if (new_si == map.size()) {
                JM_TRY(plan.remove(id));
                continue;
            }
            updated.ends.start.position = Anchor{map.bar_at(new_si), Rational(), 0};
        }
        // The end moves to the end of the last surviving bar before its run.
        std::size_t new_ei = *ei;
        if (deleted.count(*ei) != 0) {
            bool found = false;
            while (new_ei > 0) {
                --new_ei;
                if (deleted.count(new_ei) == 0) {
                    found = true;
                    break;
                }
            }
            if (!found) {
                JM_TRY(plan.remove(id));
                continue;
            }
            updated.ends.end.position =
                Anchor{map.bar_at(new_ei), map.duration_of(new_ei), 0};
        }
        // Wholly inside the deleted bars, or the clipped range is empty.
        const Anchor& ns = updated.ends.start.position;
        const Anchor& ne = updated.ends.end.position;
        const auto nsi = map.index_of(ns.bar);
        const auto nei = map.index_of(ne.bar);
        if (*nsi > *nei || (*nsi == *nei && !(ns.offset < ne.offset))) {
            JM_TRY(plan.remove(id));
            continue;
        }
        if (auto* pedal = std::get_if<Pedal>(&updated.content)) {
            // [confirm] Pedal change points in deleted bars are removed.
            std::vector<Anchor> kept;
            for (const Anchor& c : pedal->changes) {
                if (!deleted_bar(c)) {
                    kept.push_back(c);
                }
            }
            pedal->changes = std::move(kept);
        }
        if (!(updated.content == d->content)) {
            SetPrimitive set{};
            JM_ASSIGN(set, make_set(plan.w, id, Property::spanner_content, updated.content));
            JM_TRY(plan.emit(std::move(set)));
        }
        if (!(updated.ends == d->ends)) {
            SetPrimitive set{};
            JM_ASSIGN(set, make_set(plan.w, id, Property::spanner_ends, updated.ends));
            JM_TRY(plan.emit(std::move(set)));
        }
    }
    return std::move(plan.out);
}

} // namespace jubelle::model::detail
