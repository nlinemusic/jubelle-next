// Editing existing music: shared helpers (T-M02-05). Where an event is,
// what a selection holds, items as segments, and the writers that turn
// rewritten segments into primitives (SPEC-021-R-201, R-231).
#include "edit_internal.h"

#include "jubelle/model/edit.h"

#include <algorithm>
#include <charconv>

namespace jubelle::editing::edit::detail {

using model::TupletData;

// --- Parameters -------------------------------------------------------------------------

std::string param(const CommandContext& c, const std::string& key, const std::string& fallback) {
    auto it = c.parameters.find(key);
    return it == c.parameters.end() ? fallback : it->second;
}

bool param_int(const CommandContext& c, const std::string& key, std::int64_t& out) {
    const std::string v = param(c, key);
    if (v.empty()) return false;
    const char* b = v.data() + (v[0] == '+' ? 1 : 0);
    auto r = std::from_chars(b, v.data() + v.size(), out);
    return r.ec == std::errc() && r.ptr == v.data() + v.size();
}

bool param_on(const CommandContext& c, const std::string& key) {
    const std::string v = param(c, key);
    return v == "on" || v == "1" || v == "yes" || v == "true";
}

std::optional<Rational> param_rational(const CommandContext& c, const std::string& key) {
    const std::string v = param(c, key);
    if (v.empty()) return std::nullopt;
    const auto slash = v.find('/');
    std::int64_t n = 0, d = 1;
    const std::string num = v.substr(0, slash);
    auto r = std::from_chars(num.data(), num.data() + num.size(), n);
    if (r.ec != std::errc() || r.ptr != num.data() + num.size()) return std::nullopt;
    if (slash != std::string::npos) {
        const std::string den = v.substr(slash + 1);
        auto r2 = std::from_chars(den.data(), den.data() + den.size(), d);
        if (r2.ec != std::errc() || r2.ptr != den.data() + den.size()) return std::nullopt;
    }
    auto q = Rational::make(n, d);
    if (!q) return std::nullopt;
    return *q;
}

std::optional<core::BaseValue> base_of(const std::string& v) {
    if (v == "B" || v == "breve") return core::BaseValue::breve;
    if (v == "1") return core::BaseValue::whole;
    if (v == "2") return core::BaseValue::half;
    if (v == "4") return core::BaseValue::quarter;
    if (v == "8") return core::BaseValue::eighth;
    if (v == "16") return core::BaseValue::n16th;
    if (v == "32") return core::BaseValue::n32nd;
    if (v == "64") return core::BaseValue::n64th;
    if (v == "128") return core::BaseValue::n128th;
    return std::nullopt;
}

CommandFailure precondition(Reason r) { return failure(core::ErrorCode::model_precondition, r); }

// --- Bar maps ---------------------------------------------------------------------------

const model::BarMap& Bars::of(Id flow) {
    auto it = maps.find(flow);
    if (it != maps.end()) return it->second;
    auto built = model::BarMap::build(*score, flow);
    if (!built) throw rd::ArithmeticError{built.error().code()};
    return maps.emplace(flow, std::move(built).value()).first->second;
}

// --- Places -----------------------------------------------------------------------------

bool is_event(const Score& s, Id id) { return rd::data_of<EventData>(s, id) != nullptr; }

bool is_grace_event(const Score& s, Id id) {
    model::ObjectRef o = s.find(id);
    return o && o->get_if<EventData>() && rd::data_of<model::GraceGroupData>(s, o->parent);
}

std::optional<Place> place_of(const Score& s, Bars& bars, Id event) {
    model::ObjectRef o = s.find(event);
    if (!o || !o->get_if<EventData>()) return std::nullopt;
    if (const auto* gd = rd::data_of<model::GraceGroupData>(s, o->parent)) {
        model::ObjectRef g = s.find(o->parent);
        auto p = place_of(s, bars, g->parent);
        if (!p) return std::nullopt;
        Place out = *p;
        out.event = event;
        out.grace = true;
        out.principal = g->parent;
        if (gd->position == model::GracePosition::after) {
            out.onset = add(p->onset, p->length);
            out.local_onset = add(p->local_onset, p->local_length);
        }
        out.length = Rational();
        out.local_length = Rational();
        return out;
    }
    Place pl;
    pl.event = event;
    Id x = event;
    for (int guard = 0; guard < 64; ++guard) {
        model::ObjectRef xo = s.find(x);
        if (!xo) return std::nullopt;
        model::ObjectRef po = s.find(xo->parent);
        if (!po) return std::nullopt;
        if (po->get_if<model::VoiceData>()) {
            pl.voice = xo->parent;
            pl.root = x;
            break;
        }
        if (po->get_if<TupletData>()) pl.tuplets.push_back(xo->parent);
        else if (!po->get_if<model::TremoloData>()) return std::nullopt;
        if (!pl.container.is_valid()) pl.container = xo->parent;
        x = xo->parent;
    }
    if (!pl.voice.is_valid()) return std::nullopt;
    std::reverse(pl.tuplets.begin(), pl.tuplets.end());
    if (!pl.container.is_valid()) pl.container = pl.voice;
    model::ObjectRef vo = s.find(pl.voice);
    pl.voice_number = vo->get<model::VoiceData>().number;
    pl.cell = vo->parent;
    const auto* cd = rd::data_of<model::CellData>(s, pl.cell);
    if (!cd) return std::nullopt;
    pl.bar = cd->bar;
    pl.timeline = s.find(pl.cell)->parent;
    const auto* td = rd::data_of<model::StaffTimelineData>(s, pl.timeline);
    if (!td) return std::nullopt;
    pl.staff = td->staff;
    pl.flow = s.find(pl.timeline)->parent;
    const model::BarMap& bm = bars.of(pl.flow);
    auto bi = bm.index_of(pl.bar);
    if (!bi) return std::nullopt;
    pl.bar_index = *bi;
    const auto items = id::voice_items(s, bm, pl.timeline, pl.bar_index, pl.voice_number);
    const Id key = rd::data_of<model::TremoloData>(s, pl.container) ? pl.container : event;
    bool found = false;
    for (const id::Ev& e : items.events) {
        if (e.id != key) continue;
        pl.onset = e.start;
        pl.length = e.length;
        found = true;
        break;
    }
    if (!found) return std::nullopt;
    if (pl.container == pl.voice) {
        pl.local_onset = pl.onset;
        pl.local_length = pl.length;
    } else if (rd::data_of<TupletData>(s, pl.container)) {
        for (const id::TupletSpan& t : items.tuplets) {
            if (t.id != pl.container) continue;
            pl.local_onset = div(sub(pl.onset, t.start), t.scale);
            pl.local_length = div(pl.length, t.scale);
        }
    }
    return pl;
}

namespace {

// Finds `target` among a container's items (content time from `start`,
// scaled by `scale` into the bar's time), recursing into containers.
bool find_offset(const Score& s, Id container, Rational start, Rational scale, Rational bar_duration, Id target,
                 Rational& offset, Rational& length) {
    const Slot slot = rd::data_of<model::VoiceData>(s, container) ? Slot::voice_items
                      : rd::data_of<TupletData>(s, container)     ? Slot::tuplet_items
                                                                  : Slot::tremolo_items;
    const bool tremolo = slot == Slot::tremolo_items;
    Rational t = start;
    for (Id item : s.children(container, slot)) {
        const Rational len = mul(rd::item_length(s, item, bar_duration), scale);
        if (item == target) {
            offset = t;
            length = len;
            return true;
        }
        if (const auto* td = rd::data_of<TupletData>(s, item)) {
            if (find_offset(s, item, t, mul(scale, rat(td->normal, td->actual)), bar_duration, target, offset, length)) return true;
        } else if (rd::data_of<model::TremoloData>(s, item)) {
            if (find_offset(s, item, t, scale, bar_duration, target, offset, length)) return true;
        }
        if (!tremolo) t = add(t, len);
    }
    return false;
}

} // namespace

std::optional<BarPlace> bar_place(const Score& s, Id event) {
    model::ObjectRef o = s.find(event);
    if (!o || !o->get_if<EventData>()) return std::nullopt;
    if (const auto* gd = rd::data_of<model::GraceGroupData>(s, o->parent)) {
        auto p = bar_place(s, s.find(o->parent)->parent);
        if (!p) return std::nullopt;
        if (gd->position == model::GracePosition::after) p->offset = add(p->offset, p->length);
        p->length = Rational();
        return p;
    }
    Id voice = o->parent;
    while (voice.is_valid() && !rd::data_of<model::VoiceData>(s, voice)) {
        model::ObjectRef x = s.find(voice);
        if (!x) return std::nullopt;
        voice = x->parent;
    }
    if (!voice.is_valid()) return std::nullopt;
    const Id cell = s.find(voice)->parent;
    const auto* cd = rd::data_of<model::CellData>(s, cell);
    const auto* bd = cd ? rd::data_of<model::BarData>(s, cd->bar) : nullptr;
    if (!bd) return std::nullopt;
    const Id timeline = s.find(cell)->parent;
    const auto* tl = rd::data_of<model::StaffTimelineData>(s, timeline);
    if (!tl) return std::nullopt;
    BarPlace out;
    out.flow = s.find(timeline)->parent;
    out.staff = tl->staff;
    out.bar = cd->bar;
    if (!find_offset(s, voice, Rational(), rat(1), bd->actual_duration, event, out.offset, out.length)) return std::nullopt;
    return out;
}

bool adjacent(const Score& s, const BarPlace& a, const BarPlace& b) {
    if (a.flow != b.flow) return false;
    const Rational end = add(a.offset, a.length);
    if (a.bar == b.bar) return end == b.offset;
    const auto* bd = rd::data_of<model::BarData>(s, a.bar);
    if (!bd || end != bd->actual_duration || b.offset.sign() != 0) return false;
    const auto list = s.children(a.flow, Slot::flow_bars);
    for (std::size_t i = 0; i + 1 < list.size(); ++i)
        if (list[i] == a.bar) return list[i + 1] == b.bar;
    return false;
}

std::optional<Span> span_of(const Score& s, Bars& bars, const Selection& sel) {
    if (sel.kind != SelectionKind::range) return std::nullopt;
    if (!rd::data_of<model::FlowData>(s, sel.flow)) return std::nullopt;
    const model::BarMap& bm = bars.of(sel.flow);
    auto a = bm.flow_time(model::Anchor{sel.start.bar, sel.start.offset, 0});
    auto b = bm.flow_time(model::Anchor{sel.end.bar, sel.end.offset, 0});
    if (!a || !b || *b <= *a) return std::nullopt;
    Span sp;
    sp.flow = sel.flow;
    sp.start = *a;
    sp.end = *b;
    sp.staves = sel.staves;
    if (sp.staves.empty()) sp.staves = id::all_staves(s);
    return sp;
}

std::vector<Place> events_in(const Score& s, Bars& bars, const Span& span, std::int64_t voice) {
    std::vector<std::pair<std::size_t, Place>> found;
    const model::BarMap& bm = bars.of(span.flow);
    if (bm.size() == 0) return {};
    const std::size_t first = id::bar_index(bm, span.start);
    const std::size_t last = id::bar_index(bm, span.end, true);
    for (std::size_t si = 0; si < span.staves.size(); ++si) {
        const Id timeline = rd::find_timeline(s, span.flow, span.staves[si]);
        if (!timeline.is_valid()) continue;
        for (std::size_t bi = first; bi <= last && bi < bm.size(); ++bi) {
            const Id cell = rd::find_cell(s, timeline, bm.bar_at(bi));
            if (!cell.is_valid()) continue;
            for (Id v : s.children(cell, Slot::cell_voices)) {
                const auto* vd = rd::data_of<model::VoiceData>(s, v);
                if (!vd || (voice > 0 && vd->number != voice)) continue;
                const auto items = id::voice_items(s, bm, timeline, bi, vd->number);
                for (const id::Ev& e : items.events) {
                    if (!e.id.is_valid() || e.start < span.start || e.start >= span.end) continue;
                    std::vector<Id> evs{e.id};
                    if (e.tremolo) {
                        const auto list = s.children(e.id, Slot::tremolo_items);
                        evs.assign(list.begin(), list.end());
                    }
                    for (Id ev : evs)
                        if (auto p = place_of(s, bars, ev)) found.push_back({si, *p});
                }
            }
        }
    }
    std::stable_sort(found.begin(), found.end(), [](const auto& a, const auto& b) {
        if (a.second.onset != b.second.onset) return a.second.onset < b.second.onset;
        if (a.first != b.first) return a.first < b.first;
        return a.second.voice_number < b.second.voice_number;
    });
    std::vector<Place> out;
    for (auto& f : found) out.push_back(std::move(f.second));
    return out;
}

namespace {

void tuplet_events(const Score& s, Id tuplet, std::vector<Id>& out) {
    for (Id item : s.children(tuplet, Slot::tuplet_items)) {
        if (rd::data_of<EventData>(s, item)) out.push_back(item);
        else if (rd::data_of<TupletData>(s, item)) tuplet_events(s, item, out);
        else
            for (Id e : s.children(item, Slot::tremolo_items)) out.push_back(e);
    }
}

void add_unique(std::vector<Id>& v, Id id) {
    if (std::find(v.begin(), v.end(), id) == v.end()) v.push_back(id);
}

} // namespace

std::vector<Id> selected_events(const Score& s, Bars& bars, const Selection& sel) {
    std::vector<Id> out;
    if (sel.kind == SelectionKind::range) {
        if (auto sp = span_of(s, bars, sel))
            for (const Place& p : events_in(s, bars, *sp)) add_unique(out, p.event);
        return out;
    }
    if (sel.kind != SelectionKind::single && sel.kind != SelectionKind::list) return out;
    for (Id x : sel.ids) {
        model::ObjectRef o = s.find(x);
        if (!o) continue;
        if (o->get_if<NoteData>()) {
            if (is_event(s, o->parent)) add_unique(out, o->parent);
        } else if (o->get_if<EventData>()) {
            add_unique(out, x);
        } else if (o->get_if<TupletData>()) {
            std::vector<Id> evs;
            tuplet_events(s, x, evs);
            for (Id e : evs) add_unique(out, e);
        }
    }
    return out;
}

std::vector<Id> selected_notes(const Score& s, Bars& bars, const Selection& sel) {
    std::vector<Id> out;
    if (sel.kind == SelectionKind::single || sel.kind == SelectionKind::list) {
        for (Id x : sel.ids) {
            if (rd::data_of<NoteData>(s, x)) add_unique(out, x);
            else if (const auto* e = rd::data_of<EventData>(s, x))
                for (Id n : e->notes) add_unique(out, n);
            else if (rd::data_of<TupletData>(s, x)) {
                std::vector<Id> evs;
                tuplet_events(s, x, evs);
                for (Id ev : evs)
                    for (Id n : s.children(ev, Slot::event_notes)) add_unique(out, n);
            }
        }
        return out;
    }
    for (Id ev : selected_events(s, bars, sel))
        for (Id n : s.children(ev, Slot::event_notes)) add_unique(out, n);
    return out;
}

std::vector<Id> chain_of(const Score& s, Id event) {
    std::vector<Id> out{event};
    for (int guard = 0; guard < 4096; ++guard) {
        const auto* e = rd::data_of<EventData>(s, out.front());
        if (!e || e->notes.empty()) break;
        Id prev;
        s.for_each_referrer(e->notes.front(), [&](Id referrer, std::uint32_t) {
            const auto* nd = rd::data_of<NoteData>(s, referrer);
            if (nd && nd->tie_target == e->notes.front()) prev = s.find(referrer)->parent;
        });
        if (!prev.is_valid() || std::find(out.begin(), out.end(), prev) != out.end() || !rd::continues(s, prev, out.front()))
            break;
        out.insert(out.begin(), prev);
    }
    for (int guard = 0; guard < 4096; ++guard) {
        const auto* e = rd::data_of<EventData>(s, out.back());
        if (!e || e->notes.empty()) break;
        const auto* nd = rd::data_of<NoteData>(s, e->notes.front());
        if (!nd || !nd->tie_target.is_valid()) break;
        model::ObjectRef t = s.find(nd->tie_target);
        if (!t) break;
        const Id next = t->parent;
        if (std::find(out.begin(), out.end(), next) != out.end() || !rd::continues(s, out.back(), next)) break;
        out.push_back(next);
    }
    return out;
}

// --- Items --------------------------------------------------------------------------------

std::vector<Item> items_of(const Score& s, Id container, Rational start, Rational bar_duration) {
    std::vector<Item> out;
    const Slot slot = rd::data_of<model::VoiceData>(s, container) ? Slot::voice_items : Slot::tuplet_items;
    Rational t = start;
    for (Id item : s.children(container, slot)) {
        Item it;
        it.id = item;
        it.start = t;
        it.length = rd::item_length(s, item, bar_duration);
        if (const auto* e = rd::data_of<EventData>(s, item))
            it.kind = e->variant == EventVariant::chord  ? SegmentKind::sound
                      : e->variant == EventVariant::rest ? SegmentKind::rest
                                                         : SegmentKind::space;
        else
            it.kind = SegmentKind::atomic;
        out.push_back(it);
        t = add(t, it.length);
    }
    return out;
}

Segment kept(const Item& item) {
    Segment g;
    g.kind = item.kind;
    g.onset = item.start;
    g.length = item.length;
    g.events = {item.id};
    g.keep = true;
    return g;
}

Segment free_segment(SegmentKind kind, Rational onset, Rational length) {
    Segment g;
    g.kind = kind;
    g.onset = onset;
    g.length = length;
    return g;
}

Segment absent_segment(std::int64_t voice, Rational onset, Rational length) {
    Segment g;
    g.kind = voice == 1 ? SegmentKind::rest : SegmentKind::space;
    g.onset = onset;
    g.length = length;
    g.keep = g.absent = true;
    return g;
}

std::vector<Segment> bar_segments(const Score& s, const model::BarMap& bars, Id timeline, std::size_t bar,
                                  std::int64_t voice) {
    const Rational start = bars.start_of(bar), dur = bars.duration_of(bar);
    const Id v = rd::find_voice(s, rd::find_cell(s, timeline, bars.bar_at(bar)), voice);
    if (!v.is_valid()) return {absent_segment(voice, start, dur)};
    std::vector<Segment> out;
    for (const Item& it : items_of(s, v, start, dur)) out.push_back(kept(it));
    return out;
}

// --- Writers ---------------------------------------------------------------------------------

namespace {

// The cells' voices are created first (empty), then every kept item that
// now belongs to another voice (or was nested in a container of the same
// voice) is moved into its voice, and then the item sequences are written
// (R-231: Move before ReplaceItems).
void emit_moving(Score& cur, std::vector<rd::CellContent>& targets, std::vector<Primitive>& out) {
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
            push(cur, model::CreatePrimitive{c.timeline, Slot::timeline_cells, at, std::move(tree)}, out);
            continue;
        }
        for (std::size_t i = 0; i < c.voices.size(); ++i) {
            const rd::VoiceContent& v = c.voices[i];
            if (cur.find(v.id)) continue;
            model::VoiceData vd = v.data;
            vd.items.clear();
            const std::size_t at = std::min(i, cur.children(c.cell, Slot::cell_voices).size());
            push(cur, model::CreatePrimitive{c.cell, Slot::cell_voices, at, Subtree{Object{v.id, c.cell, Slot::cell_voices, vd}}}, out);
        }
    }
    for (rd::CellContent& c : targets) {
        if (!c.present) continue;
        for (const rd::VoiceContent& v : c.voices) {
            for (const Subtree& sub : v.items) {
                const Id item = sub.front().id;
                model::ObjectRef o = cur.find(item);
                if (!o || o->parent == v.id) continue;
                const std::size_t at = cur.children(v.id, Slot::voice_items).size();
                auto mv = model::make_move(cur, item, v.id, Slot::voice_items, at);
                if (!mv) throw rd::ArithmeticError{mv.error().code()};
                push(cur, std::move(mv).value(), out);
            }
        }
    }
    rd::emit(cur, targets, out);
}

} // namespace

