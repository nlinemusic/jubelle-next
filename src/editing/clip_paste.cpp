// Paste (SPEC-021 sections 10.2 to 10.5: R-099 to R-105), T-M02-06.
//
// A range fragment is pasted by overwriting each destination voice: the
// destination's own music outside the pasted span is read as a voice stream
// and written back by notate (an event cut by the span's start is shortened,
// the remainder of a chain whose attack is overwritten becomes rests, R-029
// via edit::detail::overwrite), and the fragment's items are placed in the
// span with fresh IDs, keeping their notated values wherever they do not
// cross a destination barline (R-099 item 4); an event that crosses one is
// split there into tied notes (R-007's split rule). Each touched cell is
// written once (ReplaceItems per cell, R-201).
#include "clip_paste.h"

#include <algorithm>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace jubelle::editing::clip::detail {

namespace {

std::vector<std::string> split(const std::string& text, char sep) {
    std::vector<std::string> out;
    std::stringstream ss(text);
    for (std::string t; std::getline(ss, t, sep);)
        if (!t.empty()) out.push_back(t);
    return out;
}

bool parse_int(const std::string& t, std::int64_t& out) {
    if (t.empty()) return false;
    std::size_t at = 0;
    try {
        out = std::stoll(t, &at);
    } catch (...) {
        return false;
    }
    return at == t.size();
}

// --- Generic ID rewriting --------------------------------------------------------------

template <class T>
struct is_vec : std::false_type {};
template <class T, class A>
struct is_vec<std::vector<T, A>> : std::true_type {};
template <class T>
struct is_opt : std::false_type {};
template <class T>
struct is_opt<std::optional<T>> : std::true_type {};
template <class T>
struct is_obox : std::false_type {};
template <class T>
struct is_obox<model::OptionalBox<T>> : std::true_type {};
template <class T>
struct is_box : std::false_type {};
template <class T>
struct is_box<model::Boxed<T>> : std::true_type {};
template <class T>
struct is_var : std::false_type {};
template <class... T>
struct is_var<std::variant<T...>> : std::true_type {};

// Calls f(Id&) on every ID stored in a value; ID lists lose the entries f
// clears.
template <class T, class F>
void each_id(T& v, F& f) {
    using U = std::remove_cv_t<T>;
    if constexpr (std::is_same_v<U, Id>) {
        f(v);
    } else if constexpr (is_vec<U>::value) {
        for (auto& x : v) each_id(x, f);
        if constexpr (std::is_same_v<typename U::value_type, Id>)
            v.erase(std::remove_if(v.begin(), v.end(), [](Id x) { return !x.is_valid(); }), v.end());
    } else if constexpr (is_opt<U>::value || is_obox<U>::value) {
        if (v) each_id(*v, f);
    } else if constexpr (is_box<U>::value) {
        each_id(v.mutate(), f);
    } else if constexpr (is_var<U>::value) {
        std::visit([&](auto& x) { each_id(x, f); }, v);
    } else if constexpr (std::is_class_v<U> && std::is_aggregate_v<U> && codec::detail::field_count<U>() <= 40) {
        if constexpr (codec::detail::field_count<U>() > 0)
            codec::detail::each_field<codec::detail::field_count<U>()>(v, [&](auto& m) { each_id(m, f); });
    }
    // Other types (text, numbers, enumerations, rationals, pitches) hold no ID.
}

Rational value_length(const model::NoteValue& v) { return rd::checked(model::plain_duration(v)); }

model::NoteValue stored(core::NotatedValue v) { return model::NoteValue{v.base(), v.dots()}; }

} // namespace

// --- Parameters ---------------------------------------------------------------------------

