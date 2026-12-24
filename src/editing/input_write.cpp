// Note input: entry planners (SPEC-021-R-029 item 1, R-032, R-051) and
// lookups of a voice's items in time, T-M02-03.
#include "input_internal.h"

#include <algorithm>

namespace jubelle::editing::input::detail {

using model::EventData;
using model::Object;
using model::Slot;
using model::Subtree;
using model::TupletData;
using rhythm::Segment;
using rhythm::SegmentKind;
namespace rd = rhythm::detail;

namespace {

void walk(const Score& s, const std::vector<Id>& items, Rational start, Rational scale, Rational bar_dur,
          std::vector<Id> tuplets, VoiceItems& out) {
    Rational t = start;
    for (Id item : items) {
        const Object* o = s.find(item);
        if (!o) rd::broken();
        if (const auto* td = std::get_if<TupletData>(&o->data)) {
            const Rational len = mul(rd::item_length(s, item, bar_dur), scale);
            const Rational inner = mul(scale, rat(td->normal, td->actual));
            out.tuplets.push_back(TupletSpan{item, t, len, inner, tuplets});
            auto deeper = tuplets;
            deeper.push_back(item);
            walk(s, td->items, t, inner, bar_dur, deeper, out);
            t = add(t, len);
            continue;
        }
        const Rational len = mul(rd::item_length(s, item, bar_dur), scale);
        Ev ev{item, t, len, tuplets, std::holds_alternative<model::TremoloData>(o->data)};
        out.events.push_back(std::move(ev));
        t = add(t, len);
    }
}

} // namespace

std::size_t bar_index(const model::BarMap& bars, Rational t, bool end) {
    auto pos = bars.position_at(t);
    if (!pos) throw rd::ArithmeticError{pos.error().code()};
    auto i = bars.index_of(pos->bar);
    if (!i) rd::broken();
    if (end && pos->offset.is_zero() && *i > 0) return *i - 1;
    return *i;
}

Id voice_id(const Score& s, const model::BarMap& bars, Id timeline, std::size_t bar, std::int64_t voice) {
    if (!timeline.is_valid()) return Id();
    return rd::find_voice(s, rd::find_cell(s, timeline, bars.bar_at(bar)), voice);
}

VoiceItems voice_items(const Score& s, const model::BarMap& bars, Id timeline, std::size_t bar, std::int64_t voice) {
    VoiceItems out;
    const Id v = voice_id(s, bars, timeline, bar, voice);
    const Rational start = bars.start_of(bar), dur = bars.duration_of(bar);
    if (!v.is_valid()) {
        if (voice == 1) out.events.push_back(Ev{Id(), start, dur, {}, false});
        return out;
    }
    out.present = true;
    const auto items = s.children(v, Slot::voice_items);
    walk(s, {items.begin(), items.end()}, start, rat(1), dur, {}, out);
    return out;
}

std::optional<Ev> event_at(const Score& s, const model::BarMap& bars, Id timeline, std::int64_t voice, Rational t) {
    if (t.sign() < 0 || t >= bars.length()) return std::nullopt;
    const auto items = voice_items(s, bars, timeline, bar_index(bars, t), voice);
    for (const Ev& e : items.events)
        if (e.start == t) return e;
    return std::nullopt;
}

std::optional<Ev> event_containing(const Score& s, const model::BarMap& bars, Id timeline, std::int64_t voice,
                                   Rational t) {
    if (t.sign() < 0 || t >= bars.length()) return std::nullopt;
    const auto items = voice_items(s, bars, timeline, bar_index(bars, t), voice);
    for (const Ev& e : items.events)
        if (e.start <= t && t < add(e.start, e.length)) return e;
    return std::nullopt;
}

Id voice_of(const Score& s, Id item, Id* root) {
    Id cur = item;
    for (int guard = 0; guard < 64; ++guard) {
        const Object* o = s.find(cur);
        if (!o) return Id();
        const Object* p = s.find(o->parent);
        if (!p) return Id();
        if (std::holds_alternative<model::VoiceData>(p->data)) {
            if (root) *root = cur;
            return p->id;
        }
        cur = p->id;
    }
    return Id();
}

std::optional<TupletSpan> tuplet_span(const Score& s, const model::BarMap& bars, Id timeline, std::int64_t voice,
                                      Id tuplet) {
    if (!rd::data_of<TupletData>(s, tuplet)) return std::nullopt;
    const Id v = voice_of(s, tuplet);
    const auto* vd = rd::data_of<model::VoiceData>(s, v);
    if (!vd || vd->number != voice) return std::nullopt;
    const Object* vo = s.find(v);
    const Object* cell = vo ? s.find(vo->parent) : nullptr;
    if (!cell || cell->parent != timeline) return std::nullopt;
    const auto* cd = std::get_if<model::CellData>(&cell->data);
    if (!cd) return std::nullopt;
    const auto index = bars.index_of(cd->bar);
    if (!index) return std::nullopt;
    const auto items = voice_items(s, bars, timeline, *index, voice);
    for (const TupletSpan& t : items.tuplets)
        if (t.id == tuplet) return t;
    return std::nullopt;
}

Subtree replace_inner(const Score& s, Id root, Id inner, Subtree replacement) {
    auto whole = model::subtree_of(s, root);
    auto part = model::subtree_of(s, inner);
    if (!whole || !part) rd::broken();
    Subtree out = std::move(whole).value();
    auto it = std::find_if(out.begin(), out.end(), [&](const Object& o) { return o.id == inner; });
    if (it == out.end()) rd::broken();
    replacement.front().parent = it->parent;
    replacement.front().slot = it->slot;
    const Id parent = it->parent;
    const auto at = it - out.begin();
    out.erase(it, it + static_cast<std::ptrdiff_t>(part->size()));
    out.insert(out.begin() + at, replacement.begin(), replacement.end());
    const Id new_id = replacement.front().id;
    if (new_id != inner) {
        for (Object& o : out) {
            if (o.id != parent) continue;
            if (auto* td = std::get_if<TupletData>(&o.data))
                std::replace(td->items.begin(), td->items.end(), inner, new_id);
        }
    }
    return out;
}

core::Result<std::vector<Primitive>> replace_root(const Score& s, Id voice, Id root, Subtree subtree) noexcept {
    try {
        std::vector<Subtree> items;
        for (Id item : s.children(voice, Slot::voice_items)) {
            if (item == root) {
                subtree.front().parent = voice;
                subtree.front().slot = Slot::voice_items;
                items.push_back(subtree);
                continue;
            }
            auto sub = model::subtree_of(s, item);
            if (!sub) return core::fail(sub.error().code());
            items.push_back(std::move(sub).value());
        }
        return model::plan_replace_items(s, voice, std::move(items));
    } catch (const std::bad_alloc&) {
        return core::fail(core::ErrorCode::memory_nomem);
    } catch (const rd::ArithmeticError& e) {
        return core::fail(e.code);
    }
}

Score applied(const Score& s, const std::vector<Primitive>& ps) {
    auto r = model::apply_all(s, ps);
    if (!r) throw rd::ArithmeticError{r.error().code()};
    return std::move(r).value();
}

namespace {

// Merges adjacent implicit rests (no sources) and plain rest runs that
// touch them, so that notate writes one rest segment for them.
void merge_rests(std::vector<Segment>& segs) {
    std::vector<Segment> out;
    for (Segment& g : segs) {
        if (!out.empty()) {
            Segment& p = out.back();
            const bool p_free = !p.keep && !p.absent && p.kind != SegmentKind::sound && p.kind != SegmentKind::atomic &&
                                !p.explicit_rest && !p.typed;
            const bool g_free = !g.keep && !g.absent && g.kind == p.kind && !g.explicit_rest && !g.typed;
            if (p_free && g_free && add(p.onset, p.length) == g.onset && (p.events.empty() || g.events.empty())) {
                p.length = add(p.length, g.length);
                p.events.insert(p.events.end(), g.events.begin(), g.events.end());
                if (!p.events.empty()) p.events.clear(); // fresh rests: no source onsets to match
                continue;
            }
        }
        out.push_back(std::move(g));
    }
    segs = std::move(out);
}

} // namespace

core::Result<std::vector<Primitive>, CommandFailure>
plan_tuplet_write(const Score& s, Id tuplet, Rational t, Rational length, SegmentKind kind,
                  const std::vector<model::NoteData>& notes, std::optional<core::NotatedValue> typed,
                  const rhythm::Options& o) {
    return rd::guarded<std::vector<Primitive>>([&]() -> core::Result<std::vector<Primitive>, CommandFailure> {
        using Fail = core::Unexpected<CommandFailure>;
        const auto* td = rd::data_of<TupletData>(s, tuplet);
        if (!td) return Fail(failure(core::ErrorCode::model_precondition));
        auto h = rhythm::Hierarchy::for_tuplet(td->actual, td->normal, td->unit);
        if (!h) return Fail(failure(h.error().code()));
        const Rational content = h->length();
        const Rational e = add(t, length);
        if (t.sign() < 0 || length.sign() <= 0 || e > content) return Fail(failure(core::ErrorCode::model_precondition));
        std::vector<Segment> stream;
        rd::append_items(s, td->items, Rational(), content, stream);
        rd::mark_fixed(s, stream);
        std::vector<Segment> segs;
        auto implicit = [&](SegmentKind k, Rational at, Rational len) {
            if (len.sign() <= 0) return;
            Segment g;
            g.kind = k;
            g.onset = at;
            g.length = len;
            segs.push_back(std::move(g));
        };
        auto kept = [&](SegmentKind k, Rational at, Rational len, Id ev) {
            Segment g;
            g.kind = k;
            g.onset = at;
            g.length = len;
            g.events = {ev};
            g.keep = true;
            segs.push_back(std::move(g));
        };
        for (const Segment& seg : stream) {
            const Rational s0 = seg.onset, s1 = add(seg.onset, seg.length);
            const bool outside = s1 <= t || s0 >= e;
            if (seg.kind == SegmentKind::atomic) {
                if (outside) segs.push_back(seg);
                else if (s0 < t || s1 > e) return Fail(failure(core::ErrorCode::model_precondition, Reason::splits_atomic));
                continue;
            }
            const bool attack_overwritten = seg.kind == SegmentKind::sound && s0 >= t && s0 < e;
            const SegmentKind rest_kind = seg.kind == SegmentKind::sound ? SegmentKind::rest : seg.kind;
            Rational at = s0;
            for (Id ev : seg.events) {
                const Rational len = rd::item_length(s, ev, content);
                const Rational end = add(at, len);
                if (end <= t) {
                    kept(seg.kind, at, len, ev);
                } else if (at < t) {
                    Segment g;
                    g.kind = seg.kind;
                    g.onset = at;
                    g.length = sub(t, at);
                    g.events = {ev};
                    g.cut_tie = true;
                    segs.push_back(std::move(g));
                    if (end > e) implicit(rest_kind, e, sub(end, e));
                } else if (at < e) {
                    if (end > e) implicit(rest_kind, e, sub(end, e));
                } else if (attack_overwritten) {
                    implicit(SegmentKind::rest, at, len);
                } else {
                    kept(seg.kind, at, len, ev);
                }
                at = end;
            }
        }
        Segment written;
        written.kind = kind;
        written.onset = t;
        written.length = length;
        written.explicit_rest = kind == SegmentKind::rest;
        written.typed = typed;
        written.notes = notes;
        for (model::NoteData& n : written.notes) {
            n.attachments.clear();
            n.tie_target = Id();
            n.laissez_vibrer = false;
            n.tie_from_elsewhere = false;
        }
        segs.push_back(std::move(written));
        std::stable_sort(segs.begin(), segs.end(), [](const Segment& a, const Segment& b) { return a.onset < b.onset; });
        merge_rests(segs);

        rd::IdSource ids{s.allocator().next_value(), 0};
        const std::vector<rd::Frame> frames{rd::Frame{Rational(), content, *h, false}};
        auto items = rd::notate_frames(s, segs, frames, o, ids, false);
        Subtree tree;
        model::Object root = *s.find(tuplet);
        auto& data = std::get<TupletData>(root.data);
        data.items.clear();
        for (const Subtree& sub : items.front().items) data.items.push_back(sub.front().id);
        tree.push_back(root);
        for (Subtree& sub : items.front().items) {
            sub.front().parent = tuplet;
            sub.front().slot = Slot::tuplet_items;
            tree.insert(tree.end(), sub.begin(), sub.end());
        }
        Id root_item;
        const Id voice = voice_of(s, tuplet, &root_item);
        if (!voice.is_valid()) rd::broken();
        Subtree whole = replace_inner(s, root_item, tuplet, std::move(tree));
        std::vector<Primitive> out;
        Score cur = s;
        if (ids.used) rd::push(cur, model::AllocateIdsPrimitive{ids.used}, out);
        // Ties from notes outside to notes this write deletes are removed by
        // the ReplaceItems planner (nullify).
        auto plan = replace_root(cur, voice, root_item, std::move(whole));
        if (!plan) return Fail(failure(plan.error().code()));
        for (Primitive& p : *plan) rd::push(cur, std::move(p), out);
        return out;
    });
}

namespace {

// Creates the cells and voices of `targets` that do not exist yet in `cur`
// (empty), moves kept root items into their target voices (R-231), then
// emits the diff.
void emit_with_moves(Score& cur, std::vector<rd::CellContent>& targets, std::vector<Primitive>& out) {
    for (rd::CellContent& c : targets) {
        if (!c.present) continue;
        if (!cur.find(c.cell)) {
            Subtree tree;
            model::CellData cd;
            cd.bar = c.bar;
            for (const rd::VoiceContent& v : c.voices) cd.voices.push_back(v.id);
            tree.push_back(Object{c.cell, c.timeline, Slot::timeline_cells, cd});
            for (const rd::VoiceContent& v : c.voices) {
                model::VoiceData vd = v.data;
                vd.items.clear();
                tree.push_back(Object{v.id, c.cell, Slot::cell_voices, vd});
            }
            const std::size_t at = cur.children(c.timeline, Slot::timeline_cells).size();
            rd::push(cur, model::CreatePrimitive{c.timeline, Slot::timeline_cells, at, std::move(tree)}, out);
            continue;
        }
        for (std::size_t i = 0; i < c.voices.size(); ++i) {
            const rd::VoiceContent& v = c.voices[i];
            if (cur.find(v.id)) continue;
            model::VoiceData vd = v.data;
            vd.items.clear();
            const std::size_t at = std::min(i, cur.children(c.cell, Slot::cell_voices).size());
            rd::push(cur, model::CreatePrimitive{c.cell, Slot::cell_voices, at, Subtree{Object{v.id, c.cell, Slot::cell_voices, vd}}}, out);
        }
    }
    for (rd::CellContent& c : targets) {
        if (!c.present) continue;
        for (const rd::VoiceContent& v : c.voices) {
            for (const Subtree& sub : v.items) {
                const Id id = sub.front().id;
                const Object* o = cur.find(id);
                if (!o || o->parent == v.id) continue;
                const std::size_t at = cur.children(v.id, Slot::voice_items).size();
                auto mv = model::make_move(cur, id, v.id, Slot::voice_items, at);
                if (!mv) throw rd::ArithmeticError{mv.error().code()};
                rd::push(cur, std::move(mv).value(), out);
            }
        }
    }
    rd::emit(cur, targets, out);
}

} // namespace

core::Result<std::vector<Primitive>, CommandFailure>
plan_insert(const Score& score, const rhythm::WriteRequest& req, const rhythm::Options& o,
            const std::vector<std::int64_t>& other_voices) {
    return rd::guarded<std::vector<Primitive>>([&]() -> core::Result<std::vector<Primitive>, CommandFailure> {
        using Fail = core::Unexpected<CommandFailure>;
        auto built = model::BarMap::build(score, req.voice.flow);
        if (!built) return Fail(failure(built.error().code()));
        model::BarMap bars = std::move(built).value();
        if (bars.size() == 0 || req.voice.voice < 1 || req.voice.voice > 8)
            return Fail(failure(core::ErrorCode::model_precondition, Reason::voice_limit));
        const Rational t = req.onset, d = req.length;
        if (t.sign() < 0 || d.sign() <= 0 || t >= bars.length() ||
            (req.kind == SegmentKind::sound && req.notes.empty()))
            return Fail(failure(core::ErrorCode::model_precondition));
        const Id timeline = rd::find_timeline(score, req.voice.flow, req.voice.staff);
        if (!timeline.is_valid()) return Fail(failure(core::ErrorCode::model_precondition));
        const std::size_t first = bar_index(bars, t);
        const std::size_t last = bars.size() - 1;

        std::vector<std::int64_t> numbers{req.voice.voice};
        for (std::int64_t v : other_voices)
            if (std::find(numbers.begin(), numbers.end(), v) == numbers.end()) numbers.push_back(v);

        // The shifted segment lists of every voice.
        struct Shifted {
            std::int64_t number;
            std::vector<Segment> segs;
            Rational end; // end of the last sounding or kept segment
        };
        std::vector<Shifted> voices;
        Rational needed = bars.length();
        for (std::int64_t number : numbers) {
            auto stream = rhythm::read_stream(score, bars, rhythm::VoiceRef{req.voice.flow, req.voice.staff, number}, first, last);
            if (!stream) return Fail(stream.error());
            const bool any_present = std::any_of(stream->segments.begin(), stream->segments.end(),
                                                 [](const Segment& g) { return !g.absent; });
            if (number != req.voice.voice && !any_present) continue;
            const SegmentKind fill = number == 1 || !o.secondary_fill_spaces ? SegmentKind::rest : SegmentKind::space;
            Shifted sh{number, {}, Rational()};
            auto free_seg = [&](SegmentKind k, Rational at, Rational len) {
                Segment g;
                g.kind = k;
                g.onset = at;
                g.length = len;
                return g;
            };
            for (Segment seg : stream->segments) {
                const Rational s0 = seg.onset, s1 = add(seg.onset, seg.length);
                const bool silent = seg.absent || ((seg.kind == SegmentKind::rest || seg.kind == SegmentKind::space) && !seg.keep);
                if (s1 <= t) {
                    if (seg.absent) seg = free_seg(fill, s0, seg.length);
                    sh.segs.push_back(std::move(seg));
                    continue;
                }
                if (s0 < t) {
                    if (!silent) return Fail(failure(core::ErrorCode::model_precondition, Reason::splits_atomic));
                    const SegmentKind k = seg.absent ? fill : seg.kind;
                    sh.segs.push_back(free_seg(k, s0, sub(t, s0)));
                    sh.segs.push_back(free_seg(k, add(t, d), sub(s1, t)));
                    continue;
                }
                if (silent) {
                    sh.segs.push_back(free_seg(seg.absent ? fill : seg.kind, add(s0, d), seg.length));
                    continue;
                }
                seg.onset = add(s0, d);
                seg.typed.reset();
                sh.end = std::max(sh.end, add(seg.onset, seg.length));
                sh.segs.push_back(std::move(seg));
            }
            if (number == req.voice.voice) {
                Segment w;
                w.kind = req.kind;
                w.onset = t;
                w.length = d;
                w.explicit_rest = req.kind == SegmentKind::rest;
                w.typed = req.typed;
                w.notes = req.notes;
                for (model::NoteData& n : w.notes) {
                    n.attachments.clear();
                    n.tie_target = Id();
                    n.laissez_vibrer = false;
                    n.tie_from_elsewhere = false;
                }
                sh.end = std::max(sh.end, add(t, d));
                sh.segs.push_back(std::move(w));
            } else {
                sh.segs.push_back(free_seg(fill, t, d));
            }
            std::stable_sort(sh.segs.begin(), sh.segs.end(), [](const Segment& a, const Segment& b) { return a.onset < b.onset; });
            needed = std::max(needed, sh.end);
            voices.push_back(std::move(sh));
        }

        std::vector<Primitive> out;
        Score cur = score;
        // Bars appended for sounding content pushed past the end (R-032).
        if (needed > bars.length()) {
            const Rational last_dur = bars.duration_of(last);
            const Rational excess = sub(needed, bars.length());
            const Rational q = div(excess, last_dur);
            std::int64_t count = q.num() / q.den();
            if (count * q.den() != q.num()) ++count;
            auto plan = model::plan_insert_bars(cur, req.voice.flow, bars.size(), static_cast<std::size_t>(count), last_dur);
            if (!plan) return Fail(failure(plan.error().code()));
            for (Primitive& p : *plan) rd::push(cur, std::move(p), out);
            auto again = model::BarMap::build(cur, req.voice.flow);
            if (!again) return Fail(failure(again.error().code()));
            bars = std::move(again).value();
        }
        const std::size_t new_last = bars.size() - 1;
        const Rational flow_end = bars.length();
        const auto frames = rd::bar_frames(cur, bars, timeline, first, new_last, req.voice.voice);
        rd::IdSource ids{cur.allocator().next_value(), 0};
        std::vector<rd::CellContent> targets;
        for (std::size_t i = first; i <= new_last; ++i) targets.push_back(rd::read_cell(cur, timeline, bars.bar_at(i)));
        auto frame_end = [&](Rational at) {
            for (const rd::Frame& f : frames)
                if (f.start <= at && at < add(f.start, f.length)) return add(f.start, f.length);
            return flow_end;
        };
        for (Shifted& sh : voices) {
            const SegmentKind fill = sh.number == 1 || !o.secondary_fill_spaces ? SegmentKind::rest : SegmentKind::space;
            // Silence past the end of the flow is dropped; the end is filled.
            std::vector<Segment> segs;
            for (Segment& g : sh.segs) {
                if (g.onset >= flow_end) continue;
                if (add(g.onset, g.length) > flow_end) {
                    if (!g.events.empty() || g.keep) rd::broken(); // sounding content was counted in `needed`
                    g.length = sub(flow_end, g.onset);
                }
                // Kept chains and atomic blocks must not cross a barline.
                if ((g.keep || g.kind == SegmentKind::atomic) && add(g.onset, g.length) > frame_end(g.onset))
                    return Fail(failure(core::ErrorCode::model_precondition,
                                        g.kind == SegmentKind::atomic ? Reason::tuplet_crosses_bar : Reason::splits_atomic));
                segs.push_back(std::move(g));
            }
            Rational end = segs.empty() ? frames.front().start : add(segs.back().onset, segs.back().length);
            if (end < flow_end) {
                Segment g;
                g.kind = fill;
                g.onset = end;
                g.length = sub(flow_end, end);
                segs.push_back(std::move(g));
            }
            // Rest segments are written from scratch (their old IDs stay
            // with the time they were at only if unchanged; simpler: fresh).
            for (Segment& g : segs)
                if (!g.keep && g.kind != SegmentKind::sound && g.kind != SegmentKind::atomic && g.onset >= req.onset)
                    g.events.clear();
            merge_rests(segs);
            std::vector<rd::Frame> fr = rd::bar_frames(cur, bars, timeline, first, new_last, sh.number);
            auto written = rd::notate_frames(cur, segs, fr, o, ids, false);
            for (std::size_t i = 0; i < targets.size(); ++i) rd::place(targets[i], sh.number, std::move(written[i]), ids);
        }
        if (ids.used) {
            // One allocation for the whole command (R-200): merged by the
            // pipeline with the bar insertion's.
            rd::push(cur, model::AllocateIdsPrimitive{ids.used}, out);
        }
        emit_with_moves(cur, targets, out);
        return out;
    });
}

} // namespace jubelle::editing::input::detail
