// Test support for the rhythm notation engine (T-M02-02): small valid
// documents with any meter, a compact item notation to build voices, and a
// printer of a voice's notation.
//
// Item notation, one token per item, separated by spaces:
//   <value><kind>[~]   value: 1 2 4 8 16 32 64 (or B for a breve) with dots
//                      kind:  a pitch (C4, F#4, Bb3), r (rest), s (space)
//                      ~:     tie every note to the next chord of the voice
//   R                  a bar rest
//   a:n/<unit>[ ... ]  a tuplet, e.g. "3:2/8[ 8C4 8C4 8C4 ]" (spaces around the items)
#pragma once

#include "support.h"

#include "jubelle/editing/rhythm.h"
#include "jubelle/model/time.h"

#include <cstdlib>
#include <sstream>
#include <string>
#include <vector>

namespace rtest {

using namespace edtest;
namespace rh = jubelle::editing::rhythm;
using jubelle::core::BaseValue;
using jubelle::core::NotatedValue;
using jubelle::core::Rational;

inline Rational R(std::int64_t n, std::int64_t d = 1) { return Rational::make(n, d).value(); }

// "4/4", "6/8", "2+2+3/8", "open".
inline Meter meter(const std::string& text) {
    Meter m;
    if (text == "open") {
        m.open = true;
        m.groups = {MeterGroup{{4}, 4}};
        return m;
    }
    const auto slash = text.find('/');
    MeterGroup g;
    g.denominator = std::stoll(text.substr(slash + 1));
    std::string nums = text.substr(0, slash);
    for (std::size_t at = 0; at <= nums.size();) {
        auto plus = nums.find('+', at);
        if (plus == std::string::npos) plus = nums.size();
        g.numerators.push_back(std::stoll(nums.substr(at, plus - at)));
        at = plus + 1;
    }
    m.groups = {g};
    return m;
}

inline BaseValue base_of_text(const std::string& v) {
    if (v == "B") return BaseValue::breve;
    switch (std::stoi(v)) {
    case 1: return BaseValue::whole;
    case 2: return BaseValue::half;
    case 4: return BaseValue::quarter;
    case 8: return BaseValue::eighth;
    case 16: return BaseValue::n16th;
    case 32: return BaseValue::n32nd;
    case 64: return BaseValue::n64th;
    default: throw std::runtime_error("bad value " + v);
    }
}

inline std::string value_text(BaseValue b, std::int64_t dots) {
    static const char* names[] = {"Mx", "L", "B", "1", "2", "4", "8", "16", "32", "64", "128", "256", "512", "1024"};
    return std::string(names[static_cast<int>(b)]) + std::string(static_cast<std::size_t>(dots), '.');
}
inline std::string value_text(NotatedValue v) { return value_text(v.base(), v.dots()); }

inline SpelledPitch pitch(const std::string& text) {
    const Letter letter = static_cast<Letter>(std::string("CDEFGAB").find(text[0]));
    std::size_t at = 1;
    std::int64_t alt = 0;
    while (at < text.size() && (text[at] == '#' || text[at] == 'b')) alt += text[at++] == '#' ? 1 : -1;
    return SpelledPitch::make(letter, Rational::from_integer(alt).value(), std::stoi(text.substr(at))).value();
}

inline NoteData note(const std::string& p) {
    NoteData n;
    n.pitch = pitch(p);
    return n;
}

struct Doc {
    Score score = Score::create(DocumentId::from_random_bytes({})).value();
    Id player, instrument, flow;
    std::vector<Id> staves, bars, timelines;
    std::vector<Id> pending; // notes whose tie waits for the next chord
};

// A document with one player of `staves` staves and one flow of `bars` bars
// under `meter_text`; `pickup` > 0 makes the first bar a pickup of that
// length. `changes` adds global meter changes (bar index, meter).
inline Doc doc(const std::string& meter_text, int bars, int staves = 1, Rational pickup = Rational(),
               std::vector<std::pair<int, std::string>> changes = {}) {
    Doc d;
    Score& score = d.score;
    auto apply = [&](const Primitive& p) {
        auto next = apply_primitive(score, p);
        require(static_cast<bool>(next), "doc primitive");
        score = std::move(next).value();
    };
    auto allocate = [&](std::uint64_t n) {
        const Id first = Id::from_value(score.allocator().next_value());
        apply(AllocateIdsPrimitive{n});
        return first;
    };
    auto append = [&](Id parent, Slot slot, ObjectData data) {
        const Id id = allocate(1);
        apply(CreatePrimitive{parent, slot, score.children(parent, slot).size(), {{id, parent, slot, std::move(data)}}});
        return id;
    };
    d.player = allocate(2 + static_cast<std::uint64_t>(staves));
    d.instrument = Id::from_value(d.player.value() + 1);
    PlayerData player;
    player.name_full = "Piano";
    player.name_short = "Pno.";
    player.instruments = {d.instrument};
    InstrumentData instrument;
    instrument.type_id = "test.piano";
    instrument.name_full = "Piano";
    instrument.name_short = "Pno.";
    Subtree tree{{d.player, Id(), Slot::score_players, player}};
    for (int i = 0; i < staves; ++i) {
        d.staves.push_back(Id::from_value(d.player.value() + 2 + static_cast<std::uint64_t>(i)));
        instrument.staves.push_back(d.staves.back());
    }
    tree.push_back({d.instrument, d.player, Slot::player_instruments, instrument});
    for (Id s : d.staves) tree.push_back({s, d.instrument, Slot::instrument_staves, StaffData{}});
    apply(CreatePrimitive{Id(), Slot::score_players, 0, tree});
    FlowData flow;
    flow.title = "Flow";
    flow.players = {d.player};
    d.flow = append(Id(), Slot::score_flows, flow);
    const Meter m = meter(meter_text);
    Rational full = m.open ? R(3, 2) : meter_bar_duration(m).value();
    for (int i = 0; i < bars; ++i) {
        Rational len = full;
        for (const auto& [at, text] : changes)
            if (at <= i) len = meter_bar_duration(meter(text)).value();
        BarData bar;
        bar.actual_duration = len;
        if (i == 0 && pickup.sign() > 0) {
            bar.actual_duration = pickup;
            bar.irregular = true;
            bar.counts_for_numbering = false;
        }
        if (m.open) bar.irregular = true;
        d.bars.push_back(append(d.flow, Slot::flow_bars, bar));
    }
    const Anchor start{d.bars.front(), Rational(), 0};
    append(d.flow, Slot::flow_meter_changes, MeterChangeData{start, m});
    for (const auto& [at, text] : changes)
        append(d.flow, Slot::flow_meter_changes, MeterChangeData{Anchor{d.bars[static_cast<std::size_t>(at)], Rational(), 0}, meter(text)});
    InstrumentChangeData holding;
    holding.player = d.player;
    holding.instrument = d.instrument;
    holding.position = start;
    append(d.flow, Slot::flow_instrument_changes, holding);
    KeyChangeData key;
    key.position = start;
    append(d.flow, Slot::flow_key_changes, key);
    TempoMarkData tempo;
    tempo.position = start;
    tempo.bpm = R(96);
    append(d.flow, Slot::flow_tempo_marks, tempo);
    for (Id s : d.staves) {
        StaffTimelineData timeline;
        timeline.staff = s;
        d.timelines.push_back(append(d.flow, Slot::flow_staff_timelines, timeline));
    }
    for (auto kind : {LayoutKind::full_score, LayoutKind::part}) {
        auto plan = plan_create_layout(score, kind, kind == LayoutKind::part ? "Piano" : "Full score", {d.player});
        require(static_cast<bool>(plan), "doc layout");
        for (const auto& p : plan->primitives) apply(p);
    }
    require(static_cast<bool>(validate_document(score)), "doc valid");
    return d;
}

inline void apply_all_to(Score& score, const std::vector<Primitive>& ps) {
    auto next = apply_all(score, ps);
    require(static_cast<bool>(next), "apply");
    score = std::move(next).value();
}

namespace detail {

struct Parser {
    Doc& d;
    std::uint64_t next;
    std::vector<Object> objects; // pre-order per item, appended
    std::vector<Id> roots;
    std::vector<std::pair<Id, std::vector<Id>>> ties; // pending notes -> chord notes

