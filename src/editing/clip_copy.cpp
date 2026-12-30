// Copy (SPEC-021 section 10.1, R-096, R-097) and the selection filter
// (R-020), T-M02-06.
#include "clip_internal.h"

#include <algorithm>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace jubelle::editing::clip {

namespace {

struct CategoryName {
    Category category;
    const char* name;
};
constexpr CategoryName category_names[] = {
    {Category::notes_rests, "notes"},
    {Category::grace_notes, "graceNotes"},
    {Category::articulations, "articulations"},
    {Category::dynamics, "dynamics"},
    {Category::slurs, "slurs"},
    {Category::ties, "ties"},
    {Category::other_lines, "lines"},
    {Category::staff_text, "staffText"},
    {Category::system_items, "systemItems"},
    {Category::chord_symbols, "chordSymbols"},
    {Category::lyrics, "lyrics"},
    {Category::fingering, "fingering"},
    {Category::breaks, "breaks"},
    {Category::playback_passages, "playbackPassages"},
    {Category::link_markers, "linkMarkers"},
};

std::vector<std::string> split(const std::string& text, char sep) {
    std::vector<std::string> out;
    std::stringstream ss(text);
    for (std::string t; std::getline(ss, t, sep);)
        if (!t.empty()) out.push_back(t);
    return out;
}

} // namespace

std::string_view category_name(Category c) noexcept {
    for (const auto& n : category_names)
        if (n.category == c) return n.name;
    return "";
}

std::optional<Category> category_of(std::string_view name) noexcept {
    for (const auto& n : category_names)
        if (name == n.name) return n.category;
    return std::nullopt;
}

Filter Filter::defaults() {
    Filter f;
    for (const auto& n : category_names)
        if (n.category != Category::breaks && n.category != Category::playback_passages && n.category != Category::link_markers)
            f.categories.insert(n.category);
    return f;
}

std::optional<Filter> Filter::from_parameters(const std::map<std::string, std::string>& parameters) {
    Filter f = defaults();
    if (auto it = parameters.find("filterVoices"); it != parameters.end() && !it->second.empty()) {
        f.voices.clear();
        for (const std::string& t : split(it->second, ',')) {
            if (t.size() != 1 || t[0] < '1' || t[0] > '8') return std::nullopt;
            f.voices.insert(t[0] - '0');
        }
    }
    if (auto it = parameters.find("filterCategories"); it != parameters.end() && !it->second.empty()) {
        f.categories.clear();
        for (const std::string& t : split(it->second, ',')) {
            auto c = category_of(t);
            if (!c) return std::nullopt;
            f.categories.insert(*c);
        }
    }
    return f;
}