std::optional<PasteParams> PasteParams::from(const CommandContext& c) {
    PasteParams p;
    const std::string mode = param(c, "mode", "overwrite");
    if (mode == "overwrite") p.mode = PasteMode::overwrite;
    else if (mode == "mergeChords") p.mode = PasteMode::merge_chords;
    else if (mode == "insert") p.mode = PasteMode::insert;
    else return std::nullopt;
    const std::string pitch = param(c, "pitch", "sounding");
    if (pitch == "written") p.written_pitch = true;
    else if (pitch != "sounding") return std::nullopt;
    if (!param(c, "times").empty()) {
        if (!param_int(c, "times", p.times) || p.times < 1 || p.times > 1024) return std::nullopt;
    }
    p.append_bars = param_on(c, "appendBars");
    const std::string cats = param(c, "categories");
    if (!cats.empty()) {
        p.categories.emplace();
        for (const std::string& t : split(cats, ',')) {
            auto k = clip::category_of(t);
            if (!k) return std::nullopt;
            p.categories->insert(*k);
        }
    }
    for (const std::string& pair : split(param(c, "voiceMap"), ',')) {
        const auto colon = pair.find(':');
        std::int64_t a = 0, b = 0;
        if (colon == std::string::npos || !parse_int(pair.substr(0, colon), a) || !parse_int(pair.substr(colon + 1), b) || a < 1 ||
            a > 8 || b < 1 || b > 8)
            return std::nullopt;
        p.voice_map[a] = b;
    }
    // [confirm] R-102: a map that sends two fragment voices to one
    // destination voice is refused.
    std::set<std::int64_t> targets;
    for (std::int64_t v = 1; v <= 8; ++v)
        if (!targets.insert(p.map_voice(v)).second) return std::nullopt;
    return p;
}

// --- The paste ---------------------------------------------------------------------------

Paster::Paster(const CommandContext& c, const Fragment& f, PasteParams pp)
    : ctx(c), frag(f), params(std::move(pp)), cur(c.snapshot), opts(rhythm::Options::from_preferences(c.preferences)),
      prefs(edit::Preferences::from_preferences(c.preferences)) {
    bars.reset(cur);
    same_document = frag.provenance.document == cur.document_id().to_string();
}

bool Paster::wanted(Category k) const { return !params.categories || params.categories->count(k) != 0; }

CommandFailure Paster::at(CommandFailure f, Id staff, Rational t) const { return located(f, ctx.snapshot, flow, staff, t); }

void Paster::destination(const Selection& sel) {
    const Score& s = ctx.snapshot;
    if (sel.kind == SelectionKind::range) {
        auto sp = span_of(s, bars, sel);
        if (!sp) throw precondition(Reason::no_target);
        flow = sp->flow;
        t = sp->start;
        const auto order = staff_order(s);
        for (Id st : order)
            if (std::find(sp->staves.begin(), sp->staves.end(), st) != sp->staves.end()) {
                first_staff = st;
                break;
            }
        if (!first_staff.is_valid()) throw precondition(Reason::no_target);
        return;
    }
    if (sel.kind != SelectionKind::single && sel.kind != SelectionKind::list) throw precondition(Reason::no_target);
    // R-099 item 1: the anchor element (the last one added) of a list.
    // [confirm] C-21-17 (SPEC-023-R-118 row 3).
    for (auto it = sel.ids.rbegin(); it != sel.ids.rend(); ++it) {
        model::ObjectRef o = s.find(*it);
        if (!o) continue;
        Id ev = *it;
        if (o->get_if<NoteData>()) ev = o->parent;
        else if (const auto* ad = o->get_if<AttachmentData>(); ad && o->slot == Slot::timeline_attachments) {
            const auto* tl = rd::data_of<model::StaffTimelineData>(s, o->parent);
            if (!tl) continue;
            flow = s.find(o->parent)->parent;
            auto tt = bars.of(flow).flow_time(ad->position);
            if (!tt) continue;
            t = *tt;
            first_staff = tl->staff;
            return;
        }
        auto p = place_of(s, bars, ev);
        if (!p || p->grace) continue;
        flow = p->flow;
        t = p->onset;
        first_staff = p->staff;
        anchor_voice = p->voice_number;
        return;
    }
    throw precondition(Reason::no_target);
}

void Paster::map_staves() {
    const auto order = staff_order(ctx.snapshot);
    const auto at = std::find(order.begin(), order.end(), first_staff);
    if (at == order.end()) throw precondition(Reason::no_target);
    const auto base = static_cast<std::int64_t>(at - order.begin());
    dest.assign(frag.staves.size(), Id());
    for (std::size_t i = 0; i < frag.staves.size(); ++i) {
        const std::int64_t k = base + frag.staves[i].offset;
        if (k >= 0 && k < static_cast<std::int64_t>(order.size())) dest[i] = order[static_cast<std::size_t>(k)];
        else ++staves_left_out; // R-099 item 1: below the last staff
    }
    system_ok = first_staff == order.front();
}