void write_plans(Score& cur, const model::BarMap& bars, std::vector<VoicePlan>& plans, const rhythm::Options& o,
                 std::vector<Primitive>& out) {
    rd::IdSource ids{cur.allocator().next_value(), 0};
    std::map<std::pair<Id, std::size_t>, std::size_t> index;
    std::vector<rd::CellContent> targets;
    const Score base = cur;
    for (VoicePlan& plan : plans) {
        const Id timeline = rd::find_timeline(base, plan.flow, plan.staff);
        if (!timeline.is_valid()) rd::broken();
        const auto frames = rd::bar_frames(base, bars, timeline, plan.first, plan.last, plan.voice);
        auto written = rd::notate_frames(base, plan.segments, frames, o, ids, false);
        for (std::size_t i = 0; i < frames.size(); ++i) {
            const auto key = std::make_pair(timeline, plan.first + i);
            auto it = index.find(key);
            if (it == index.end()) {
                it = index.emplace(key, targets.size()).first;
                targets.push_back(rd::read_cell(base, timeline, bars.bar_at(plan.first + i)));
            }
            rd::place(targets[it->second], plan.voice, std::move(written[i]), ids);
        }
    }
    if (ids.used) push(cur, model::AllocateIdsPrimitive{ids.used}, out);
    emit_moving(cur, targets, out);
}

