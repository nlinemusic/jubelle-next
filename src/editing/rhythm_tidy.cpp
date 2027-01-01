// The rhythm tidy (SPEC-021-R-075) with the bar-rest rule (R-065) and the
// deletion of cells that return to "voice 1 bar rest only" (R-201),
// T-M02-02.
#include "jubelle/editing/rhythm.h"

#include "rhythm_model.h"

#include <algorithm>
#include <map>

namespace jubelle::editing::rhythm {

using namespace detail;
using model::EventData;
using model::EventVariant;
using model::Primitive;
using model::Subtree;

namespace {

bool plain_data(const EventData& e) {
    return e.variant != EventVariant::chord && !e.explicit_duration && e.visible && !e.cue &&
           e.stem == model::StemChoice::automatic && e.beam == model::BeamMode{} &&
           e.feather == model::Feather::none && e.staff_shift == 0 && !e.rest_position &&
           e.tremolo == model::SingleTremolo{} && !e.colour && e.notes.empty() && e.grace_groups.empty() &&
           e.attachments.empty() && !e.generation_tag.is_valid();
}

// A rest or space item that may be merged or removed.
bool plain_item(const Score& after, const Subtree& sub) {
    if (sub.size() != 1) return false;
    const auto* e = std::get_if<EventData>(&sub.front().data);
    return e && plain_data(*e) && !referred(after, sub.front().id);
}

const EventData* event_of(const Subtree& sub) { return std::get_if<EventData>(&sub.front().data); }

bool same_cell(const CellContent& a, const CellContent& b) {
    if (a.present != b.present || a.voices.size() != b.voices.size()) return false;
    for (std::size_t i = 0; i < a.voices.size(); ++i)
        if (a.voices[i].id != b.voices[i].id || a.voices[i].items != b.voices[i].items) return false;
    return true;
}

// The pipeline has already replayed the preceding primitives to obtain
// StageContext::after. Use that snapshot instead of rebuilding the same
// document. Standalone callers still replay and check the primitives below.
core::Result<void, CommandFailure> tidy_applied(const Score& before, const Score& after,
                                                std::vector<Primitive>& primitives, const Options& o,
                                                const std::set<Id>& explicit_rests, bool all_explicit,
                                                std::optional<Score>* computed_after = nullptr) {
    return guarded<void>([&]() -> core::Result<void, CommandFailure> {
        // The voices and cells the core touched.
        std::set<Id> voices;
        for (const Primitive& p : primitives) {
            if (const auto* r = std::get_if<model::ReplaceItemsPrimitive>(&p)) voices.insert(r->voice);
            if (const auto* c = std::get_if<model::CreatePrimitive>(&p))
                for (const model::Object& obj : c->subtree)
                    if (std::holds_alternative<model::VoiceData>(obj.data)) voices.insert(obj.id);
        }
        std::set<Id> cells;
        for (Id v : voices)
            if (model::ObjectRef vo = after.find(v)) cells.insert(vo->parent);
        if (cells.empty()) {
            if (computed_after) computed_after->emplace(after);
            return {};
        }

        IdSource ids{after.allocator().next_value(), 0};
        std::map<Id, model::BarMap> maps;
        std::vector<CellContent> targets;
        bool changed = false;
        for (Id cell : cells) {
            model::ObjectRef co = after.find(cell);
            const auto* cd = co ? co->get_if<model::CellData>() : nullptr;
            model::ObjectRef tl = co ? after.find(co->parent) : nullptr;
            if (!cd || !tl) broken();
            const Id flow = tl->parent;
            auto mit = maps.find(flow);
            if (mit == maps.end()) {
                auto built = model::BarMap::build(after, flow);
                if (!built) throw ArithmeticError{built.error().code()};
                mit = maps.emplace(flow, std::move(built).value()).first;
            }
            const model::BarMap& bars = mit->second;
            const auto index = bars.index_of(cd->bar);
            if (!index) broken();
            const CellContent original = read_cell(after, co->parent, cd->bar);
            CellContent cc = original;
            const Hierarchy h = bar_hierarchy(after, bars, co->parent, *index);
            const Rational dur = bars.duration_of(*index);
            for (std::size_t vi = 0; vi < cc.voices.size();) {
                VoiceContent& v = cc.voices[vi];
                const bool touched = voices.count(v.id) != 0;
                const std::int64_t number = v.data.number;
                if (touched) {
                    // Item 1: runs of plain rests (or spaces) holding an
                    // implicit one are written again as one segment.
                    std::vector<Segment> segs;
                    Rational t;
                    bool any = false;
                    for (const Subtree& sub : v.items) {
                        const Id id = sub.front().id;
                        const Rational len = item_length(after, id, dur);
                        const EventData* e = event_of(sub);
                        const bool candidate = e && plain_item(after, sub);
                        const SegmentKind kind = !e ? SegmentKind::atomic
                                                 : e->variant == EventVariant::chord ? SegmentKind::sound
                                                 : e->variant == EventVariant::rest  ? SegmentKind::rest
                                                                                     : SegmentKind::space;
                        bool implicit = false;
                        if (candidate && !all_explicit && !explicit_rests.count(id)) {
                            const auto* old = data_of<EventData>(before, id);
                            implicit = !old || old->value != e->value || old->bar_rest != e->bar_rest;
                        }
                        Segment* prev = segs.empty() ? nullptr : &segs.back();
                        if (candidate && prev && !prev->keep && prev->kind == kind) {
                            prev->events.push_back(id);
                            prev->length = add(prev->length, len);
                            prev->explicit_rest = prev->explicit_rest || implicit; // "has an implicit rest"
                        } else {
                            Segment g;
                            g.kind = kind;
                            g.onset = t;
                            g.length = len;
                            g.events = {id};
                            g.keep = !candidate;
                            g.explicit_rest = implicit;
                            segs.push_back(std::move(g));
                        }
                        t = add(t, len);
                    }
                    for (Segment& g : segs) {
                        if (!g.keep && !g.explicit_rest) g.keep = true; // no implicit rest: unchanged (item 2)
                        any = any || !g.keep;
                        g.explicit_rest = false;
                    }
                    if (any) {
                        const std::vector<Frame> frames{Frame{Rational(), dur, h, number == 1}};
                        auto written = notate_frames(after, segs, frames, o, ids, false);
                        v.items = std::move(written.front().items);
                    }
                    // Item 3: an empty secondary voice disappears.
                    if (number >= 2 && !all_explicit &&
                        std::all_of(v.items.begin(), v.items.end(), [&](const Subtree& sub) {
                            return plain_item(after, sub) && !explicit_rests.count(sub.front().id);
                        })) {
                        cc.voices.erase(cc.voices.begin() + static_cast<std::ptrdiff_t>(vi));
                        continue;
                    }
                }
                // R-065: a silent voice 1 is one bar rest (explicit rests too).
                if (number == 1 && !v.items.empty() &&
                    std::all_of(v.items.begin(), v.items.end(), [&](const Subtree& sub) {
                        const EventData* e = event_of(sub);
                        return e && e->variant == EventVariant::rest && plain_item(after, sub);
                    })) {
                    const EventData* first = event_of(v.items.front());
                    if (v.items.size() != 1 || !first->bar_rest) {
                        Subtree rest{v.items.front().front()};
                        auto& e = std::get<EventData>(rest.front().data);
                        e.bar_rest = true;
                        e.value = model::NoteValue{core::BaseValue::whole, 0};
                        v.items = {std::move(rest)};
                    }
                }
                ++vi;
            }
            // R-201: a cell back to "voice 1 bar rest only" is deleted.
            if (cc.voices.size() == 1 && cc.voices.front().data.number == 1 &&
                cc.voices.front().data.stem == model::StemChoice::automatic && cc.voices.front().items.size() == 1) {
                const Subtree& only = cc.voices.front().items.front();
                const EventData* e = event_of(only);
                if (e && e->bar_rest && e->variant == EventVariant::rest && plain_item(after, only)) {
                    cc.present = false;
                    cc.voices.clear();
                }
            }
            changed = changed || !same_cell(cc, original);
            targets.push_back(std::move(cc));
        }
        if (!changed) {
            if (computed_after) computed_after->emplace(after);
            return {};
        }

        // Rewrite the transaction: the core's structural primitives on these
        // cells give way to one diff from the state without them (R-202).
        std::set<Id> owned(cells.begin(), cells.end());
        for (Id cell : cells) {
            for (Id v : after.children(cell, Slot::cell_voices)) owned.insert(v);
            for (Id v : before.children(cell, Slot::cell_voices)) owned.insert(v);
        }
        std::vector<Primitive> rest;
        for (const Primitive& p : primitives) {
            if (const auto* r = std::get_if<model::ReplaceItemsPrimitive>(&p); r && owned.count(r->voice)) continue;
            if (const auto* c = std::get_if<model::CreatePrimitive>(&p);
                c && !c->subtree.empty() && owned.count(c->subtree.front().id))
                continue;
            if (const auto* d = std::get_if<model::DeletePrimitive>(&p); d && owned.count(d->id)) continue;
            rest.push_back(p);
        }
        std::vector<Primitive> out;
        try {
            Score cur = before;
            if (ids.used) push(cur, model::AllocateIdsPrimitive{ids.used}, out);
            for (const Primitive& p : rest) push(cur, p, out);
            auto copy = targets;
            emit(cur, copy, out);
            if (computed_after) computed_after->emplace(std::move(cur));
        } catch (const ArithmeticError&) {
            // Fallback: the tidy's diff after the core's primitives.
            out = primitives;
            Score cur = after;
            if (ids.used) push(cur, model::AllocateIdsPrimitive{ids.used}, out);
            emit(cur, targets, out);
            if (computed_after) computed_after->emplace(std::move(cur));
        }
        primitives = std::move(out);
        return {};
    });
}

} // namespace

core::Result<void, CommandFailure> tidy(const model::Score& before, std::vector<Primitive>& primitives,
                                        const Options& o, const std::set<Id>& explicit_rests,
                                        bool all_explicit) {
    return guarded<void>([&]() -> core::Result<void, CommandFailure> {
        auto applied = model::apply_all(before, primitives);
        if (!applied) return core::Unexpected<CommandFailure>(failure(applied.error().code()));
        return tidy_applied(before, *applied, primitives, o, explicit_rests, all_explicit);
    });
}

Stage tidy_stage(ExplicitRests explicit_rests) {
    return [rests_of = std::move(explicit_rests)](const StageContext& sc,
                                                       std::vector<Primitive>& primitives)
               -> core::Result<void, CommandFailure> {
        const std::set<Id> rests = rests_of ? rests_of(sc) : std::set<Id>{};
        auto all = sc.command.parameters.find(rests_explicit_parameter);
        const bool every = all != sc.command.parameters.end() && all->second == "all";
        return tidy_applied(sc.before, sc.after, primitives, Options::from_preferences(sc.command.preferences),
                            rests, every, sc.computed_after);
    };
}

} // namespace jubelle::editing::rhythm
