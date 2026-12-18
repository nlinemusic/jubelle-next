// jubelle_model (T-M01-06g): queries and planners for the Jubelle-specific
// records (jubelle/model/jubelle.h): linked-passage queries (SPEC-141-R-16,
// R-17), articulation-playback resolution (SPEC-001-R-137, R-139), the
// repeats overview (R-140), dismissal staleness (R-142), style levels and
// engraving-rule precedence (R-115, R-143, R-145, R-146), page-turn break
// removal (R-147) and Apply Part Layout (R-148); and (in namespace detail)
// the nullify policies of the Jubelle-specific references (SPEC-001-R-161;
// SPEC-141-R-08), linked-passage group repair (SPEC-141-R-15) and the rules
// for these records when bars are deleted (SPEC-001-R-162). One translation
// unit: every function here builds primitives, and keeping them together
// keeps the debug build small.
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
            with_extended_field(d, p, [&](const auto& field) { out = to_property_value(field); });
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
        auto order = score_order(s, jubelle_get<LinkPassageData>(fp->data).staff);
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
            const LinkPassageData pd = jubelle_get<LinkPassageData>(po->data);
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
        const Anchor at = jubelle_get<TimelineMarkerData>(mo->data).position;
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
                jubelle_get<TimelineMarkerData>(oo->data).position == target) {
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
        GenerationRecordData g = jubelle_get<GenerationRecordData>(ro->data);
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
        const auto& data = jubelle_get<DismissalData>(o->data);
        if (data.position && is_deleted(data.position->bar)) {
            JM_TRY(work.remove(d));
        }
    }
    return std::move(work.out);
}

} // namespace jubelle::model::detail