std::vector<Segment> container_segments(const Score& s, Bars& bars, Id container, Rational* start, Rational* length) {
    Rational st, len;
    if (const auto* td = rd::data_of<TupletData>(s, container)) {
        len = rd::times(rd::checked(model::plain_duration(td->unit)), td->actual);
    } else {
        model::ObjectRef vo = s.find(container);
        if (!vo || !vo->get_if<model::VoiceData>()) rd::broken();
        const auto* cd = rd::data_of<model::CellData>(s, vo->parent);
        if (!cd) rd::broken();
        const Id timeline = s.find(vo->parent)->parent;
        const Id flow = s.find(timeline)->parent;
        const model::BarMap& bm = bars.of(flow);
        auto bi = bm.index_of(cd->bar);
        if (!bi) rd::broken();
        st = bm.start_of(*bi);
        len = bm.duration_of(*bi);
    }
    if (start) *start = st;
    if (length) *length = len;
    std::vector<Segment> out;
    for (const Item& it : items_of(s, container, st, len)) out.push_back(kept(it));
    return out;
}

void rewrite_container(Score& cur, Bars& bars, Id container, std::vector<Segment> segments, const rhythm::Options& o,
                       std::vector<Primitive>& out) {
    if (const auto* td = rd::data_of<TupletData>(cur, container)) {
        auto h = rhythm::Hierarchy::for_tuplet(td->actual, td->normal, td->unit);
        if (!h) throw rd::ArithmeticError{h.error().code()};
        rd::IdSource ids{cur.allocator().next_value(), 0};
        const std::vector<rd::Frame> frames{rd::Frame{Rational(), h->length(), *h, false}};
        auto items = rd::notate_frames(cur, segments, frames, o, ids, false);
        Subtree tree;
        Object root = cur.find(container)->to_object();
        auto& data = std::get<TupletData>(root.data);
        data.items.clear();
        for (const Subtree& sub : items.front().items) data.items.push_back(sub.front().id);
        tree.push_back(root);
        for (Subtree& sub : items.front().items) {
            sub.front().parent = container;
            sub.front().slot = Slot::tuplet_items;
            tree.insert(tree.end(), sub.begin(), sub.end());
        }
        Id root_item;
        const Id voice = id::voice_of(cur, container, &root_item);
        if (!voice.is_valid()) rd::broken();
        Subtree whole = id::replace_inner(cur, root_item, container, std::move(tree));
        if (ids.used) push(cur, model::AllocateIdsPrimitive{ids.used}, out);
        auto plan = id::replace_root(cur, voice, root_item, std::move(whole));
        if (!plan) throw rd::ArithmeticError{plan.error().code()};
        for (Primitive& p : *plan) push(cur, std::move(p), out);
        return;
    }
    model::ObjectRef vo = cur.find(container);
    if (!vo || !vo->get_if<model::VoiceData>()) rd::broken();
    const auto* cd = rd::data_of<model::CellData>(cur, vo->parent);
    if (!cd) rd::broken();
    const Id timeline = cur.find(vo->parent)->parent;
    const Id flow = cur.find(timeline)->parent;
    const auto* tl = rd::data_of<model::StaffTimelineData>(cur, timeline);
    if (!tl) rd::broken();
    const model::BarMap& bm = bars.of(flow); // bar structure is unchanged within a command
    auto bi = bm.index_of(cd->bar);
    if (!bi) rd::broken();
    std::vector<VoicePlan> plans{VoicePlan{flow, tl->staff, vo->get<model::VoiceData>().number, *bi, *bi, std::move(segments)}};
    write_plans(cur, bm, plans, o, out);
}