namespace detail {

std::optional<Category> category_of(const AttachmentData& a, bool system) {
    using K = model::AttachmentKind;
    switch (model::kind_of(a.content)) {
    case K::articulation:
    case K::jazz_articulation:
    case K::ornament:
    case K::arpeggio:
    case K::breath_mark:
    case K::guitar_bend:
    case K::tapping: return Category::articulations; // [confirm] bends and tapping counted as articulations
    case K::dynamic: return Category::dynamics;
    case K::text:
    case K::playing_technique: return system ? Category::system_items : Category::staff_text;
    case K::rehearsal_mark: return Category::system_items;
    case K::lyric: return Category::lyrics;
    case K::chord_symbol:
    case K::fretboard: return Category::chord_symbols;
    case K::fingering:
    case K::string_number: return Category::fingering;
    case K::capo_change: return std::nullopt;
    }
    return std::nullopt;
}

std::optional<Category> category_of(const SpannerData& s) {
    using K = model::SpannerKind;
    switch (model::kind_of(s.content)) {
    case K::slur: return Category::slurs;
    case K::hairpin: return Category::dynamics;
    case K::octave_line:
    case K::pedal:
    case K::trill_line:
    case K::glissando:
    case K::generic_line:
    case K::hammer_on:
    case K::pull_off:
    case K::staff_arpeggio:
    case K::cross_staff_tremolo:
    case K::slash_region: return Category::other_lines;
    case K::ossia:
    case K::cue:
    case K::volta:
    case K::tempo_change:
    case K::bar_repeat:
    case K::playback_passage: return std::nullopt;
    }
    return std::nullopt;
}

std::vector<Id> staff_order(const Score& s) { return id::all_staves(s); }

Id instrument_of(const Score& s, Id staff) {
    model::ObjectRef o = s.find(staff);
    return o ? o->parent : Id();
}

Id player_of(const Score& s, Id staff) {
    model::ObjectRef i = s.find(instrument_of(s, staff));
    return i ? i->parent : Id();
}

model::Anchor position_at(const model::BarMap& bm, Rational t) {
    auto a = bm.position_at(t);
    if (!a) rd::broken();
    return *a;
}

bool same_marking(const model::AttachmentContent& a, const model::AttachmentContent& b) {
    if (a.index() != b.index()) return false;
    if (const auto* x = std::get_if<model::Articulation>(&a)) return x->kind == std::get<model::Articulation>(b).kind;
    if (const auto* x = model::alt_if<model::JazzArticulation>(a)) return x->kind == model::alt_get<model::JazzArticulation>(b).kind;
    if (const auto* x = model::alt_if<model::Ornament>(a)) return x->kind == model::alt_get<model::Ornament>(b).kind;
    if (const auto* x = std::get_if<model::BreathMark>(&a)) return x->kind == std::get<model::BreathMark>(b).kind;
    if (const auto* x = model::alt_if<model::Fingering>(a)) return x->finger == model::alt_get<model::Fingering>(b).finger;
    if (const auto* x = std::get_if<model::StringNumber>(&a)) return x->string == std::get<model::StringNumber>(b).string;
    return a == b; // other kinds: the same content
}

unsigned exclusive_groups(const model::AttachmentContent& c) {
    using A = model::ArticulationKind;
    constexpr unsigned staccato = 1, accent = 2, tenuto = 4, bow = 8, fermata = 16;
    const auto* a = std::get_if<model::Articulation>(&c);
    if (!a) return 0;
    switch (a->kind) {
    case A::staccato:
    case A::staccatissimo_wedge:
    case A::staccatissimo_stroke: return staccato;
    case A::portato: return staccato | tenuto;
    case A::tenuto: return tenuto;
    case A::accent:
    case A::marcato: return accent;
    case A::up_bow:
    case A::down_bow: return bow;
    case A::fermata_short:
    case A::fermata:
    case A::fermata_long:
    case A::fermata_very_long:
    case A::fermata_short_henze:
    case A::fermata_long_henze: return fermata;
    default: return 0;
    }
}

} // namespace detail

using namespace detail;

namespace {

struct Copier {
    const Score& s;
    const Filter& f;
    Bars bars;
    Fragment out;
    std::set<Id> inside; // every object of the fragment's trees

    explicit Copier(const Score& score, const Filter& filter) : s(score), f(filter) { bars.reset(score); }

    Subtree tree_of(Id root) {
        auto t = model::subtree_of(s, root);
        if (!t) rd::broken();
        return std::move(t).value();
    }

    // R-020: the categories an event's subtree keeps.
    void filter_tree(Subtree& tree) {
        prune(tree, [&](const Object& o) {
            if (o.slot == Slot::event_grace_groups) return !f.has(Category::grace_notes);
            if (const auto* a = o.get_if<AttachmentData>()) {
                auto c = category_of(*a, false);
                return !c || !f.has(*c);
            }
            return false;
        });
        if (!f.has(Category::ties))
            for (Object& o : tree)
                if (auto* n = o.get_if<NoteData>()) n->tie_target = Id(); // ties left alone (R-020)
    }

