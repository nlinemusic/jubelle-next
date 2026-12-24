// jubelle_model (T-M01-06c): logical durations (SPEC-001-R-035, R-036,
// R-041, R-052, R-062), the content index (event places in time) and the
// ReplaceItems planner (SPEC-001-R-209).
#include "jubelle/model/events.h"

#include "../organisation/errors.h"
#include "../organisation/score_internal.h"
#include "../spanners/markings_internal.h"
#include "../jubelle/jubelle_internal.h"
#include "../organisation/incremental_internal.h"
#include "jubelle/model/edit.h"
#include "jubelle/model/time.h"

#include <algorithm>
#include <set>
#include <tuple>

namespace jubelle::model {

using core::Result;

Result<Rational> plain_duration(NoteValue value) noexcept {
    if (value.dots < 0 || value.dots > core::NotatedValue::max_dots) {
        return core::fail(detail::precondition("plain_duration: dots"));
    }
    core::NotatedValue nv = core::NotatedValue::make(core::BaseValue::quarter, 0).value();
    JM_ASSIGN(nv, core::NotatedValue::make(value.base, static_cast<int>(value.dots)));
    return nv.plain_duration();
}

// Builds a ContentIndex (friend of the class).
struct ContentIndexBuilder {
    const Score& s;
    ContentIndex& out;
    ContentIndex::Lookups& tables;

    struct Ctx {
        Id flow, staff, cell, bar, voice;
        std::size_t bar_index = 0;
        std::int64_t voice_number = 1;
        Rational bar_start, bar_duration;
    };
    // Grace events waiting for their slots: (flow, staff, time, voice) ->
    // (after-group events, before-group events).
    using GraceKey = std::tuple<Id, Id, Rational, std::int64_t>;
    std::map<GraceKey, std::pair<std::vector<std::size_t>, std::vector<std::size_t>>> graces;

    std::size_t add(const Ctx& c, Id event, Rational offset, Rational duration, Id principal) {
        EventPlace p;
        p.event = event;
        p.flow = c.flow;
        p.staff = c.staff;
        p.cell = c.cell;
        p.bar = c.bar;
        p.bar_index = c.bar_index;
        p.voice = c.voice;
        p.voice_number = c.voice_number;
        p.offset = offset;
        p.duration = duration;
        p.flow_start = c.bar_start.add(offset).value_or(Rational());
        p.principal = principal;
        out.places_.push_back(p);
        return out.places_.size() - 1;
    }

    void notes_of(Id event, const EventData& e) {
        for (Id n : e.notes) {
            tables.note_event_.emplace(n, event);
        }
    }

    // Walks an item list from `offset` with the time scale of the enclosing
    // tuplets; returns the offset after the items.
    Result<Rational> walk(const Ctx& c, const std::vector<Id>& items, Rational offset,
                          Rational scale, bool tremolo, int depth) {
        if (depth > 64) {
            return core::fail(detail::precondition("content: nesting too deep"));
        }
        for (Id id : items) {
            const Object* o = s.find(id);
            if (o == nullptr) {
                return core::fail(detail::precondition_at("content: missing item", id));
            }
            if (const auto* e = std::get_if<EventData>(&o->data)) {
                Rational d;
                if (e->bar_rest) {
                    d = c.bar_duration;
                } else if (e->explicit_duration) {
                    d = *e->explicit_duration;
                } else {
                    JM_ASSIGN(d, plain_duration(e->value));
                    JM_ASSIGN(d, d.multiply(scale));
                    if (tremolo) {
                        JM_ASSIGN(d, d.multiply(Rational::make(1, 2).value()));
                    }
                }
                add(c, id, offset, d, Id());
                notes_of(id, *e);
                Rational end;
                JM_ASSIGN(end, offset.add(d));
                for (Id g : e->grace_groups) {
                    const Object* go = s.find(g);
                    const auto* gd = go ? std::get_if<GraceGroupData>(&go->data) : nullptr;
                    if (gd == nullptr) {
                        continue;
                    }
                    const bool after = gd->position == GracePosition::after;
                    const Rational at = after ? end : offset;
                    Rational t;
                    JM_ASSIGN(t, c.bar_start.add(at));
                    auto& slot = graces[GraceKey{c.flow, c.staff, t, c.voice_number}];
                    for (Id ge : gd->events) {
                        const Object* eo = s.find(ge);
                        const auto* ed = eo ? std::get_if<EventData>(&eo->data) : nullptr;
                        if (ed == nullptr) {
                            continue;
                        }
                        const std::size_t k = add(c, ge, at, Rational(), id);
                        notes_of(ge, *ed);
                        (after ? slot.first : slot.second).push_back(k);
                    }
                }
                offset = end;
            } else if (const auto* t = std::get_if<TupletData>(&o->data)) {
                if (t->actual < 1 || t->normal < 1) {
                    return core::fail(detail::precondition_at("content: tuplet ratio", id));
                }
                Rational ratio, inner, unit, d;
                JM_ASSIGN(ratio, Rational::make(t->normal, t->actual));
                JM_ASSIGN(inner, scale.multiply(ratio));
                JM_TRY(walk(c, t->items, offset, inner, false, depth + 1));
                JM_ASSIGN(unit, plain_duration(t->unit));
                Rational normal;
                JM_ASSIGN(normal, Rational::from_integer(t->normal));
                JM_ASSIGN(d, unit.multiply(normal));
                JM_ASSIGN(d, d.multiply(scale));
                JM_ASSIGN(offset, offset.add(d));
            } else if (const auto* tr = std::get_if<TremoloData>(&o->data)) {
                JM_ASSIGN(offset, walk(c, tr->items, offset, scale, true, depth + 1));
            } else {
                return core::fail(detail::precondition_at("content: not an item", id));
            }
        }
        return offset;
    }

