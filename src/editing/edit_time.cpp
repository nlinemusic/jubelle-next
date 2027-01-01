// Editing existing music: time shifting (SPEC-021 section 9.3): insert time,
// delete time and the ripple boundary, T-M02-05.
#include "edit_cores.h"

#include <algorithm>

namespace jubelle::editing::edit {

using namespace detail;

namespace {

// Whether a voice of a staff is silent in a bar (rests and spaces only, or
// absent).
bool silent_bar(const Score& s, const model::BarMap& bm, Id timeline, std::size_t bar, std::int64_t voice) {
    const Id v = rd::find_voice(s, rd::find_cell(s, timeline, bm.bar_at(bar)), voice);
    if (!v.is_valid()) return true;
    // Rests that carry something (a fermata, an anchor) are not absorbed.
    for (Id item : s.children(v, Slot::voice_items))
        if (!rd::plain_rest(s, item)) return false;
    return true;
}

// The first bar index >= from whose bars [b, ...) covering `absorb` are
// silent in every voice of the scope (R-083); bars.size() if none.
std::size_t resting_bar(const Score& s, const model::BarMap& bm, Id flow, const std::vector<ScopeVoice>& scope,
                        std::size_t from, Rational absorb) {
    for (std::size_t b = from; b < bm.size(); ++b) {
        const Rational start = bm.start_of(b);
        const Rational end = add(start, absorb);
        if (end > bm.length()) break;
        std::size_t last = absorb.sign() > 0 ? id::bar_index(bm, end, true) : b;
        if (last < b) last = b;
        bool ok = true;
        for (const ScopeVoice& sv : scope) {
            const Id timeline = rd::find_timeline(s, flow, sv.staff);
            if (!timeline.is_valid()) continue;
            for (std::size_t i = b; i <= last && ok; ++i) ok = silent_bar(s, bm, timeline, i, sv.voice);
            if (!ok) break;
        }
        if (ok) return b;
    }
    return bm.size();
}

} // namespace

core::Result<Rational> ripple_boundary(const model::Score& score, Id flow, const std::vector<ScopeVoice>& scope, Rational t,
                                       Rational absorb, RippleBoundary preference) noexcept {
    try {
        auto bm = model::BarMap::build(score, flow);
        if (!bm) return core::fail(bm.error().code());
        if (preference == RippleBoundary::end_of_flow || bm->size() == 0) return bm->length();
        const std::size_t b = resting_bar(score, *bm, flow, scope, id::bar_index(*bm, t) + 1, absorb);
        return b < bm->size() ? bm->start_of(b) : bm->length();
    } catch (const rd::ArithmeticError& e) {
        return core::fail(e.code);
    } catch (const CommandFailure& f) {
        return core::fail(f.code);
    } catch (const std::bad_alloc&) {
        return core::fail(core::ErrorCode::memory_nomem);
    }
}

namespace detail {

namespace {

struct Where {
    Id flow, staff;
    std::int64_t voice = 1;
    Rational t;
    std::vector<Id> staves; // the selected staves
};

std::optional<Where> where_of(const CommandContext& c, Bars& bars) {
    const Score& s = c.snapshot;
    Where w;
    std::int64_t voice = 0;
    param_int(c, "voice", voice);
    if (auto sp = span_of(s, bars, c.selection)) {
        if (sp->staves.empty()) return std::nullopt;
        w.flow = sp->flow;
        w.staff = sp->staves.front();
        w.staves = sp->staves;
        w.t = sp->start;
        w.voice = voice > 0 ? voice : 1;
        return w;
    }
    const auto events = selected_events(s, bars, c.selection);
    std::optional<Place> first;
    for (Id ev : events) {
        auto p = place_of(s, bars, ev);
        if (p && !p->grace && (!first || p->onset < first->onset)) first = p;
    }
    if (!first) return std::nullopt;
    w.flow = first->flow;
    w.staff = first->staff;
    w.staves = {first->staff};
    w.t = first->onset;
    w.voice = voice > 0 ? voice : first->voice_number;
    return w;
}

// The ripple scope (R-082) from insertScope.
std::vector<ScopeVoice> scope_of(const Score& s, const model::BarMap& bm, const Where& w, const Preferences& prefs,
                                 std::size_t from_bar) {
    std::vector<ScopeVoice> out;
    std::vector<Id> staves;
    if (prefs.input.insert_scope == input::InsertScope::voice) return {ScopeVoice{w.staff, w.voice}};
    staves = prefs.input.insert_scope == input::InsertScope::staff ? std::vector<Id>{w.staff} : w.staves;
    for (Id staff : staves) {
        std::set<std::int64_t> voices{1};
        const Id timeline = rd::find_timeline(s, w.flow, staff);
        if (timeline.is_valid())
            for (std::size_t b = from_bar; b < bm.size(); ++b)
                for (Id v : s.children(rd::find_cell(s, timeline, bm.bar_at(b)), Slot::cell_voices))
                    voices.insert(s.find(v)->get<model::VoiceData>().number);
        for (std::int64_t v : voices) out.push_back(ScopeVoice{staff, v});
    }
    return out;
}

bool whole_staff(const std::vector<ScopeVoice>& scope, Id staff) {
    return std::any_of(scope.begin(), scope.end(), [&](const ScopeVoice& v) { return v.staff == staff && v.voice == 1; }) &&
           std::count_if(scope.begin(), scope.end(), [&](const ScopeVoice& v) { return v.staff == staff; }) > 1;
}

// A voice-scoped anchor follows that voice; an all-voices anchor follows
// the existing whole-staff ripple policy.
bool anchor_voice_in(const std::vector<ScopeVoice>& scope, Id staff, std::optional<std::int64_t> voice) {
    if (!voice) return whole_staff(scope, staff);
    return std::any_of(scope.begin(), scope.end(), [&](const ScopeVoice& v) {
        return v.staff == staff && v.voice == *voice;
    });
}

bool silent_segment(const Segment& g) {
    return g.absent || ((g.kind == SegmentKind::rest || g.kind == SegmentKind::space) && !g.keep);
}

// The segments of an unchanged part as their items.
void keep_items(const Score& s, const Segment& g, const std::function<Rational(Rational)>& dur_at, std::vector<Segment>& out) {
    if (g.events.empty()) { // a free run (divided above): written by notate
        out.push_back(g);
        return;
    }
    if (g.absent || g.events.size() <= 1 || g.kind == SegmentKind::atomic) {
        Segment k = g;
        if (!g.absent) k.keep = true;
        out.push_back(std::move(k));
        return;
    }
    Rational at = g.onset;
    for (Id ev : g.events) {
        const Rational len = rd::item_length(s, ev, dur_at(at));
        Segment k = g;
        k.onset = at;
        k.length = len;
        k.events = {ev};
        k.keep = true;
        out.push_back(std::move(k));
        at = add(at, len);
    }
}

// A segment moved by `delta` (R-084): sounds re-written by notate (their
// IDs kept by onset), plain rests fresh, rests that carry something keep
// their first ID, fixed chains and atomic blocks moved whole.
Segment shifted(const Score& s, const Segment& g, Rational delta, SegmentKind fill) {
    Segment w = g;
    w.onset = add(g.onset, delta);
    w.typed.reset();
    w.explicit_rest = false;
    if (g.absent) return free_segment(fill, w.onset, g.length);
    if (g.kind == SegmentKind::rest || g.kind == SegmentKind::space) {
        if (!g.keep) w.events.clear();
        w.keep = false;
        (void)s;
    }
    return w;
}

// Silent runs (merged rests that may cross barlines) divided at the given
// times, so that every region of a shift starts and ends on a segment
// boundary.
std::vector<Segment> split_silent(const std::vector<Segment>& segs, std::vector<Rational> points) {
    std::vector<Segment> out;
    for (const Segment& g : segs) {
        const bool silent = !g.absent && (g.kind == SegmentKind::rest || g.kind == SegmentKind::space) && !g.keep;
        Rational at = g.onset;
        const Rational end = add(g.onset, g.length);
        bool split = false;
        if (silent) {
            std::sort(points.begin(), points.end());
            for (Rational p : points) {
                if (p <= at || p >= end) continue;
                out.push_back(free_segment(g.kind, at, sub(p, at)));
                at = p;
                split = true;
            }
        }
        if (!split) {
            out.push_back(g);
            continue;
        }
        out.push_back(free_segment(g.kind, at, sub(end, at)));
    }
    return out;
}

// The time-anchored items of the shifted region of a staff: staff-position
// attachments (only when the scope is the whole staff, or the attachment's
// voice is in the scope) and time-anchored spanners of the staff (R-084).
void move_anchors(Score& cur, const model::BarMap& bm, Id flow, Id staff, const std::vector<ScopeVoice>& scope, Rational from,
                  Rational to, Rational delta, Rational cut_from, Rational cut_to, std::vector<Primitive>& out) {
    auto anchor = [&](Rational t, std::int32_t grace) {
        model::Anchor a = id::anchor_at(bm, t);
        a.grace_slot = grace;
        return a;
    };
    auto voice_in = [&](std::optional<std::int64_t> v) { return anchor_voice_in(scope, staff, v); };
    const Id timeline = rd::find_timeline(cur, flow, staff);
    if (timeline.is_valid()) {
        const auto list = cur.children(timeline, Slot::timeline_attachments);
        for (Id a : std::vector<Id>(list.begin(), list.end())) {
            const auto* ad = rd::data_of<model::AttachmentData>(cur, a);
            if (!ad || !voice_in(ad->voice)) continue;
            auto t = bm.flow_time(ad->position);
            if (!t) continue;
            if (*t >= cut_from && *t < cut_to) {
                push_delete(cur, out, a);
                continue;
            }
            if (*t < from || *t >= to) continue;
            push_set(cur, out, a, model::Property::attachment_position, anchor(add(*t, delta), ad->position.grace_slot));
        }
    }
    const auto spanners = cur.children(flow, Slot::flow_spanners);
    for (Id sp : std::vector<Id>(spanners.begin(), spanners.end())) {
        const auto* sd = rd::data_of<model::SpannerData>(cur, sp);
        if (!sd || sd->ends.kind != model::AnchorKind::time || sd->staff != staff || !voice_in(sd->voice)) continue;
        auto a = bm.flow_time(sd->ends.start.position), b = bm.flow_time(sd->ends.end.position);
        if (!a || !b) continue;
        Rational na = *a, nb = *b;
        auto move_point = [&](Rational x, bool is_end) {
            if (x >= cut_from && x < cut_to) return cut_from; // inside a cut: to its start
            const bool in = is_end ? (x > from && x <= to) : (x >= from && x < to);
            return in ? add(x, delta) : x;
        };
        na = move_point(*a, false);
        nb = move_point(*b, true);
        if (na == *a && nb == *b) continue;
        if (nb <= na) {
            push_delete(cur, out, sp); // a range that collapses (M INV-030)
            continue;
        }
        // A spanner end can legally be the end of the final bar (M R-038).
        // The input caret helper instead clamps that time to the start of
        // the last bar. Preserve unshifted anchors as written and map moved
        // positions exactly, including the end-of-flow boundary.
        auto spanner_anchor = [&](Rational t, std::int32_t grace) {
            auto pos = bm.position_at(t);
            if (!pos) throw rd::ArithmeticError{pos.error().code()};
            pos->grace_slot = grace;
            return *pos;
        };
        model::SpannerEnds ends = sd->ends;
        if (na != *a) ends.start.position = spanner_anchor(na, sd->ends.start.position.grace_slot);
        if (nb != *b) ends.end.position = spanner_anchor(nb, sd->ends.end.position.grace_slot);
        push_set(cur, out, sp, model::Property::spanner_ends, ends);
    }
}

// Kept chains and atomic blocks must not cross a barline after a shift.
std::optional<CommandFailure> crossing(const Score& s, const model::BarMap& bm, const std::vector<Segment>& segs, Id flow, Id staff) {
    for (const Segment& g : segs) {
        if (g.absent || !(g.keep || g.kind == SegmentKind::atomic)) continue;
        const std::size_t bi = id::bar_index(bm, g.onset);
        if (add(g.onset, g.length) > add(bm.start_of(bi), bm.duration_of(bi)))
            return located(precondition(g.kind == SegmentKind::atomic ? Reason::tuplet_crosses_bar : Reason::splits_atomic), s, flow,
                           staff, g.onset);
    }
    return std::nullopt;
}

std::vector<Id> flow_staves(const Score& s, Id flow) {
    std::vector<Id> out;
    const auto* fd = rd::data_of<model::FlowData>(s, flow);
    if (!fd) return out;
    for (Id st : id::all_staves(s)) {
        Id player = s.find(s.find(st)->parent)->parent;
        if (std::find(fd->players.begin(), fd->players.end(), player) != fd->players.end()) out.push_back(st);
    }
    return out;
}

// Whether the scope is every voice of every staff of the flow (R-082).
bool covers_every_staff(const Score& s, Id flow, const std::vector<ScopeVoice>& scope, const Preferences& prefs) {
    if (prefs.input.insert_scope == input::InsertScope::voice) return false;
    for (Id st : flow_staves(s, flow))
        if (std::none_of(scope.begin(), scope.end(), [&](const ScopeVoice& v) { return v.staff == st; })) return false;
    return true;
}

} // namespace

Out insert_time(const CommandContext& c) {
    return guarded_out([&]() -> Out {
        const Score& s = c.snapshot;
        Bars bars;
        bars.reset(s);
        auto w = where_of(c, bars);
        if (!w) return Fail(precondition(Reason::no_target));
        // The length: `length` (a rational of a whole note) or value + dots.
        Rational d;
        if (auto l = param_rational(c, "length")) {
            d = *l;
        } else {
            auto b = base_of(param(c, "value", "4"));
            std::int64_t dots = 0;
            if (!param(c, "dots").empty() && !param_int(c, "dots", dots)) return Fail(precondition());
            if (!b || dots < 0 || dots > 4) return Fail(precondition());
            d = rd::checked(model::plain_duration(model::NoteValue{*b, dots}));
        }
        if (d.sign() <= 0) return Fail(precondition());
        const Preferences prefs = Preferences::from_preferences(c.preferences);
        const rhythm::Options o = rhythm::Options::from_preferences(c.preferences);
        model::BarMap bm = bars.of(w->flow);
        if (w->t >= bm.length()) return Fail(precondition(Reason::no_target));
        const std::size_t first = id::bar_index(bm, w->t);
        const auto scope = scope_of(s, bm, *w, prefs, first);
        Score cur = s;
        std::vector<Primitive> prims;
        // R-082: a shift of every staff by whole bars is a bar operation.
        const Rational bar_d = bm.duration_of(first);
        if (covers_every_staff(s, w->flow, scope, prefs) && bm.start_of(first) == w->t && div(d, bar_d).is_integer()) {
            const auto count = static_cast<std::size_t>(div(d, bar_d).num());
            auto plan = model::plan_insert_bars(cur, w->flow, first, count, bar_d);
            if (!plan) return Fail(failure(plan.error().code()));
            for (Primitive& p : *plan) push(cur, std::move(p), prims);
            Proposal p = proposal(c, std::move(prims), c.selection, "insert-time");
            p.messages.push_back(StepName{"bars-inserted-in-every-staff", {}}); // R-014
            return p;
        }
        // R-083: the ripple boundary.
        std::size_t rb = prefs.ripple == RippleBoundary::end_of_flow ? bm.size() : resting_bar(s, bm, w->flow, scope, first + 1, d);
        const bool to_end = rb >= bm.size();
        const Rational boundary = to_end ? bm.length() : bm.start_of(rb);
        auto dur_at = [&](Rational at) { return bm.duration_of(id::bar_index(bm, at)); };
        struct Built {
            ScopeVoice v;
            std::vector<Segment> segs;
            Rational end; // end of sounding content
        };
        std::vector<Built> built;
        Rational needed = bm.length();
        for (const ScopeVoice& sv : scope) {
            const SegmentKind fill = sv.voice == 1 || !prefs.input.secondary_fill_spaces ? SegmentKind::rest : SegmentKind::space;
            const std::size_t last = to_end ? bm.size() - 1 : id::bar_index(bm, add(boundary, d), true);
            if (!rd::find_timeline(s, w->flow, sv.staff).is_valid()) continue;
            auto stream = rhythm::read_stream(s, bm, rhythm::VoiceRef{w->flow, sv.staff, sv.voice}, first, last);
            if (!stream) return Fail(stream.error());
            Built b{sv, {}, Rational()};
            bool present = false;
            for (const Segment& g : split_silent(stream->segments, {w->t, boundary, add(boundary, d)})) {
                const Rational s0 = g.onset, s1 = add(g.onset, g.length);
                if (!g.absent) present = true;
                if (s1 <= w->t) {
                    keep_items(s, g, dur_at, b.segs);
                } else if (s0 < w->t) {
                    if (!silent_segment(g)) return Fail(located(precondition(Reason::splits_atomic), s, w->flow, sv.staff, w->t));
                    const SegmentKind k = g.absent ? fill : g.kind;
                    b.segs.push_back(free_segment(k, s0, sub(w->t, s0)));
                    if (s1 <= boundary) b.segs.push_back(free_segment(k, add(w->t, d), sub(s1, w->t)));
                } else if (s0 < boundary) {
                    Segment m = shifted(s, g, d, fill);
                    if (!silent_segment(g)) b.end = std::max(b.end, add(m.onset, m.length));
                    b.segs.push_back(std::move(m));
                } else if (s0 >= add(boundary, d)) {
                    keep_items(s, g, dur_at, b.segs);
                } else if (!silent_segment(g)) {
                    rd::broken(); // the boundary's bars are silent
                } else if (s1 > add(boundary, d)) {
                    b.segs.push_back(free_segment(g.absent ? fill : g.kind, add(boundary, d), sub(s1, add(boundary, d))));
                }
            }
            if (!present && !(sv.staff == w->staff && sv.voice == w->voice)) continue;
            b.segs.push_back(free_segment(fill, w->t, d)); // the inserted time (implicit)
            std::stable_sort(b.segs.begin(), b.segs.end(), [](const Segment& x, const Segment& y) { return x.onset < y.onset; });
            needed = std::max(needed, b.end);
            built.push_back(std::move(b));
        }
        if (built.empty()) return Fail(precondition(Reason::no_target));
        // A shifted time-spanner may extend past the last sounding event,
        // including across trailing rests. At endOfFlow it too must survive
        // the ripple (R-084); append the bars needed for its moved end.
        if (to_end) {
            for (Id sp : s.children(w->flow, Slot::flow_spanners)) {
                const auto* sd = rd::data_of<model::SpannerData>(s, sp);
                if (!sd || sd->ends.kind != model::AnchorKind::time ||
                    !anchor_voice_in(scope, sd->staff, sd->voice)) continue;
                const auto end = bm.flow_time(sd->ends.end.position);
                if (end && *end > w->t && *end <= boundary)
                    needed = std::max(needed, add(*end, d));
            }
        }
        // End of the flow (R-032, R-083 endOfFlow): bars are appended for
        // sounding content or anchors pushed past the end; nothing is lost.
        if (needed > bm.length()) {
            const std::size_t last = bm.size() - 1;
            const Rational last_dur = bm.duration_of(last);
            const Rational q = div(sub(needed, bm.length()), last_dur);
            std::int64_t count = q.num() / q.den();
            if (count * q.den() != q.num()) ++count;
            auto plan = model::plan_insert_bars(cur, w->flow, bm.size(), static_cast<std::size_t>(count), last_dur);
            if (!plan) return Fail(failure(plan.error().code()));
            for (Primitive& p : *plan) push(cur, std::move(p), prims);
            auto again = model::BarMap::build(cur, w->flow);
            if (!again) return Fail(failure(again.error().code()));
            bm = std::move(again).value();
        }
        const Rational flow_end = bm.length();
        std::vector<VoicePlan> plans;
        for (Built& b : built) {
            const SegmentKind fill = b.v.voice == 1 || !prefs.input.secondary_fill_spaces ? SegmentKind::rest : SegmentKind::space;
            std::vector<Segment> segs;
            for (Segment& g : b.segs) {
                if (g.onset >= flow_end) continue;
                if (add(g.onset, g.length) > flow_end) {
                    if (!silent_segment(g) && !(g.kind == SegmentKind::rest || g.kind == SegmentKind::space)) rd::broken();
                    g.length = sub(flow_end, g.onset);
                }
                segs.push_back(std::move(g));
            }
            Rational end = segs.empty() ? bm.start_of(first) : add(segs.back().onset, segs.back().length);
            if (to_end && end < flow_end) segs.push_back(free_segment(fill, end, sub(flow_end, end)));
            if (auto f = crossing(cur, bm, segs, w->flow, b.v.staff)) return Fail(*f);
            const std::size_t last = to_end ? bm.size() - 1 : id::bar_index(bm, add(boundary, d), true);
            plans.push_back(VoicePlan{w->flow, b.v.staff, b.v.voice, first, last, std::move(segs)});
        }
        write_plans(cur, bm, plans, o, prims);
        std::set<Id> staves;
        for (const ScopeVoice& sv : scope) staves.insert(sv.staff);
        for (Id st : staves) move_anchors(cur, bm, w->flow, st, scope, w->t, boundary, d, Rational(), Rational(), prims);
        return proposal(c, std::move(prims), c.selection, "insert-time");
    });
}

Out delete_time(const CommandContext& c) {
    return guarded_out([&]() -> Out {
        const Score& s = c.snapshot;
        Bars bars;
        bars.reset(s);
        auto sp = span_of(s, bars, c.selection);
        if (!sp || sp->staves.empty()) return Fail(precondition(Reason::no_target));
        Where w;
        w.flow = sp->flow;
        w.staff = sp->staves.front();
        w.staves = sp->staves;
        w.t = sp->start;
        std::int64_t voice = 1;
        param_int(c, "voice", voice);
        w.voice = voice;
        const Preferences prefs = Preferences::from_preferences(c.preferences);
        const rhythm::Options o = rhythm::Options::from_preferences(c.preferences);
        const model::BarMap& bm = bars.of(sp->flow);
        const Rational s0 = sp->start, e0 = sp->end, d = sub(e0, s0);
        const std::size_t first = id::bar_index(bm, s0);
        const auto scope = scope_of(s, bm, w, prefs, first);
        Score cur = s;
        std::vector<Primitive> prims;
        // R-082: whole bars of every staff are a bar operation.
        const std::size_t last_cut = id::bar_index(bm, e0, true);
        if (covers_every_staff(s, sp->flow, scope, prefs) && bm.start_of(first) == s0 &&
            add(bm.start_of(last_cut), bm.duration_of(last_cut)) == e0 && last_cut - first + 1 < bm.size()) {
            std::vector<Id> cut;
            for (std::size_t i = first; i <= last_cut; ++i) cut.push_back(bm.bar_at(i));
            auto plan = model::plan_delete_bars(cur, sp->flow, cut);
            if (!plan) return Fail(failure(plan.error().code()));
            for (Primitive& p : *plan) push(cur, std::move(p), prims);
            Proposal p = proposal(c, std::move(prims), Selection{}, "delete-time");
            p.messages.push_back(StepName{"bars-deleted-in-every-staff", {}});
            return p;
        }
        // R-083: the boundary is the first resting bar at or after the cut's end.
        std::size_t from = id::bar_index(bm, e0, true) + 1;
        if (e0 < bm.length() && bm.start_of(id::bar_index(bm, e0)) == e0) from = id::bar_index(bm, e0);
        from = std::max(from, first + 1);
        const std::size_t rb = prefs.ripple == RippleBoundary::end_of_flow ? bm.size() : resting_bar(s, bm, sp->flow, scope, from, Rational());
        const Rational boundary = rb >= bm.size() ? bm.length() : bm.start_of(rb);
        const std::size_t last = id::bar_index(bm, boundary, true);
        auto dur_at = [&](Rational at) { return bm.duration_of(id::bar_index(bm, at)); };
        std::vector<VoicePlan> plans;
        for (const ScopeVoice& sv : scope) {
            const SegmentKind fill = sv.voice == 1 || !prefs.input.secondary_fill_spaces ? SegmentKind::rest : SegmentKind::space;
            if (!rd::find_timeline(s, sp->flow, sv.staff).is_valid()) continue;
            auto stream = rhythm::read_stream(s, bm, rhythm::VoiceRef{sp->flow, sv.staff, sv.voice}, first, last);
            if (!stream) return Fail(stream.error());
            std::vector<Segment> segs;
            bool present = false;
            for (const Segment& g : split_silent(stream->segments, {s0, e0, boundary})) {
                const Rational g0 = g.onset, g1 = add(g.onset, g.length);
                if (!g.absent) present = true;
                // R-085: never part of an atomic block.
                const bool cut_inside = g0 < e0 && g1 > s0;
                if (cut_inside && (g0 < s0 || g1 > e0) && !silent_segment(g))
                    return Fail(located(precondition(Reason::splits_atomic), s, sp->flow, sv.staff, g0 < s0 ? s0 : e0));
                if (g1 <= s0) {
                    keep_items(s, g, dur_at, segs);
                    continue;
                }
                const SegmentKind k = g.absent ? fill : g.kind;
                if (g0 < s0) segs.push_back(free_segment(k, g0, sub(s0, g0)));
                if (g1 <= e0) continue; // cut
                if (g0 < e0) {
                    // a silent segment straddling the cut's end
                    const Rational part_end = std::min(g1, boundary);
                    segs.push_back(free_segment(k, s0, sub(part_end, e0)));
                    if (g1 > boundary) segs.push_back(free_segment(k, boundary, sub(g1, boundary)));
                    continue;
                }
                if (g0 < boundary) {
                    segs.push_back(shifted(s, g, sub(Rational(), d), fill));
                    continue;
                }
                keep_items(s, g, dur_at, segs);
            }
            if (!present) continue;
            segs.push_back(free_segment(fill, sub(boundary, d), d)); // the gap before the boundary (implicit)
            std::stable_sort(segs.begin(), segs.end(), [](const Segment& x, const Segment& y) { return x.onset < y.onset; });
            if (auto f = crossing(cur, bm, segs, sp->flow, sv.staff)) return Fail(*f);
            plans.push_back(VoicePlan{sp->flow, sv.staff, sv.voice, first, last, std::move(segs)});
        }
        if (plans.empty()) return Fail(precondition(Reason::no_target));
        write_plans(cur, bm, plans, o, prims);
        std::set<Id> staves;
        for (const ScopeVoice& sv : scope) staves.insert(sv.staff);
        for (Id st : staves) move_anchors(cur, bm, sp->flow, st, scope, e0, boundary, sub(Rational(), d), s0, e0, prims);
        Proposal p = proposal(c, std::move(prims), c.selection, "delete-time");
        // R-085: told that later music in the scope moved to other bars.
        // [confirm] "the first time per session" is the interface's; the
        // message is given every time here.
        p.messages.push_back(StepName{"delete-time-moved-bars", {}});
        return p;
    });
}

} // namespace detail
} // namespace jubelle::editing::edit