namespace jubelle::model {

using core::Result;

namespace {

template <class T>
const T* data_of(const Score& s, Id id) {
    const Object* o = s.find(id);
    if (o == nullptr) {
            return nullptr;
        }
        if constexpr (is_jubelle_kind_data<T>) {
            return jubelle_if<T>(o->data);
        } else {
            return std::get_if<T>(&o->data);
        }
}

Id flow_of(const Score& s, Id id) {
    const Object* o = s.find(id);
    while (o != nullptr && o->kind() != ObjectKind::flow) {
        o = o->parent.is_valid() ? s.find(o->parent) : nullptr;
    }
    return o == nullptr ? Id() : o->id;
}

// The flow-time range of a passage.
Result<std::pair<Rational, Rational>> passage_range(const Score& s, const BarMap& m, Id passage) {
    const auto* p = data_of<LinkPassageData>(s, passage);
    if (p == nullptr) {
        return core::fail(detail::precondition_at("passage", passage));
    }
    Rational a;
    Rational b;
    JM_ASSIGN(a, m.flow_time(p->start));
    JM_ASSIGN(b, m.flow_time(p->end));
    return std::make_pair(a, b);
}

std::vector<Id> passages_of_group(const Score& s, Id group) {
    std::vector<Id> out;
    for (Id p : s.children(group, Slot::link_group_leader)) {
        out.push_back(p);
    }
    for (Id f : s.children(group, Slot::link_group_followers)) {
        for (Id p : s.children(f, Slot::link_follower_passage)) {
            out.push_back(p);
        }
    }
    return out;
}

// Where an element sounds: its flow, staff, voice (0 = all) and flow time.
struct Place {
    Id flow;
    Id staff;
    std::int64_t voice = 0;
    Rational time;
};

std::optional<Place> place_of(const Score& s, const ContentIndex& index, Id element) {
    auto event_place = [&](Id event) -> std::optional<Place> {
        const EventPlace* ep = index.find(event);
        if (ep == nullptr) {
            return std::nullopt;
        }
        return Place{ep->flow, ep->staff, ep->voice_number, ep->flow_start};
    };
    const Object* o = s.find(element);
    if (o == nullptr) {
        return std::nullopt;
    }
    auto time_at = [&](Id flow, const Anchor& a) -> std::optional<Rational> {
        auto m = BarMap::build(s, flow);
        if (!m) {
            return std::nullopt;
        }
        auto t = m->flow_time(a);
        return t ? std::optional<Rational>(*t) : std::nullopt;
    };
    switch (o->kind()) {
    case ObjectKind::event:
        return event_place(element);
    case ObjectKind::note:
        return event_place(index.event_of_note(element));
    case ObjectKind::attachment: {
        const Object* host = s.find(o->parent);
        if (host == nullptr) {
            return std::nullopt;
        }
        if (host->kind() == ObjectKind::event) {
            return event_place(host->id);
        }
        if (host->kind() == ObjectKind::note) {
            return event_place(index.event_of_note(host->id));
        }
        const auto& a = std::get<AttachmentData>(o->data);
        if (const auto* tl = std::get_if<StaffTimelineData>(&host->data)) {
            auto t = time_at(host->parent, a.position);
            if (!t) {
                return std::nullopt;
            }
            return Place{host->parent, tl->staff, a.voice.value_or(0), *t};
        }
        return std::nullopt;
    }
    case ObjectKind::spanner: {
        const auto& sp = std::get<SpannerData>(o->data);
        if (sp.ends.kind == AnchorKind::note) {
            return event_place(index.event_of_note(sp.ends.start.element));
        }
        if (sp.ends.kind == AnchorKind::event) {
            return event_place(sp.ends.start.element);
        }
        auto t = time_at(o->parent, sp.ends.start.position);
        if (!t) {
            return std::nullopt;
        }
        return Place{o->parent, sp.staff, sp.voice.value_or(0), *t};
    }
    default:
        return std::nullopt;
    }
}

const PlaybackParam* find_param(const PlaybackOverrides& block, std::string_view id) {
    for (const PlaybackParam& p : block) {
        if (p.id == id) {
            return &p;
        }
    }
    return nullptr;
}

const ArticulationOverrideBlock* find_block(const std::vector<ArticulationOverrideBlock>& blocks,
                                            std::string_view articulation) {
    for (const ArticulationOverrideBlock& b : blocks) {
        if (b.articulation == articulation) {
            return &b;
        }
    }
    return nullptr;
}

// Work with primitives applied as they are planned.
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
    Result<Id> create(Id parent, Slot slot, ObjectData data) {
        const Id id = Id::from_value(w.allocator().next_value());
        JM_TRY(emit(AllocateIdsPrimitive{1}));
        const std::size_t at = w.children(parent, slot).size();
        JM_TRY(emit(CreatePrimitive{parent, slot, at, {Object{id, parent, slot, std::move(data)}}}));
        return id;
    }
};

// The staves a layout shows, in player, instrument and staff order.
std::vector<Id> layout_staves(const Score& s, const LayoutData& l) {
    std::vector<Id> out;
    for (Id p : l.players) {
        for (Id i : s.children(p, Slot::player_instruments)) {
            for (Id st : s.children(i, Slot::instrument_staves)) {
                out.push_back(st);
            }
        }
    }
    return out;
}

bool player_in_group(const Score& s, Id group, Id player) {
    const auto* g = data_of<PlayerGroupData>(s, group);
    if (g == nullptr) {
        return false;
    }
    if (std::find(g->members.begin(), g->members.end(), player) != g->members.end()) {
        return true;
    }
    for (Id sub : g->subgroups) {
        if (player_in_group(s, sub, player)) {
            return true;
        }
    }
    return false;
}

} // namespace

// --- Linked passages ------------------------------------------------------------------------

CategorySet effective_categories(const LinkGroupData& group,
                                 const LinkFollowerData& follower) noexcept {
    return follower.categories.value_or(group.categories);
}

