// Voice streams (SPEC-021-R-067) and the model lookups of the rhythm
// notation engine, T-M02-02.
#include "jubelle/editing/rhythm.h"

#include "rhythm_model.h"

#include <algorithm>

namespace jubelle::editing::rhythm {

using namespace detail;
using model::EventData;
using model::EventVariant;
using model::NoteData;
using model::TremoloData;
using model::TupletData;

namespace detail {

void broken() { throw ArithmeticError{core::ErrorCode::model_precondition}; }

Id find_timeline(const Score& s, Id flow, Id staff) {
    for (Id t : s.children(flow, Slot::flow_staff_timelines)) {
        const auto* d = data_of<model::StaffTimelineData>(s, t);
        if (d && d->staff == staff) return t;
    }
    return Id();
}

Id find_cell(const Score& s, Id timeline, Id bar) {
    if (!timeline.is_valid()) return Id();
    // T-M01-14: through the reverse index of the bar (cells name their bar),
    // which is proportional to the bar's referrers rather than to the
    // timeline's length. A cell holding the bar is always among its
    // referrers (SPEC-001-R-160), so none found means the scan finds none;
    // the scan decides if more than one were found (its first one).
    Id hit;
    int hits = 0;
    s.for_each_referrer(bar, [&](Id r, std::uint32_t) {
        if (hits > 1) return;
        model::ObjectRef o = s.find(r);
        const auto* d = o ? o->get_if<model::CellData>() : nullptr;
        if (d && d->bar == bar && o->parent == timeline && o->slot == Slot::timeline_cells) {
            hit = r;
            ++hits;
        }
    });
    if (hits == 0) return Id();
    if (hits == 1) return hit;
    for (Id c : s.children(timeline, Slot::timeline_cells)) {
        const auto* d = data_of<model::CellData>(s, c);
        if (d && d->bar == bar) return c;
    }
    return Id();
}

Id find_voice(const Score& s, Id cell, std::int64_t number) {
    if (!cell.is_valid()) return Id();
    for (Id v : s.children(cell, Slot::cell_voices)) {
        const auto* d = data_of<model::VoiceData>(s, v);
        if (d && d->number == number) return v;
    }
    return Id();
}

const model::Meter* meter_for(const Score& s, const model::BarMap& bars, Id timeline, std::size_t index) {
    const model::Meter* global = bars.meter_at(index);
    std::optional<std::size_t> global_at;
    for (Id m : s.children(bars.flow(), Slot::flow_meter_changes)) {
        const auto* d = data_of<model::MeterChangeData>(s, m);
        if (!d) continue;
        auto i = bars.index_of(d->position.bar);
        if (i && *i <= index && (!global_at || *i > *global_at)) global_at = *i;
    }
    const model::Meter* local = nullptr;
    std::optional<std::size_t> local_at;
    if (timeline.is_valid()) {
        for (Id m : s.children(timeline, Slot::timeline_local_meters)) {
            const auto* d = data_of<model::LocalMeterChangeData>(s, m);
            if (!d) continue;
            auto i = bars.index_of(d->position.bar);
            if (i && *i <= index && (!local_at || *i > *local_at)) {
                local_at = *i;
                local = &d->meter;
            }
        }
    }
    if (local && (!global_at || *local_at >= *global_at)) return local;
    return global;
}

Hierarchy bar_hierarchy(const Score& s, const model::BarMap& bars, Id timeline, std::size_t index) {
    const model::Meter* meter = meter_for(s, bars, timeline, index);
    if (!meter) broken();
    const auto* bar = data_of<model::BarData>(s, bars.bar_at(index));
    if (!bar) broken();
    BarShape shape = BarShape::regular;
    if (bars.is_pickup(index)) shape = BarShape::pickup;
    else if (bar->irregular) shape = BarShape::irregular;
    auto h = Hierarchy::for_bar(*meter, bars.duration_of(index), shape);
    if (!h) throw ArithmeticError{h.error().code()};
    return std::move(h).value();
}

Rational item_length(const Score& s, Id item, Rational bar_duration) {
    model::ObjectRef o = s.find(item);
    if (!o) broken();
    if (const auto* e = o->get_if<EventData>()) {
        if (e->bar_rest) return bar_duration;
        if (e->explicit_duration) return *e->explicit_duration;
        return checked(model::plain_duration(e->value));
    }
    if (const auto* t = o->get_if<TupletData>())
        return times(checked(model::plain_duration(t->unit)), t->normal);
    if (const auto* tr = o->get_if<TremoloData>()) {
        if (tr->items.empty()) broken();
        const auto* m = data_of<EventData>(s, tr->items.front());
        if (!m) broken();
        return checked(model::plain_duration(m->value));
    }
    broken();
}

bool referred(const Score& s, Id id) {
    bool any = false;
    s.for_each_referrer(id, [&](Id, std::uint32_t) { any = true; });
    return any;
}

bool plain_rest(const Score& s, Id id) {
    const auto* e = data_of<EventData>(s, id);
    if (!e || e->variant == EventVariant::chord) return false;
    return !e->explicit_duration && e->visible && !e->cue && e->stem == model::StemChoice::automatic &&
           e->beam == model::BeamMode{} && e->feather == model::Feather::none && e->staff_shift == 0 &&
           !e->rest_position && e->tremolo == model::SingleTremolo{} && !e->colour && e->notes.empty() &&
           e->grace_groups.empty() && e->attachments.empty() && !e->generation_tag.is_valid() &&
           !referred(s, id);
}

std::vector<std::vector<Id>> chain_notes(const Score& s, const std::vector<Id>& events) {
    std::vector<std::vector<Id>> out;
    for (std::size_t i = 0; i < events.size(); ++i) {
        const auto* e = data_of<EventData>(s, events[i]);
        if (!e) broken();
        if (i == 0) {
            out.push_back(e->notes);
            continue;
        }
        std::vector<Id> row;
        for (Id prev : out.back()) {
            const auto* n = data_of<NoteData>(s, prev);
            if (!n) broken();
            row.push_back(n->tie_target);
        }
        out.push_back(std::move(row));
    }
    return out;
}

} // namespace detail

// Whether event `next` continues the tie chain ending with event `last`
// (R-067: every note tied, equal note counts).
bool detail::continues(const Score& s, Id last, Id next) {
    const auto* a = data_of<EventData>(s, last);
    const auto* b = data_of<EventData>(s, next);
    if (!a || !b || a->variant != EventVariant::chord || b->variant != EventVariant::chord) return false;
    if (a->notes.empty() || a->notes.size() != b->notes.size() || a->explicit_duration || b->explicit_duration)
        return false;
    for (Id n : a->notes) {
        const auto* nd = data_of<NoteData>(s, n);
        if (!nd || !nd->tie_target.is_valid() ||
            std::find(b->notes.begin(), b->notes.end(), nd->tie_target) == b->notes.end())
            return false;
    }
    return true;
}

namespace {

// Event fields that a rewrite would take from the first event of a chain.
EventData comparable(EventData e) {
    e.value = {};
    e.notes.clear();
    e.attachments.clear();
    e.grace_groups.clear();
    e.bar_rest = false;
    return e;
}
NoteData comparable(NoteData n) {
    n.tie_target = Id();
    n.laissez_vibrer = false;
    n.tie_from_elsewhere = false;
    n.attachments.clear();
    return n;
}

// A chain can be rewritten when its later events carry nothing of their own.
bool rewritable_chain(const Score& s, const std::vector<Id>& events) {
    const auto* first = data_of<EventData>(s, events.front());
    if (!first || first->explicit_duration || first->tremolo != model::SingleTremolo{}) return false;
    if (events.size() == 1) return true;
    const auto notes = chain_notes(s, events);
    for (std::size_t i = 1; i < events.size(); ++i) {
        const auto* e = data_of<EventData>(s, events[i]);
        if (!e || !e->attachments.empty() || !e->grace_groups.empty() || referred(s, events[i]) ||
            comparable(*e) != comparable(*first))
            return false;
        for (std::size_t j = 0; j < notes[i].size(); ++j) {
            const auto* n = data_of<NoteData>(s, notes[i][j]);
            const auto* n0 = data_of<NoteData>(s, notes[0][j]);
            if (!n || !n0 || !n->attachments.empty() || comparable(*n) != comparable(*n0)) return false;
            std::uint32_t refs = 0;
            s.for_each_referrer(notes[i][j], [&](Id, std::uint32_t c) { refs += c; });
            if (refs != 1) return false; // only the incoming tie
        }
    }
    // A grace group placed after the first event belongs at the chain's end.
    for (Id g : first->grace_groups) {
        const auto* gd = data_of<model::GraceGroupData>(s, g);
        if (gd && gd->position == model::GracePosition::after) return false;
    }
    return true;
}

} // namespace

void detail::append_items(const Score& s, const std::vector<Id>& items, Rational start, Rational dur,
                          std::vector<Segment>& segs) {
    Rational t = start;
    for (Id item : items) {
        const Rational len = item_length(s, item, dur);
        const auto* e = data_of<EventData>(s, item);
        Segment* prev = segs.empty() ? nullptr : &segs.back();
        const bool adjacent = prev && !prev->absent && add(prev->onset, prev->length) == t &&
                              !prev->events.empty();
        if (!e) {
            Segment seg;
            seg.kind = SegmentKind::atomic;
            seg.onset = t;
            seg.length = len;
            seg.events = {item};
            seg.keep = true;
            segs.push_back(std::move(seg));
        } else if (e->variant == EventVariant::chord && adjacent && prev->kind == SegmentKind::sound &&
                   continues(s, prev->events.back(), item)) {
            prev->events.push_back(item);
            prev->length = add(prev->length, len);
        } else if (e->variant != EventVariant::chord && adjacent && !prev->keep &&
                   prev->kind == (e->variant == EventVariant::rest ? SegmentKind::rest : SegmentKind::space) &&
                   plain_rest(s, item)) {
            prev->events.push_back(item);
            prev->length = add(prev->length, len);
        } else {
            Segment seg;
            seg.kind = e->variant == EventVariant::chord  ? SegmentKind::sound
                       : e->variant == EventVariant::rest ? SegmentKind::rest
                                                          : SegmentKind::space;
            seg.onset = t;
            seg.length = len;
            seg.events = {item};
            seg.keep = seg.kind == SegmentKind::sound ? false : !plain_rest(s, item);
            segs.push_back(std::move(seg));
        }
        t = add(t, len);
    }
    if (t != add(start, dur)) broken();
}

void detail::mark_fixed(const Score& s, std::vector<Segment>& segs) {
    for (Segment& seg : segs)
        if (seg.kind == SegmentKind::sound && !rewritable_chain(s, seg.events)) seg.keep = true;
}

core::Result<VoiceStream, CommandFailure> read_stream(const model::Score& s, const model::BarMap& bars,
                                                      const VoiceRef& voice, std::size_t first_bar,
                                                      std::size_t last_bar) {
    return guarded<VoiceStream>([&]() -> core::Result<VoiceStream, CommandFailure> {
        if (first_bar > last_bar || last_bar >= bars.size())
            return core::Unexpected<CommandFailure>(failure(core::ErrorCode::model_precondition));
        VoiceStream out;
        out.voice = voice;
        out.first_bar = first_bar;
        out.last_bar = last_bar;
        const Id timeline = find_timeline(s, voice.flow, voice.staff);
        auto& segs = out.segments;
        for (std::size_t i = first_bar; i <= last_bar; ++i) {
            const Rational start = bars.start_of(i), dur = bars.duration_of(i);
            const Id v = find_voice(s, find_cell(s, timeline, bars.bar_at(i)), voice.voice);
            if (!v.is_valid()) {
                Segment seg;
                seg.kind = voice.voice == 1 ? SegmentKind::rest : SegmentKind::space;
                seg.onset = start;
                seg.length = dur;
                seg.keep = seg.absent = true;
                segs.push_back(std::move(seg));
                continue;
            }
            append_items(s, {s.children(v, Slot::voice_items).begin(), s.children(v, Slot::voice_items).end()}, start, dur, segs);
        }
        mark_fixed(s, segs);
        return out;
    });
}

core::Result<std::vector<SoundingItem>> sounding_form(const model::Score& s, const VoiceRef& voice,
                                                      std::size_t first_bar, std::size_t last_bar) noexcept {
    try {
        auto index = model::ContentIndex::build(s);
        if (!index) return core::fail(index.error());
        std::vector<const model::EventPlace*> places;
        for (const auto& p : index->places())
            if (p.flow == voice.flow && p.staff == voice.staff && p.voice_number == voice.voice &&
                p.grace_slot == 0 && !p.principal.is_valid() && p.bar_index >= first_bar && p.bar_index <= last_bar)
                places.push_back(&p);
        // A bar without a cell holds a voice-1 bar rest (SPEC-001-R-045).
        std::vector<std::pair<Rational, Rational>> implicit;
        if (voice.voice == 1) {
            auto bars = model::BarMap::build(s, voice.flow);
            if (!bars) return core::fail(bars.error());
            for (std::size_t i = first_bar; i <= last_bar && i < bars->size(); ++i) {
                const bool any = std::any_of(places.begin(), places.end(), [&](const auto* p) { return p->bar_index == i; });
                if (!any) implicit.push_back({bars->start_of(i), bars->duration_of(i)});
            }
        }
        struct Raw {
            Rational onset, length;
            const model::EventPlace* place;
        };
        std::vector<Raw> raw;
        for (const auto* p : places) raw.push_back(Raw{p->flow_start, p->duration, p});
        for (const auto& [at, len] : implicit) raw.push_back(Raw{at, len, nullptr});
        std::stable_sort(raw.begin(), raw.end(), [](const Raw& a, const Raw& b) { return a.onset < b.onset; });
        std::vector<SoundingItem> out;
        Id last_chord;
        for (const Raw& r : raw) {
            if (!r.place) {
                if (!out.empty() && out.back().kind == SegmentKind::rest && add(out.back().onset, out.back().length) == r.onset)
                    out.back().length = add(out.back().length, r.length);
                else
                    out.push_back(SoundingItem{r.onset, r.length, SegmentKind::rest, {}});
                last_chord = Id();
                continue;
            }
            const auto* p = r.place;
            const auto* e = data_of<EventData>(s, p->event);
            if (!e) return core::fail(core::ErrorCode::model_precondition);
            SoundingItem item;
            item.onset = p->flow_start;
            item.length = p->duration;
            item.kind = e->variant == EventVariant::chord  ? SegmentKind::sound
                        : e->variant == EventVariant::rest ? SegmentKind::rest
                                                           : SegmentKind::space;
            for (Id n : e->notes) {
                const auto* nd = data_of<NoteData>(s, n);
                if (!nd) return core::fail(core::ErrorCode::model_precondition);
                const std::int64_t key = (static_cast<std::int64_t>(nd->pitch.letter()) * 100 + nd->pitch.octave()) * 1000 +
                                         nd->pitch.alteration().num() * 100 / nd->pitch.alteration().den();
                item.pitches.push_back({static_cast<std::int64_t>(nd->kind), key + static_cast<std::int64_t>(nd->component.value())});
            }
            std::sort(item.pitches.begin(), item.pitches.end());
            const bool joins = !out.empty() && add(out.back().onset, out.back().length) == item.onset &&
                               ((item.kind != SegmentKind::sound && out.back().kind == item.kind) ||
                                (item.kind == SegmentKind::sound && last_chord.is_valid() &&
                                 out.back().kind == SegmentKind::sound && continues(s, last_chord, p->event)));
            if (joins) {
                out.back().length = add(out.back().length, item.length);
            } else {
                out.push_back(std::move(item));
            }
            last_chord = e->variant == EventVariant::chord ? p->event : Id();
        }
        return out;
    } catch (const ArithmeticError& e) {
        return core::fail(e.code);
    } catch (const std::bad_alloc&) {
        return core::fail(core::ErrorCode::memory_nomem);
    }
}

std::set<Id> rests_in_span(const model::Score& s, const VoiceRef& voice, Rational onset, Rational length) {
    std::set<Id> out;
    try {
        auto index = model::ContentIndex::build(s);
        if (!index) return out;
        const Rational end = add(onset, length);
        for (const auto& p : index->places()) {
            if (p.flow != voice.flow || p.staff != voice.staff || p.voice_number != voice.voice || p.grace_slot != 0)
                continue;
            const auto* e = data_of<EventData>(s, p.event);
            if (!e || e->variant == EventVariant::chord) continue;
            if (p.flow_start >= onset && add(p.flow_start, p.duration) <= end) out.insert(p.event);
        }
    } catch (...) {
        out.clear();
    }
    return out;
}

} // namespace jubelle::editing::rhythm