    void add_fill(std::size_t staff, std::int64_t voice, Rational at, Rational len) {
        if (len.sign() <= 0) return;
        const bool space = voice != 1;
        if (!out.pieces.empty()) {
            Piece& last = out.pieces.back();
            if (last.role == PieceRole::fill && last.staff == staff && last.voice == voice && last.space == space &&
                add(last.onset, last.length) == at) {
                last.length = add(last.length, len);
                return;
            }
        }
        Piece p;
        p.role = PieceRole::fill;
        p.staff = staff;
        p.voice = voice;
        p.onset = at;
        p.length = len;
        p.space = space;
        out.pieces.push_back(std::move(p));
    }

    // The voice streams of one staff over [t0, t1) (R-096 item 2).
    void voices(std::size_t si, Id staff, const model::BarMap& bm, Rational t0, Rational t1) {
        const Id timeline = rd::find_timeline(s, out.provenance.flow, staff);
        if (!timeline.is_valid()) return;
        const std::size_t first = id::bar_index(bm, t0);
        const std::size_t last = id::bar_index(bm, t1, true);
        for (std::int64_t v = 1; v <= 8; ++v) {
            if (!f.voices.count(v)) continue;
            const std::size_t mark = out.pieces.size();
            bool music = false;
            for (std::size_t bi = first; bi <= last && bi < bm.size(); ++bi) {
                const Rational bs = bm.start_of(bi), dur = bm.duration_of(bi), be = add(bs, dur);
                const Rational lo = std::max(bs, t0), hi = std::min(be, t1);
                if (hi <= lo) continue;
                const Id voice = rd::find_voice(s, rd::find_cell(s, timeline, bm.bar_at(bi)), v);
                if (!voice.is_valid()) {
                    add_fill(si, v, sub(lo, t0), sub(hi, lo));
                    continue;
                }
                for (const Item& it : items_of(s, voice, bs, dur)) {
                    const Rational a = it.start, b = add(it.start, it.length);
                    const Rational x = std::max(a, t0), y = std::min(b, t1);
                    if (y <= x) continue;
                    const auto* ed = rd::data_of<EventData>(s, it.id);
                    // R-023: a range never cuts an atomic block (a tuplet or
                    // a two-note tremolo): refused. [confirm] An event it
                    // cuts is copied as silence for the part inside.
                    if (!ed && (a < t0 || b > t1)) throw located(precondition(Reason::splits_atomic), s, out.provenance.flow, staff, std::max(a, t0));
                    if (a < t0 || b > t1 || (ed && ed->bar_rest)) {
                        add_fill(si, v, sub(x, t0), sub(y, x));
                        continue;
                    }
                    Piece p;
                    p.role = PieceRole::voice_item;
                    p.staff = si;
                    p.voice = v;
                    p.onset = sub(a, t0);
                    p.length = it.length;
                    p.tree = tree_of(it.id);
                    filter_tree(p.tree);
                    if (!ed || ed->variant != EventVariant::space) music = true;
                    out.pieces.push_back(std::move(p));
                }
            }
            if (v != 1 && !music) {
                out.pieces.resize(mark); // a secondary voice with nothing in the range
                continue;
            }
            out.staves[si].voices.push_back(v);
        }
    }

    // Ties leaving the fragment (R-096): recorded and cut (copy policy drop).
    void ties() {
        for (const Piece& p : out.pieces)
            for (const Object& o : p.tree) inside.insert(o.id);
        for (Piece& p : out.pieces)
            for (Object& o : p.tree)
                if (auto* n = o.get_if<NoteData>(); n && n->tie_target.is_valid() && !inside.count(n->tie_target)) {
                    p.tie_out.push_back(o.id);
                    n->tie_target = Id();
                }
    }