Result<Rational> passage_duration(const Score& score, Id passage) noexcept {
    return detail::guarded<Result<Rational>>("passage_duration", [&]() -> Result<Rational> {
        const Id flow = flow_of(score, passage);
        if (!detail::is_link_passage(score, passage) || !flow.is_valid()) {
            return core::fail(detail::precondition_at("passage_duration", passage));
        }
        BarMap m;
        JM_ASSIGN(m, BarMap::build(score, flow));
        std::pair<Rational, Rational> r;
        JM_ASSIGN(r, passage_range(score, m, passage));
        return r.second.subtract(r.first);
    });
}

Result<bool> rhythm_paused(const Score& score, Id group) noexcept {
    return detail::guarded<Result<bool>>("rhythm_paused", [&]() -> Result<bool> {
        const Object* g = score.find(group);
        if (g == nullptr || g->kind() != ObjectKind::link_group) {
            return core::fail(detail::precondition_at("rhythm_paused", group));
        }
        std::optional<Rational> first;
        for (Id p : passages_of_group(score, group)) {
            Rational d;
            JM_ASSIGN(d, passage_duration(score, p));
            if (first && !(*first == d)) {
                return true;
            }
            first = d;
        }
        return false;
    });
}

Result<std::vector<Id>> passages_intersecting(const Score& score, Id flow, Id staff,
                                              const std::vector<std::int64_t>& voices,
                                              Rational start, Rational end) noexcept {
    return detail::guarded<Result<std::vector<Id>>>(
        "passages_intersecting", [&]() -> Result<std::vector<Id>> {
            const auto* fd = data_of<FlowData>(score, flow);
            if (fd == nullptr) {
                return core::fail(detail::precondition_at("passages_intersecting", flow));
            }
            BarMap m;
            JM_ASSIGN(m, BarMap::build(score, flow));
            std::vector<std::pair<Rational, Id>> hits;
            for (Id g : fd->link_groups) {
                for (Id p : passages_of_group(score, g)) {
                    const auto* pd = data_of<LinkPassageData>(score, p);
                    if (pd == nullptr || pd->staff != staff) {
                        continue;
                    }
                    const bool voice = std::any_of(voices.begin(), voices.end(), [&](std::int64_t v) {
                        return std::find(pd->voices.begin(), pd->voices.end(), v) != pd->voices.end();
                    });
                    auto r = passage_range(score, m, p);
                    if (!voice || !r) {
                        continue;
                    }
                    if (r->first < end && start < r->second) {
                        hits.emplace_back(r->first, p);
                    }
                }
            }
            std::sort(hits.begin(), hits.end());
            std::vector<Id> out;
            for (const auto& h : hits) {
                out.push_back(h.second);
            }
            return out;
        });
}

Result<LinkRole> link_role(const Score& score, Id element) noexcept {
    return detail::guarded<Result<LinkRole>>("link_role", [&]() -> Result<LinkRole> {
        if (score.find(element) == nullptr) {
            return core::fail(detail::precondition_at("link_role", element));
        }
        LinkRole role;
        ContentIndex index;
        JM_ASSIGN(index, ContentIndex::build(score));
        auto place = place_of(score, index, element);
        if (!place) {
            return role;
        }
        // A point query: the passage whose [start, end) holds the time.
        BarMap m;
        JM_ASSIGN(m, BarMap::build(score, place->flow));
        const auto* fd = data_of<FlowData>(score, place->flow);
        for (Id g : fd->link_groups) {
            for (Id p : passages_of_group(score, g)) {
                const auto* pd = data_of<LinkPassageData>(score, p);
                auto r = passage_range(score, m, p);
                if (pd == nullptr || !r || pd->staff != place->staff ||
                    place->time < r->first || !(place->time < r->second)) {
                    continue;
                }
                if (place->voice != 0 &&
                    std::find(pd->voices.begin(), pd->voices.end(), place->voice) ==
                        pd->voices.end()) {
                    continue;
                }
                const Object* po = score.find(p);
                role.group = g;
                if (po->slot == Slot::link_group_leader) {
                    role.kind = LinkRoleKind::leader;
                    return role;
                }
                role.kind = LinkRoleKind::follower;
                role.follower = po->parent;
                const auto& f = jubelle_get<LinkFollowerData>(score.find(po->parent)->data);
                for (const OwnMark& mk : f.own_marks) {
                    if (mk.element == element) {
                        role.own = mk.categories;
                    }
                }
                role.guessed = std::binary_search(f.guessed_notes.begin(), f.guessed_notes.end(),
                                                  element);
                return role;
            }
        }
        return role;
    });
}

