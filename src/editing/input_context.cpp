// Note input: context lookups for the command cores (staff, instrument,
// key, clef, displayed pitch, targets), T-M02-03.
#include "input_context.h"

#include "jubelle/model/keys.h"

#include <algorithm>

namespace jubelle::editing::input::detail {

using model::NoteData;
using model::Object;
using model::Slot;
using model::SpelledPitch;
namespace rd = rhythm::detail;

core::Result<Here, CommandFailure> here(const Score& s, const InputData& in) noexcept {
    using Fail = core::Unexpected<CommandFailure>;
    try {
        Here h;
        auto bars = model::BarMap::build(s, in.flow);
        if (!bars || bars->size() == 0) return Fail(failure(core::ErrorCode::model_precondition));
        h.bars = std::move(bars).value();
        auto t = h.bars.flow_time(model::Anchor{in.bar, in.offset, 0});
        if (!t) return Fail(failure(core::ErrorCode::model_precondition));
        h.t = *t;
        const Object* st = s.find(in.staff);
        h.staff = st ? std::get_if<model::StaffData>(&st->data) : nullptr;
        if (!h.staff) return Fail(failure(core::ErrorCode::model_precondition));
        const Object* inst = s.find(st->parent);
        h.instrument = inst ? std::get_if<model::InstrumentData>(&inst->data) : nullptr;
        h.instrument_id = st->parent;
        h.timeline = rd::find_timeline(s, in.flow, in.staff);
        return h;
    } catch (...) {
        return Fail(failure(core::ErrorCode::model_precondition));
    }
}

model::Anchor anchor_at(const model::BarMap& bars, Rational t) {
    if (t >= bars.length()) {
        const std::size_t last = bars.size() - 1;
        return model::Anchor{bars.bar_at(last), Rational(), 0};
    }
    auto pos = bars.position_at(t);
    if (!pos) return model::Anchor{bars.bar_at(0), Rational(), 0};
    return *pos;
}

model::KeySignature displayed_key(const Score& s, const InputData& in, const Here& h, Rational t) {
    const model::Anchor at = anchor_at(h.bars, t);
    if (in.concert_view) {
        auto k = model::key_at(s, in.flow, in.staff, at);
        return k ? k->key : model::KeySignature{};
    }
    auto k = model::written_key_at(s, in.flow, in.staff, at, model::EnharmonicPolicy::fewer_accidentals);
    return k ? *k : model::KeySignature{};
}

model::Clef clef_at(const Score& s, const InputData& in, const Here& h, Rational t) {
    model::Clef clef = h.staff->initial_clef;
    if (!h.timeline.is_valid()) return clef;
    Rational best = Rational::integer(-1);
    for (Id c : s.children(h.timeline, Slot::timeline_clef_changes)) {
        const auto* cd = rd::data_of<model::ClefChangeData>(s, c);
        if (!cd) continue;
        if (cd->applies_to == model::ClefAppliesTo::concert_only && !in.concert_view) continue;
        if (cd->applies_to == model::ClefAppliesTo::transposed_only && in.concert_view) continue;
        auto ft = h.bars.flow_time(cd->position);
        if (!ft || *ft > t || *ft < best) continue;
        best = *ft;
        clef = cd->clef;
    }
    return clef;
}

SpelledPitch middle_line(const model::Clef& clef) {
    // Reference steps (from C0): G clef line = G4, F clef line = F3, C clef
    // line = C4; the middle line is two steps per line away.
    std::int64_t ref = 0;
    switch (clef.kind) {
    case model::ClefKind::f: ref = 7 * 3 + 3; break;
    case model::ClefKind::c: ref = 7 * 4 + 0; break;
    default: ref = 7 * 4 + 4; break; // G; percussion, tablature and none as G [confirm]
    }
    const std::int64_t step = ref + 2 * (3 - clef.line) + 7 * clef.octave;
    const std::int64_t oct = step >= 0 ? step / 7 : -((-step + 6) / 7);
    return SpelledPitch::make(static_cast<model::Letter>(step - 7 * oct), Rational(), static_cast<std::int32_t>(oct)).value();
}

core::Result<SpelledPitch> to_concert(const SpelledPitch& displayed, const InputData& in, const Here& h) noexcept {
    if (in.concert_view || !h.instrument) return displayed;
    return model::transpose(displayed, h.instrument->transposition);
}

core::Result<SpelledPitch> to_displayed(const NoteData& n, const InputData& in, const Here& h) noexcept {
    if (in.concert_view || !h.instrument) return n.pitch;
    if (n.written_override) return *n.written_override;
    auto inv = h.instrument->transposition.negated();
    if (!inv) return core::fail(inv.error().code());
    return model::transpose(n.pitch, *inv);
}

bool in_range(const SpelledPitch& concert) {
    auto s = concert.semitone();
    if (!s) return false;
    return !(*s < Rational()) && !(*s > Rational::from_integer(127).value());
}

std::vector<Id> event_notes(const Score& s, Id event) {
    const auto* e = rd::data_of<model::EventData>(s, event);
    if (!e || e->variant != model::EventVariant::chord) return {};
    return e->notes;
}

Id event_of_note(const Score& s, Id note) {
    const Object* o = s.find(note);
    return o && std::holds_alternative<NoteData>(o->data) ? o->parent : Id();
}

std::vector<Id> target_notes(const Score& s, const Selection& sel, const InputData& in, bool last_note_only) {
    std::vector<Id> out;
    if (in.active) {
        if (last_note_only && in.last_note.is_valid() && rd::data_of<NoteData>(s, in.last_note)) return {in.last_note};
        return event_notes(s, in.last_event);
    }
    if (sel.kind != SelectionKind::single && sel.kind != SelectionKind::list) return out;
    for (Id id : sel.ids) {
        if (rd::data_of<NoteData>(s, id)) {
            if (std::find(out.begin(), out.end(), id) == out.end()) out.push_back(id);
            continue;
        }
        for (Id n : event_notes(s, id))
            if (std::find(out.begin(), out.end(), n) == out.end()) out.push_back(n);
    }
    return out;
}

std::vector<Id> target_events(const Score& s, const Selection& sel, const InputData& in) {
    std::vector<Id> out;
    auto add_event = [&](Id e) {
        if (rd::data_of<model::EventData>(s, e) && std::find(out.begin(), out.end(), e) == out.end()) out.push_back(e);
    };
    if (in.active) {
        add_event(in.last_event);
        return out;
    }
    if (sel.kind != SelectionKind::single && sel.kind != SelectionKind::list) return out;
    for (Id id : sel.ids) {
        if (rd::data_of<NoteData>(s, id)) add_event(event_of_note(s, id));
        else add_event(id);
    }
    return out;
}

std::vector<Id> tie_chain(const Score& s, Id note) {
    std::vector<Id> back;
    // Backwards: the note that ties into this one (one incoming tie, INV-028).
    Id cur = note;
    for (int guard = 0; guard < 4096; ++guard) {
        Id from;
        s.for_each_referrer(cur, [&](Id referrer, std::uint32_t) {
            const auto* n = rd::data_of<NoteData>(s, referrer);
            if (n && n->tie_target == cur) from = referrer;
        });
        if (!from.is_valid() || from == note) break;
        back.push_back(from);
        cur = from;
    }
    std::vector<Id> out(back.rbegin(), back.rend());
    out.push_back(note);
    cur = note;
    for (int guard = 0; guard < 4096; ++guard) {
        const auto* n = rd::data_of<NoteData>(s, cur);
        if (!n || !n->tie_target.is_valid() || std::find(out.begin(), out.end(), n->tie_target) != out.end()) break;
        cur = n->tie_target;
        out.push_back(cur);
    }
    return out;
}

bool has_incoming_tie(const Score& s, Id note) {
    bool any = false;
    s.for_each_referrer(note, [&](Id referrer, std::uint32_t) {
        const auto* n = rd::data_of<NoteData>(s, referrer);
        if (n && n->tie_target == note) any = true;
    });
    return any;
}

bool same_sound(const NoteData& a, const NoteData& b) {
    if (a.kind != b.kind) return false;
    if (a.kind == model::PitchKind::unpitched) return a.component == b.component && a.variant == b.variant;
    auto x = a.pitch.semitone();
    auto y = b.pitch.semitone();
    return x && y && *x == *y;
}

CommandFailure located(CommandFailure f, const Score& s, const InputData& in, Rational t) {
    try {
        auto bars = model::BarMap::build(s, in.flow);
        if (!bars || bars->size() == 0) return f;
        const model::Anchor at = anchor_at(*bars, t);
        auto bb = bars->bar_and_beat(at);
        Location loc;
        if (bb) {
            loc.bar = bb->display_text ? *bb->display_text : bb->number ? std::to_string(*bb->number) : "pickup";
            loc.beat = std::to_string(bb->beat);
        }
        const Object* st = s.find(in.staff);
        const Object* inst = st ? s.find(st->parent) : nullptr;
        if (const auto* id = inst ? std::get_if<model::InstrumentData>(&inst->data) : nullptr) loc.staff = id->name_full;
        f.location = loc;
    } catch (...) {
    }
    return f;
}

std::vector<Id> all_staves(const Score& s) {
    std::vector<Id> out;
    for (Id p : s.children(Id(), Slot::score_players)) {
        const auto* pd = rd::data_of<model::PlayerData>(s, p);
        if (!pd) continue;
        for (Id i : pd->instruments) {
            const auto* id = rd::data_of<model::InstrumentData>(s, i);
            if (!id) continue;
            out.insert(out.end(), id->staves.begin(), id->staves.end());
        }
    }
    return out;
}

} // namespace jubelle::editing::input::detail