core::Result<std::vector<Segment>, CommandFailure>
overwrite(const Score& s, const std::vector<Segment>& stream, const std::function<Rational(Rational)>& bar_duration_at,
          Rational t, Rational e, std::vector<Segment> written, SegmentKind fill, std::size_t* overwritten) {
    using Fail = core::Unexpected<CommandFailure>;
    std::set<Id> sources;
    for (const Segment& w : written)
        for (Id ev : w.events) sources.insert(ev);
    std::vector<Segment> segs;
    auto implicit = [&](SegmentKind kind, Rational at, Rational len) {
        if (len.sign() > 0) segs.push_back(free_segment(kind, at, len));
    };
    for (const Segment& seg : stream) {
        const Rational s0 = seg.onset, s1 = add(seg.onset, seg.length);
        const bool outside = s1 <= t || s0 >= e;
        if (seg.absent) {
            if (outside) {
                segs.push_back(seg);
            } else {
                if (s0 < t) implicit(fill, s0, sub(t, s0));
                if (s1 > e) implicit(fill, e, sub(s1, e));
            }
            continue;
        }
        if (seg.kind == SegmentKind::atomic) {
            if (outside) segs.push_back(seg);
            else if (s0 < t || s1 > e) return Fail(precondition(Reason::splits_atomic));
            continue;
        }
        const bool own = !seg.events.empty() && sources.count(seg.events.front());
        const bool attack_overwritten = seg.kind == SegmentKind::sound && s0 >= t && s0 < e;
        if (attack_overwritten && !own && overwritten) ++*overwritten;
        const SegmentKind rest_kind = seg.kind == SegmentKind::sound ? SegmentKind::rest : seg.kind;
        Rational at = s0;
        for (Id ev : seg.events) {
            const Rational len = rd::item_length(s, ev, bar_duration_at(at));
            const Rational end = add(at, len);
            Segment one = seg;
            one.onset = at;
            one.length = len;
            one.events = {ev};
            one.typed.reset();
            if (end <= t) {
                one.keep = true;
                segs.push_back(std::move(one));
            } else if (at < t) {
                one.length = sub(t, at);
                one.keep = false;
                one.cut_tie = true;
                segs.push_back(std::move(one));
                if (end > e) implicit(rest_kind, e, sub(end, e));
            } else if (at < e) {
                if (end > e) implicit(rest_kind, e, sub(end, e));
            } else if (attack_overwritten) {
                implicit(SegmentKind::rest, at, len);
            } else {
                one.keep = true;
                segs.push_back(std::move(one));
            }
            at = end;
        }
    }
    for (Segment& w : written) segs.push_back(std::move(w));
    std::stable_sort(segs.begin(), segs.end(), [](const Segment& a, const Segment& b) { return a.onset < b.onset; });
    return segs;
}