void Paster::bounds() {
    model::BarMap bm = bars.of(flow);
    total = times(frag.duration, params.times);
    if (t > bm.length() || (t == bm.length() && !params.append_bars)) throw at(precondition(Reason::no_target), first_staff, sub(bm.length(), rat(1, 1024)));
    const Rational end = add(t, total);
    if (end <= bm.length()) return;
    if (!params.append_bars) {
        // R-099 item 2: never drop music silently; offer "Add bars and paste".
        throw at(precondition(Reason::no_target), first_staff, sub(bm.length(), rat(1, 1024)));
    }
    const std::size_t last = bm.size() - 1;
    const Rational dur = bm.duration_of(last);
    const Rational q = div(sub(end, bm.length()), dur);
    std::int64_t count = q.num() / q.den();
    if (count * q.den() != q.num()) ++count;
    auto plan = model::plan_insert_bars(cur, flow, bm.size(), static_cast<std::size_t>(count), dur);
    if (!plan) throw rd::ArithmeticError{plan.error().code()};
    for (Primitive& p : *plan) push(cur, std::move(p), prims);
    bars.reset(cur);
    messages.push_back(StepName{"paste-bars-appended", {NameParam{"count", count, false}}});
}

// R-101: the destination player must hold the staff's instrument over the
// whole span (M INV-006).
void Paster::instruments() {
    const model::BarMap& bm = bars.of(flow);
    const Rational end = add(t, total);
    for (Id st : dest) {
        if (!st.is_valid()) continue;
        const Id inst = instrument_of(cur, st), player = player_of(cur, st);
        bool any = false;
        std::optional<std::pair<Rational, Id>> holding;
        std::vector<std::pair<Rational, Id>> inside;
        for (Id ch : cur.children(flow, Slot::flow_instrument_changes)) {
            const auto* cd = rd::data_of<model::InstrumentChangeData>(cur, ch);
            if (!cd || cd->player != player) continue;
            any = true;
            auto ct = bm.flow_time(cd->position);
            if (!ct) continue;
            if (*ct <= t) {
                if (!holding || holding->first <= *ct) holding = std::make_pair(*ct, cd->instrument);
            } else if (*ct < end) {
                inside.push_back({*ct, cd->instrument});
            }
        }
        if (!any) continue; // [confirm] a player without change records holds its instrument throughout
        if (!holding || holding->second != inst) throw at(precondition(Reason::inactive_instrument), st, t);
        for (const auto& [ct, ins] : inside)
            if (ins != inst) throw at(precondition(Reason::inactive_instrument), st, ct);
    }
}

// Fresh IDs for one copy of the fragment's objects (R-099 item 7, M R-164),
// and library objects kept or copied by value (M R-165, R-217).
void Paster::allocate(std::size_t copy) {
    std::map<Id, Id>& fresh = copies[copy];
    for (const Piece& p : frag.pieces)
        for (const Object& o : p.tree) fresh.emplace(o.id, ids.take());
    if (copy != 0) return;
    for (const Subtree& lib : frag.library) {
        if (lib.empty()) continue;
        const Id src = lib.front().id;
        model::ObjectRef live = cur.find(src);
        bool same = false;
        if (live && live->kind() == lib.front().kind()) {
            auto now = model::subtree_of(cur, src);
            same = now && *now == lib;
        }
        if (same) {
            kept_library.insert(src);
            continue;
        }
        if (lib.front().kind() == model::ObjectKind::drum_kit) continue; // kits are rebound by component (R-101)
        for (const Object& o : lib) library_ids.emplace(o.id, ids.take());
        library_copies.push_back(&lib);
    }
}