    void staff_items(std::size_t si, Id staff, const model::BarMap& bm, Rational t0, Rational t1, bool notes) {
        const Id timeline = rd::find_timeline(s, out.provenance.flow, staff);
        if (!timeline.is_valid()) return;
        auto in_range = [&](const model::Anchor& a, Rational& rel) {
            auto t = bm.flow_time(a);
            if (!t || *t < t0 || *t >= t1) return false;
            rel = sub(*t, t0);
            return true;
        };
        auto add_item = [&](Id id, Rational rel) {
            Piece p;
            p.role = PieceRole::staff_item;
            p.staff = si;
            p.onset = rel;
            p.tree = tree_of(id);
            out.pieces.push_back(std::move(p));
        };
        for (Id a : s.children(timeline, Slot::timeline_attachments)) {
            const auto* ad = rd::data_of<AttachmentData>(s, a);
            Rational rel;
            if (!ad || !in_range(ad->position, rel)) continue;
            auto c = category_of(*ad, false);
            if (!c || !f.has(*c) || (ad->voice && !f.voices.count(*ad->voice))) continue;
            add_item(a, rel);
        }
        if (!notes) return;
        // Clef changes and local key changes travel with the music
        // ([confirm] R-096; local meter changes are left out: a paste never
        // changes the destination's bar structure).
        for (Id c : s.children(timeline, Slot::timeline_clef_changes)) {
            const auto* cd = rd::data_of<model::ClefChangeData>(s, c);
            Rational rel;
            if (cd && in_range(cd->position, rel)) add_item(c, rel);
        }
        for (Id k : s.children(timeline, Slot::timeline_local_keys)) {
            const auto* kd = rd::data_of<model::LocalKeyChangeData>(s, k);
            Rational rel;
            if (kd && in_range(kd->position, rel)) add_item(k, rel);
        }
    }

    void system_items(const model::BarMap& bm, Rational t0, Rational t1) {
        auto add_item = [&](Id id, const model::Anchor& at) {
            auto t = bm.flow_time(at);
            if (!t || *t < t0 || *t >= t1) return;
            Piece p;
            p.role = PieceRole::system_item;
            p.onset = sub(*t, t0);
            p.tree = tree_of(id);
            out.pieces.push_back(std::move(p));
        };
        for (Id a : s.children(out.provenance.flow, Slot::flow_attachments)) {
            const auto* ad = rd::data_of<AttachmentData>(s, a);
            if (!ad) continue;
            auto c = category_of(*ad, true);
            if (c && f.has(*c)) add_item(a, ad->position);
        }
        for (Id m : s.children(out.provenance.flow, Slot::flow_tempo_marks))
            if (const auto* td = rd::data_of<model::TempoMarkData>(s, m)) add_item(m, td->position);
    }

    // Spanners starting in the range (R-096 item 4).
    void spanners(const model::BarMap& bm, Rational t0, Rational t1, const std::vector<Id>& staves, bool system) {
        for (Id sp : s.children(out.provenance.flow, Slot::flow_spanners)) {
            const auto* sd = rd::data_of<SpannerData>(s, sp);
            if (!sd) continue;
            auto c = category_of(*sd);
            if (!c || !f.has(*c) || (sd->voice && !f.voices.count(*sd->voice))) continue;
            Piece p;
            p.role = PieceRole::spanner;
            if (sd->ends.kind == model::AnchorKind::time) {
                auto a = bm.flow_time(sd->ends.start.position), b = bm.flow_time(sd->ends.end.position);
                if (!a || !b || *a < t0 || *a >= t1) continue;
                if (sd->scope == model::SpannerScope::system) {
                    if (!system) continue;
                } else {
                    auto at = std::find(staves.begin(), staves.end(), sd->staff);
                    if (at == staves.end()) continue;
                    p.staff = static_cast<std::size_t>(at - staves.begin());
                }
                const Rational end = std::min(*b, t1); // clipped to the range end
                p.onset = sub(*a, t0);
                p.length = sub(end, *a);
                p.tree = tree_of(sp);
                if (auto* pd = std::get_if<model::Pedal>(&std::get<SpannerData>(p.tree.front().data).content)) {
                    for (const model::Anchor& ch : pd->changes) {
                        auto t = bm.flow_time(ch);
                        if (t && *t > *a && *t < end) p.times.push_back(sub(*t, t0));
                    }
                }
            } else {
                // Note- and event-anchored: both ends inside the fragment.
                if (!inside.count(sd->ends.start.element) || !inside.count(sd->ends.end.element)) continue;
                const Id ev = rd::data_of<NoteData>(s, sd->ends.start.element) ? s.find(sd->ends.start.element)->parent
                                                                               : sd->ends.start.element;
                auto pl = place_of(s, bars, ev);
                if (!pl) continue;
                auto at = std::find(staves.begin(), staves.end(), pl->staff);
                if (at == staves.end()) continue;
                p.staff = static_cast<std::size_t>(at - staves.begin());
                p.onset = sub(pl->onset, t0);
                p.tree = tree_of(sp);
            }
            out.pieces.push_back(std::move(p));
        }
    }