core::Result<rhythm::VoiceStream, CommandFailure>
stream_for(const Score& s, const model::BarMap& bars, const rhythm::VoiceRef& voice, std::size_t first, Rational t,
           Rational e) {
    std::size_t last = id::bar_index(bars, e, true);
    if (last < first) last = first;
    const Id timeline = rd::find_timeline(s, voice.flow, voice.staff);
    for (;;) {
        auto read = rhythm::read_stream(s, bars, voice, first, last);
        if (!read) return read;
        bool extend = false;
        if (last + 1 < bars.size()) {
            const Id nv = rd::find_voice(s, rd::find_cell(s, timeline, bars.bar_at(last + 1)), voice.voice);
            const std::span<const Id> next_items = nv.is_valid() ? s.children(nv, Slot::voice_items) : std::span<const Id>{};
            const Id next = next_items.empty() ? Id() : *next_items.begin();
            for (const Segment& seg : read->segments) {
                if (seg.kind != SegmentKind::sound || seg.onset < t || seg.onset >= e || seg.events.empty()) continue;
                if (next.is_valid() && add(seg.onset, seg.length) == bars.start_of(last + 1) &&
                    rd::continues(s, seg.events.back(), next))
                    extend = true;
            }
        }
        if (!extend) return read;
        ++last;
    }
}

