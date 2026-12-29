// Editing existing music: durations (SPEC-021 section 9.1), ties (9.6) and
// tuplets (9.7), T-M02-05.
#include "edit_cores.h"

#include <algorithm>

namespace jubelle::editing::edit::detail {

using model::NoteValue;
using model::TupletData;

namespace {

SegmentKind kind_of_event(const EventData& e) {
    return e.variant == EventVariant::chord ? SegmentKind::sound
           : e.variant == EventVariant::rest ? SegmentKind::rest
                                             : SegmentKind::space;
}

// Whether every event of a chain lies in one container.
bool one_container(const Score& s, const std::vector<Id>& chain) {
    if (chain.empty()) return false;
    const Id p = s.find(chain.front())->parent;
    return std::all_of(chain.begin(), chain.end(), [&](Id e) { return s.find(e)->parent == p; });
}

Rational chain_length(const Score& s, const std::vector<Id>& chain, Rational bar_duration) {
    Rational t;
    for (Id e : chain) t = add(t, rd::item_length(s, e, bar_duration));
    return t;
}

} // namespace

// --- Set duration (R-078, R-079 dots) ------------------------------------------------------

core::Result<std::size_t, CommandFailure> set_duration_of(Score& cur, Id event, NoteValue value,
                                                         const Preferences& prefs, const rhythm::Options& o,
                                                         std::vector<Primitive>& out, std::vector<StepName>& messages,
                                                         Id* first_out) {
    Bars bars;
    bars.reset(cur);
    auto pe = place_of(cur, bars, event);
    if (!pe || pe->grace) return core::Unexpected<CommandFailure>(precondition(Reason::no_target));
    const auto* ed = rd::data_of<EventData>(cur, event);
    if (!ed) return core::Unexpected<CommandFailure>(precondition(Reason::no_target));
    if (rd::data_of<model::TremoloData>(cur, pe->container))
        return core::Unexpected<CommandFailure>(located(precondition(Reason::splits_atomic), cur, pe->flow, pe->staff, pe->onset));
    std::vector<Id> chain = ed->variant == EventVariant::chord ? chain_of(cur, event) : std::vector<Id>{event};
    if (!one_container(cur, chain)) chain = {event};
    const Id first = chain.front();
    if (first_out) *first_out = first;
    auto pf = place_of(cur, bars, first);
    if (!pf) rd::broken();
    const auto* fd = rd::data_of<EventData>(cur, first);
    if (fd->explicit_duration || fd->tremolo != model::SingleTremolo{})
        return core::Unexpected<CommandFailure>(located(precondition(Reason::not_notatable), cur, pf->flow, pf->staff, pf->onset));
    auto typed = core::NotatedValue::make(value.base, static_cast<int>(value.dots));
    if (!typed) return core::Unexpected<CommandFailure>(precondition(Reason::not_notatable));
    Rational d = typed->plain_duration();
    const model::BarMap& bm = bars.of(pf->flow);
    const Rational old_len = chain_length(cur, chain, bm.duration_of(pf->bar_index));
    Segment written;
    written.kind = kind_of_event(*fd);
    written.events = chain;
    written.explicit_rest = written.kind == SegmentKind::rest;
    written.typed = *typed;
    std::size_t over = 0;
    const SegmentKind fill = pf->voice_number == 1 || !prefs.input.secondary_fill_spaces ? SegmentKind::rest : SegmentKind::space;
    if (pf->container == pf->voice) {
        const Rational t = pf->onset;
        if (add(t, d) > bm.length()) {
            // R-029 item 5 (end of the flow): shortened and reported.
            d = sub(bm.length(), t);
            written.typed.reset();
            messages.push_back(StepName{"duration-shortened-to-fit-last-bar", {}});
        }
        written.onset = t;
        written.length = d;
        written.cut_tie = d != old_len;
        const rhythm::VoiceRef vr{pf->flow, pf->staff, pf->voice_number};
        auto stream = stream_for(cur, bm, vr, pf->bar_index, t, add(t, d));
        if (!stream) return core::Unexpected<CommandFailure>(stream.error());
        auto dur_at = [&](Rational at) { return bm.duration_of(id::bar_index(bm, at)); };
        auto segs = overwrite(cur, stream->segments, dur_at, t, add(t, d), {written}, fill, &over);
        if (!segs) return core::Unexpected<CommandFailure>(located(segs.error(), cur, pf->flow, pf->staff, t));
        std::vector<VoicePlan> plans{VoicePlan{pf->flow, pf->staff, pf->voice_number, stream->first_bar, stream->last_bar, std::move(segs).value()}};
        write_plans(cur, bm, plans, o, out);
    } else {
        const auto* td = rd::data_of<TupletData>(cur, pf->container);
        const Rational content = times(rd::checked(model::plain_duration(td->unit)), td->actual);
        const Rational t = pf->local_onset;
        if (add(t, d) > content) {
            // R-078 / R-051: shortened to fit the tuplet, and the user told.
            d = sub(content, t);
            written.typed.reset();
            messages.push_back(StepName{"duration-shortened-to-fit-tuplet", {}});
        }
        written.onset = t;
        written.length = d;
        written.cut_tie = d != old_len;
        std::vector<Segment> stream;
        rd::append_items(cur, td->items, Rational(), content, stream);
        rd::mark_fixed(cur, stream);
        auto segs = overwrite(cur, stream, [&](Rational) { return content; }, t, add(t, d), {written}, SegmentKind::rest, &over);
        if (!segs) return core::Unexpected<CommandFailure>(located(segs.error(), cur, pf->flow, pf->staff, pf->onset));
        rewrite_container(cur, bars, pf->container, std::move(segs).value(), o, out);
    }
    return over;
}

Out set_durations(const CommandContext& c, const std::function<std::optional<NoteValue>(const EventData&)>& value_for,
                  const std::string& name) {
    return guarded_out([&]() -> Out {
        const Score& s = c.snapshot;
        Bars bars;
        bars.reset(s);
        const auto events = selected_events(s, bars, c.selection);
        // R-078: per voice, from the last event to the first.
        struct Target {
            Id event;
            Id voice;
            Rational onset;
            NoteValue value;
        };
        std::vector<Target> targets;
        for (Id ev : events) {
            auto p = place_of(s, bars, ev);
            const auto* ed = rd::data_of<EventData>(s, ev);
            if (!p || p->grace || !ed) continue;
            auto v = value_for(*ed);
            if (!v) continue;
            targets.push_back(Target{ev, p->voice, p->onset, *v});
        }
        if (targets.empty()) return Fail(precondition(Reason::no_target));
        std::stable_sort(targets.begin(), targets.end(), [](const Target& a, const Target& b) {
            if (a.voice != b.voice) return a.voice < b.voice;
            return a.onset > b.onset;
        });
        const Preferences prefs = Preferences::from_preferences(c.preferences);
        const rhythm::Options o = rhythm::Options::from_preferences(c.preferences);
        Score cur = s;
        std::vector<Primitive> prims;
        std::vector<StepName> messages;
        std::vector<Id> firsts;
        std::size_t overwritten = 0;
        for (const Target& t : targets) {
            if (!rd::data_of<EventData>(cur, t.event)) continue; // overwritten by a later step
            Id first;
            auto r = set_duration_of(cur, t.event, t.value, prefs, o, prims, messages, &first);
            if (!r) return Fail(r.error());
            overwritten += *r;
            if (rd::data_of<EventData>(cur, first)) firsts.push_back(first);
        }
        if (overwritten) messages.push_back(StepName{"notes-overwritten", {NameParam{"count", static_cast<std::int64_t>(overwritten), false}}});
        Selection after = c.selection;
        if (c.selection.kind != SelectionKind::range) {
            std::reverse(firsts.begin(), firsts.end());
            after = firsts.size() == 1 ? input::select_single(firsts.front()) : Selection{};
            if (firsts.size() > 1) {
                after.kind = SelectionKind::list;
                after.ids = firsts;
            }
        }
        Proposal p = proposal(c, std::move(prims), after, name);
        p.messages = std::move(messages);
        return p;
    });
}

// --- Halve and double (R-079) -------------------------------------------------------------

namespace {

std::optional<core::BaseValue> scaled_base(core::BaseValue b, bool halve) {
    const int i = static_cast<int>(b) + (halve ? 1 : -1);
    if (i < static_cast<int>(core::BaseValue::maxima) || i > static_cast<int>(core::BaseValue::n1024th)) return std::nullopt;
    return static_cast<core::BaseValue>(i);
}

// Scales a tuplet's unit and every value inside it (R-079: "tuplets are
// scaled by changing their unit value").
bool scale_tuplet(Score& cur, Id item, bool halve, std::vector<Primitive>& out) {
    if (const auto* td = rd::data_of<TupletData>(cur, item)) {
        auto b = scaled_base(td->unit.base, halve);
        if (!b) return false;
        const std::vector<Id> items = td->items;
        push_set(cur, out, item, model::Property::tuplet_unit, NoteValue{*b, td->unit.dots});
        for (Id x : items)
            if (!scale_tuplet(cur, x, halve, out)) return false;
        return true;
    }
    if (const auto* tr = rd::data_of<model::TremoloData>(cur, item)) {
        const std::vector<Id> items = tr->items;
        for (Id x : items)
            if (!scale_tuplet(cur, x, halve, out)) return false;
        return true;
    }
    const auto* ed = rd::data_of<EventData>(cur, item);
    if (!ed) return false;
    auto b = scaled_base(ed->value.base, halve);
    if (!b || ed->explicit_duration) return false;
    push_set(cur, out, item, model::Property::event_value, NoteValue{*b, ed->value.dots});
    return true;
}

} // namespace

Out halve_double(const CommandContext& c, bool halve) {
    return guarded_out([&]() -> Out {
        const Score& s = c.snapshot;
        Bars bars;
        bars.reset(s);
        auto sp = span_of(s, bars, c.selection);
        if (!sp) return Fail(precondition(Reason::no_target));
        const model::BarMap& bm = bars.of(sp->flow);
        const Preferences prefs = Preferences::from_preferences(c.preferences);
        const rhythm::Options o = rhythm::Options::from_preferences(c.preferences);
        const Rational s0 = sp->start, len = sub(sp->end, sp->start);
        Rational e1 = halve ? sp->end : add(s0, times(len, 2));
        std::vector<StepName> messages;
        if (e1 > bm.length()) {
            e1 = bm.length();
            messages.push_back(StepName{"duration-shortened-to-fit-last-bar", {}});
        }
        const Rational factor = halve ? rat(1, 2) : rat(2);
        const std::size_t first = id::bar_index(bm, s0);
        Score cur = s;
        std::vector<Primitive> prims;
        std::vector<VoicePlan> plans;
        auto dur_at = [&](Rational at) { return bm.duration_of(id::bar_index(bm, at)); };
        for (Id staff : sp->staves) {
            const Id timeline = rd::find_timeline(s, sp->flow, staff);
            if (!timeline.is_valid()) continue;
            std::set<std::int64_t> voices{1};
            for (std::size_t bi = first; bi <= id::bar_index(bm, e1, true); ++bi)
                for (Id v : s.children(rd::find_cell(s, timeline, bm.bar_at(bi)), Slot::cell_voices))
                    voices.insert(s.find(v)->get<model::VoiceData>().number);
            for (std::int64_t voice : voices) {
                const rhythm::VoiceRef vr{sp->flow, staff, voice};
                auto stream = stream_for(s, bm, vr, first, s0, e1);
                if (!stream) return Fail(stream.error());
                std::vector<Segment> written;
                bool any = false;
                for (const Segment& g : stream->segments) {
                    const Rational g1 = add(g.onset, g.length);
                    if (g1 <= s0 || g.onset >= sp->end) continue;
                    const bool silent = g.absent || ((g.kind == SegmentKind::rest || g.kind == SegmentKind::space) && !g.keep);
                    if ((g.onset < s0 || g1 > sp->end) && !silent)
                        return Fail(located(precondition(Reason::splits_atomic), s, sp->flow, staff, g.onset < s0 ? s0 : sp->end));
                    const Rational a = std::max(g.onset, s0), b = std::min(g1, sp->end);
                    Segment w = g;
                    w.onset = add(s0, mul(sub(a, s0), factor));
                    w.length = mul(sub(b, a), factor);
                    w.typed.reset();
                    w.keep = false;
                    w.explicit_rest = false;
                    if (g.absent || silent) {
                        w = free_segment(voice == 1 || g.kind == SegmentKind::rest ? SegmentKind::rest : SegmentKind::space, w.onset, w.length);
                        if (g.absent && voice == 1) w.kind = SegmentKind::rest;
                    } else {
                        any = true;
                    }
                    if (g.kind == SegmentKind::atomic) {
                        for (Id item : g.events)
                            if (!scale_tuplet(cur, item, halve, prims))
                                return Fail(located(precondition(Reason::not_notatable), s, sp->flow, staff, g.onset));
                        w.keep = true;
                    } else if (g.kind == SegmentKind::sound) {
                        w.cut_tie = b == sp->end;
                    } else if (g.kind == SegmentKind::rest && !g.events.empty() && !rd::plain_rest(s, g.events.front())) {
                        // A rest that carries something keeps its ID at its new time.
                    } else if (!g.absent) {
                        w.events.clear();
                    }
                    if (w.onset >= e1) continue; // pushed past the end of the flow
                    if (add(w.onset, w.length) > e1) {
                        if (g.kind == SegmentKind::atomic) return Fail(located(precondition(Reason::splits_atomic), s, sp->flow, staff, g.onset));
                        w.length = sub(e1, w.onset);
                    }
                    written.push_back(std::move(w));
                }
                if (!any && voice != 1) continue;
                if (halve) {
                    const Rational tail = add(s0, mul(len, factor));
                    if (tail < sp->end)
                        written.push_back(free_segment(voice == 1 || !prefs.input.secondary_fill_spaces ? SegmentKind::rest : SegmentKind::space,
                                                       tail, sub(sp->end, tail)));
                }
                if (!any) continue;
                auto segs = overwrite(s, stream->segments, dur_at, s0, e1, std::move(written),
                                      voice == 1 || !prefs.input.secondary_fill_spaces ? SegmentKind::rest : SegmentKind::space);
                if (!segs) return Fail(located(segs.error(), s, sp->flow, staff, s0));
                // Kept and atomic segments must not cross a barline.
                for (const Segment& g : *segs) {
                    if (!(g.keep || g.kind == SegmentKind::atomic) || g.absent) continue;
                    const std::size_t bi = id::bar_index(bm, g.onset);
                    if (add(g.onset, g.length) > add(bm.start_of(bi), bm.duration_of(bi)))
                        return Fail(located(precondition(g.kind == SegmentKind::atomic ? Reason::tuplet_crosses_bar : Reason::splits_atomic),
                                            s, sp->flow, staff, g.onset));
                }
                plans.push_back(VoicePlan{sp->flow, staff, voice, stream->first_bar, stream->last_bar, std::move(segs).value()});
            }
        }
        if (plans.empty()) return Fail(precondition(Reason::no_target));
        write_plans(cur, bm, plans, o, prims);
        Proposal p = proposal(c, std::move(prims), c.selection, halve ? "halve-durations" : "double-durations");
        p.messages = std::move(messages);
        return p;
    });
}

// --- Ties (R-089) ---------------------------------------------------------------------------

Out remove_ties(const CommandContext& c) {
    return guarded_out([&]() -> Out {
        Bars bars;
        bars.reset(c.snapshot);
        Score cur = c.snapshot;
        std::vector<Primitive> prims;
        for (Id n : selected_notes(c.snapshot, bars, c.selection)) {
            push_set(cur, prims, n, model::Property::note_tie_target, Id());
            push_set(cur, prims, n, model::Property::note_laissez_vibrer, false);
        }
        return proposal(c, std::move(prims), c.selection, "remove-tie");
    });
}

// R-045's tie target of a note: a note of equal sound in the event of the
// same voice that starts where the note's event ends, else in another voice
// of the staff.
std::optional<Id> tie_target(const Score& s, Bars& bars, Id note) {
    const auto* nd = rd::data_of<NoteData>(s, note);
    if (!nd) return std::nullopt;
    auto pl = place_of(s, bars, s.find(note)->parent);
    if (!pl || pl->grace) return std::nullopt;
    const model::BarMap& bm = bars.of(pl->flow);
    const Rational end = add(pl->onset, pl->length);
    if (end >= bm.length()) return std::nullopt;
    std::vector<std::int64_t> order{pl->voice_number};
    for (std::int64_t v = 1; v <= 8; ++v)
        if (v != pl->voice_number) order.push_back(v);
    for (std::int64_t v : order) {
        auto ev = id::event_at(s, bm, pl->timeline, v, end);
        if (!ev || !ev->id.is_valid() || ev->tremolo) continue;
        for (Id tn : id::event_notes(s, ev->id)) {
            const auto* td = rd::data_of<NoteData>(s, tn);
            if (td && id::same_sound(*nd, *td) && !id::has_incoming_tie(s, tn)) return tn;
        }
    }
    return std::nullopt;
}

Out tie_selection(const CommandContext& c) {
    return guarded_out([&]() -> Out {
        const Score& s = c.snapshot;
        Bars bars;
        bars.reset(s);
        const auto events = selected_events(s, bars, c.selection);
        std::set<Id> inside(events.begin(), events.end());
        Score cur = s;
        std::vector<Primitive> prims;
        for (Id ev : events) {
            if (is_grace_event(s, ev)) continue;
            for (Id n : id::event_notes(s, ev)) {
                const auto* nd = rd::data_of<NoteData>(cur, n);
                if (!nd || nd->tie_target.is_valid() || nd->laissez_vibrer) continue;
                Bars b2;
                b2.reset(cur);
                auto target = tie_target(cur, b2, n);
                if (!target || !inside.count(cur.find(*target)->parent)) continue;
                push_set(cur, prims, n, model::Property::note_tie_target, *target);
            }
        }
        return proposal(c, std::move(prims), c.selection, "tie-selection");
    });
}

Out join_tied(const CommandContext& c) {
    return guarded_out([&]() -> Out {
        const Score& s = c.snapshot;
        Bars bars;
        bars.reset(s);
        const auto events = selected_events(s, bars, c.selection);
        std::set<Id> inside(events.begin(), events.end());
        const rhythm::Options o = rhythm::Options::from_preferences(c.preferences);
        Score cur = s;
        std::vector<Primitive> prims;
        std::set<Id> done;
        Selection after = c.selection;
        std::vector<Id> joined;
        for (Id ev : events) {
            if (done.count(ev) || !rd::data_of<EventData>(cur, ev)) continue;
            const auto chain = chain_of(cur, ev);
            for (Id x : chain) done.insert(x);
            if (chain.size() < 2 || !std::all_of(chain.begin(), chain.end(), [&](Id x) { return inside.count(x) > 0; }))
                continue;
            Bars b2;
            b2.reset(cur);
            auto pf = place_of(cur, b2, chain.front());
            auto pl = place_of(cur, b2, chain.back());
            if (!pf || !pl) continue;
            if (pf->container != pf->voice || pl->container != pl->voice) {
                // A chain inside one tuplet: regrouped in the tuplet's content.
                if (!one_container(cur, chain) || !rd::data_of<TupletData>(cur, pf->container)) continue;
                const auto* td = rd::data_of<TupletData>(cur, pf->container);
                const Rational content = times(rd::checked(model::plain_duration(td->unit)), td->actual);
                std::vector<Segment> stream;
                rd::append_items(cur, td->items, Rational(), content, stream);
                rd::mark_fixed(cur, stream);
                bool found = false;
                for (Segment& g : stream) {
                    const bool target = !g.events.empty() && g.events.front() == chain.front() && g.kind == SegmentKind::sound;
                    if (target && !g.keep && g.events.size() > 1) found = true;
                    g.keep = !(target && !g.keep);
                }
                if (!found) continue;
                rewrite_container(cur, b2, pf->container, std::move(stream), o, prims);
                joined.push_back(chain.front());
                continue;
            }
            const model::BarMap& bm = b2.of(pf->flow);
            auto stream = rhythm::read_stream(cur, bm, rhythm::VoiceRef{pf->flow, pf->staff, pf->voice_number}, pf->bar_index, pl->bar_index);
            if (!stream) return Fail(stream.error());
            bool found = false;
            for (Segment& g : stream->segments) {
                const bool target = !g.events.empty() && g.events.front() == chain.front() && g.kind == SegmentKind::sound;
                // [confirm] SPEC-021-R-007 moves non-attack attachments of
                // merged events; a chain whose later events carry anything
                // (marked fixed) is left as it is.
                if (target && !g.keep && g.events.size() > 1) found = true;
                g.keep = !(target && !g.keep);
            }
            if (!found) continue;
            std::vector<VoicePlan> plans{VoicePlan{pf->flow, pf->staff, pf->voice_number, stream->first_bar, stream->last_bar, std::move(stream->segments)}};
            write_plans(cur, bm, plans, o, prims);
            joined.push_back(chain.front());
        }
        if (c.selection.kind != SelectionKind::range && !joined.empty()) {
            after = Selection{};
            after.kind = joined.size() == 1 ? SelectionKind::single : SelectionKind::list;
            after.ids = joined;
        }
        return proposal(c, std::move(prims), after, "join-tied-notes");
    });
}

Out split_note(const CommandContext& c) {
    return guarded_out([&]() -> Out {
        const Score& s = c.snapshot;
        Bars bars;
        bars.reset(s);
        const auto events = selected_events(s, bars, c.selection);
        if (events.size() != 1) return Fail(precondition(Reason::no_target));
        const Id ev = events.front();
        const auto* ed = rd::data_of<EventData>(s, ev);
        auto pl = place_of(s, bars, ev);
        if (!ed || !pl || pl->grace || ed->variant != EventVariant::chord) return Fail(precondition(Reason::no_target));
        if (rd::data_of<model::TremoloData>(s, pl->container) || ed->explicit_duration || ed->tremolo != model::SingleTremolo{})
            return Fail(located(precondition(Reason::splits_atomic), s, pl->flow, pl->staff, pl->onset));
        // `at`: the split point, an offset from the event's start in its own
        // notated time (default: the middle).
        Rational at = div(pl->local_length, rat(2));
        if (auto a = param_rational(c, "at")) at = *a;
        if (at.sign() <= 0 || at >= pl->local_length) return Fail(located(precondition(Reason::no_target), s, pl->flow, pl->staff, pl->onset));
        const rhythm::Options o = rhythm::Options::from_preferences(c.preferences);
        Rational start, length;
        auto segs = container_segments(s, bars, pl->container, &start, &length);
        const Rational on = pl->local_onset, mid = add(on, at), end = add(on, pl->local_length);
        std::vector<Segment> out;
        std::vector<NoteData> copies;
        for (Id n : ed->notes) {
            NoteData nd = s.find(n)->get<NoteData>();
            nd.attachments.clear();
            nd.tie_target = Id();
            nd.laissez_vibrer = false;
            nd.tie_from_elsewhere = false;
            copies.push_back(nd);
        }
        for (Segment& g : segs) {
            if (g.events.empty() || g.events.front() != ev) {
                out.push_back(std::move(g));
                continue;
            }
            Segment a = free_segment(SegmentKind::sound, on, at);
            a.events = {ev};
            a.cut_tie = true;
            Segment b = free_segment(SegmentKind::sound, mid, sub(end, mid));
            b.notes = copies;
            out.push_back(std::move(a));
            out.push_back(std::move(b));
        }
        Score cur = s;
        std::vector<Primitive> prims;
        rewrite_container(cur, bars, pl->container, std::move(out), o, prims);
        // Ties: the first part to the second, the second's end to where the
        // note was tied (R-089, R-007: the outgoing tie goes to the last fragment).
        Id container = pl->container;
        if (!cur.find(container)) rd::broken();
        auto items = items_of(cur, container, start, length);
        auto ending = [&](Rational t) -> Id {
            for (const Item& it : items)
                if (add(it.start, it.length) == t && it.kind == SegmentKind::sound) return it.id;
            return Id();
        };
        auto starting = [&](Rational t) -> Id {
            for (const Item& it : items)
                if (it.start == t && it.kind == SegmentKind::sound) return it.id;
            return Id();
        };
        const Id a_last = ending(mid), b_first = starting(mid), b_last = ending(end);
        if (!a_last.is_valid() || !b_first.is_valid() || !b_last.is_valid()) rd::broken();
        const auto an = id::event_notes(cur, a_last), bn = id::event_notes(cur, b_first), ln = id::event_notes(cur, b_last);
        for (std::size_t j = 0; j < an.size() && j < bn.size(); ++j) push_set(cur, prims, an[j], model::Property::note_tie_target, bn[j]);
        for (std::size_t j = 0; j < ed->notes.size() && j < ln.size(); ++j) {
            const auto& orig = s.find(ed->notes[j])->get<NoteData>();
            if (orig.tie_target.is_valid() && cur.find(orig.tie_target)) push_set(cur, prims, ln[j], model::Property::note_tie_target, orig.tie_target);
            else if (orig.laissez_vibrer) push_set(cur, prims, ln[j], model::Property::note_laissez_vibrer, true);
        }
        return proposal(c, std::move(prims), input::select_single(ev), "split-note");
    });
}

// --- Tuplets (R-090, R-052, R-053) ------------------------------------------------------------

namespace {

// The innermost tuplet of an event, or the tuplet itself.
Id tuplet_of(const Score& s, Id id) {
    if (rd::data_of<TupletData>(s, id)) return id;
    model::ObjectRef o = s.find(id);
    if (o && o->get_if<NoteData>()) o = s.find(o->parent);
    if (!o) return Id();
    for (Id x = o->parent; x.is_valid();) {
        model::ObjectRef xo = s.find(x);
        if (!xo) return Id();
        if (xo->get_if<TupletData>()) return x;
        if (xo->get_if<model::VoiceData>()) return Id();
        x = xo->parent;
    }
    return Id();
}

std::vector<Id> selected_tuplets(const Score& s, Bars& bars, const Selection& sel) {
    std::vector<Id> out;
    auto add_t = [&](Id t) {
        if (t.is_valid() && std::find(out.begin(), out.end(), t) == out.end()) out.push_back(t);
    };
    if (sel.kind == SelectionKind::single || sel.kind == SelectionKind::list) {
        for (Id x : sel.ids) add_t(tuplet_of(s, x));
    } else {
        for (Id ev : selected_events(s, bars, sel)) add_t(tuplet_of(s, ev));
    }
    return out;
}

Id first_chord(const Score& s, Id tuplet) {
    for (Id item : s.children(tuplet, Slot::tuplet_items)) {
        if (const auto* e = rd::data_of<EventData>(s, item)) {
            if (e->variant == EventVariant::chord) return item;
        } else if (rd::data_of<TupletData>(s, item)) {
            if (Id x = first_chord(s, item); x.is_valid()) return x;
        } else {
            for (Id m : s.children(item, Slot::tremolo_items))
                if (rd::data_of<EventData>(s, m)) return Id(); // a tremolo: not held as one chord
        }
    }
    return Id();
}

std::size_t depth_of(const Score& s, Id container) {
    std::size_t depth = 0;
    for (Id x = container; x.is_valid() && rd::data_of<TupletData>(s, x); x = s.find(x)->parent) ++depth;
    return depth;
}

} // namespace

Out create_tuplet_range(const CommandContext& c) {
    return guarded_out([&]() -> Out {
        const Score& s = c.snapshot;
        std::int64_t actual = 0, normal = 0;
        if (!param_int(c, "actual", actual) || !param_int(c, "normal", normal) || actual < 1 || normal < 1 || actual > 64 ||
            normal > 64)
            return Fail(precondition());
        Bars bars;
        bars.reset(s);
        // The items: contiguous items of one container (a voice or a tuplet).
        Id container;
        Rational from, to; // container time
        Id flow, staff;
        Rational where;
        if (c.selection.kind == SelectionKind::range) {
            auto sp = span_of(s, bars, c.selection);
            if (!sp || sp->staves.empty()) return Fail(precondition(Reason::no_target));
            std::int64_t voice = 1;
            param_int(c, "voice", voice);
            flow = sp->flow;
            staff = sp->staves.front();
            where = sp->start;
            const model::BarMap& bm = bars.of(flow);
            const std::size_t bi = id::bar_index(bm, sp->start);
            if (id::bar_index(bm, sp->end, true) != bi) return Fail(located(precondition(Reason::tuplet_crosses_bar), s, flow, staff, sp->start));
            const Id timeline = rd::find_timeline(s, flow, staff);
            container = rd::find_voice(s, rd::find_cell(s, timeline, bm.bar_at(bi)), voice);
            if (!container.is_valid()) return Fail(located(precondition(Reason::no_target), s, flow, staff, sp->start));
            from = sp->start;
            to = sp->end;
            // Inside one tuplet: the innermost one holding the span.
            Rational offset = bm.start_of(bi), scale = rat(1);
            for (bool deeper = true; deeper;) {
                deeper = false;
                for (const Item& it : items_of(s, container, offset, bm.duration_of(bi))) {
                    if (!rd::data_of<TupletData>(s, it.id)) continue;
                    const Rational fa = add(offset, mul(sub(it.start, offset), scale));
                    const Rational fb = add(fa, mul(it.length, scale));
                    if (fa <= from && to <= fb && !(fa == from && to == fb)) {
                        const auto* td = rd::data_of<TupletData>(s, it.id);
                        scale = mul(scale, rat(td->normal, td->actual));
                        offset = fa;
                        container = it.id;
                        deeper = true;
                        break;
                    }
                }
            }
            // Container time of the span.
            if (rd::data_of<TupletData>(s, container)) {
                from = div(sub(from, offset), scale);
                to = div(sub(to, offset), scale);
            }
        } else {
            const auto events = selected_events(s, bars, c.selection);
            if (events.empty()) return Fail(precondition(Reason::no_target));
            std::optional<Rational> a, b;
            for (Id ev : events) {
                auto p = place_of(s, bars, ev);
                if (!p || p->grace) return Fail(precondition(Reason::no_target));
                // The item of the event in the common container.
                if (!container.is_valid()) {
                    container = p->container;
                    flow = p->flow;
                    staff = p->staff;
                    where = p->onset;
                }
                if (p->container != container) return Fail(located(precondition(Reason::splits_atomic), s, p->flow, p->staff, p->onset));
                if (!a || p->local_onset < *a) a = p->local_onset;
                if (!b || add(p->local_onset, p->local_length) > *b) b = add(p->local_onset, p->local_length);
            }
            from = *a;
            to = *b;
        }
        if (rd::data_of<model::TremoloData>(s, container)) return Fail(located(precondition(Reason::splits_atomic), s, flow, staff, where));
        Rational cstart, clen;
        container_segments(s, bars, container, &cstart, &clen);
        const auto items = items_of(s, container, cstart, clen);
        std::vector<Item> inside;
        bool starts = false, ends = false;
        for (const Item& it : items) {
            const Rational e = add(it.start, it.length);
            if (it.start == from) starts = true;
            if (e == to) ends = true;
            if (it.start >= from && e <= to) inside.push_back(it);
            else if (it.start < to && e > from) return Fail(located(precondition(Reason::splits_atomic), s, flow, staff, where));
        }
        if (!starts || !ends || inside.empty()) return Fail(located(precondition(Reason::splits_atomic), s, flow, staff, where));
        for (const Item& it : inside)
            if (const auto* ed = rd::data_of<EventData>(s, it.id); ed && ed->bar_rest)
                return Fail(located(precondition(Reason::not_notatable), s, flow, staff, where));
        // [confirm] SPEC-001-R-042's nesting limit: four levels (as note input).
        if (depth_of(s, container) >= 4) return Fail(located(precondition(Reason::not_notatable), s, flow, staff, where));
        const Rational d = sub(to, from);
        // R-090 / R-050 item 2: unit = D / n, a notated value with at most one dot.
        auto unit = rhythm::single_value(div(d, rat(normal)), 1);
        if (!unit) return Fail(located(precondition(Reason::not_notatable), s, flow, staff, where));
        const Rational capacity = times(unit->plain_duration(), actual);
        // The members keep their notated values; the unused units are rests.
        // [confirm] SPEC-021-R-090: a ratio whose content time is shorter
        // than the selection (e.g. a duplet over three eighths) cannot keep
        // the values and is refused.
        if (d > capacity) return Fail(located(precondition(Reason::not_notatable), s, flow, staff, where));
        TupletData tdata;
        tdata.actual = actual;
        tdata.normal = normal;
        tdata.unit = NoteValue{unit->base(), unit->dots()};
        auto h = rhythm::Hierarchy::for_tuplet(actual, normal, tdata.unit);
        if (!h) return Fail(located(precondition(Reason::not_notatable), s, flow, staff, where));
        const rhythm::Options o = rhythm::Options::from_preferences(c.preferences);
        rd::IdSource ids{s.allocator().next_value(), 0};
        const Id tuplet = ids.take();
        std::vector<Subtree> content;
        for (const Item& it : inside) {
            auto sub_i = model::subtree_of(s, it.id);
            if (!sub_i) rd::broken();
            Subtree t = std::move(sub_i).value();
            t.front().parent = tuplet;
            t.front().slot = Slot::tuplet_items;
            content.push_back(std::move(t));
        }
        if (capacity > d) {
            auto values = rhythm::write_values(SegmentKind::rest, d, sub(capacity, d), *h, o);
            if (!values) return Fail(located(values.error(), s, flow, staff, where));
            for (const auto& w : *values) {
                EventData r;
                r.variant = EventVariant::rest;
                r.value = NoteValue{w.value.base(), w.value.dots()};
                content.push_back(Subtree{Object{ids.take(), tuplet, Slot::tuplet_items, r}});
            }
        }
        for (const Subtree& sub : content) tdata.items.push_back(sub.front().id);
        const bool in_voice = rd::data_of<model::VoiceData>(s, container) != nullptr;
        Subtree tree{Object{tuplet, container, in_voice ? Slot::voice_items : Slot::tuplet_items, tdata}};
        for (const Subtree& sub : content) tree.insert(tree.end(), sub.begin(), sub.end());
        // The container's new item list.
        std::vector<Subtree> new_items;
        bool placed = false;
        for (const Item& it : items) {
            const bool in = std::any_of(inside.begin(), inside.end(), [&](const Item& x) { return x.id == it.id; });
            if (in) {
                if (!placed) new_items.push_back(tree);
                placed = true;
                continue;
            }
            auto sub_i = model::subtree_of(s, it.id);
            if (!sub_i) rd::broken();
            new_items.push_back(std::move(sub_i).value());
        }
        Score cur = s;
        std::vector<Primitive> prims;
        push(cur, model::AllocateIdsPrimitive{ids.used}, prims);
        if (in_voice) {
            auto plan = model::plan_replace_items(cur, container, std::move(new_items));
            if (!plan) return Fail(failure(plan.error().code()));
            for (Primitive& p : *plan) push(cur, std::move(p), prims);
        } else {
            Object root = cur.find(container)->to_object();
            auto& data = std::get<TupletData>(root.data);
            data.items.clear();
            Subtree whole_c{root};
            for (Subtree& sub : new_items) {
                data.items.push_back(sub.front().id);
                std::get<TupletData>(whole_c.front().data).items = data.items;
            }
            for (Subtree& sub : new_items) {
                sub.front().parent = container;
                sub.front().slot = Slot::tuplet_items;
                whole_c.insert(whole_c.end(), sub.begin(), sub.end());
            }
            replace_event(cur, container, std::move(whole_c), prims);
        }
        Proposal p = proposal(c, std::move(prims), input::select_single(tuplet), "create-tuplet");
        p.name = StepName{"create-tuplet", {NameParam{"actual", actual, false}, NameParam{"normal", normal, false}}};
        return p;
    });
}

Out remove_tuplets(const CommandContext& c) {
    return guarded_out([&]() -> Out {
        const Score& s = c.snapshot;
        Bars bars;
        bars.reset(s);
        const auto tuplets = selected_tuplets(s, bars, c.selection);
        if (tuplets.empty()) return Fail(precondition(Reason::no_target));
        const rhythm::Options o = rhythm::Options::from_preferences(c.preferences);
        Score cur = s;
        std::vector<Primitive> prims;
        std::vector<Id> kept_ids;
        for (Id t : tuplets) {
            if (!rd::data_of<TupletData>(cur, t)) continue; // inside one removed before
            const Id container = cur.find(t)->parent;
            Bars b2;
            b2.reset(cur);
            auto segs = container_segments(cur, b2, container);
            const Id chord = first_chord(cur, t);
            for (Segment& g : segs) {
                if (g.events.empty() || g.events.front() != t) continue;
                // R-052: a rest if the tuplet holds only rests, else its first
                // sounding chord held for the whole duration, keeping its IDs.
                // [confirm] the alternative (always a rest) is not offered.
                Segment w = free_segment(chord.is_valid() ? SegmentKind::sound : SegmentKind::rest, g.onset, g.length);
                if (chord.is_valid()) {
                    w.events = {chord};
                    w.cut_tie = true;
                    kept_ids.push_back(chord);
                }
                g = std::move(w);
            }
            rewrite_container(cur, b2, container, std::move(segs), o, prims);
        }
        Selection after;
        if (!kept_ids.empty()) after = kept_ids.size() == 1 ? input::select_single(kept_ids.front()) : Selection{SelectionKind::list, kept_ids, {}, {}, {}, {}};
        return proposal(c, std::move(prims), after, "remove-tuplet");
    });
}

Out change_tuplet(const CommandContext& c) {
    return guarded_out([&]() -> Out {
        const Score& s = c.snapshot;
        Bars bars;
        bars.reset(s);
        const auto tuplets = selected_tuplets(s, bars, c.selection);
        if (tuplets.empty()) return Fail(precondition(Reason::no_target));
        const rhythm::Options o = rhythm::Options::from_preferences(c.preferences);
        Score cur = s;
        std::vector<Primitive> prims;
        for (Id t : tuplets) {
            const auto* td = rd::data_of<TupletData>(cur, t);
            if (!td) continue;
            std::int64_t actual = td->actual, normal = td->normal;
            if (!param(c, "actual").empty() && !param_int(c, "actual", actual)) return Fail(precondition());
            if (!param(c, "normal").empty() && !param_int(c, "normal", normal)) return Fail(precondition());
            NoteValue unit = td->unit;
            if (!param(c, "unit").empty()) {
                std::string v = param(c, "unit");
                std::int64_t dots = 0;
                while (!v.empty() && v.back() == '.') v.pop_back(), ++dots;
                auto b = base_of(v);
                if (!b || dots > 1) return Fail(precondition());
                unit = NoteValue{*b, dots};
            }
            if (actual < 1 || normal < 1 || actual > 64 || normal > 64) return Fail(precondition());
            auto pl_place = [&]() {
                std::vector<Id> evs;
                Bars b3;
                b3.reset(cur);
                Id ev = first_chord(cur, t);
                if (!ev.is_valid() && !td->items.empty()) ev = td->items.front();
                auto p = place_of(cur, b3, ev);
                return p;
            };
            auto where = pl_place();
            auto loc = [&](Reason r) {
                CommandFailure f = precondition(r);
                return where ? located(f, cur, where->flow, where->staff, where->onset) : f;
            };
            const Rational old_flow = times(rd::checked(model::plain_duration(td->unit)), td->normal);
            const Rational new_flow = times(rd::checked(model::plain_duration(unit)), normal);
            // [confirm] SPEC-021-R-053: the tuplet keeps its place in the bar
            // (normal x unit unchanged), so that the bar stays full.
            if (old_flow != new_flow) return Fail(loc(Reason::not_notatable));
            const Rational capacity = times(rd::checked(model::plain_duration(unit)), actual);
            auto h = rhythm::Hierarchy::for_tuplet(actual, normal, unit);
            if (!h) return Fail(loc(Reason::not_notatable));
            // The content up to its last item that is not a plain rest.
            const Rational old_capacity = times(rd::checked(model::plain_duration(td->unit)), td->actual);
            const auto items = items_of(cur, t, Rational(), old_capacity);
            Rational needed;
            for (const Item& it : items) {
                const bool silent = (it.kind == SegmentKind::rest || it.kind == SegmentKind::space) && rd::plain_rest(cur, it.id);
                if (!silent) needed = add(it.start, it.length);
            }
            if (needed > capacity) return Fail(loc(Reason::not_notatable));
            if (actual == td->actual && normal == td->normal && unit == td->unit) continue;
            std::vector<Segment> segs;
            for (const Item& it : items)
                if (add(it.start, it.length) <= needed) segs.push_back(kept(it));
            if (needed < capacity) segs.push_back(free_segment(SegmentKind::rest, needed, sub(capacity, needed)));
            push_set(cur, prims, t, model::Property::tuplet_actual, actual);
            push_set(cur, prims, t, model::Property::tuplet_normal, normal);
            push_set(cur, prims, t, model::Property::tuplet_unit, unit);
            Bars b2;
            b2.reset(cur);
            rewrite_container(cur, b2, t, std::move(segs), o, prims);
        }
        return proposal(c, std::move(prims), c.selection, "change-tuplet");
    });
}

Out tuplet_display(const CommandContext& c) {
    return guarded_out([&]() -> Out {
        Bars bars;
        bars.reset(c.snapshot);
        const auto tuplets = selected_tuplets(c.snapshot, bars, c.selection);
        if (tuplets.empty()) return Fail(precondition(Reason::no_target));
        Score cur = c.snapshot;
        std::vector<Primitive> prims;
        const std::string number = param(c, "number"), bracket = param(c, "bracket");
        for (Id t : tuplets) {
            if (!number.empty()) {
                model::TupletNumber n;
                if (number == "none") n = model::TupletNumber::none;
                else if (number == "actual") n = model::TupletNumber::actual;
                else if (number == "ratio") n = model::TupletNumber::ratio;
                else if (number == "ratioWithNote") n = model::TupletNumber::ratio_with_note;
                else return Fail(precondition());
                push_set(cur, prims, t, model::Property::tuplet_number, n);
            }
            if (!bracket.empty()) {
                model::TupletBracket b;
                if (bracket == "auto") b = model::TupletBracket::automatic;
                else if (bracket == "on") b = model::TupletBracket::on;
                else if (bracket == "off") b = model::TupletBracket::off;
                else return Fail(precondition());
                push_set(cur, prims, t, model::Property::tuplet_bracket, b);
            }
        }
        return proposal(c, std::move(prims), c.selection, "tuplet-display");
    });
}

Out select_tuplet(const CommandContext& c) {
    return guarded_out([&]() -> Out {
        Bars bars;
        bars.reset(c.snapshot);
        const auto tuplets = selected_tuplets(c.snapshot, bars, c.selection);
        if (tuplets.empty()) return Fail(precondition(Reason::no_target));
        Selection after = tuplets.size() == 1 ? input::select_single(tuplets.front()) : Selection{SelectionKind::list, tuplets, {}, {}, {}, {}};
        return proposal(c, {}, after, "select-tuplet");
    });
}

} // namespace jubelle::editing::edit::detail
