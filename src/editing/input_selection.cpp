// Note input: the selection operations note input needs (SPEC-021 section
// 6: R-017, R-022 in part, R-024, R-025), T-M02-03.
#include "input_context.h"

#include <algorithm>

namespace jubelle::editing::input {

using namespace detail;
using model::EventData;
using model::EventVariant;
using model::NoteData;
using model::Object;
namespace rd = rhythm::detail;

Selection select_single(Id id) {
    Selection s;
    if (!id.is_valid()) return s;
    s.kind = SelectionKind::single;
    s.ids = {id};
    return s;
}

Selection add_to_list(const Selection& selection, Id id) {
    Selection s;
    s.kind = SelectionKind::list;
    if (selection.kind == SelectionKind::single || selection.kind == SelectionKind::list) s.ids = selection.ids;
    s.ids.erase(std::remove(s.ids.begin(), s.ids.end(), id), s.ids.end());
    s.ids.push_back(id); // the anchor element is the last one added (R-017)
    return s;
}

Selection remove_from_list(const Selection& selection, Id id) {
    if (selection.kind != SelectionKind::single && selection.kind != SelectionKind::list) return selection;
    Selection s = selection;
    s.ids.erase(std::remove(s.ids.begin(), s.ids.end(), id), s.ids.end());
    if (s.ids.empty()) return Selection{};
    s.kind = s.ids.size() == 1 && selection.kind == SelectionKind::single ? SelectionKind::single : SelectionKind::list;
    return s;
}

Selection toggle_in_list(const Selection& selection, Id id) {
    const bool in = (selection.kind == SelectionKind::single || selection.kind == SelectionKind::list) &&
                    std::find(selection.ids.begin(), selection.ids.end(), id) != selection.ids.end();
    return in ? remove_from_list(selection, id) : add_to_list(selection, id);
}

Selection remap(const Selection& selection, const model::Score& score, const std::map<Id, Id>& replaced) {
    switch (selection.kind) {
    case SelectionKind::none: return selection;
    case SelectionKind::single:
    case SelectionKind::list: {
        Selection s = selection;
        s.ids.clear();
        for (Id id : selection.ids) {
            Id use = id;
            if (!score.find(use)) {
                auto it = replaced.find(id);
                use = it != replaced.end() && score.find(it->second) ? it->second : Id();
            }
            if (use.is_valid() && std::find(s.ids.begin(), s.ids.end(), use) == s.ids.end()) s.ids.push_back(use);
        }
        if (s.ids.empty()) return Selection{};
        return s;
    }
    case SelectionKind::range: {
        if (!score.find(selection.flow)) return Selection{};
        auto bars = model::BarMap::build(score, selection.flow);
        if (!bars) return Selection{};
        Selection s = selection;
        s.staves.clear();
        for (Id st : selection.staves)
            if (score.find(st)) s.staves.push_back(st);
        if (s.staves.empty()) return Selection{};
        const auto a = bars->index_of(selection.start.bar);
        const auto b = bars->index_of(selection.end.bar);
        // [confirm] R-024 "clipped to surviving bars": without the old bar
        // map, a range that lost one end collapses to the surviving bar.
        if (!a && !b) return Selection{};
        if (!a) s.start = RangeEnd{selection.end.bar, Rational()};
        if (!b) s.end = RangeEnd{selection.start.bar, bars->duration_of(*a)};
        const std::size_t ia = *bars->index_of(s.start.bar), ib = *bars->index_of(s.end.bar);
        if (s.start.offset > bars->duration_of(ia)) s.start.offset = bars->duration_of(ia);
        if (s.end.offset > bars->duration_of(ib)) s.end.offset = bars->duration_of(ib);
        return s;
    }
    }
    return Selection{};
}

namespace {

std::string value_name(model::NoteValue v) {
    static const char* names[] = {"maxima", "long", "breve", "whole", "half", "quarter", "eighth",
                                  "16th", "32nd", "64th", "128th", "256th", "512th", "1024th"};
    std::string out;
    if (v.dots == 1) out = "dotted ";
    else if (v.dots == 2) out = "double-dotted ";
    else if (v.dots > 2) out = std::to_string(v.dots) + "-dotted ";
    return out + names[static_cast<int>(v.base)];
}

std::string pitch_name(const model::SpelledPitch& p) {
    std::string out(1, "CDEFGAB"[static_cast<int>(p.letter())]);
    const Rational a = p.alteration();
    if (a == Rational::integer(1)) out += "\u266F";
    else if (a == Rational::integer(-1)) out += "\u266D";
    else if (a == Rational::integer(2)) out += "\U0001D12A";
    else if (a == Rational::integer(-2)) out += "\U0001D12B";
    else if (!a.is_zero()) out += a.sign() > 0 ? " (raised)" : " (lowered)";
    return out + std::to_string(p.octave());
}

std::string plural(std::size_t n, const char* one, const char* many) {
    return std::to_string(n) + " " + (n == 1 ? one : many);
}

} // namespace

std::string describe_selection(const Selection& selection, const model::Score& score, bool concert_view) {
    if (selection.kind == SelectionKind::none) return "Nothing selected";
    auto index = model::ContentIndex::build(score);
    if (!index) return "Selection";
    std::vector<Id> events, notes;
    if (selection.kind == SelectionKind::range) {
        auto bars = model::BarMap::build(score, selection.flow);
        if (!bars) return "Selection";
        auto a = bars->flow_time(model::Anchor{selection.start.bar, selection.start.offset, 0});
        auto b = bars->flow_time(model::Anchor{selection.end.bar, selection.end.offset, 0});
        if (!a || !b) return "Selection";
        for (const auto& pl : index->places())
            if (pl.flow == selection.flow && pl.grace_slot == 0 && pl.flow_start >= *a && pl.flow_start < *b &&
                std::find(selection.staves.begin(), selection.staves.end(), pl.staff) != selection.staves.end())
                events.push_back(pl.event);
    } else {
        for (Id id : selection.ids) {
            if (rd::data_of<NoteData>(score, id)) notes.push_back(id);
            else if (rd::data_of<EventData>(score, id)) events.push_back(id);
        }
    }
    // A single note: its displayed pitch, duration, voice, bar and beat.
    if (selection.kind == SelectionKind::single && (notes.size() == 1 || events.size() == 1)) {
        const Id event = notes.empty() ? events.front() : event_of_note(score, notes.front());
        const model::EventPlace* pl = index->find(event);
        const auto* ed = rd::data_of<EventData>(score, event);
        if (pl && ed) {
            InputData at;
            at.flow = pl->flow;
            at.staff = pl->staff;
            at.bar = pl->bar;
            at.offset = pl->offset;
            at.concert_view = concert_view;
            auto h = here(score, at);
            std::string out = h && h->instrument ? h->instrument->name_full : std::string("Staff");
            Id note = notes.empty() ? (ed->notes.empty() ? Id() : ed->notes.front()) : notes.front();
            const auto* nd = rd::data_of<NoteData>(score, note);
            if (ed->variant == EventVariant::chord && nd && h) {
                if (nd->kind == model::PitchKind::pitched) {
                    auto d = to_displayed(*nd, at, *h);
                    const bool transposed = !concert_view && h->instrument &&
                                            h->instrument->transposition != model::SpelledInterval{};
                    if (d && transposed) out += " \u00B7 written " + pitch_name(*d) + " (sounds " + pitch_name(nd->pitch) + ")";
                    else if (d) out += " \u00B7 " + pitch_name(*d);
                } else if (const auto* cd = rd::data_of<model::DrumComponentData>(score, nd->component)) {
                    out += " \u00B7 " + cd->name;
                }
                out += " \u00B7 " + (ed->bar_rest ? std::string("whole bar") : value_name(ed->value));
            } else {
                out += " \u00B7 " + (ed->bar_rest ? std::string("bar rest")
                                                  : value_name(ed->value) + (ed->variant == EventVariant::rest ? " rest" : " space"));
            }
            out += " \u00B7 voice " + std::to_string(pl->voice_number);
            auto bars = model::BarMap::build(score, pl->flow);
            if (bars) {
                auto bb = bars->bar_and_beat(model::Anchor{pl->bar, pl->offset, 0});
                if (bb) {
                    out += " \u00B7 bar " + (bb->display_text ? *bb->display_text : bb->number ? std::to_string(*bb->number) : std::string("pickup"));
                    out += ", beat " + std::to_string(bb->beat);
                }
            }
            return out;
        }
    }
    std::size_t n_notes = notes.size(), n_rests = 0, n_other = 0;
    for (Id e : events) {
        const auto* ed = rd::data_of<EventData>(score, e);
        if (!ed) continue;
        if (ed->variant == EventVariant::chord) n_notes += ed->notes.size();
        else if (ed->variant == EventVariant::rest) ++n_rests;
    }
    if (selection.kind != SelectionKind::range)
        n_other = selection.ids.size() - notes.size() - events.size();
    std::string out;
    auto part = [&](std::size_t n, const char* one, const char* many) {
        if (!n) return;
        if (!out.empty()) out += ", ";
        out += plural(n, one, many);
    };
    part(n_notes, "note", "notes");
    part(n_rests, "rest", "rests");
    part(n_other, "other item", "other items");
    return out.empty() ? "Nothing selected" : out;
}

} // namespace jubelle::editing::input