// --- Primitives --------------------------------------------------------------------------

void push_set(Score& cur, std::vector<Primitive>& out, Id id, model::Property property, model::PropertyValue value) {
    auto set = model::make_set(cur, id, property, std::move(value));
    if (!set) throw rd::ArithmeticError{set.error().code()};
    if (set->old_value == set->new_value) return;
    push(cur, std::move(set).value(), out);
}

void push_delete(Score& cur, std::vector<Primitive>& out, Id id) {
    auto plan = model::plan_delete(cur, id);
    if (!plan) throw rd::ArithmeticError{plan.error().code()};
    for (Primitive& p : *plan) push(cur, std::move(p), out);
}

void replace_event(Score& cur, Id event, Subtree replacement, std::vector<Primitive>& out) {
    Id root;
    const Id voice = id::voice_of(cur, event, &root);
    if (!voice.is_valid()) rd::broken();
    Subtree whole = id::replace_inner(cur, root, event, std::move(replacement));
    auto plan = id::replace_root(cur, voice, root, std::move(whole));
    if (!plan) throw rd::ArithmeticError{plan.error().code()};
    for (Primitive& p : *plan) push(cur, std::move(p), out);
}

void append_notes(Subtree& tree, const std::vector<Object>& notes) {
    auto& ed = std::get<EventData>(tree.front().data);
    std::set<Id> inside(ed.notes.begin(), ed.notes.end());
    std::size_t at = 1;
    for (std::size_t i = 1; i < tree.size(); ++i) {
        if (inside.count(tree[i].id) || inside.count(tree[i].parent)) {
            inside.insert(tree[i].id);
            at = i + 1;
        }
    }
    for (const Object& n : notes) ed.notes.push_back(n.id);
    tree.insert(tree.begin() + static_cast<std::ptrdiff_t>(at), notes.begin(), notes.end());
}