    Result<void> run() {
        std::vector<Id> flows;
        s.for_each_object([&](const Object& o) {
            if (o.kind() == ObjectKind::flow) {
                flows.push_back(o.id);
            }
        });
        std::sort(flows.begin(), flows.end());
        for (Id flow : flows) {
            auto map = BarMap::build(s, flow);
            if (!map) {
                continue;
            }
            const auto& fd = std::get<FlowData>(s.find(flow)->data);
            for (Id tl : fd.staff_timelines) {
                const Object* to = s.find(tl);
                const auto* td = to ? std::get_if<StaffTimelineData>(&to->data) : nullptr;
                if (td == nullptr) {
                    continue;
                }
                for (Id cell : td->cells) {
                    walk_cell(flow, td->staff, cell, *map);
                }
            }
        }
        assign_grace_slots();
        finish();
        return {};
    }

    // The places of one cell's voices (T-M02-04: the body of run, shared
    // with the partial index of the incremental validator).
    void walk_cell(Id flow, Id staff, Id cell, const BarMap& map) {
        const Object* co = s.find(cell);
        const auto* cd = co ? std::get_if<CellData>(&co->data) : nullptr;
        if (cd == nullptr) {
            return;
        }
        const auto index = map.index_of(cd->bar);
        if (!index) {
            return;
        }
        for (Id v : cd->voices) {
            const Object* vo = s.find(v);
            const auto* vd = vo ? std::get_if<VoiceData>(&vo->data) : nullptr;
            if (vd == nullptr) {
                continue;
            }
            Ctx c{flow,   staff, cell, cd->bar, v, *index, vd->number,
                  map.start_of(*index), map.duration_of(*index)};
            const std::size_t before = out.places_.size();
            auto walked = walk(c, vd->items, Rational(), Rational::integer(1), false, 0);
            if (!walked) {
                // A damaged voice: leave it out (the validator says why).
                out.places_.resize(before);
            }
        }
    }

    void assign_grace_slots() {
        // Grace slots (SPEC-001-R-038): counted backwards from the principal
        // time, after-group of the event ending there first.
        for (auto& [key, lists] : graces) {
            const auto& [after, before] = lists;
            const auto total = static_cast<std::int32_t>(after.size() + before.size());
            std::int32_t slot = -total;
            for (std::size_t k : after) {
                if (k < out.places_.size()) {
                    out.places_[k].grace_slot = slot;
                }
                ++slot;
            }
            for (std::size_t k : before) {
                if (k < out.places_.size()) {
                    out.places_[k].grace_slot = slot;
                }
                ++slot;
            }
            auto& count = tables.graces_[{{std::get<0>(key), std::get<1>(key)}, std::get<2>(key)}];
            count = std::max(count, total);
        }
    }

    void finish() {
        // Grace events of a voice that was left out were truncated away.
        std::vector<EventPlace>& p = out.places_;
        std::sort(p.begin(), p.end(), [](const EventPlace& a, const EventPlace& b) {
            return std::tie(a.flow, a.staff, a.flow_start, a.grace_slot, a.voice_number, a.event) <
                   std::tie(b.flow, b.staff, b.flow_start, b.grace_slot, b.voice_number, b.event);
        });
        for (std::size_t i = 0; i < p.size(); ++i) {
            tables.by_event_.emplace(p[i].event, i);
        }
    }