// R-101 / M R-164 `rebind`: a source drum component -> the destination
// kit's component of the same name.
Id Paster::component_for(std::size_t piece_staff, Id component) const {
    if (piece_staff >= dest.size() || !dest[piece_staff].is_valid()) return Id();
    const auto* in = rd::data_of<model::InstrumentData>(cur, instrument_of(cur, dest[piece_staff]));
    if (!in || !in->drum_kit.is_valid()) return Id();
    const Id src_kit = frag.staves[piece_staff].drum_kit;
    if (same_document && src_kit == in->drum_kit && cur.find(component)) return component;
    std::string name;
    for (const Subtree& lib : frag.library)
        for (const Object& o : lib)
            if (o.id == component)
                if (const auto* cd = o.get_if<model::DrumComponentData>()) name = cd->name;
    if (name.empty()) return Id();
    for (Id c : cur.children(in->drum_kit, Slot::kit_components))
        if (const auto* cd = rd::data_of<model::DrumComponentData>(cur, c); cd && cd->name == name) return c;
    return Id();
}

Subtree Paster::remap(const Subtree& tree, std::size_t copy, std::size_t piece_staff) const {
    const std::map<Id, Id>& fresh = copies.at(copy);
    Subtree out = tree;
    for (Object& o : out) {
        std::map<Id, model::CopyPolicy> refs;
        std::map<Id, model::RefField> fields;
        for (const model::OutgoingRef& r : model::references_of(model::DataRef(o.data))) {
            refs[r.target] = model::ref_field_info(r.field).on_copy;
            fields[r.target] = r.field;
        }
        auto fix = [&](Id& x) {
            if (!x.is_valid()) return;
            if (auto it = fresh.find(x); it != fresh.end()) {
                x = it->second;
                return;
            }
            auto pol = refs.find(x);
            if (pol == refs.end()) return; // not a reference (an anchor's bar): re-anchored by the caller
            switch (pol->second) {
            case model::CopyPolicy::keep:
                if (kept_library.count(x)) return;
                if (auto it = library_ids.find(x); it != library_ids.end()) x = it->second;
                else x = Id();
                return;
            case model::CopyPolicy::rebind: {
                const model::RefField field = fields[x];
                if (field == model::RefField::note_component || field == model::RefField::note_variant) {
                    x = field == model::RefField::note_component ? component_for(piece_staff, x) : Id();
                    return;
                }
                if (field == model::RefField::spanner_staff) {
                    x = piece_staff < dest.size() ? dest[piece_staff] : Id();
                    return;
                }
                // Layout sets and other rebinds: kept within one document if
                // live, else dropped ([confirm] M R-164 leaves "the
                // equivalent object" to the paste command).
                if (!(same_document && cur.find(x))) x = Id();
                return;
            }
            case model::CopyPolicy::drop: x = Id(); return;
            }
        };
        fix(o.id);
        fix(o.parent);
        std::visit([&](auto& d) { each_id(d, fix); }, o.data);
    }
    return out;
}

// --- Voice composition ---------------------------------------------------------------------

rd::CellContent& Paster::cell(Id timeline, std::size_t bar) {
    const auto key = std::make_pair(timeline, bar);
    auto it = target_index.find(key);
    if (it == target_index.end()) {
        it = target_index.emplace(key, targets.size()).first;
        targets.push_back(rd::read_cell(cur, timeline, bars.of(flow).bar_at(bar)));
    }
    return targets[it->second];
}

namespace {

// The written values of [at, at + len) inside one frame.
std::vector<rhythm::WrittenValue> values_in(SegmentKind kind, const rd::Frame& f, Rational at, Rational len, const rhythm::Options& o) {
    auto v = rhythm::write_values(kind, sub(at, f.start), len, f.hierarchy, o, f.voice1);
    if (!v) throw v.error();
    return std::move(v).value();
}

Object* find_object(Subtree& tree, Id id) {
    for (Object& o : tree)
        if (o.id == id) return &o;
    return nullptr;
}

} // namespace