bool rest_may_carry(const model::AttachmentContent& content) {
    if (const auto* a = std::get_if<model::Articulation>(&content)) {
        switch (a->kind) {
        case model::ArticulationKind::fermata_short:
        case model::ArticulationKind::fermata:
        case model::ArticulationKind::fermata_long:
        case model::ArticulationKind::fermata_very_long:
        case model::ArticulationKind::fermata_short_henze:
        case model::ArticulationKind::fermata_long_henze: return true;
        default: return false;
        }
    }
    // [confirm] SPEC-021-R-065 names articulations, ornaments and lyrics as
    // kinds a rest cannot carry; jazz articulations and arpeggios are added
    // (as in note input).
    const auto k = model::kind_of(content);
    return k != model::AttachmentKind::jazz_articulation && k != model::AttachmentKind::ornament &&
           k != model::AttachmentKind::lyric && k != model::AttachmentKind::arpeggio;
}

void to_rest(Score& cur, Bars& bars, Id event, bool all_attachments, bool delete_grace, std::vector<Primitive>& out,
             std::vector<StepName>& messages) {
    const auto* ed = rd::data_of<EventData>(cur, event);
    if (!ed || ed->variant != EventVariant::chord) return;
    for (Id a : std::vector<Id>(ed->attachments)) {
        const auto* ad = rd::data_of<model::AttachmentData>(cur, a);
        if (ad && (all_attachments || !rest_may_carry(ad->content))) push_delete(cur, out, a);
    }
    ed = rd::data_of<EventData>(cur, event);
    for (Id g : std::vector<Id>(ed->grace_groups)) {
        const auto* gd = rd::data_of<model::GraceGroupData>(cur, g);
        if (!gd) continue;
        bool moved = false;
        if (!delete_grace && gd->position == model::GracePosition::before) {
            // R-055: to the next chord of the voice (the first event at or
            // after this one's end), if it has no group before.
            if (auto pl = place_of(cur, bars, event); pl && !pl->grace) {
                const model::BarMap& bm = bars.of(pl->flow);
                const Rational end = add(pl->onset, pl->length);
                std::optional<id::Ev> next;
                for (std::size_t bi = pl->bar_index; bi < bm.size() && !next; ++bi) {
                    for (const id::Ev& e : id::voice_items(cur, bm, pl->timeline, bi, pl->voice_number).events)
                        if (e.id.is_valid() && e.start >= end) {
                            next = e;
                            break;
                        }
                }
                const auto* nd = next ? rd::data_of<EventData>(cur, next->id) : nullptr;
                if (nd && nd->variant == EventVariant::chord &&
                    std::none_of(nd->grace_groups.begin(), nd->grace_groups.end(), [&](Id x) {
                        const auto* xd = rd::data_of<model::GraceGroupData>(cur, x);
                        return xd && xd->position == model::GracePosition::before;
                    })) {
                    auto mv = model::make_move(cur, g, next->id, Slot::event_grace_groups, nd->grace_groups.size());
                    if (!mv) throw rd::ArithmeticError{mv.error().code()};
                    push(cur, std::move(mv).value(), out);
                    moved = true;
                }
            }
        }
        if (!moved) {
            push_delete(cur, out, g);
            messages.push_back(StepName{"grace-notes-deleted", {}});
        }
    }
    auto sub_e = model::subtree_of(cur, event);
    if (!sub_e) rd::broken();
    Subtree tree;
    for (const Object& o : *sub_e) {
        if (o.id == event) {
            tree.push_back(o);
            continue;
        }
        bool under_attachment = false;
        for (Id x = o.id; x.is_valid() && x != event;) {
            model::ObjectRef xo = cur.find(x);
            if (!xo) break;
            if (xo->parent == event && xo->slot == Slot::event_attachments) under_attachment = true;
            x = xo->parent;
        }
        if (under_attachment) tree.push_back(o);
    }
    auto& red = std::get<EventData>(tree.front().data);
    red.variant = EventVariant::rest;
    red.notes.clear();
    red.grace_groups.clear();
    red.tremolo = model::SingleTremolo{};
    replace_event(cur, event, std::move(tree), out);
}

CommandFailure located(CommandFailure f, const Score& s, Id flow, Id staff, Rational t) {
    input::InputData in;
    in.flow = flow;
    in.staff = staff;
    return id::located(f, s, in, t);
}

Proposal proposal(const CommandContext& c, std::vector<Primitive> prims, Selection after, const std::string& name) {
    Proposal p;
    p.primitives = std::move(prims);
    p.selection_after = std::move(after);
    p.input_after = c.input;
    p.name = StepName{name, {}};
    return p;
}

} // namespace jubelle::editing::edit::detail