    void staves_of(const std::vector<Id>& staves) {
        const auto order = staff_order(s);
        auto index = [&](Id st) {
            return static_cast<std::int64_t>(std::find(order.begin(), order.end(), st) - order.begin());
        };
        const std::int64_t base = staves.empty() ? 0 : index(staves.front());
        for (Id st : staves) {
            FragmentStaff fs;
            fs.offset = index(st) - base;
            fs.source_staff = st;
            if (const auto* sd = rd::data_of<model::StaffData>(s, st)) fs.staff_type = sd->type;
            if (const auto* in = rd::data_of<model::InstrumentData>(s, instrument_of(s, st))) {
                fs.instrument_type = in->type_id;
                fs.transposition = in->transposition;
                fs.drum_kit = in->drum_kit;
            }
            out.staves.push_back(std::move(fs));
        }
    }

    // The values of the library objects `keep` references name (M R-217),
    // and the staves' drum kits (for rebinding, R-101).
    void library() {
        std::set<Id> done;
        auto add_lib = [&](Id target) {
            if (!target.is_valid() || !done.insert(target).second || !s.find(target)) return;
            out.library.push_back(tree_of(target));
        };
        for (const FragmentStaff& fs : out.staves) add_lib(fs.drum_kit);
        for (const Piece& p : out.pieces)
            for (const Object& o : p.tree)
                for (const model::OutgoingRef& r : model::references_of(model::DataRef(o.data)))
                    if (model::ref_field_info(r.field).on_copy == model::CopyPolicy::keep) add_lib(r.target);
        std::sort(out.library.begin(), out.library.end(), [](const Subtree& a, const Subtree& b) { return a.front().id < b.front().id; });
    }

    void provenance(const model::BarMap& bm, Rational t0, Rational t1) {
        out.provenance.document = s.document_id().to_string();
        out.provenance.start = t0;
        auto a = bm.position_at(t0);
        if (a) {
            out.provenance.start_bar = a->bar;
            out.provenance.start_offset = a->offset;
        }
        const std::size_t first = id::bar_index(bm, t0), last = id::bar_index(bm, t1, true);
        const auto keys = s.children(out.provenance.flow, Slot::flow_key_changes);
        for (std::size_t bi = first; bi <= last && bi < bm.size(); ++bi) {
            if (const model::Meter* m = bm.meter_at(bi)) out.provenance.meters.push_back(*m);
            const Rational bs = bm.start_of(bi);
            std::optional<std::pair<Rational, model::KeySignature>> key;
            for (Id k : keys) {
                const auto* kd = rd::data_of<model::KeyChangeData>(s, k);
                auto t = kd ? bm.flow_time(kd->position) : core::Result<Rational>(core::fail(core::ErrorCode::model_precondition));
                if (t && *t <= bs && (!key || key->first <= *t)) key = std::make_pair(*t, kd->key);
            }
            if (key) out.provenance.keys.push_back(key->second);
        }
    }