// --- Articulation playback ------------------------------------------------------------------

Result<ResolvedPlayback> resolve_articulation_playback(const Score& score, Id element,
                                                       std::string_view articulation,
                                                       std::string_view parameter) noexcept {
    return detail::guarded<Result<ResolvedPlayback>>(
        "resolve_articulation_playback", [&]() -> Result<ResolvedPlayback> {
            const Object* o = score.find(element);
            const PlaybackOverrides* own = nullptr;
            if (o != nullptr) {
                if (const auto* a = std::get_if<AttachmentData>(&o->data)) {
                    own = &a->playback;
                } else if (const auto* sp = std::get_if<SpannerData>(&o->data)) {
                    own = &sp->playback;
                }
            }
            if (own == nullptr) {
                return core::fail(detail::precondition_at("resolve_articulation_playback", element));
            }
            // (1) The element's own override block.
            if (const PlaybackParam* p = find_param(*own, parameter)) {
                return ResolvedPlayback{p->value, PlaybackLevel::element, element};
            }
            ContentIndex index;
            JM_ASSIGN(index, ContentIndex::build(score));
            auto place = place_of(score, index, element);
            const Object* staff = place ? score.find(place->staff) : nullptr;
            if (staff == nullptr) {
                return core::fail(detail::precondition_at("resolve_articulation_playback", element));
            }
            const Id instrument = staff->parent;
            // (2) Playback passages of the instrument covering the time: the
            // later-starting one with a block for this kind wins.
            BarMap m;
            JM_ASSIGN(m, BarMap::build(score, place->flow));
            std::optional<std::pair<Rational, Id>> best;
            const ArticulationOverrideBlock* best_block = nullptr;
            for (Id sid : score.children(place->flow, Slot::flow_spanners)) {
                const auto* sd = data_of<SpannerData>(score, sid);
                const auto* pp = sd ? std::get_if<PlaybackPassage>(&sd->content) : nullptr;
                if (pp == nullptr || pp->instrument != instrument) {
                    continue;
                }
                auto a = m.flow_time(sd->ends.start.position);
                auto b = m.flow_time(sd->ends.end.position);
                if (!a || !b || place->time < *a || !(place->time < *b)) {
                    continue;
                }
                const ArticulationOverrideBlock* block = find_block(pp->blocks, articulation);
                if (block == nullptr) {
                    continue;
                }
                if (!best || best->first < *a || (best->first == *a && best->second < sid)) {
                    best = std::make_pair(*a, sid);
                    best_block = block;
                }
            }
            if (best_block != nullptr) {
                if (const PlaybackParam* p = find_param(best_block->parameters, parameter)) {
                    return ResolvedPlayback{p->value, PlaybackLevel::passage, best->second};
                }
            }
            // (3) The instrument level, (4) the score level.
            auto level = [&](Id inst) -> std::optional<ResolvedPlayback> {
                for (Id r : score.children(Id(), Slot::score_articulation_playback)) {
                    const auto* d = data_of<ArticulationPlaybackData>(score, r);
                    if (d == nullptr || d->instrument != inst) {
                        continue;
                    }
                    if (const auto* b = find_block(d->blocks, articulation)) {
                        if (const PlaybackParam* p = find_param(b->parameters, parameter)) {
                            return ResolvedPlayback{p->value,
                                                    inst.is_valid() ? PlaybackLevel::instrument
                                                                    : PlaybackLevel::score,
                                                    r};
                        }
                    }
                }
                return std::nullopt;
            };
            if (auto r = level(instrument)) {
                return *r;
            }
            if (auto r = level(Id())) {
                return *r;
            }
            return ResolvedPlayback{};
        });
}