    Id fresh() { return Id::from_value(next++); }

    NoteValue value(const std::string& tok, std::size_t& at) {
        std::size_t start = at;
        // The breve token is exactly one B; numeric durations end before
        // the pitch letter, which may itself be B.
        if (at < tok.size() && tok[at] == 'B') {
            ++at;
        } else {
            while (at < tok.size() && std::isdigit(static_cast<unsigned char>(tok[at]))) ++at;
        }
        BaseValue b = base_of_text(tok.substr(start, at - start));
        std::int64_t dots = 0;
        while (at < tok.size() && tok[at] == '.') ++at, ++dots;
        return NoteValue{b, dots};
    }

    // Parses one item at tokens[i]; returns its root.
    Id item(const std::vector<std::string>& toks, std::size_t& i, Id parent, Slot slot) {
        const std::string tok = toks[i++];
        if (tok == "R") {
            EventData e;
            e.variant = EventVariant::rest;
            e.bar_rest = true;
            e.value = NoteValue{BaseValue::whole, 0};
            const Id id = fresh();
            objects.push_back({id, parent, slot, e});
            return id;
        }
        if (tok.find(':') != std::string::npos) {
            // a:n/unit[
            const auto colon = tok.find(':'), slash = tok.find('/'), open = tok.find('[');
            TupletData t;
            t.actual = std::stoll(tok.substr(0, colon));
            t.normal = std::stoll(tok.substr(colon + 1, slash - colon - 1));
            std::size_t at = slash + 1;
            t.unit = value(tok.substr(0, open), at);
            const Id id = fresh();
            const std::size_t index = objects.size();
            objects.push_back({id, parent, slot, t});
            std::vector<Id> children;
            while (toks.at(i) != "]") children.push_back(item(toks, i, id, Slot::tuplet_items));
            ++i; // "]"
            std::get<TupletData>(objects[index].data).items = children;
            return id;
        }
        std::size_t at = 0;
        EventData e;
        e.value = value(tok, at);
        bool tie = !tok.empty() && tok.back() == '~';
        std::string kind = tok.substr(at, tok.size() - at - (tie ? 1 : 0));
        const Id id = fresh();
        if (kind == "r" || kind == "s") {
            e.variant = kind == "r" ? EventVariant::rest : EventVariant::space;
            objects.push_back({id, parent, slot, e});
            return id;
        }
        e.variant = EventVariant::chord;
        const std::size_t index = objects.size();
        objects.push_back({id, parent, slot, e});
        std::vector<Id> notes;
        std::stringstream ps(kind);
        std::string p;
        while (std::getline(ps, p, ',')) {
            const Id n = fresh();
            NoteData nd = note(p);
            objects.push_back({n, id, Slot::event_notes, nd});
            notes.push_back(n);
        }
        std::get<EventData>(objects[index].data).notes = notes;
        // ties from the pending notes into this chord
        if (!d.pending.empty()) {
            for (std::size_t k = 0; k < d.pending.size() && k < notes.size(); ++k) ties.push_back({d.pending[k], {notes[k]}});
            d.pending.clear();
        }
        if (tie) d.pending = notes;
        return id;
    }
};

// Sets the tie of a note that is already in the score (its voice's items
// are replaced with the note changed).
inline void set_tie(Score& score, Id note, Id target) {
    Id voice = note;
    while (score.find(voice) && score.find(voice)->kind() != ObjectKind::voice) voice = score.find(voice)->parent;
    std::vector<Subtree> items;
    for (Id item : score.children(voice, Slot::voice_items)) {
        Subtree sub = subtree_of(score, item).value();
        for (Object& o : sub)
            if (o.id == note) std::get<NoteData>(o.data).tie_target = target;
        items.push_back(std::move(sub));
    }
    apply_all_to(score, {make_replace_items(score, voice, items).value()});
}

} // namespace detail

// Sets the items of voice `voice` of staff `staff` in bar `bar` (creating the
// cell and the voice as needed).
inline void fill(Doc& d, std::size_t staff, std::size_t bar, std::int64_t voice, const std::string& text) {
    std::vector<std::string> toks;
    std::stringstream ss(text);
    for (std::string t; ss >> t;) toks.push_back(t);
    Score& score = d.score;
    const Id timeline = d.timelines[staff];
    Id cell;
    for (Id c : score.children(timeline, Slot::timeline_cells))
        if (score.find(c)->get<CellData>().bar == d.bars[bar]) cell = c;
    Id v;
    if (cell.is_valid())
        for (Id x : score.children(cell, Slot::cell_voices))
            if (score.find(x)->get<VoiceData>().number == voice) v = x;
    const std::vector<Id> pending_before = d.pending;
    detail::Parser p{d, score.allocator().next_value(), {}, {}, {}};
    const Id new_cell = cell.is_valid() ? Id() : p.fresh();
    const Id new_voice = v.is_valid() ? Id() : p.fresh();
    const Id vid = v.is_valid() ? v : new_voice;
    std::vector<Subtree> items;
    for (std::size_t i = 0; i < toks.size();) {
        const std::size_t first = p.objects.size();
        const Id root = p.item(toks, i, vid, Slot::voice_items);
        (void)root;
        items.emplace_back(p.objects.begin() + static_cast<std::ptrdiff_t>(first), p.objects.end());
    }
    apply_all_to(score, {AllocateIdsPrimitive{p.next - score.allocator().next_value()}});
    if (!cell.is_valid()) {
        Subtree tree;
        CellData cd;
        cd.bar = d.bars[bar];
        Subtree v1;
        if (voice != 1) {
            // voice 1 holds a bar rest
            const Id v1id = Id::from_value(score.allocator().next_value());
            apply_all_to(score, {AllocateIdsPrimitive{2}});
            EventData rest;
            rest.variant = EventVariant::rest;
            rest.bar_rest = true;
            rest.value = NoteValue{BaseValue::whole, 0};
            VoiceData vd;
            vd.items = {Id::from_value(v1id.value() + 1)};
            v1 = {{v1id, new_cell, Slot::cell_voices, vd}, {Id::from_value(v1id.value() + 1), v1id, Slot::voice_items, rest}};
            cd.voices.push_back(v1id);
        }
        cd.voices.push_back(new_voice);
        tree.push_back({new_cell, timeline, Slot::timeline_cells, cd});
        tree.insert(tree.end(), v1.begin(), v1.end());
        VoiceData vd;
        vd.number = voice;
        for (const Subtree& s : items) vd.items.push_back(s.front().id);
        tree.push_back({new_voice, new_cell, Slot::cell_voices, vd});
        for (const Subtree& s : items) tree.insert(tree.end(), s.begin(), s.end());
        apply_all_to(score, {CreatePrimitive{timeline, Slot::timeline_cells, score.children(timeline, Slot::timeline_cells).size(), tree}});
    } else if (!v.is_valid()) {
        VoiceData vd;
        vd.number = voice;
        for (const Subtree& s : items) vd.items.push_back(s.front().id);
        Subtree tree{{new_voice, cell, Slot::cell_voices, vd}};
        for (const Subtree& s : items) tree.insert(tree.end(), s.begin(), s.end());
        apply_all_to(score, {CreatePrimitive{cell, Slot::cell_voices, score.children(cell, Slot::cell_voices).size(), tree}});
    } else {
        apply_all_to(score, {make_replace_items(score, v, items).value()});
    }
    for (const auto& [from, to] : p.ties) {
        // ties inside this call
        bool inside = false;
        for (const Subtree& s : items)
            for (const Object& o : s)
                if (o.id == from) inside = true;
        (void)inside;
        detail::set_tie(score, from, to.front());
    }
    (void)pending_before;
}

inline void must_be_valid(const Score& s) {
    auto v = find_document_violations(s);
    require(static_cast<bool>(v), "violations computed");
    if (!v->empty()) {
        std::string what = std::string(v->front().invariant.view()) + " " + std::string(v->front().what.view());
        throw std::runtime_error("invalid document: " + what);
    }
}

// The notation of one voice, bar by bar.
inline std::string show_items(const Score& s, const std::vector<Id>& items) {
    std::string out;
    for (Id item : items) {
        if (!out.empty()) out += ' ';
        ObjectRef o = s.find(item);
        if (const auto* t = o->get_if<TupletData>()) {
            out += std::to_string(t->actual) + ":" + std::to_string(t->normal) + "[" + show_items(s, t->items) + "]";
            continue;
        }
        const auto& e = o->get<EventData>();
        if (e.bar_rest) {
            out += "R";
            continue;
        }
        if (e.variant == EventVariant::rest) out += "r";
        if (e.variant == EventVariant::space) out += "s";
        out += value_text(e.value.base, e.value.dots);
        if (e.variant == EventVariant::chord) {
            bool tied = !e.notes.empty();
            for (Id n : e.notes)
                if (!s.find(n)->get<NoteData>().tie_target.is_valid()) tied = false;
            if (tied) out += "~";
        }
    }
    return out;
}

inline std::string show(const Doc& d, const Score& s, std::size_t staff = 0, std::int64_t voice = 1) {
    std::string out;
    for (std::size_t b = 0; b < d.bars.size(); ++b) {
        if (b) out += " | ";
        Id cell, v;
        for (Id c : s.children(d.timelines[staff], Slot::timeline_cells))
            if (s.find(c)->get<CellData>().bar == d.bars[b]) cell = c;
        if (cell.is_valid())
            for (Id x : s.children(cell, Slot::cell_voices))
                if (s.find(x)->get<VoiceData>().number == voice) v = x;
        if (!v.is_valid()) {
            out += voice == 1 ? "R" : "-";
            continue;
        }
        const auto items = s.children(v, Slot::voice_items);
        out += show_items(s, {items.begin(), items.end()});
    }
    return out;
}

inline Id cell_of(const Doc& d, const Score& s, std::size_t staff, std::size_t bar) {
    for (Id c : s.children(d.timelines[staff], Slot::timeline_cells))
        if (s.find(c)->get<CellData>().bar == d.bars[bar]) return c;
    return Id();
}

// Applies a write and the tidy (as the pipeline would), checks validity.
inline Score write(const Doc& d, const Score& s, rh::WriteRequest r, const rh::Options& o = {},
                   std::set<Id> explicit_rests = {}, bool auto_explicit = true) {
    auto planned = rh::plan_write(s, r, o);
    if (!planned) throw std::runtime_error("write failed: " + std::string(reason_id(planned.error().reason)));
    std::vector<Primitive> ps = std::move(planned).value();
    if (auto_explicit && r.kind == rh::SegmentKind::rest) {
        Score mid = s;
        apply_all_to(mid, ps);
        explicit_rests = rh::rests_in_span(mid, r.voice, r.onset, r.length);
    }
    auto t = rh::tidy(s, ps, o, explicit_rests);
    require(static_cast<bool>(t), "tidy");
    Score out = s;
    apply_all_to(out, ps);
    must_be_valid(out);
    (void)d;
    return out;
}

inline rh::WriteRequest sound(const Doc& d, Rational onset, Rational length, std::string p = "C4",
                              std::size_t staff = 0, std::int64_t voice = 1) {
    rh::WriteRequest r;
    r.voice = rh::VoiceRef{d.flow, d.staves[staff], voice};
    r.onset = onset;
    r.length = length;
    r.kind = rh::SegmentKind::sound;
    r.notes = {note(p)};
    return r;
}
inline rh::WriteRequest rest(const Doc& d, Rational onset, Rational length, std::size_t staff = 0,
                             std::int64_t voice = 1) {
    rh::WriteRequest r;
    r.voice = rh::VoiceRef{d.flow, d.staves[staff], voice};
    r.onset = onset;
    r.length = length;
    r.kind = rh::SegmentKind::rest;
    return r;
}

} // namespace rtest