    // T-M02-04: the partial index (detail::build_partial_index).
    static ContentIndex partial(const Score& score, const std::map<Id, BarMap>& maps,
                                std::span<const detail::IndexCell> walked, const std::set<Id>& kept,
                                std::span<const detail::GraceRange> exact) {
        ContentIndex index;
        auto tables = std::make_shared<ContentIndex::Lookups>();
        ContentIndexBuilder b{score, index, *tables, {}};
        b.run_partial(maps, walked, kept, exact);
        index.lookups_ = std::move(tables);
        return index;
    }

    // T-M02-04: the grace-position counts of an index.
    static std::vector<detail::GraceCount> grace_table(const ContentIndex& index) {
        std::vector<detail::GraceCount> out;
        if (index.lookups_) {
            for (const auto& [key, count] : index.lookups_->graces_) {
                out.push_back({key.first.first, key.first.second, key.second, count});
            }
        }
        return out;
    }

    void run_partial(const std::map<Id, BarMap>& maps, std::span<const detail::IndexCell> walked,
                     const std::set<Id>& kept, std::span<const detail::GraceRange> exact) {
        for (const detail::IndexCell& c : walked) {
            auto mit = maps.find(c.flow);
            if (mit != maps.end()) {
                walk_cell(c.flow, c.staff, c.cell, mit->second);
            }
        }
        assign_grace_slots();
        // Keep the places of the kept cells only (their places are exact:
        // the cells before and after them were walked too), the notes of the
        // kept events, and the grace counts at the exact times.
        std::vector<EventPlace> places;
        std::set<Id> events;
        for (const EventPlace& p : out.places_) {
            if (kept.count(p.cell) != 0) {
                places.push_back(p);
                events.insert(p.event);
            }
        }
        out.places_ = std::move(places);
        for (auto it = tables.note_event_.begin(); it != tables.note_event_.end();) {
            it = events.count(it->second) != 0 ? std::next(it) : tables.note_event_.erase(it);
        }
        for (auto it = tables.graces_.begin(); it != tables.graces_.end();) {
            const auto& [where, t] = it->first;
            const bool keep = std::any_of(exact.begin(), exact.end(), [&](const detail::GraceRange& r) {
                return r.flow == where.first && r.staff == where.second && !(t < r.start) &&
                       !(r.end < t);
            });
            it = keep ? std::next(it) : tables.graces_.erase(it);
        }
        finish();
    }
};

Result<ContentIndex> ContentIndex::build(const Score& score) noexcept {
    return detail::guarded<Result<ContentIndex>>("content_index", [&]() -> Result<ContentIndex> {
        ContentIndex index;
        auto tables = std::make_shared<Lookups>();
        ContentIndexBuilder b{score, index, *tables, {}};
        JM_TRY(b.run());
        index.lookups_ = std::move(tables);
        return index;
    });
}

Result<ContentIndex> detail::build_partial_index(const Score& score,
                                                const std::map<Id, BarMap>& maps,
                                                std::span<const IndexCell> walked,
                                                const std::set<Id>& kept,
                                                std::span<const GraceRange> exact) noexcept {
    return detail::guarded<Result<ContentIndex>>("partial_index", [&]() -> Result<ContentIndex> {
        return ContentIndexBuilder::partial(score, maps, walked, kept, exact);
    });
}

std::vector<detail::GraceCount> detail::grace_counts(const ContentIndex& index) {
    return ContentIndexBuilder::grace_table(index);
}

const EventPlace* ContentIndex::find(Id event) const noexcept {
    if (!lookups_) return nullptr;
    auto it = lookups_->by_event_.find(event);
    return it == lookups_->by_event_.end() ? nullptr : &places_[it->second];
}

Id ContentIndex::event_of_note(Id note) const noexcept {
    if (!lookups_) return Id();
    auto it = lookups_->note_event_.find(note);
    return it == lookups_->note_event_.end() ? Id() : it->second;
}

std::int32_t ContentIndex::grace_positions(Id flow, Id staff, Rational flow_time) const noexcept {
    if (!lookups_) return 0;
    auto it = lookups_->graces_.find({{flow, staff}, flow_time});
    return it == lookups_->graces_.end() ? 0 : it->second;
}

Result<std::vector<Primitive>> plan_replace_items(const Score& score, Id voice,
                                                  std::vector<Subtree> new_items) noexcept {
    return detail::guarded<Result<std::vector<Primitive>>>(
        "plan_replace_items", [&]() -> Result<std::vector<Primitive>> {
            ReplaceItemsPrimitive replace{};
            JM_ASSIGN(replace, make_replace_items(score, voice, std::move(new_items)));
            std::set<Id> kept;
            for (const Subtree& sub : replace.new_items) {
                for (const Object& o : sub) {
                    kept.insert(o.id);
                }
            }
            std::set<Id> inside; // every old object
            std::vector<Id> deleted;
            for (const Subtree& sub : replace.old_items) {
                for (const Object& o : sub) {
                    inside.insert(o.id);
                    if (kept.count(o.id) == 0) {
                        deleted.push_back(o.id);
                    }
                }
            }
            std::vector<Primitive> out;
            Score w = score;
            // Referrers outside the replaced items, in ID order.
            std::set<Id> referrers;
            for (Id d : deleted) {
                w.for_each_referrer(d, [&](Id r, std::uint32_t) {
                    if (inside.count(r) == 0) {
                        referrers.insert(r);
                    }
                });
            }
            const std::set<Id> gone(deleted.begin(), deleted.end());
            // Kept or new notes in the replacement that are tied to a deleted
            // note lose that tie (note_tie: nullify), within the replacement.
            for (Subtree& sub : replace.new_items) {
                for (Object& o : sub) {
                    if (auto* n = std::get_if<NoteData>(&o.data);
                        n != nullptr && gone.count(n->tie_target) != 0) {
                        n->tie_target = Id();
                    }
                }
            }
            // T-M01-06d: kept or new lyric syllables whose extender ends on
            // a deleted event lose the extender (nullify).
            detail::clear_marking_refs(replace.new_items, gone);
            std::vector<Id> retarget_later; // T-M01-06d: spanners
            for (Id r : referrers) {
                const Object* ro = w.find(r);
                if (std::holds_alternative<SpannerData>(ro->data)) {
                    // T-M01-06d: spanner ends on deleted notes or events are
                    // retargeted after the replacement (SPEC-001-R-161).
                    retarget_later.push_back(r);
                    continue;
                }
                if (detail::is_jubelle(ro->data)) {
                    // T-M01-06g: correspondence entries, own marks and
                    // guessed notes naming deleted events or notes are
                    // removed (SPEC-141-R-08); a dismissal of a deleted
                    // element is deleted (cascade).
                    detail::JubelleNullifyPlan plan;
                    JM_ASSIGN(plan, detail::jubelle_nullify(w, r, gone));
                    if (!plan.delete_referrer) {
                        for (SetPrimitive& set : plan.sets) {
                            JM_ASSIGN(w, apply_primitive(w, set));
                            out.push_back(std::move(set));
                        }
                        continue;
                    }
                }
                if (std::holds_alternative<AttachmentData>(ro->data)) {
                    // T-M01-06d: lyric extenders to deleted events (nullify).
                    std::vector<SetPrimitive> sets;
                    JM_ASSIGN(sets, detail::marking_nullify(w, r, gone));
                    for (SetPrimitive& set : sets) {
                        JM_ASSIGN(w, apply_primitive(w, set));
                        out.push_back(std::move(set));
                    }
                    continue;
                }
                for (const OutgoingRef& ref : references_of(ro->data)) {
                    if (gone.count(ref.target) == 0) {
                        continue;
                    }
                    const RefFieldInfo& info = ref_field_info(ref.field);
                    if (info.on_delete == DeletePolicy::forbid) {
                        return core::fail(detail::referenced("plan_replace_items", ref.target, r));
                    }
                    if (info.on_delete == DeletePolicy::cascade) {
                        auto plan = plan_delete(w, r);
                        if (!plan) {
                            return core::fail(std::move(plan).error());
                        }
                        for (Primitive& p : *plan) {
                            JM_ASSIGN(w, apply_primitive(w, p));
                            out.push_back(std::move(p));
                        }
                        break;
                    }
                    if (ref.field == RefField::note_tie) {
                        SetPrimitive set{};
                        JM_ASSIGN(set, make_set(w, r, Property::note_tie_target, Id()));
                        JM_ASSIGN(w, apply_primitive(w, set));
                        out.push_back(std::move(set));
                    }
                }
            }
            out.push_back(std::move(replace));
            // T-M01-06d: retarget the spanner ends that named deleted notes
            // or events to the nearest surviving event (in the document
            // after the replacement), or delete the spanner (cascade).
            if (!retarget_later.empty()) {
                Score after = w;
                JM_ASSIGN(after, apply_primitive(w, out.back()));
                for (Id r : retarget_later) {
                    if (after.find(r) == nullptr) {
                        continue;
                    }
                    std::optional<SetPrimitive> moved;
                    JM_ASSIGN(moved, detail::spanner_retarget(w, after, r, gone));
                    std::vector<Primitive> steps;
                    if (moved) {
                        steps.push_back(std::move(*moved));
                    } else {
                        JM_ASSIGN(steps, plan_delete(after, r));
                    }
                    for (Primitive& p : steps) {
                        JM_ASSIGN(after, apply_primitive(after, p));
                        out.push_back(std::move(p));
                    }
                }
            }
            return out;
        });
}

} // namespace jubelle::model
