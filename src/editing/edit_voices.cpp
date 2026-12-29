// Editing existing music: voices (SPEC-021 section 9.4): move to voice,
// exchange voices and percussion "reset to default voice" (R-079), T-M02-05.
#include "edit_cores.h"

#include <algorithm>

namespace jubelle::editing::edit::detail {

using model::TupletData;

namespace {

constexpr std::int64_t voice_limit = 8; // [confirm] SPEC-001 Q-03: the usable maximum

bool silent_kept(const Score& s, const Segment& g) {
    if (g.absent) return true;
    if (g.kind != SegmentKind::rest && g.kind != SegmentKind::space) return false;
    return std::all_of(g.events.begin(), g.events.end(), [&](Id e) { return rd::plain_rest(s, e); });
}

SegmentKind fill_of(std::int64_t voice, const Preferences& prefs) {
    return voice == 1 || !prefs.input.secondary_fill_spaces ? SegmentKind::rest : SegmentKind::space;
}

// The segments of a bar's voice with [a, b) taken out (silent parts kept as
// free fill) and `insert` put in its place. Fails when something that is not
// silent overlaps [a, b).
std::optional<std::vector<Segment>> carve(const Score& s, const std::vector<Segment>& segs, Rational a, Rational b,
                                          SegmentKind fill, std::vector<Segment> insert, bool replace = false) {
    std::vector<Segment> out;
    for (const Segment& g : segs) {
        const Rational g0 = g.onset, g1 = add(g.onset, g.length);
        if (g1 <= a || g0 >= b) {
            out.push_back(g);
            continue;
        }
        if (replace && g0 >= a && g1 <= b) continue; // replaced whole
        if (!silent_kept(s, g)) return std::nullopt;
        const SegmentKind k = g.absent ? fill : g.kind;
        if (g0 < a) out.push_back(free_segment(k, g0, sub(a, g0)));
        if (g1 > b) out.push_back(free_segment(k, b, sub(g1, b)));
    }
    for (Segment& g : insert) out.push_back(std::move(g));
    std::stable_sort(out.begin(), out.end(), [](const Segment& x, const Segment& y) { return x.onset < y.onset; });
    return out;
}

CommandFailure occupied(const Score& s, const Place& p) {
    // "Voice 2 already has notes in bar 14, beat 3" (R-086).
    return located(precondition(Reason::no_target), s, p.flow, p.staff, p.onset);
}

// Moves a whole voice item (an event, or a tuplet with everything in it)
// to voice v of its cell (R-086 items 1 to 4), or merges a chord into the
// destination's chord of the same onset and length.
core::Result<std::vector<Id>, CommandFailure> move_whole(Score& cur, const Place& p, Id unit, std::int64_t v,
                                                         const Preferences& prefs, const rhythm::Options& o,
                                                         std::vector<Primitive>& out, std::vector<StepName>& messages) {
    using F = core::Unexpected<CommandFailure>;
    Bars bars;
    bars.reset(cur);
    const model::BarMap& bm = bars.of(p.flow);
    const Rational bar_start = bm.start_of(p.bar_index);
    const Rational u0 = unit == p.event ? p.onset : [&]() {
        for (const Item& it : items_of(cur, p.voice, bar_start, bm.duration_of(p.bar_index)))
            if (it.id == unit) return it.start;
        rd::broken();
    }();
    const Rational ulen = rd::item_length(cur, unit, bm.duration_of(p.bar_index));
    const Rational u1 = add(u0, ulen);
    auto src = bar_segments(cur, bm, p.timeline, p.bar_index, p.voice_number);
    auto dst = bar_segments(cur, bm, p.timeline, p.bar_index, v);
    // A chord of the same onset and length in the destination: merge (R-086 item 1).
    Id merge_into;
    for (const Segment& g : dst)
        if (!g.absent && g.kind == SegmentKind::sound && g.onset == u0 && g.length == ulen && g.events.size() == 1 && unit == p.event)
            merge_into = g.events.front();
    if (merge_into.is_valid()) {
        const auto* xd = rd::data_of<EventData>(cur, merge_into);
        const auto* ed = rd::data_of<EventData>(cur, p.event);
        if (!xd || !ed || xd->value != ed->value || ed->variant != EventVariant::chord) return F(occupied(cur, p));
        std::vector<Id> moving, duplicate;
        for (Id n : ed->notes) {
            const auto& nd = cur.find(n)->get<NoteData>();
            bool dup = false;
            for (Id x : xd->notes) {
                const auto& xn = cur.find(x)->get<NoteData>();
                if (nd.kind == model::PitchKind::pitched ? xn.pitch == nd.pitch && xn.kind == nd.kind
                                                          : xn.component == nd.component && xn.variant == nd.variant)
                    dup = true;
            }
            (dup ? duplicate : moving).push_back(n);
        }
        if (!duplicate.empty()) messages.push_back(StepName{"duplicate-pitches-dropped", {NameParam{"count", static_cast<std::int64_t>(duplicate.size()), false}}});
        // R-007: one note leaving alone keeps its ID (Move); otherwise copies.
        if (moving.size() == 1) {
            auto mv = model::make_move(cur, moving.front(), merge_into, Slot::event_notes, xd->notes.size());
            if (!mv) throw rd::ArithmeticError{mv.error().code()};
            push(cur, std::move(mv).value(), out);
        } else if (!moving.empty()) {
            rd::IdSource ids{cur.allocator().next_value(), 0};
            auto sub_x = model::subtree_of(cur, merge_into);
            if (!sub_x) rd::broken();
            Subtree tree = std::move(sub_x).value();
            std::vector<Object> extra;
            for (Id n : moving) {
                NoteData nd = cur.find(n)->get<NoteData>();
                nd.attachments.clear();
                nd.tie_target = Id();
                nd.laissez_vibrer = false;
                nd.tie_from_elsewhere = false;
                const Id fresh = ids.take();
                std::get<EventData>(tree.front().data).notes.push_back(fresh);
                extra.push_back(Object{fresh, merge_into, Slot::event_notes, nd});
            }
            push(cur, model::AllocateIdsPrimitive{ids.used}, out);
            tree.insert(tree.end(), extra.begin(), extra.end());
            replace_event(cur, merge_into, std::move(tree), out);
        }
        // The source chord is left empty: a rest (voice 1) or removed by the
        // tidy (secondary voices), R-086 item 2.
        Bars b2;
        b2.reset(cur);
        if (rd::data_of<EventData>(cur, p.event) && !rd::data_of<EventData>(cur, p.event)->notes.empty()) {
            std::set<Id> gone(rd::data_of<EventData>(cur, p.event)->notes.begin(), rd::data_of<EventData>(cur, p.event)->notes.end());
            auto sub_e = model::subtree_of(cur, p.event);
            Subtree tree;
            std::set<Id> dropped;
            for (const Object& ob : *sub_e) {
                if (gone.count(ob.id) || dropped.count(ob.parent)) {
                    dropped.insert(ob.id);
                    continue;
                }
                tree.push_back(ob);
            }
            std::get<EventData>(tree.front().data).notes.clear();
            replace_event(cur, p.event, std::move(tree), out);
        }
        // [confirm] R-086 item 5: the attachments stay with the event, which
        // becomes a rest; those a rest cannot carry are deleted (R-065).
        const auto* left = rd::data_of<EventData>(cur, p.event);
        if (left) {
            for (Id a : std::vector<Id>(left->attachments)) {
                const auto* ad = rd::data_of<model::AttachmentData>(cur, a);
                if (ad && !rest_may_carry(ad->content)) push_delete(cur, out, a);
            }
            for (Id g : std::vector<Id>(rd::data_of<EventData>(cur, p.event)->grace_groups)) {
                push_delete(cur, out, g);
                messages.push_back(StepName{"grace-notes-deleted", {}});
            }
            push_set(cur, out, p.event, model::Property::event_variant, EventVariant::rest);
            push_set(cur, out, p.event, model::Property::event_tremolo, model::SingleTremolo{});
        }
        return std::vector<Id>{merge_into};
    }
    auto dst_new = carve(cur, dst, u0, u1, fill_of(v, prefs), {kept(Item{unit, u0, ulen, rd::data_of<EventData>(cur, unit) ? SegmentKind::sound : SegmentKind::atomic})});
    if (!dst_new) return F(occupied(cur, p));
    if (const auto* ue = rd::data_of<EventData>(cur, unit)) {
        for (Segment& g : *dst_new)
            if (!g.events.empty() && g.events.front() == unit)
                g.kind = ue->variant == EventVariant::chord ? SegmentKind::sound : ue->variant == EventVariant::rest ? SegmentKind::rest : SegmentKind::space;
    }
    std::vector<Segment> src_new;
    for (const Segment& g : src) {
        if (!g.events.empty() && g.events.front() == unit) src_new.push_back(free_segment(fill_of(p.voice_number, prefs), u0, ulen));
        else src_new.push_back(g);
    }
    std::vector<VoicePlan> plans{VoicePlan{p.flow, p.staff, p.voice_number, p.bar_index, p.bar_index, std::move(src_new)},
                                 VoicePlan{p.flow, p.staff, v, p.bar_index, p.bar_index, std::move(dst_new).value()}};
    write_plans(cur, bm, plans, o, out);
    return std::vector<Id>{unit};
}

// Moves some notes of a chord to voice v (a new event of the same value at
// the same onset): one note keeps its ID (Move into the new event), several
// are copied with fresh IDs (R-007).
core::Result<std::vector<Id>, CommandFailure> move_notes(Score& cur, const Place& p, const std::vector<Id>& notes, std::int64_t v,
                                                         const Preferences& prefs, const rhythm::Options& o,
                                                         std::vector<Primitive>& out) {
    using F = core::Unexpected<CommandFailure>;
    Bars bars;
    bars.reset(cur);
    const model::BarMap& bm = bars.of(p.flow);
    const auto* ed = rd::data_of<EventData>(cur, p.event);
    auto typed = core::NotatedValue::make(ed->value.base, static_cast<int>(ed->value.dots));
    if (!typed) rd::broken();
    auto dst = bar_segments(cur, bm, p.timeline, p.bar_index, v);
    // A chord of the same onset and length in the destination: merged into
    // (R-086 item 1); duplicates of a spelled pitch are dropped (R-041).
    for (const Segment& g : dst) {
        if (g.absent || g.kind != SegmentKind::sound || g.onset != p.onset || g.length != p.length || g.events.size() != 1) continue;
        const Id into = g.events.front();
        const auto* xd = rd::data_of<EventData>(cur, into);
        if (!xd || xd->value != ed->value) break;
        std::vector<Id> moving;
        for (Id n : notes) {
            const auto& nd = cur.find(n)->get<NoteData>();
            const bool dup = std::any_of(xd->notes.begin(), xd->notes.end(), [&](Id x) {
                const auto& xn = cur.find(x)->get<NoteData>();
                return nd.kind == model::PitchKind::pitched ? xn.kind == nd.kind && xn.pitch == nd.pitch
                                                            : xn.component == nd.component && xn.variant == nd.variant;
            });
            if (!dup) moving.push_back(n);
        }
        if (moving.size() == 1) {
            auto mv = model::make_move(cur, moving.front(), into, Slot::event_notes, xd->notes.size());
            if (!mv) throw rd::ArithmeticError{mv.error().code()};
            push(cur, std::move(mv).value(), out);
        } else if (!moving.empty()) {
            rd::IdSource ids{cur.allocator().next_value(), 0};
            auto sub_x = model::subtree_of(cur, into);
            if (!sub_x) rd::broken();
            Subtree tree = std::move(sub_x).value();
            std::vector<Object> extra;
            for (Id n : moving) {
                NoteData nd = cur.find(n)->get<NoteData>();
                nd.attachments.clear();
                nd.tie_target = Id();
                nd.laissez_vibrer = false;
                nd.tie_from_elsewhere = false;
                const Id fresh = ids.take();
                std::get<EventData>(tree.front().data).notes.push_back(fresh);
                extra.push_back(Object{fresh, into, Slot::event_notes, nd});
            }
            push(cur, model::AllocateIdsPrimitive{ids.used}, out);
            tree.insert(tree.end(), extra.begin(), extra.end());
            replace_event(cur, into, std::move(tree), out);
        }
        std::set<Id> gone;
        for (Id n : notes)
            if (rd::data_of<NoteData>(cur, n) && cur.find(n)->parent == p.event) gone.insert(n);
        if (!gone.empty()) {
            auto sub_e = model::subtree_of(cur, p.event);
            Subtree tree;
            std::set<Id> dropped;
            for (const Object& ob : *sub_e) {
                if (gone.count(ob.id) || dropped.count(ob.parent)) {
                    dropped.insert(ob.id);
                    continue;
                }
                tree.push_back(ob);
            }
            auto& tn = std::get<EventData>(tree.front().data).notes;
            tn.erase(std::remove_if(tn.begin(), tn.end(), [&](Id x) { return gone.count(x) > 0; }), tn.end());
            replace_event(cur, p.event, std::move(tree), out);
        }
        return std::vector<Id>{into};
    }
    Segment w = free_segment(notes.size() == 1 ? SegmentKind::rest : SegmentKind::sound, p.onset, p.length);
    w.typed = *typed;
    w.explicit_rest = true;
    if (notes.size() > 1) {
        for (Id n : notes) {
            NoteData nd = cur.find(n)->get<NoteData>();
            nd.attachments.clear();
            nd.tie_target = Id();
            nd.laissez_vibrer = false;
            nd.tie_from_elsewhere = false;
            w.notes.push_back(nd);
        }
    }
    auto dst_new = carve(cur, dst, p.onset, add(p.onset, p.length), fill_of(v, prefs), {w});
    if (!dst_new) return F(occupied(cur, p));
    std::vector<VoicePlan> plans{VoicePlan{p.flow, p.staff, v, p.bar_index, p.bar_index, std::move(dst_new).value()}};
    write_plans(cur, bm, plans, o, out);
    // The new event.
    auto made = id::event_at(cur, bm, p.timeline, v, p.onset);
    if (!made || !made->id.is_valid()) rd::broken();
    if (notes.size() == 1) {
        push_set(cur, out, made->id, model::Property::event_variant, EventVariant::chord);
        auto mv = model::make_move(cur, notes.front(), made->id, Slot::event_notes, 0);
        if (!mv) throw rd::ArithmeticError{mv.error().code()};
        push(cur, std::move(mv).value(), out);
    } else {
        std::set<Id> gone(notes.begin(), notes.end());
        auto sub_e = model::subtree_of(cur, p.event);
        Subtree tree;
        std::set<Id> dropped;
        for (const Object& ob : *sub_e) {
            if (gone.count(ob.id) || dropped.count(ob.parent)) {
                dropped.insert(ob.id);
                continue;
            }
            tree.push_back(ob);
        }
        auto& tn = std::get<EventData>(tree.front().data).notes;
        tn.erase(std::remove_if(tn.begin(), tn.end(), [&](Id x) { return gone.count(x) > 0; }), tn.end());
        replace_event(cur, p.event, std::move(tree), out);
    }
    return std::vector<Id>{made->id};
}

struct MoveRequest {
    Id event;
    std::vector<Id> notes; // empty: the whole event
    std::int64_t voice;
};

core::Result<std::vector<Id>, CommandFailure> run_moves(Score& cur, std::vector<MoveRequest> requests, const std::set<Id>& whole_events,
                                                        const Preferences& prefs, const rhythm::Options& o,
                                                        std::vector<Primitive>& out, std::vector<StepName>& messages) {
    using F = core::Unexpected<CommandFailure>;
    std::vector<Id> result;
    std::set<Id> moved_units;
    for (const MoveRequest& r : requests) {
        if (r.voice < 1 || r.voice > voice_limit) return F(precondition(Reason::voice_limit));
        Bars bars;
        bars.reset(cur);
        auto p = place_of(cur, bars, r.event);
        if (!p || p->grace) continue;
        if (p->voice_number == r.voice) continue;
        const auto* ed = rd::data_of<EventData>(cur, r.event);
        if (!ed) continue;
        if (!r.notes.empty() && r.notes.size() < ed->notes.size()) {
            if (!p->tuplets.empty() || p->container != p->voice) return F(located(precondition(Reason::splits_atomic), cur, p->flow, p->staff, p->onset));
            auto m = move_notes(cur, *p, r.notes, r.voice, prefs, o, out);
            if (!m) return F(m.error());
            result.insert(result.end(), m->begin(), m->end());
            continue;
        }
        Id unit = r.event;
        if (p->root != r.event) {
            // A tuplet member: the whole tuplet must be moved (R-086 item 3).
            std::vector<Id> members;
            std::vector<Id> stack{p->root};
            while (!stack.empty()) {
                const Id x = stack.back();
                stack.pop_back();
                if (rd::data_of<EventData>(cur, x)) {
                    members.push_back(x);
                    continue;
                }
                const Slot slot = rd::data_of<TupletData>(cur, x) ? Slot::tuplet_items : Slot::tremolo_items;
                for (Id y : cur.children(x, slot)) stack.push_back(y);
            }
            const bool all = std::all_of(members.begin(), members.end(), [&](Id m) {
                const auto* md = rd::data_of<EventData>(cur, m);
                return whole_events.count(m) || (md && md->variant != EventVariant::chord);
            });
            if (!all) return F(located(precondition(Reason::splits_atomic), cur, p->flow, p->staff, p->onset));
            unit = p->root;
            if (moved_units.count(unit)) continue;
        }
        moved_units.insert(unit);
        auto m = move_whole(cur, *p, unit, r.voice, prefs, o, out, messages);
        if (!m) return F(m.error());
        result.insert(result.end(), m->begin(), m->end());
    }
    return result;
}

Selection list_of(const std::vector<Id>& ids) {
    Selection s;
    if (ids.empty()) return s;
    s.kind = ids.size() == 1 ? SelectionKind::single : SelectionKind::list;
    s.ids = ids;
    return s;
}

} // namespace

Out move_to_voice(const CommandContext& c) {
    return guarded_out([&]() -> Out {
        const Score& s = c.snapshot;
        std::int64_t v = 0;
        if (!param_int(c, "voice", v)) return Fail(precondition());
        if (v < 1 || v > voice_limit) return Fail(precondition(Reason::voice_limit));
        Bars bars;
        bars.reset(s);
        std::vector<MoveRequest> requests;
        std::set<Id> whole;
        std::map<Id, std::vector<Id>> partial;
        if (c.selection.kind == SelectionKind::range) {
            for (Id ev : selected_events(s, bars, c.selection)) whole.insert(ev);
        } else if (c.selection.kind == SelectionKind::single || c.selection.kind == SelectionKind::list) {
            for (Id x : c.selection.ids) {
                model::ObjectRef o = s.find(x);
                if (!o) continue;
                if (o->get_if<NoteData>() && is_event(s, o->parent) && !is_grace_event(s, o->parent)) partial[o->parent].push_back(x);
                else if (o->get_if<EventData>() && !is_grace_event(s, x)) whole.insert(x);
                else if (o->get_if<TupletData>()) {
                    for (Id e : selected_events(s, bars, input::select_single(x))) whole.insert(e);
                }
            }
        }
        for (auto& [ev, notes] : partial)
            if (notes.size() >= s.find(ev)->get<EventData>().notes.size()) whole.insert(ev);
        // In time order.
        std::vector<std::pair<Rational, MoveRequest>> ordered;
        for (Id ev : whole)
            if (auto p = place_of(s, bars, ev)) ordered.push_back({p->onset, MoveRequest{ev, {}, v}});
        for (auto& [ev, notes] : partial)
            if (!whole.count(ev))
                if (auto p = place_of(s, bars, ev)) ordered.push_back({p->onset, MoveRequest{ev, notes, v}});
        std::stable_sort(ordered.begin(), ordered.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
        if (ordered.empty()) return Fail(precondition(Reason::no_target));
        for (auto& o : ordered) requests.push_back(o.second);
        const Preferences prefs = Preferences::from_preferences(c.preferences);
        const rhythm::Options o = rhythm::Options::from_preferences(c.preferences);
        Score cur = s;
        std::vector<Primitive> prims;
        std::vector<StepName> messages;
        auto r = run_moves(cur, requests, whole, prefs, o, prims, messages);
        if (!r) return Fail(r.error());
        Proposal p = proposal(c, std::move(prims), c.selection.kind == SelectionKind::range ? c.selection : list_of(*r), "move-to-voice");
        p.messages = std::move(messages);
        return p;
    });
}

Out reset_default_voice(const CommandContext& c) {
    return guarded_out([&]() -> Out {
        const Score& s = c.snapshot;
        Bars bars;
        bars.reset(s);
        std::vector<MoveRequest> requests;
        std::set<Id> whole;
        for (Id ev : selected_events(s, bars, c.selection)) {
            auto p = place_of(s, bars, ev);
            const auto* ed = rd::data_of<EventData>(s, ev);
            if (!p || p->grace || !ed || ed->variant != EventVariant::chord) continue;
            const auto* sd = rd::data_of<model::StaffData>(s, p->staff);
            if (!sd || sd->type.kind != model::StaffKind::percussion) continue;
            std::map<std::int64_t, std::vector<Id>> by_voice;
            for (Id n : ed->notes) {
                const auto* nd = rd::data_of<NoteData>(s, n);
                const auto* comp = nd ? rd::data_of<model::DrumComponentData>(s, nd->component) : nullptr;
                by_voice[comp ? comp->default_voice : p->voice_number].push_back(n);
            }
            for (auto& [v, notes] : by_voice) {
                if (v == p->voice_number) continue;
                if (notes.size() == ed->notes.size()) {
                    whole.insert(ev);
                    requests.push_back(MoveRequest{ev, {}, v});
                } else {
                    requests.push_back(MoveRequest{ev, notes, v});
                }
            }
        }
        const Preferences prefs = Preferences::from_preferences(c.preferences);
        const rhythm::Options o = rhythm::Options::from_preferences(c.preferences);
        Score cur = s;
        std::vector<Primitive> prims;
        std::vector<StepName> messages;
        auto r = run_moves(cur, requests, whole, prefs, o, prims, messages);
        if (!r) return Fail(r.error());
        Proposal p = proposal(c, std::move(prims), c.selection, "reset-to-default-voice");
        p.messages = std::move(messages);
        return p;
    });
}

Out exchange_voices(const CommandContext& c) {
    return guarded_out([&]() -> Out {
        const Score& s = c.snapshot;
        std::int64_t a = 1, b = 2;
        if (!param(c, "first").empty() && !param_int(c, "first", a)) return Fail(precondition());
        if (!param(c, "second").empty() && !param_int(c, "second", b)) return Fail(precondition());
        if (a < 1 || b < 1 || a > voice_limit || b > voice_limit) return Fail(precondition(Reason::voice_limit));
        if (a == b) return Fail(precondition());
        if (a > b) std::swap(a, b);
        Bars bars;
        bars.reset(s);
        auto sp = span_of(s, bars, c.selection);
        if (!sp) return Fail(precondition(Reason::no_target));
        const model::BarMap& bm = bars.of(sp->flow);
        const Preferences prefs = Preferences::from_preferences(c.preferences);
        const rhythm::Options o = rhythm::Options::from_preferences(c.preferences);
        const std::size_t first = id::bar_index(bm, sp->start), last = id::bar_index(bm, sp->end, true);
        std::vector<VoicePlan> plans;
        for (Id staff : sp->staves) {
            const Id timeline = rd::find_timeline(s, sp->flow, staff);
            if (!timeline.is_valid()) continue;
            for (std::size_t bi = first; bi <= last; ++bi) {
                const Rational b0 = std::max(sp->start, bm.start_of(bi));
                const Rational b1 = std::min(sp->end, add(bm.start_of(bi), bm.duration_of(bi)));
                auto sa = bar_segments(s, bm, timeline, bi, a);
                auto sb = bar_segments(s, bm, timeline, bi, b);
                const bool absent_a = sa.size() == 1 && sa.front().absent, absent_b = sb.size() == 1 && sb.front().absent;
                if (absent_a && absent_b) continue;
                // The range boundaries must be event boundaries in both voices
                // (silent items may be divided), R-087.
                std::vector<Segment> in_a, in_b;
                auto inside = [&](const std::vector<Segment>& segs, std::int64_t to_voice, std::vector<Segment>& got) -> bool {
                    for (const Segment& g : segs) {
                        const Rational g0 = g.onset, g1 = add(g.onset, g.length);
                        if (g1 <= b0 || g0 >= b1) continue;
                        if (silent_kept(s, g)) {
                            got.push_back(free_segment(to_voice == 1 ? SegmentKind::rest : (g.absent ? fill_of(to_voice, prefs) : g.kind),
                                                       std::max(g0, b0), sub(std::min(g1, b1), std::max(g0, b0))));
                            continue;
                        }
                        if (g0 < b0 || g1 > b1) return false;
                        Segment k = g;
                        if (to_voice == 1 && k.kind == SegmentKind::space) k = free_segment(SegmentKind::rest, g0, g.length);
                        got.push_back(std::move(k));
                    }
                    return true;
                };
                if (!inside(sa, b, in_a) || !inside(sb, a, in_b))
                    return Fail(located(precondition(Reason::splits_atomic), s, sp->flow, staff, b0));
                auto na = carve(s, sa, b0, b1, fill_of(a, prefs), in_b, true);
                auto nb = carve(s, sb, b0, b1, fill_of(b, prefs), in_a, true);
                if (!na || !nb) return Fail(located(precondition(Reason::splits_atomic), s, sp->flow, staff, b0));
                // A voice that ends up silent in a bar where it was absent stays absent.
                auto all_free = [&](const std::vector<Segment>& v) {
                    return std::all_of(v.begin(), v.end(), [&](const Segment& g) {
                        return g.absent || (!g.keep && (g.kind == SegmentKind::rest || g.kind == SegmentKind::space) && g.events.empty());
                    });
                };
                if (absent_b && all_free(*nb)) nb = std::vector<Segment>{absent_segment(b, bm.start_of(bi), bm.duration_of(bi))};
                plans.push_back(VoicePlan{sp->flow, staff, a, bi, bi, std::move(na).value()});
                plans.push_back(VoicePlan{sp->flow, staff, b, bi, bi, std::move(nb).value()});
            }
        }
        if (plans.empty()) return Fail(precondition(Reason::no_target));
        Score cur = s;
        std::vector<Primitive> prims;
        write_plans(cur, bm, plans, o, prims);
        // Voice-scoped staff attachments swap their voices with the content (R-087).
        for (Id staff : sp->staves) {
            const Id timeline = rd::find_timeline(cur, sp->flow, staff);
            if (!timeline.is_valid()) continue;
            const auto list = cur.children(timeline, Slot::timeline_attachments);
            for (Id at : std::vector<Id>(list.begin(), list.end())) {
                const auto* ad = rd::data_of<model::AttachmentData>(cur, at);
                if (!ad || !ad->voice || (*ad->voice != a && *ad->voice != b)) continue;
                auto t = bm.flow_time(ad->position);
                if (!t || *t < sp->start || *t >= sp->end) continue;
                push_set(cur, prims, at, model::Property::attachment_voice, std::optional<std::int64_t>(*ad->voice == a ? b : a));
            }
        }
        return proposal(c, std::move(prims), c.selection, "exchange-voices");
    });
}

} // namespace jubelle::editing::edit::detail