// Splits a placed item at the destination's barlines (R-099 item 4), into
// the frames' pasted item lists.
void Paster::place_items(const std::vector<Placed>& items, const std::vector<rd::Frame>& frames, std::int64_t,
                         std::vector<std::vector<Timed>>& out, Id staff) {
    auto frame_of = [&](Rational at) {
        std::size_t fi = 0;
        while (fi + 1 < frames.size() && frames[fi + 1].start <= at) ++fi;
        return fi;
    };
    for (const Placed& it : items) {
        const Rational end = add(it.at, it.length);
        if (it.tree.empty()) {
            // A fill: rests (voice 1) or spaces written by notate.
            const SegmentKind kind = it.space ? SegmentKind::space : SegmentKind::rest;
            for (Rational x = it.at; x < end;) {
                const std::size_t fi = frame_of(x);
                const Rational fe = add(frames[fi].start, frames[fi].length);
                const Rational y = std::min(end, fe);
                for (const rhythm::WrittenValue& w : values_in(kind, frames[fi], x, sub(y, x), opts)) {
                    EventData e;
                    e.variant = it.space ? EventVariant::space : EventVariant::rest;
                    e.value = stored(w.value);
                    e.bar_rest = w.bar_rest;
                    const Rational wl = w.bar_rest ? frames[fi].length : w.value.plain_duration();
                    out[fi].push_back(Timed{add(frames[fi].start, w.offset), wl, Subtree{Object{ids.take(), Id(), Slot::voice_items, e}}});
                }
                x = y;
            }
            continue;
        }
        const std::size_t fi = frame_of(it.at);
        const Rational fe = add(frames[fi].start, frames[fi].length);
        const Object& root = it.tree.front();
        const auto* ed = root.get_if<EventData>();
        if (end <= fe && !(ed && ed->bar_rest)) {
            out[fi].push_back(Timed{it.at, it.length, it.tree});
            continue;
        }
        if (!ed) {
            // R-099 item 4: a tuplet (or two-note tremolo) across a
            // destination barline fails the whole paste.
            throw at(precondition(root.get_if<model::TupletData>() ? Reason::tuplet_crosses_bar : Reason::splits_atomic), staff, fe);
        }
        // An event across a barline: split into tied pieces (R-007: the
        // first keeps the attack's attachments and the grace notes before,
        // the last takes the grace notes after and the outgoing ties).
        const SegmentKind kind = ed->variant == EventVariant::chord ? SegmentKind::sound
                                 : ed->variant == EventVariant::rest ? SegmentKind::rest
                                                                     : SegmentKind::space;
        struct Part {
            std::size_t frame;
            Rational at, length;
            rhythm::WrittenValue w;
        };
        std::vector<Part> parts;
        for (Rational x = it.at; x < end;) {
            const std::size_t f = frame_of(x);
            const Rational y = std::min(end, add(frames[f].start, frames[f].length));
            for (const rhythm::WrittenValue& w : values_in(kind, frames[f], x, sub(y, x), opts)) {
                const Rational wl = w.bar_rest ? frames[f].length : w.value.plain_duration();
                parts.push_back(Part{f, add(frames[f].start, w.offset), wl, w});
            }
            x = y;
        }
        Subtree first = it.tree;
        // The grace group after goes to the last piece.
        Subtree after_grace;
        {
            auto& fd = std::get<EventData>(first.front().data);
            Id after;
            for (Id g : fd.grace_groups)
                if (const Object* go = find_object(first, g))
                    if (const auto* gd = go->get_if<model::GraceGroupData>(); gd && gd->position == model::GracePosition::after) after = g;
            if (after.is_valid() && parts.size() > 1) {
                std::set<Id> in{after};
                Subtree rest;
                for (std::size_t i = 0; i < first.size(); ++i) {
                    if (i > 0 && (in.count(first[i].id) || in.count(first[i].parent))) {
                        in.insert(first[i].id);
                        after_grace.push_back(first[i]);
                    } else {
                        rest.push_back(first[i]);
                    }
                }
                first = std::move(rest);
                auto& fe2 = std::get<EventData>(first.front().data);
                fe2.grace_groups.erase(std::remove(fe2.grace_groups.begin(), fe2.grace_groups.end(), after), fe2.grace_groups.end());
            }
        }
        auto& head = std::get<EventData>(first.front().data);
        const std::vector<Id> head_notes = head.notes;
        std::vector<NoteData> note_data;
        std::vector<Id> tails, lv_ids;
        for (Id n : head_notes)
            if (Object* no = find_object(first, n)) note_data.push_back(no->get<NoteData>());
        std::vector<std::vector<Id>> notes(parts.size());
        notes[0] = head_notes;
        std::vector<Id> events(parts.size());
        events[0] = first.front().id;
        for (std::size_t k = 1; k < parts.size(); ++k) {
            events[k] = ids.take();
            for (std::size_t j = 0; j < head_notes.size(); ++j) notes[k].push_back(ids.take());
        }
        for (std::size_t k = 0; k < parts.size(); ++k) {
            Subtree sub_tree;
            if (k == 0) {
                sub_tree = first;
            } else {
                EventData e = head;
                e.notes = notes[k];
                e.grace_groups.clear();
                e.attachments.clear();
                e.generation_tag = Id();
                sub_tree.push_back(Object{events[k], Id(), Slot::voice_items, e});
                for (std::size_t j = 0; j < head_notes.size(); ++j) {
                    NoteData nd = note_data[j];
                    nd.attachments.clear();
                    nd.tie_from_elsewhere = false;
                    sub_tree.push_back(Object{notes[k][j], events[k], Slot::event_notes, nd});
                }
            }
            auto& e = std::get<EventData>(sub_tree.front().data);
            e.value = stored(parts[k].w.value);
            e.bar_rest = parts[k].w.bar_rest;
            e.explicit_duration.reset();
            for (std::size_t j = 0; j < notes[k].size(); ++j) {
                Object* no = find_object(sub_tree, notes[k][j]);
                auto& nd = no->get<NoteData>();
                if (k + 1 < parts.size()) {
                    nd.tie_target = notes[k + 1][j];
                    nd.laissez_vibrer = false;
                } else {
                    nd.tie_target = note_data[j].tie_target;
                    nd.laissez_vibrer = note_data[j].laissez_vibrer;
                }
            }
            if (k + 1 == parts.size() && !after_grace.empty()) {
                after_grace.front().parent = events[k];
                e.grace_groups.push_back(after_grace.front().id);
                sub_tree.insert(sub_tree.end(), after_grace.begin(), after_grace.end());
            }
            out[parts[k].frame].push_back(Timed{parts[k].at, parts[k].length, std::move(sub_tree)});
        }
        if (parts.size() > 1)
            for (std::size_t j = 0; j < head_notes.size(); ++j) redirected[head_notes[j]] = notes.back()[j];
    }
}