    core::Result<void, CommandFailure> range(const Selection& sel) {
        auto sp = span_of(s, bars, sel);
        if (!sp) return Fail(precondition(Reason::no_target));
        const model::BarMap& bm = bars.of(sp->flow);
        out.kind = FragmentKind::range;
        out.provenance.flow = sp->flow;
        out.duration = sub(sp->end, sp->start);
        const auto order = staff_order(s);
        std::vector<Id> staves;
        for (Id st : order)
            if (std::find(sp->staves.begin(), sp->staves.end(), st) != sp->staves.end()) staves.push_back(st);
        if (staves.empty()) return Fail(precondition(Reason::no_target));
        staves_of(staves);
        const bool notes = f.has(Category::notes_rests);
        if (notes)
            for (std::size_t si = 0; si < staves.size(); ++si) voices(si, staves[si], bm, sp->start, sp->end);
        ties();
        // R-018: system items only when the range holds the top staff.
        // [confirm] the system-item staff is the first staff in score order
        // (the layouts' system-item players are not read yet).
        const bool system = staves.front() == order.front() && f.has(Category::system_items);
        for (std::size_t si = 0; si < staves.size(); ++si) staff_items(si, staves[si], bm, sp->start, sp->end, notes);
        if (system) system_items(bm, sp->start, sp->end);
        spanners(bm, sp->start, sp->end, staves, system);
        library();
        provenance(bm, sp->start, sp->end);
        return {};
    }
};

// R-097: a list (or single) selection.
core::Result<Fragment, CommandFailure> copy_list(const Score& s, const Selection& sel, const Filter& f) {
    Bars bars;
    bars.reset(s);
    std::vector<Id> events = selected_events(s, bars, sel);
    events.erase(std::remove_if(events.begin(), events.end(), [&](Id e) { return is_grace_event(s, e); }), events.end());
    if (!events.empty()) {
        // The smallest range covering the selected events on their staves.
        Id flow;
        Rational lo, hi;
        std::vector<Id> staves;
        bool first = true;
        for (Id e : events) {
            auto p = place_of(s, bars, e);
            if (!p) continue;
            if (first) {
                flow = p->flow;
                lo = p->onset;
                hi = add(p->onset, p->length);
                first = false;
            }
            if (p->flow != flow) continue; // [confirm] one flow: the first event's
            lo = std::min(lo, p->onset);
            hi = std::max(hi, add(p->onset, p->length));
            if (std::find(staves.begin(), staves.end(), p->staff) == staves.end()) staves.push_back(p->staff);
        }
        if (first || hi <= lo) return Fail(precondition(Reason::no_target));
        const model::BarMap& bm = bars.of(flow);
        Selection r;
        r.kind = SelectionKind::range;
        r.flow = flow;
        auto a = bm.position_at(lo), b = bm.position_at(hi);
        if (!a || !b) return Fail(precondition(Reason::no_target));
        r.start = RangeEnd{a->bar, a->offset};
        r.end = RangeEnd{b->bar, b->offset};
        r.staves = staves;
        // [confirm] R-097 copies "only the selected music": staff, system
        // and spanner items that were not selected are left out.
        Filter music = f;
        Copier c(s, music);
        auto done = c.range(r);
        if (!done) return Fail(done.error());
        std::set<Id> chosen(events.begin(), events.end());
        std::set<Id> named(sel.ids.begin(), sel.ids.end());
        std::vector<Piece> kept;
        for (Piece& p : c.out.pieces) {
            if (p.role == PieceRole::voice_item) {
                // (copies: the tree is pruned below)
                const Id root_id = p.tree.front().id;
                const bool is_event = p.tree.front().get_if<EventData>() != nullptr;
                if (is_event && !chosen.count(root_id)) {
                    // An unselected event becomes silence (R-097).
                    Piece fill;
                    fill.role = PieceRole::fill;
                    fill.staff = p.staff;
                    fill.voice = p.voice;
                    fill.onset = p.onset;
                    fill.length = p.length;
                    fill.space = p.voice != 1;
                    kept.push_back(std::move(fill));
                    continue;
                }
                if (!is_event) {
                    // A tuplet or tremolo: its unselected chords become rests.
                    for (Object& o : p.tree) {
                        auto* e = o.get_if<EventData>();
                        if (!e || chosen.count(o.id) || e->variant != EventVariant::chord) continue;
                        e->variant = EventVariant::rest;
                    }
                    std::set<Id> rests;
                    for (const Object& o : p.tree)
                        if (const auto* e = o.get_if<EventData>(); e && e->variant == EventVariant::rest && o.id != root_id) rests.insert(o.id);
                    prune(p.tree, [&](const Object& o) {
                        return rests.count(o.parent) && (o.slot == Slot::event_notes || o.slot == Slot::event_grace_groups ||
                                                         o.slot == Slot::event_attachments);
                    });
                    if (rd::data_of<model::TremoloData>(s, root_id)) {
                        bool any = false;
                        for (const Object& o : p.tree)
                            if (const auto* e = o.get_if<EventData>(); e && e->variant == EventVariant::chord) any = true;
                        if (!any) {
                            Piece fill;
                            fill.role = PieceRole::fill;
                            fill.staff = p.staff;
                            fill.voice = p.voice;
                            fill.onset = p.onset;
                            fill.length = p.length;
                            fill.space = p.voice != 1;
                            kept.push_back(std::move(fill));
                            continue;
                        }
                    }
                }
                kept.push_back(std::move(p));
            } else if (p.role == PieceRole::fill) {
                kept.push_back(std::move(p));
            } else if (named.count(p.tree.front().id)) {
                kept.push_back(std::move(p));
            }
        }
        c.out.pieces = std::move(kept);
        // Spanners whose ends were dropped with unselected events go too.
        std::set<Id> live;
        for (const Piece& p : c.out.pieces)
            for (const Object& o : p.tree) live.insert(o.id);
        c.out.pieces.erase(std::remove_if(c.out.pieces.begin(), c.out.pieces.end(), [&](const Piece& p) {
                               if (p.role != PieceRole::spanner) return false;
                               const auto& sd = std::get<SpannerData>(p.tree.front().data);
                               return sd.ends.kind != model::AnchorKind::time &&
                                      (!live.count(sd.ends.start.element) || !live.count(sd.ends.end.element));
                           }),
                           c.out.pieces.end());
        c.out.kind = FragmentKind::list;
        return std::move(c.out);
    }
    // Attachments and spanners only: relative to the earliest (R-097).
    Fragment out;
    out.kind = FragmentKind::list;
    out.markings_only = true;
    struct Found {
        Id id;
        PieceRole role;
        Id staff;
        std::int64_t voice = 0;
        Rational at, length;
        bool on_note = false;
        std::vector<Rational> times;
    };
    std::vector<Found> found;
    Id flow;
    for (Id x : sel.ids) {
        model::ObjectRef o = s.find(x);
        if (!o) continue;
        if (const auto* ad = o->get_if<AttachmentData>()) {
            Found fd;
            fd.id = x;
            if (o->slot == Slot::timeline_attachments) {
                const auto* tl = rd::data_of<model::StaffTimelineData>(s, o->parent);
                if (!tl) continue;
                const Id fl = s.find(o->parent)->parent;
                auto t = bars.of(fl).flow_time(ad->position);
                if (!t) continue;
                fd.role = PieceRole::staff_item;
                fd.staff = tl->staff;
                fd.at = *t;
                if (!flow.is_valid()) flow = fl;
                if (fl != flow) continue;
            } else if (o->slot == Slot::flow_attachments) {
                auto t = bars.of(o->parent).flow_time(ad->position);
                if (!t) continue;
                fd.role = PieceRole::system_item;
                fd.at = *t;
                if (!flow.is_valid()) flow = o->parent;
                if (o->parent != flow) continue;
            } else {
                Id host = o->parent;
                fd.on_note = o->slot == Slot::note_attachments;
                if (fd.on_note) host = s.find(host)->parent;
                auto p = place_of(s, bars, host);
                if (!p || p->grace) continue;
                if (!flow.is_valid()) flow = p->flow;
                if (p->flow != flow) continue;
                fd.role = PieceRole::marking;
                fd.staff = p->staff;
                fd.voice = p->voice_number;
                fd.at = p->onset;
            }
            auto c = category_of(*ad, fd.role == PieceRole::system_item);
            if (!c || !f.has(*c)) continue;
            found.push_back(std::move(fd));
        } else if (const auto* sd = o->get_if<SpannerData>()) {
            auto c = category_of(*sd);
            if (!c || !f.has(*c) || sd->ends.kind != model::AnchorKind::time || !sd->staff.is_valid()) continue;
            // [confirm] R-097: a note- or event-anchored spanner copied on its
            // own has no hosts in the fragment; only time-anchored ones copy.
            if (!flow.is_valid()) flow = o->parent;
            if (o->parent != flow) continue;
            const model::BarMap& bm = bars.of(flow);
            auto a = bm.flow_time(sd->ends.start.position), b = bm.flow_time(sd->ends.end.position);
            if (!a || !b) continue;
            Found fd;
            fd.id = x;
            fd.role = PieceRole::spanner;
            fd.staff = sd->staff;
            fd.at = *a;
            fd.length = sub(*b, *a);
            if (const auto* pd = std::get_if<model::Pedal>(&sd->content))
                for (const model::Anchor& ch : pd->changes)
                    if (auto t = bm.flow_time(ch)) fd.times.push_back(*t);
            found.push_back(std::move(fd));
        }
    }
    if (found.empty()) return Fail(precondition(Reason::no_target));
    Rational lo = found.front().at, hi = found.front().at;
    for (const Found& fd : found) {
        lo = std::min(lo, fd.at);
        hi = std::max(hi, add(fd.at, fd.length));
    }
    const auto order = staff_order(s);
    std::vector<Id> staves;
    for (Id st : order)
        for (const Found& fd : found)
            if (fd.staff == st && std::find(staves.begin(), staves.end(), st) == staves.end()) staves.push_back(st);
    Copier c(s, f);
    c.out.provenance.flow = flow;
    c.staves_of(staves);
    for (const Found& fd : found) {
        Piece p;
        p.role = fd.role;
        p.voice = fd.voice;
        p.on_note = fd.on_note;
        p.onset = sub(fd.at, lo);
        p.length = fd.length;
        for (Rational t : fd.times) p.times.push_back(sub(t, lo));
        if (fd.staff.is_valid())
            p.staff = static_cast<std::size_t>(std::find(staves.begin(), staves.end(), fd.staff) - staves.begin());
        p.tree = c.tree_of(fd.id);
        c.out.pieces.push_back(std::move(p));
    }
    std::stable_sort(c.out.pieces.begin(), c.out.pieces.end(), [](const Piece& a, const Piece& b) { return a.onset < b.onset; });
    c.library();
    c.provenance(bars.of(flow), lo, hi > lo ? hi : add(lo, rat(1, 1024)));
    c.out.kind = FragmentKind::list;
    c.out.markings_only = true;
    c.out.duration = sub(hi, lo);
    return std::move(c.out);
}

} // namespace

core::Result<Fragment, CommandFailure> copy(const model::Score& score, const Selection& selection, const Filter& filter) {
    return rd::guarded<Fragment>([&]() -> core::Result<Fragment, CommandFailure> {
        if (selection.kind == SelectionKind::range) {
            Copier c(score, filter);
            auto r = c.range(selection);
            if (!r) return Fail(r.error());
            if (std::none_of(c.out.pieces.begin(), c.out.pieces.end(), [](const Piece& p) { return p.role != PieceRole::fill; }) &&
                !filter.has(Category::notes_rests))
                return Fail(precondition(Reason::no_target));
            return std::move(c.out);
        }
        if (selection.kind == SelectionKind::single || selection.kind == SelectionKind::list) return copy_list(score, selection, filter);
        return Fail(precondition(Reason::no_target));
    });
}

} // namespace jubelle::editing::clip