Result<std::optional<Rational>> dynamic_level(const Score& score, Id instrument,
                                              std::string_view dynamic) noexcept {
    return detail::guarded<Result<std::optional<Rational>>>(
        "dynamic_level", [&]() -> Result<std::optional<Rational>> {
            const auto* inst = data_of<InstrumentData>(score, instrument);
            if (inst == nullptr) {
                return core::fail(detail::precondition_at("dynamic_level", instrument));
            }
            std::optional<Rational> base;
            Rational trim;
            for (Id r : score.children(Id(), Slot::score_articulation_playback)) {
                const auto* d = data_of<ArticulationPlaybackData>(score, r);
                if (d == nullptr) {
                    continue;
                }
                if (!d->instrument.is_valid()) {
                    for (const DynamicLevel& l : d->dynamic_levels) {
                        if (l.family == inst->family && l.dynamic == dynamic) {
                            base = l.decibels;
                        }
                    }
                } else if (d->instrument == instrument && d->dynamic_trim) {
                    trim = *d->dynamic_trim;
                }
            }
            if (!base) {
                return std::optional<Rational>();
            }
            Rational sum;
            JM_ASSIGN(sum, base->add(trim));
            return std::optional<Rational>(sum);
        });
}

// --- Repeat switches ------------------------------------------------------------------------

Result<std::vector<RepeatSwitch>> repeat_switches(const Score& score, Id flow) noexcept {
    return detail::guarded<Result<std::vector<RepeatSwitch>>>(
        "repeat_switches", [&]() -> Result<std::vector<RepeatSwitch>> {
            const auto* fd = data_of<FlowData>(score, flow);
            if (fd == nullptr) {
                return core::fail(detail::precondition_at("repeat_switches", flow));
            }
            BarMap m;
            JM_ASSIGN(m, BarMap::build(score, flow));
            // (bar index, rank, ID): voltas at their first bar, end repeats at
            // their bar's end, jumps at their position [confirm].
            std::vector<std::tuple<std::size_t, int, Id, RepeatSwitch>> rows;
            for (std::size_t i = 0; i < m.size(); ++i) {
                const auto* b = data_of<BarData>(score, m.bar_at(i));
                if (b != nullptr && b->end_repeat) {
                    rows.emplace_back(i, 1, m.bar_at(i),
                                      RepeatSwitch{m.bar_at(i), ObjectKind::bar, b->end_repeat->play});
                }
            }
            for (Id sid : fd->spanners) {
                const auto* sd = data_of<SpannerData>(score, sid);
                const auto* v = sd ? std::get_if<Volta>(&sd->content) : nullptr;
                auto i = v ? m.index_of(sd->ends.start.position.bar) : std::nullopt;
                if (i) {
                    rows.emplace_back(*i, 0, sid, RepeatSwitch{sid, ObjectKind::spanner, v->play});
                }
            }
            for (Id jid : fd->jumps) {
                const auto* j = data_of<JumpData>(score, jid);
                auto i = j ? m.index_of(j->position.bar) : std::nullopt;
                if (i) {
                    rows.emplace_back(*i, 2, jid, RepeatSwitch{jid, ObjectKind::jump, j->play});
                }
            }
            std::sort(rows.begin(), rows.end(), [](const auto& a, const auto& b) {
                return std::tie(std::get<0>(a), std::get<1>(a), std::get<2>(a)) <
                       std::tie(std::get<0>(b), std::get<1>(b), std::get<2>(b));
            });
            std::vector<RepeatSwitch> out;
            for (const auto& r : rows) {
                out.push_back(std::get<3>(r));
            }
            return out;
        });
}