void Paster::compose(Id staff, std::int64_t voice, std::vector<Region> regions) {
    if (regions.empty()) return;
    const Score& s = cur;
    const model::BarMap& bm = bars.of(flow);
    const Id timeline = rd::find_timeline(s, flow, staff);
    if (!timeline.is_valid()) rd::broken();
    std::sort(regions.begin(), regions.end(), [](const Region& a, const Region& b) { return a.t < b.t; });
    const Rational t0 = regions.front().t, e1 = regions.back().e;
    const std::size_t first = id::bar_index(bm, t0);
    auto stream = stream_for(s, bm, rhythm::VoiceRef{flow, staff, voice}, first, t0, e1);
    if (!stream) throw at(stream.error(), staff, t0);
    const SegmentKind fill = voice == 1 || !opts.secondary_fill_spaces ? SegmentKind::rest : SegmentKind::space;
    auto dur_at = [&](Rational x) { return bm.duration_of(id::bar_index(bm, x)); };
    // The predecessor tied into the first region (R-100).
    std::vector<Id> tied_in;
    {
        // The event ending at the first region's start: in the stream, or
        // the last event of the bar before.
        std::optional<id::Ev> prev;
        const std::size_t pb = bm.start_of(first) == t0 && first > 0 ? first - 1 : first;
        for (const id::Ev& e : id::voice_items(s, bm, timeline, pb, voice).events)
            if (e.id.is_valid() && add(e.start, e.length) == t0) prev = e;
        if (prev) {
            std::vector<Id> evs{prev->id};
            if (prev->tremolo) evs.assign(s.children(prev->id, Slot::tremolo_items).begin(), s.children(prev->id, Slot::tremolo_items).end());
            for (Id ev : evs)
                for (Id n : id::event_notes(s, ev)) {
                    const auto* nd = rd::data_of<NoteData>(s, n);
                    if (nd && nd->tie_target.is_valid()) tied_in.push_back(n);
                }
        }
    }
    std::vector<Segment> segs = stream->segments;
    for (const Region& r : regions) {
        Segment ph;
        ph.kind = SegmentKind::space;
        ph.onset = r.t;
        ph.length = sub(r.e, r.t);
        ph.absent = ph.keep = true;
        // Only the segments that meet this span are overwritten: the others
        // (among them what an earlier span's overwrite wrote, which no longer
        // matches its source items' lengths) stay as they are.
        std::vector<Segment> meeting, others;
        for (Segment& g : segs) {
            const Rational g1 = add(g.onset, g.length);
            if (!(g.onset < r.e && g1 > r.t)) {
                others.push_back(std::move(g));
            } else if (!g.absent && g.events.empty()) {
                // A free segment (no source items, which overwrite reads
                // through): its parts outside the span are kept.
                if (g.onset < r.t) others.push_back(free_segment(g.kind, g.onset, sub(r.t, g.onset)));
                if (g1 > r.e) others.push_back(free_segment(g.kind, r.e, sub(g1, r.e)));
            } else {
                meeting.push_back(std::move(g));
            }
        }
        std::size_t lost = 0;
        auto w = overwrite(s, meeting, dur_at, r.t, r.e, {ph}, fill, &lost);
        if (!w) throw at(w.error(), staff, r.t);
        segs = std::move(w).value();
        for (Segment& g : others) segs.push_back(std::move(g));
        std::stable_sort(segs.begin(), segs.end(), [](const Segment& a, const Segment& b) { return a.onset < b.onset; });
        overwritten += lost;
    }
    const std::size_t last = std::max(stream->last_bar, id::bar_index(bm, e1, true));
    const auto frames = rd::bar_frames(s, bm, timeline, first, last, voice);
    // Groups of kept segments between the regions, notated one by one.
    std::vector<std::vector<rd::FrameItems>> groups;
    for (std::size_t g = 0; g <= regions.size(); ++g) {
        const Rational lo = g == 0 ? Rational() : regions[g - 1].e;
        const bool open_end = g == regions.size();
        const Rational hi = open_end ? Rational() : regions[g].t;
        std::vector<Segment> part;
        for (const Segment& x : segs) {
            const bool inside_region = std::any_of(regions.begin(), regions.end(), [&](const Region& r) { return x.onset >= r.t && x.onset < r.e; });
            if (inside_region) continue;
            if ((g == 0 || x.onset >= lo) && (open_end || x.onset < hi)) part.push_back(x);
        }
        groups.push_back(rd::notate_frames(s, part, frames, opts, ids, false));
    }
    std::vector<std::vector<std::vector<Timed>>> pasted(regions.size(), std::vector<std::vector<Timed>>(frames.size()));
    for (std::size_t r = 0; r < regions.size(); ++r) place_items(regions[r].items, frames, voice, pasted[r], staff);
    // The composed frames, with every top-level item's onset (for the ties
    // at the edges, R-100).
    struct FrameOut {
        rd::FrameItems items;
        std::vector<Rational> onsets;
    };
    std::vector<FrameOut> composed(frames.size());
    for (std::size_t f = 0; f < frames.size(); ++f) {
        FrameOut& fo = composed[f];
        fo.items.absent = true;
        Rational at = frames[f].start;
        auto add_kept = [&](rd::FrameItems& fi) {
            if (!fi.absent) fo.items.absent = false;
            for (Subtree& sub_tree : fi.items) {
                const Rational len = tree_length(sub_tree, frames[f].length);
                fo.onsets.push_back(at);
                at = add(at, len);
                fo.items.items.push_back(std::move(sub_tree));
            }
        };
        for (std::size_t g = 0; g <= regions.size(); ++g) {
            add_kept(groups[g][f]);
            if (g < regions.size())
                for (Timed& x : pasted[g][f]) {
                    fo.items.absent = false;
                    fo.onsets.push_back(x.at);
                    at = add(x.at, x.length);
                    fo.items.items.push_back(std::move(x.tree));
                }
        }
        // A secondary voice left with nothing but spaces disappears.
        if (voice != 1 && std::all_of(fo.items.items.begin(), fo.items.items.end(), [](const Subtree& x) {
                const auto* e = x.front().get_if<EventData>();
                return x.size() == 1 && e && e->variant == EventVariant::space;
            }))
            fo.items = rd::FrameItems{};
    }
    // The first composed event at or after a time, in these frames.
    auto event_at = [&](Rational x) -> std::pair<Subtree*, Id> {
        for (FrameOut& fo : composed)
            for (std::size_t i = 0; i < fo.items.items.size(); ++i) {
                if (fo.onsets[i] != x) continue;
                Subtree& st = fo.items.items[i];
                Id ev = st.front().id;
                if (!st.front().get_if<EventData>()) {
                    // A container: its first event.
                    ev = Id();
                    for (const Object& o : st)
                        if (o.get_if<EventData>() && o.slot != Slot::grace_events) {
                            ev = o.id;
                            break;
                        }
                }
                return {&st, ev};
            }
        return {nullptr, Id()};
    };
    auto same_note = [&](const NoteData& a, Subtree* tree, Id ev) -> Id {
        if (!tree) return Id();
        const Object* eo = find_object(*tree, ev);
        const auto* ed = eo ? eo->get_if<EventData>() : nullptr;
        if (!ed || ed->variant != EventVariant::chord) return Id();
        for (Id n : ed->notes)
            if (const Object* no = find_object(*tree, n); no && id::same_sound(a, no->get<NoteData>())) return n;
        return Id();
    };
    // R-100: a note tied into the span keeps its tie when the pasted note at
    // the span's start has its pitch.
    for (Id n : tied_in) {
        const auto* nd = rd::data_of<NoteData>(s, n);
        auto [tree, ev] = event_at(t0);
        const Id to = same_note(*nd, tree, ev);
        if (!to.is_valid()) continue;
        // The predecessor's note: in these frames, or in the bar before.
        bool done = false;
        for (FrameOut& fo : composed)
            for (Subtree& st : fo.items.items)
                if (Object* o = find_object(st, n)) {
                    o->get<NoteData>().tie_target = to;
                    done = true;
                }
        if (done || first == 0) continue;
        rd::CellContent& prev = cell(timeline, first - 1);
        for (rd::VoiceContent& v : prev.voices)
            for (Subtree& st : v.items)
                if (Object* o = find_object(st, n)) o->get<NoteData>().tie_target = to;
    }
    // R-100: ties leaving the fragment go to the next note of equal pitch.
    for (const Region& r : regions)
        for (const auto& [note, end_at] : r.tie_out) {
            const Id n = redirected.count(note) ? redirected.at(note) : note;
            Subtree* holder = nullptr;
            for (FrameOut& fo : composed)
                for (Subtree& st : fo.items.items)
                    if (find_object(st, n)) holder = &st;
            if (!holder) continue;
            Object* no = find_object(*holder, n);
            Rational end_time = end_at;
            auto [tree, ev] = event_at(end_time);
            Id to = same_note(no->get<NoteData>(), tree, ev);
            if (!to.is_valid() && !tree && last + 1 < bm.size() && bm.start_of(last + 1) == end_time) {
                // The next bar, outside these frames: its first event.
                const Id v = rd::find_voice(s, rd::find_cell(s, timeline, bm.bar_at(last + 1)), voice);
                const auto list = v.is_valid() ? s.children(v, Slot::voice_items) : std::span<const Id>{};
                if (!list.empty())
                    if (const auto* ed = rd::data_of<EventData>(s, list.front()); ed && ed->variant == EventVariant::chord)
                        for (Id m : ed->notes)
                            if (const auto* md = rd::data_of<NoteData>(s, m); md && id::same_sound(no->get<NoteData>(), *md)) to = m;
            }
            if (to.is_valid()) no->get<NoteData>().tie_target = to;
        }
    for (std::size_t f = 0; f < frames.size(); ++f) rd::place(cell(timeline, first + f), voice, std::move(composed[f].items), ids);
    touched_voices.push_back({staff, voice});
}

Rational Paster::tree_length(const Subtree& tree, Rational bar_duration) const {
    const Object& root = tree.front();
    if (const auto* e = root.get_if<EventData>()) {
        if (e->bar_rest) return bar_duration;
        if (e->explicit_duration) return *e->explicit_duration;
        return value_length(e->value);
    }
    if (const auto* td = root.get_if<model::TupletData>()) return times(value_length(td->unit), td->normal);
    if (cur.find(root.id)) return rd::item_length(cur, root.id, bar_duration);
    for (const Object& o : tree)
        if (const auto* e = o.get_if<EventData>(); e && o.parent == root.id) return value_length(e->value);
    rd::broken();
}

} // namespace jubelle::editing::clip::detail
