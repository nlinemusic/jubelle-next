// Writing segments into the model (SPEC-021-R-069, R-072, R-076, R-201):
// notate, cell targets and their primitives, and plan_write (overwrite of
// one span, R-029 items 2 to 4 and 6). T-M02-02.
#include "jubelle/editing/rhythm.h"

#include "rhythm_model.h"

#include <algorithm>

namespace jubelle::editing::rhythm {

using namespace detail;
using model::CreatePrimitive;
using model::EventData;
using model::EventVariant;
using model::NoteData;
using model::Primitive;
using model::Subtree;
using model::TupletData;

namespace detail {

namespace {

Subtree subtree(const Score& s, Id id) {
    auto r = model::subtree_of(s, id);
    if (!r) throw ArithmeticError{r.error().code()};
    return std::move(r).value();
}

model::NoteValue stored(NotatedValue v) { return model::NoteValue{v.base(), v.dots()}; }

std::size_t frame_of(const std::vector<Frame>& frames, Rational t) {
    auto it = std::upper_bound(frames.begin(), frames.end(), t,
                               [](Rational v, const Frame& f) { return v < f.start; });
    if (it == frames.begin()) broken();
    return static_cast<std::size_t>(it - frames.begin()) - 1;
}

struct Piece {
    std::size_t frame;
    Rational at; // stream time
    WrittenValue written;
};

// R-069: the segment split at every frame boundary, each part written by
// write_values (R-074: a typed value inside one frame is kept).
std::vector<Piece> pieces(const Segment& seg, const std::vector<Frame>& frames, const Options& o) {
    std::vector<Piece> out;
    const Rational end = add(seg.onset, seg.length);
    for (Rational t = seg.onset; t < end;) {
        const std::size_t fi = frame_of(frames, t);
        const Frame& f = frames[fi];
        const Rational pe = std::min(end, add(f.start, f.length));
        const Rational off = sub(t, f.start), len = sub(pe, t);
        if (seg.typed && t == seg.onset && pe == end && seg.typed->plain_duration() == len) {
            out.push_back(Piece{fi, t, WrittenValue{off, *seg.typed, false}});
        } else {
            auto values = write_values(seg.kind, off, len, f.hierarchy, o, f.voice1);
            if (!values) throw values.error();
            for (const WrittenValue& w : *values) out.push_back(Piece{fi, add(f.start, w.offset), w});
        }
        t = pe;
    }
    return out;
}

// The onsets of a segment's source events.
std::vector<std::pair<Rational, Id>> source_onsets(const Score& s, const Segment& seg,
                                                   const std::vector<Frame>& frames) {
    std::vector<std::pair<Rational, Id>> out;
    Rational t = seg.onset;
    for (Id e : seg.events) {
        out.push_back({t, e});
        t = add(t, item_length(s, e, frames[frame_of(frames, t)].length));
    }
    return out;
}

// R-076: a fragment at the same place as a source event keeps that event's
// ID (the first fragment always does, being at the segment's onset).
// [confirm] R-076's "same in number and position" is applied per fragment.
std::optional<std::size_t> match(const std::vector<std::pair<Rational, Id>>& sources, std::vector<bool>& used,
                                 Rational at) {
    for (std::size_t i = 0; i < sources.size(); ++i)
        if (!used[i] && sources[i].first == at) {
            used[i] = true;
            return i;
        }
    return std::nullopt;
}

void write_rests(const Score& s, const Segment& seg, const std::vector<Piece>& pcs,
                 const std::vector<Frame>& frames, IdSource& ids, std::vector<FrameItems>& out) {
    const auto sources = source_onsets(s, seg, frames);
    std::vector<bool> used(sources.size(), false);
    EventData tmpl;
    tmpl.variant = seg.kind == SegmentKind::space ? EventVariant::space : EventVariant::rest;
    if (!sources.empty()) {
        const auto* first = data_of<EventData>(s, sources.front().second);
        if (!first) broken();
        tmpl = *first;
        tmpl.notes.clear();
        tmpl.grace_groups.clear();
        tmpl.attachments.clear();
        tmpl.generation_tag = Id();
    }
    tmpl.explicit_duration.reset();
    for (const Piece& p : pcs) {
        Subtree sub;
        if (auto i = match(sources, used, p.at)) {
            sub = subtree(s, sources[*i].second);
        } else {
            sub.push_back(model::Object{ids.take(), Id(), Slot::voice_items, tmpl});
        }
        auto& e = std::get<EventData>(sub.front().data);
        e.value = stored(p.written.value);
        e.bar_rest = p.written.bar_rest;
        e.explicit_duration.reset();
        out[p.frame].items.push_back(std::move(sub));
        out[p.frame].absent = false;
    }
}

void write_sound(const Score& s, const Segment& seg, const std::vector<Piece>& pcs,
                 const std::vector<Frame>& frames, IdSource& ids, std::vector<FrameItems>& out) {
    const auto sources = source_onsets(s, seg, frames);
    const auto chain = seg.events.empty() ? std::vector<std::vector<Id>>{} : chain_notes(s, seg.events);
    std::vector<NoteData> tmpl_notes;
    EventData tmpl;
    tmpl.variant = EventVariant::chord;
    if (seg.events.empty()) {
        tmpl_notes = seg.notes;
    } else {
        const auto* first = data_of<EventData>(s, seg.events.front());
        if (!first) broken();
        tmpl = *first;
        for (Id n : chain.front()) {
            const auto* nd = data_of<NoteData>(s, n);
            if (!nd) broken();
            tmpl_notes.push_back(*nd);
        }
    }
    tmpl.notes.clear();
    tmpl.grace_groups.clear();
    tmpl.attachments.clear();
    tmpl.generation_tag = Id();
    tmpl.explicit_duration.reset();
    tmpl.bar_rest = false;
    for (NoteData& n : tmpl_notes) {
        n.attachments.clear();
        n.tie_target = Id();
        n.laissez_vibrer = false;
        n.tie_from_elsewhere = false;
    }
    const std::size_t count = tmpl_notes.size();
    if (count == 0) throw failure(core::ErrorCode::model_precondition);
    // The outgoing ties of the segment's end (R-007: they go to the last
    // fragment), unless the sound was shortened.
    std::vector<Id> tail(count);
    std::vector<bool> lv(count, false);
    if (!chain.empty() && !seg.cut_tie) {
        for (std::size_t j = 0; j < count; ++j) {
            const auto* nd = data_of<NoteData>(s, chain.back()[j]);
            if (!nd) broken();
            tail[j] = nd->tie_target;
            lv[j] = nd->laissez_vibrer;
        }
    }
    const std::size_t n = pcs.size();
    std::vector<bool> used(sources.size(), false);
    std::vector<std::optional<std::size_t>> matched(n);
    std::vector<Id> events(n);
    std::vector<std::vector<Id>> notes(n);
    for (std::size_t k = 0; k < n; ++k) {
        matched[k] = match(sources, used, pcs[k].at);
        if (matched[k]) {
            events[k] = sources[*matched[k]].second;
            notes[k] = chain[*matched[k]];
        } else {
            events[k] = ids.take();
            for (std::size_t j = 0; j < count; ++j) notes[k].push_back(ids.take());
        }
    }
    for (std::size_t k = 0; k < n; ++k) {
        auto tie_of = [&](std::size_t j) { return k + 1 < n ? notes[k + 1][j] : tail[j]; };
        Subtree sub;
        if (matched[k]) {
            sub = subtree(s, events[k]);
            for (model::Object& o : sub) {
                auto* nd = std::get_if<NoteData>(&o.data);
                if (!nd || o.parent != events[k]) continue;
                auto it = std::find(notes[k].begin(), notes[k].end(), o.id);
                if (it == notes[k].end()) broken();
                const auto j = static_cast<std::size_t>(it - notes[k].begin());
                nd->tie_target = tie_of(j);
                nd->laissez_vibrer = k + 1 < n ? false : lv[j];
                if (k > 0) nd->tie_from_elsewhere = false;
            }
        } else {
            EventData e = tmpl;
            e.notes = notes[k];
            sub.push_back(model::Object{events[k], Id(), Slot::voice_items, e});
            for (std::size_t j = 0; j < count; ++j) {
                NoteData nd = tmpl_notes[j];
                nd.tie_target = tie_of(j);
                nd.laissez_vibrer = k + 1 < n ? false : lv[j];
                nd.tie_from_elsewhere = k == 0 && !chain.empty() ? nd.tie_from_elsewhere : false;
                sub.push_back(model::Object{notes[k][j], events[k], Slot::event_notes, nd});
            }
        }
        auto& e = std::get<EventData>(sub.front().data);
        e.value = stored(pcs[k].written.value);
        e.bar_rest = false;
        e.explicit_duration.reset();
        out[pcs[k].frame].items.push_back(std::move(sub));
        out[pcs[k].frame].absent = false;
    }
}

Subtree regroup_tuplet(const Score& s, Id tuplet, const Options& o, IdSource& ids);

void write_kept(const Score& s, const Segment& seg, const std::vector<Frame>& frames, const Options& o,
                IdSource& ids, bool regroup, std::vector<FrameItems>& out) {
    Rational t = seg.onset;
    for (Id item : seg.events) {
        const std::size_t fi = frame_of(frames, t);
        if (regroup && seg.kind == SegmentKind::atomic && data_of<TupletData>(s, item))
            out[fi].items.push_back(regroup_tuplet(s, item, o, ids));
        else
            out[fi].items.push_back(subtree(s, item));
        out[fi].absent = false;
        t = add(t, item_length(s, item, frames[fi].length));
    }
}

// R-077: a tuplet is regrouped inside, under its own hierarchy (R-069 item 3).
Subtree regroup_tuplet(const Score& s, Id tuplet, const Options& o, IdSource& ids) {
    const auto* td = data_of<TupletData>(s, tuplet);
    if (!td) broken();
    auto h = Hierarchy::for_tuplet(td->actual, td->normal, td->unit);
    if (!h) throw ArithmeticError{h.error().code()};
    std::vector<Segment> segs;
    append_items(s, td->items, Rational(), h->length(), segs);
    mark_fixed(s, segs);
    const std::vector<Frame> frames{Frame{Rational(), h->length(), *h, false}};
    auto items = notate_frames(s, segs, frames, o, ids, true);
    Subtree out;
    model::Object root = s.find(tuplet)->to_object();
    auto& data = std::get<TupletData>(root.data);
    data.items.clear();
    for (const Subtree& sub : items.front().items) data.items.push_back(sub.front().id);
    out.push_back(root);
    for (Subtree& sub : items.front().items) {
        sub.front().parent = tuplet;
        sub.front().slot = Slot::tuplet_items;
        out.insert(out.end(), sub.begin(), sub.end());
    }
    return out;
}

} // namespace

std::vector<Frame> bar_frames(const Score& s, const model::BarMap& bars, Id timeline, std::size_t first,
                              std::size_t last, std::int64_t voice) {
    std::vector<Frame> out;
    for (std::size_t i = first; i <= last; ++i)
        out.push_back(Frame{bars.start_of(i), bars.duration_of(i), bar_hierarchy(s, bars, timeline, i), voice == 1});
    return out;
}

std::vector<FrameItems> notate_frames(const Score& s, const std::vector<Segment>& segments,
                                      const std::vector<Frame>& frames, const Options& o, IdSource& ids,
                                      bool regroup) {
    std::vector<FrameItems> out(frames.size());
    for (const Segment& seg : segments) {
        if (seg.absent) continue;
        if (seg.keep || seg.kind == SegmentKind::atomic) {
            write_kept(s, seg, frames, o, ids, regroup, out);
            continue;
        }
        const auto pcs = pieces(seg, frames, o);
        if (seg.kind == SegmentKind::sound)
            write_sound(s, seg, pcs, frames, ids, out);
        else
            write_rests(s, seg, pcs, frames, ids, out);
    }
    return out;
}

CellContent read_cell(const Score& s, Id timeline, Id bar) {
    CellContent c;
    c.timeline = timeline;
    c.bar = bar;
    c.cell = find_cell(s, timeline, bar);
    if (!c.cell.is_valid()) return c;
    c.present = true;
    for (Id v : s.children(c.cell, Slot::cell_voices)) {
        const auto* vd = data_of<model::VoiceData>(s, v);
        if (!vd) broken();
        VoiceContent vc{v, *vd, {}};
        for (Id item : vd->items) vc.items.push_back(subtree(s, item));
        c.voices.push_back(std::move(vc));
    }
    return c;
}

void place(CellContent& cell, std::int64_t number, FrameItems items, IdSource& ids) {
    auto it = std::find_if(cell.voices.begin(), cell.voices.end(),
                           [&](const VoiceContent& v) { return v.data.number == number; });
    if (items.absent) {
        if (it != cell.voices.end()) cell.voices.erase(it);
        return;
    }
    if (!cell.present) {
        cell.present = true;
        cell.cell = ids.take();
        if (number != 1) {
            // A new cell holds voice 1 as a bar rest (SPEC-001-R-045).
            VoiceContent v1{ids.take(), model::VoiceData{}, {}};
            EventData rest;
            rest.variant = EventVariant::rest;
            rest.bar_rest = true;
            rest.value = model::NoteValue{core::BaseValue::whole, 0};
            v1.items.push_back(Subtree{model::Object{ids.take(), v1.id, Slot::voice_items, rest}});
            cell.voices.push_back(std::move(v1));
        }
        it = cell.voices.end();
    }
    if (it == cell.voices.end()) {
        model::VoiceData vd;
        vd.number = number;
        VoiceContent v{ids.take(), vd, {}};
        auto at = std::find_if(cell.voices.begin(), cell.voices.end(),
                               [&](const VoiceContent& x) { return x.data.number > number; });
        it = cell.voices.insert(at, std::move(v));
    }
    it->items = std::move(items.items);
}

void push(Score& cur, Primitive p, std::vector<Primitive>& out) {
    auto next = model::apply_primitive(cur, p);
    if (!next) throw ArithmeticError{next.error().code()};
    cur = std::move(next).value();
    out.push_back(std::move(p));
}

namespace {

// Deletes a voice or a cell, first applying the on-delete policies of the
// references to what it holds (SPEC-001-R-161).
void remove_object(Score& cur, Id id, std::vector<Primitive>& out) {
    std::vector<Id> voices;
    if (data_of<model::VoiceData>(cur, id)) {
        voices.push_back(id);
    } else {
        const auto list = cur.children(id, Slot::cell_voices);
        voices.assign(list.begin(), list.end());
    }
    for (Id v : voices) {
        auto plan = model::plan_replace_items(cur, v, {});
        if (!plan) throw ArithmeticError{plan.error().code()};
        for (Primitive& p : *plan)
            if (!std::holds_alternative<model::ReplaceItemsPrimitive>(p)) push(cur, std::move(p), out);
    }
    auto del = model::make_delete(cur, id);
    if (!del) throw ArithmeticError{del.error().code()};
    push(cur, std::move(del).value(), out);
}

template <class F>
void each_note(std::vector<CellContent>& targets, F&& f) {
    for (CellContent& c : targets)
        for (VoiceContent& v : c.voices)
            for (Subtree& sub : v.items)
                for (model::Object& o : sub)
                    if (auto* n = std::get_if<NoteData>(&o.data)) f(o.id, *n);
}

} // namespace

void emit(Score& cur, std::vector<CellContent>& targets, std::vector<Primitive>& out) {
    // Ties to notes that the targets delete are removed (R-049).
    // Only the identities of old notes are needed for the tie sweep;
    // avoid constructing deep copies of every existing CellContent (and
    // its attachments, grace groups and event subtrees) just to discard
    // them. Walk the immutable model's owned children instead.
    std::set<Id> old_notes, new_notes;
    std::vector<Id> pending;
    for (const CellContent& t : targets) {
        const Id cell = find_cell(cur, t.timeline, t.bar);
        if (cell.is_valid()) pending.push_back(cell);
    }
    while (!pending.empty()) {
        const Id id = pending.back();
        pending.pop_back();
        const auto object = cur.find(id);
        if (!object) broken();
        if (object->get_if<NoteData>()) {
            old_notes.insert(id);
            continue;
        }
        for (Slot slot : model::slots_of(object->kind())) {
            const auto children = cur.children(id, slot);
            pending.insert(pending.end(), children.begin(), children.end());
        }
    }
    each_note(targets, [&](Id id, NoteData&) { new_notes.insert(id); });
    each_note(targets, [&](Id, NoteData& n) {
        if (n.tie_target.is_valid() && old_notes.count(n.tie_target) && !new_notes.count(n.tie_target))
            n.tie_target = Id();
    });
    for (CellContent& t : targets) {
        for (VoiceContent& v : t.voices) {
            v.data.items.clear();
            for (Subtree& sub : v.items) {
                sub.front().parent = v.id;
                sub.front().slot = Slot::voice_items;
                v.data.items.push_back(sub.front().id);
            }
        }
        const Id cell = find_cell(cur, t.timeline, t.bar);
        if (!t.present) {
            if (cell.is_valid()) remove_object(cur, cell, out);
            continue;
        }
        if (!cell.is_valid()) {
            Subtree tree;
            model::CellData cd;
            cd.bar = t.bar;
            for (const VoiceContent& v : t.voices) cd.voices.push_back(v.id);
            tree.push_back(model::Object{t.cell, t.timeline, Slot::timeline_cells, cd});
            for (const VoiceContent& v : t.voices) {
                tree.push_back(model::Object{v.id, t.cell, Slot::cell_voices, v.data});
                for (const Subtree& sub : v.items) tree.insert(tree.end(), sub.begin(), sub.end());
            }
            const std::size_t at = cur.children(t.timeline, Slot::timeline_cells).size();
            push(cur, CreatePrimitive{t.timeline, Slot::timeline_cells, at, std::move(tree)}, out);
            continue;
        }
        const auto listed = cur.children(cell, Slot::cell_voices);
        const std::vector<Id> existing(listed.begin(), listed.end());
        for (Id v : existing) {
            const bool kept = std::any_of(t.voices.begin(), t.voices.end(), [&](const VoiceContent& x) { return x.id == v; });
            if (!kept) remove_object(cur, v, out);
        }
        for (std::size_t i = 0; i < t.voices.size(); ++i) {
            const VoiceContent& v = t.voices[i];
            if (cur.find(v.id) == nullptr) {
                Subtree tree{model::Object{v.id, cell, Slot::cell_voices, v.data}};
                for (const Subtree& sub : v.items) tree.insert(tree.end(), sub.begin(), sub.end());
                const std::size_t at = std::min(i, cur.children(cell, Slot::cell_voices).size());
                push(cur, CreatePrimitive{cell, Slot::cell_voices, at, std::move(tree)}, out);
                continue;
            }
            std::vector<Subtree> now;
            for (Id item : cur.children(v.id, Slot::voice_items)) now.push_back(subtree(cur, item));
            if (now == v.items) continue;
            auto plan = model::plan_replace_items(cur, v.id, v.items);
            if (!plan) throw ArithmeticError{plan.error().code()};
            for (Primitive& p : *plan) push(cur, std::move(p), out);
        }
    }
}

} // namespace detail

// --- plan_write ----------------------------------------------------------------------

namespace {

Id voice_at(const Score& s, Id timeline, const model::BarMap& bars, std::size_t index, std::int64_t number) {
    return find_voice(s, find_cell(s, timeline, bars.bar_at(index)), number);
}

// The first item of a voice in a bar, or the last.
Id edge_item(const Score& s, Id voice, bool last) {
    if (!voice.is_valid()) return Id();
    const auto items = s.children(voice, Slot::voice_items);
    if (items.empty()) return Id();
    return last ? items.back() : items.front();
}

} // namespace

core::Result<std::vector<Primitive>, CommandFailure> plan_write(const model::Score& score,
                                                                const WriteRequest& req, const Options& o) {
    return guarded<std::vector<Primitive>>([&]() -> core::Result<std::vector<Primitive>, CommandFailure> {
        using Fail = core::Unexpected<CommandFailure>;
        auto built = model::BarMap::build(score, req.voice.flow);
        if (!built) return Fail(failure(built.error().code()));
        const model::BarMap& bars = *built;
        if (req.voice.voice < 1 || req.voice.voice > 8)
            return Fail(failure(core::ErrorCode::model_precondition, Reason::voice_limit));
        if ((req.kind != SegmentKind::sound && req.kind != SegmentKind::rest) || req.length.sign() <= 0 ||
            req.onset.sign() < 0 || (req.kind == SegmentKind::sound && req.notes.empty()))
            return Fail(failure(core::ErrorCode::model_precondition));
        const Rational t = req.onset, e = add(req.onset, req.length);
        if (e > bars.length() || bars.size() == 0) return Fail(failure(core::ErrorCode::model_precondition));
        const Id staff_timeline = find_timeline(score, req.voice.flow, req.voice.staff);
        auto bar_index = [&](Rational time, bool end) {
            auto pos = bars.position_at(time);
            if (!pos) throw ArithmeticError{pos.error().code()};
            auto i = bars.index_of(pos->bar);
            if (!i) broken();
            return (end && pos->offset.is_zero() && *i > 0) ? *i - 1 : *i;
        };
        const std::size_t first = bar_index(t, false);
        std::size_t last = bar_index(e, true);

        // Whether a sound segment's attack is its own (not tied in from the
        // bar before the stream).
        auto own_attack = [&](const VoiceStream& st, std::size_t k) {
            if (k != 0 || st.first_bar == 0) return true;
            const Id before = edge_item(score, voice_at(score, staff_timeline, bars, st.first_bar - 1, req.voice.voice), true);
            return !(before.is_valid() && continues(score, before, st.segments[k].events.front()));
        };
        VoiceStream stream;
        for (;;) {
            auto read = read_stream(score, bars, req.voice, first, last);
            if (!read) return Fail(read.error());
            stream = std::move(read).value();
            bool extend = false;
            for (std::size_t k = 0; k < stream.segments.size(); ++k) {
                const Segment& seg = stream.segments[k];
                if (seg.kind != SegmentKind::sound || seg.onset < t || seg.onset >= e || !own_attack(stream, k)) continue;
                if (seg.events.empty() || last + 1 >= bars.size()) continue;
                const Id next = edge_item(score, voice_at(score, staff_timeline, bars, last + 1, req.voice.voice), false);
                if (next.is_valid() && add(seg.onset, seg.length) == bars.start_of(last + 1) &&
                    continues(score, seg.events.back(), next))
                    extend = true;
            }
            if (!extend) break;
            ++last; // R-029 item 3: the whole tie chain becomes rests
        }

        // The new segments (R-029 item 3).
        const SegmentKind fill_kind = req.voice.voice == 1 || !o.secondary_fill_spaces ? SegmentKind::rest : SegmentKind::space;
        std::vector<Segment> segs;
        auto implicit = [&](SegmentKind kind, Rational at, Rational len) {
            if (len.sign() <= 0) return;
            Segment g;
            g.kind = kind;
            g.onset = at;
            g.length = len;
            segs.push_back(std::move(g));
        };
        auto kept = [&](SegmentKind kind, Rational at, Rational len, Id ev) {
            Segment g;
            g.kind = kind;
            g.onset = at;
            g.length = len;
            g.events = {ev};
            g.keep = true;
            segs.push_back(std::move(g));
        };
        for (std::size_t k = 0; k < stream.segments.size(); ++k) {
            const Segment& seg = stream.segments[k];
            const Rational s0 = seg.onset, s1 = add(seg.onset, seg.length);
            const bool outside = s1 <= t || s0 >= e;
            if (seg.absent) {
                if (outside) {
                    segs.push_back(seg);
                } else {
                    implicit(fill_kind, s0, sub(t, s0));
                    implicit(fill_kind, e, sub(s1, e));
                }
                continue;
            }
            if (seg.kind == SegmentKind::atomic) {
                if (outside) segs.push_back(seg);
                else if (s0 < t || s1 > e) return Fail(failure(core::ErrorCode::model_precondition, Reason::splits_atomic));
                continue;
            }
            const bool attack_overwritten = seg.kind == SegmentKind::sound && s0 >= t && s0 < e && own_attack(stream, k);
            const SegmentKind rest_kind = seg.kind == SegmentKind::sound ? SegmentKind::rest : seg.kind;
            Rational at = s0;
            for (Id ev : seg.events) {
                const std::size_t bi = bar_index(at, false);
                const Rational len = item_length(score, ev, bars.duration_of(bi));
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
        written.kind = req.kind;
        written.onset = t;
        written.length = req.length;
        written.explicit_rest = req.kind == SegmentKind::rest;
        written.typed = req.typed;
        written.notes = req.notes;
        for (NoteData& n : written.notes) {
            n.attachments.clear();
            n.tie_target = Id();
            n.laissez_vibrer = false;
            n.tie_from_elsewhere = false;
        }
        segs.push_back(std::move(written));
        std::stable_sort(segs.begin(), segs.end(), [](const Segment& a, const Segment& b) { return a.onset < b.onset; });

        IdSource ids{score.allocator().next_value(), 0};
        Id timeline = staff_timeline;
        std::optional<model::Object> new_timeline;
        if (!timeline.is_valid()) {
            timeline = ids.take();
            model::StaffTimelineData td;
            td.staff = req.voice.staff;
            new_timeline = model::Object{timeline, req.voice.flow, Slot::flow_staff_timelines, td};
        }
        const auto frames = bar_frames(score, bars, staff_timeline, stream.first_bar, last, req.voice.voice);
        auto written_items = notate_frames(score, segs, frames, o, ids, false);
        std::vector<CellContent> targets;
        for (std::size_t i = 0; i < frames.size(); ++i) {
            CellContent c = read_cell(score, timeline, bars.bar_at(stream.first_bar + i));
            place(c, req.voice.voice, std::move(written_items[i]), ids);
            targets.push_back(std::move(c));
        }
        std::vector<Primitive> out;
        Score cur = score;
        if (ids.used) push(cur, model::AllocateIdsPrimitive{ids.used}, out);
        if (new_timeline) {
            const std::size_t at = cur.children(req.voice.flow, Slot::flow_staff_timelines).size();
            push(cur, CreatePrimitive{req.voice.flow, Slot::flow_staff_timelines, at, {*new_timeline}}, out);
        }
        emit(cur, targets, out);
        return out;
    });
}

} // namespace jubelle::editing::rhythm