Result<std::vector<Primitive>> plan_set_repeat_switches(const Score& score, Id flow,
                                                        bool play) noexcept {
    return detail::guarded<Result<std::vector<Primitive>>>(
        "plan_set_repeat_switches", [&]() -> Result<std::vector<Primitive>> {
            std::vector<RepeatSwitch> rows;
            JM_ASSIGN(rows, repeat_switches(score, flow));
            Work work{score, {}};
            for (const RepeatSwitch& r : rows) {
                if (r.play == play) {
                    continue;
                }
                const Object* o = work.w.find(r.object);
                if (const auto* b = std::get_if<BarData>(&o->data)) {
                    EndRepeat e = *b->end_repeat;
                    e.play = play;
                    JM_TRY(work.set(r.object, Property::bar_end_repeat, std::optional<EndRepeat>(e)));
                } else if (const auto* sd = std::get_if<SpannerData>(&o->data)) {
                    Volta v = std::get<Volta>(sd->content);
                    v.play = play;
                    JM_TRY(work.set(r.object, Property::spanner_content, SpannerContent(v)));
                } else {
                    JM_TRY(work.set(r.object, Property::jump_play, play));
                }
            }
            return std::move(work.out);
        });
}

// --- Dismissals -----------------------------------------------------------------------------

bool dismissal_is_stale(const DismissalData& dismissal, std::string_view fingerprint,
                        std::int64_t check_version) noexcept {
    return dismissal.fingerprint != fingerprint || dismissal.check_version != check_version;
}

// --- Style and engraving rules --------------------------------------------------------------

const StyleValue* find_setting(const StyleSettings& settings, std::string_view id) noexcept {
    auto it = std::lower_bound(settings.begin(), settings.end(), id,
                               [](const StyleSetting& s, std::string_view k) { return s.id < k; });
    return it != settings.end() && it->id == id ? &it->value : nullptr;
}

Id score_style(const Score& score) noexcept {
    auto list = score.children(Id(), Slot::score_style);
    return list.empty() ? Id() : list.front();
}

Id layout_style(const Score& score, Id layout) noexcept {
    auto list = score.children(layout, Slot::layout_style);
    return list.empty() ? Id() : list.front();
}

bool layout_in_scope(const LayoutScope& scope, Id layout, LayoutKind kind) noexcept {
    switch (scope.kind) {
    case LayoutScopeKind::all:
        return true;
    case LayoutScopeKind::score_only:
        return kind == LayoutKind::full_score;
    case LayoutScopeKind::parts_only:
        return kind == LayoutKind::part;
    case LayoutScopeKind::explicit_set:
        return std::binary_search(scope.layouts.begin(), scope.layouts.end(), layout);
    }
    return false;
}

Result<std::optional<Id>> winning_engraving_rule(const Score& score, Id layout, Id instrument,
                                                 std::string_view target,
                                                 std::string_view setting) noexcept {
    return detail::guarded<Result<std::optional<Id>>>(
        "winning_engraving_rule", [&]() -> Result<std::optional<Id>> {
            const auto* l = data_of<LayoutData>(score, layout);
            if (l == nullptr) {
                return core::fail(detail::precondition_at("winning_engraving_rule", layout));
            }
            const auto* inst = data_of<InstrumentData>(score, instrument);
            const Object* io = score.find(instrument);
            std::optional<Id> best;
            int best_rank = -1;
            for (Id r : score.children(Id(), Slot::score_engraving_rules)) {
                const auto* d = data_of<EngravingRuleData>(score, r);
                if (d == nullptr || !d->enabled || d->target != target || d->setting != setting ||
                    !layout_in_scope(d->layouts, layout, l->kind)) {
                    continue;
                }
                int rank = -1;
                switch (d->scope.kind) {
                case RuleScopeKind::whole_score:
                    rank = 0;
                    break;
                case RuleScopeKind::player_group:
                    rank = inst && player_in_group(score, d->scope.group, io->parent) ? 1 : -1;
                    break;
                case RuleScopeKind::family:
                    rank = inst && inst->family == d->scope.family ? 1 : -1;
                    break;
                case RuleScopeKind::instrument_type:
                    rank = inst && inst->type_id == d->scope.instrument_type ? 2 : -1;
                    break;
                case RuleScopeKind::instrument:
                    rank = inst && d->scope.instrument == instrument ? 3 : -1;
                    break;
                }
                // Narrower scope wins; at equal scope, the later rule.
                if (rank >= 0 && rank >= best_rank) {
                    best = r;
                    best_rank = rank;
                }
            }
            return best;
        });
}

Result<StyleLevels> style_levels(const Score& score, Id layout, Id instrument,
                                 std::string_view target, std::string_view setting) noexcept {
    return detail::guarded<Result<StyleLevels>>("style_levels", [&]() -> Result<StyleLevels> {
        StyleLevels out;
        std::optional<Id> rule;
        JM_ASSIGN(rule, winning_engraving_rule(score, layout, instrument, target, setting));
        if (const auto* st = data_of<StyleData>(score, layout_style(score, layout))) {
            if (const StyleValue* v = find_setting(st->settings, setting)) {
                out.levels.layout_style = *v;
                out.layout_style = layout_style(score, layout);
            }
        }
        if (rule) {
            out.levels.engraving_rule = jubelle_get<EngravingRuleData>(score.find(*rule)->data).value;
            out.engraving_rule = *rule;
        }
        if (const auto* st = data_of<StyleData>(score, score_style(score))) {
            if (const StyleValue* v = find_setting(st->settings, setting)) {
                out.levels.score_style = *v;
                out.score_style = score_style(score);
            }
        }
        out.applied_style = newest_applied_style(score);
        return out;
    });
}

Id newest_applied_style(const Score& score) noexcept {
    auto list = score.children(Id(), Slot::score_applied_styles);
    return list.empty() ? Id() : list.back();
}

// --- Page-turn breaks and Apply Part Layout -------------------------------------------------

Result<std::vector<Primitive>> plan_remove_page_turn_breaks(const Score& score,
                                                            Id layout) noexcept {
    return detail::guarded<Result<std::vector<Primitive>>>(
        "plan_remove_page_turn_breaks", [&]() -> Result<std::vector<Primitive>> {
            std::vector<Id> layouts;
            if (layout.is_valid()) {
                if (data_of<LayoutData>(score, layout) == nullptr) {
                    return core::fail(detail::precondition_at("plan_remove_page_turn_breaks", layout));
                }
                layouts.push_back(layout);
            } else {
                for (Id l : score.children(Id(), Slot::score_layouts)) {
                    layouts.push_back(l);
                }
            }
            Work work{score, {}};
            for (Id l : layouts) {
                const std::vector<Id> marks(score.children(l, Slot::layout_marks).begin(),
                                            score.children(l, Slot::layout_marks).end());
                for (Id mk : marks) {
                    const auto* d = data_of<LayoutMarkData>(score, mk);
                    const auto* b = d ? std::get_if<LayoutBreak>(&d->content) : nullptr;
                    if (b != nullptr && b->origin == BreakOrigin::page_turn_tool) {
                        JM_TRY(work.remove(mk));
                    }
                }
            }
            return std::move(work.out);
        });
}

Result<std::vector<Primitive>> plan_apply_part_layout(const Score& score, Id source,
                                                      const std::vector<Id>& destinations) noexcept {
    return detail::guarded<Result<std::vector<Primitive>>>(
        "plan_apply_part_layout", [&]() -> Result<std::vector<Primitive>> {
            const auto* src = data_of<LayoutData>(score, source);
            if (src == nullptr) {
                return core::fail(detail::precondition_at("plan_apply_part_layout", source));
            }
            for (Id d : destinations) {
                if (d == source || data_of<LayoutData>(score, d) == nullptr) {
                    return core::fail(detail::precondition_at("plan_apply_part_layout", d));
                }
            }
            auto copied = [](const LayoutMarkContent& c) {
                switch (kind_of(c)) {
                case LayoutMarkKind::layout_break:
                case LayoutMarkKind::system_lock:
                case LayoutMarkKind::keep_together:
                case LayoutMarkKind::bars_per_system:
                case LayoutMarkKind::width_factor:
                case LayoutMarkKind::staff_spacer:
                    return true;
                default:
                    return false;
                }
            };
            auto page_or_spacing = [](const std::string& id) {
                return id.rfind("page.", 0) == 0 || id.rfind("spacing.", 0) == 0;
            };
            const std::vector<Id> src_staves = layout_staves(score, *src);
            std::vector<LayoutMarkContent> src_marks;
            for (Id mk : score.children(source, Slot::layout_marks)) {
                if (const auto* d = data_of<LayoutMarkData>(score, mk); d && copied(d->content)) {
                    src_marks.push_back(d->content);
                }
            }
            StyleSettings src_style;
            if (const auto* st = data_of<StyleData>(score, layout_style(score, source))) {
                for (const StyleSetting& s : st->settings) {
                    if (page_or_spacing(s.id)) {
                        src_style.push_back(s);
                    }
                }
            }
            Work work{score, {}};
            for (Id dest : destinations) {
                const LayoutData dd = std::get<LayoutData>(work.w.find(dest)->data);
                const std::vector<Id> staves = layout_staves(work.w, dd);
                const bool spacers = staves.size() == src_staves.size();
                // Remove the destination's records of the copied kinds.
                const std::vector<Id> marks(work.w.children(dest, Slot::layout_marks).begin(),
                                            work.w.children(dest, Slot::layout_marks).end());
                for (Id mk : marks) {
                    const auto* d = data_of<LayoutMarkData>(work.w, mk);
                    if (d == nullptr || !copied(d->content) ||
                        (!spacers && kind_of(d->content) == LayoutMarkKind::staff_spacer)) {
                        continue;
                    }
                    JM_TRY(work.remove(mk));
                }
                for (LayoutMarkContent c : src_marks) {
                    if (auto* b = std::get_if<LayoutBreak>(&c)) {
                        b->origin = BreakOrigin::apply_part_layout;
                    }
                    if (auto* sp = std::get_if<StaffSpacer>(&c)) {
                        if (!spacers) {
                            continue;
                        }
                        auto it = std::find(src_staves.begin(), src_staves.end(), sp->staff);
                        if (it == src_staves.end()) {
                            continue;
                        }
                        sp->staff = staves[static_cast<std::size_t>(it - src_staves.begin())];
                    }
                    JM_TRY(work.create(dest, Slot::layout_marks, LayoutMarkData{c}));
                }
                JM_TRY(work.set(dest, Property::layout_page_setup, src->page_setup));
                // Page and spacing style values [confirm].
                StyleSettings merged;
                const Id dst_style = layout_style(work.w, dest);
                if (const auto* st = data_of<StyleData>(work.w, dst_style)) {
                    for (const StyleSetting& s : st->settings) {
                        if (!page_or_spacing(s.id)) {
                            merged.push_back(s);
                        }
                    }
                }
                merged.insert(merged.end(), src_style.begin(), src_style.end());
                std::sort(merged.begin(), merged.end(),
                          [](const StyleSetting& a, const StyleSetting& b) { return a.id < b.id; });
                if (dst_style.is_valid()) {
                    JM_TRY(work.set(dst_style, Property::style_settings, merged));
                } else if (!merged.empty()) {
                    JM_TRY(work.create(dest, Slot::layout_style, StyleData{merged}));
                }
            }
            return std::move(work.out);
        });
}

} // namespace jubelle::model
