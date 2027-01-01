// Note input: the command cores (SPEC-021 section 7), T-M02-03.
//
// Command IDs and parameters ([confirm] the names are this task's):
//   input.start       flow, staff, bar (UI: first visible bar), voice, mode,
//                     lastDuration (value text), concertView (on/off)
//   input.stop
//   input.mode        mode = overwrite | insert | repitch
//   input.duration    value = B | 1 | 2 | 4 | 8 | 16 | 32 | 64 | 128, dots = 0..4
//   input.dots        dots = 0..4 (the current duration's dots)
//   input.voice       voice = 1..8
//   input.next / input.previous / input.nextBar / input.previousBar /
//   input.nextStaff / input.previousStaff
//   input.chordMode   on | off
//   input.pendingTie  (toggle)
//   input.grace       position = before | after | off, kind, value
//   input.space       (a rest if spaceEntersRest, else the next event)
//   note.enterPitch   letter = A..G, chord = on | off, octave = up | down
//   note.enterRest
//   note.enterMidiPitch  note = 0..127, chord = on | off (on-screen keyboard)
//   note.enterComponent  letter (percussion entry letter), chord = on | off
//   midi.noteOn / midi.noteOff  note = 0..127
//   note.accidental   alteration = -2 | -1 | 0 | 1 | 2 | -1/2 | 1/2 ...
//   note.semitone / note.diatonic / note.octave   direction = up | down
//   note.addInterval  number = 1..9 (unison..ninth), direction = above | below,
//                     quality = perfect | major | minor | augmented | diminished
//   note.tie / note.laissezVibrer / note.tieIntoEnding
//   tuplet.create     actual, normal
//   grace.add         position, kind, value, pitches (displayed, "C5,E5")
//   rest.turnInto / rest.resetPosition / rest.move (steps = +-n)
//   percussion.cycle
#include "input_context.h"
#include "edit_internal.h"

#include "jubelle/model/keys.h"

#include <algorithm>
#include <charconv>

namespace jubelle::editing::input {

using namespace detail;
using model::EventData;
using model::EventVariant;
using model::NoteData;
using model::Object;
using model::Slot;
using model::SpelledPitch;
using model::Subtree;
using rhythm::SegmentKind;
namespace rd = rhythm::detail;
using Fail = core::Unexpected<CommandFailure>;
using Out = core::Result<Proposal, CommandFailure>;

namespace {

constexpr const char* rest_entry_parameter = "input.restEntry";

std::string param(const CommandContext& c, const std::string& key, const std::string& fallback = {}) {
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

CommandFailure precondition(Reason r = Reason::none) { return failure(core::ErrorCode::model_precondition, r); }

Proposal unchanged(const CommandContext& c, const InputData& in) {
    Proposal p;
    p.selection_after = c.selection;
    p.input_after = to_state(in);
    return p;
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

std::optional<model::Letter> letter_of(const std::string& v) {
    if (v.size() != 1) return std::nullopt;
    const auto at = std::string("CDEFGAB").find(static_cast<char>(std::toupper(static_cast<unsigned char>(v[0]))));
    if (at == std::string::npos) return std::nullopt;
    return static_cast<model::Letter>(at);
}

std::optional<Rational> alteration_of(const std::string& v) {
    if (v.empty()) return std::nullopt;
    const auto slash = v.find('/');
    std::int64_t n = 0, d = 1;
    auto num = v.substr(0, slash);
    if (!num.empty() && num[0] == '+') num = num.substr(1);
    auto r = std::from_chars(num.data(), num.data() + num.size(), n);
    if (r.ec != std::errc() || r.ptr != num.data() + num.size()) return std::nullopt;
    if (slash != std::string::npos) {
        const auto den = v.substr(slash + 1);
        auto r2 = std::from_chars(den.data(), den.data() + den.size(), d);
        if (r2.ec != std::errc() || r2.ptr != den.data() + den.size()) return std::nullopt;
    }
    auto a = Rational::make(n, d);
    if (!a || *a > Rational::integer(3) || *a < Rational::integer(-3)) return std::nullopt;
    return *a;
}

// "C#5", "Bb3", "F4" (displayed).
std::optional<SpelledPitch> pitch_text(const std::string& text) {
    if (text.size() < 2) return std::nullopt;
    auto l = letter_of(text.substr(0, 1));
    if (!l) return std::nullopt;
    std::size_t at = 1;
    std::int64_t alt = 0;
    while (at < text.size() && (text[at] == '#' || text[at] == 'b')) alt += text[at++] == '#' ? 1 : -1;
    std::int64_t oct = 0;
    const auto rest = text.substr(at);
    const char* b = rest.data();
    auto r = std::from_chars(b, b + rest.size(), oct);
    if (rest.empty() || r.ec != std::errc() || r.ptr != b + rest.size() || oct < -1 || oct > 10) return std::nullopt;
    auto p = SpelledPitch::make(*l, Rational::from_integer(alt).value(), static_cast<std::int32_t>(oct));
    if (!p) return std::nullopt;
    return *p;
}

bool percussion(const Here& h) { return h.staff->type.kind == model::StaffKind::percussion; }

void set_caret(InputData& in, const model::BarMap& bars, Rational t) {
    const model::Anchor a = t >= bars.length() ? model::Anchor{bars.bar_at(bars.size() - 1), bars.duration_of(bars.size() - 1), 0}
                                               : bars.position_at(t).value();
    in.bar = a.bar;
    in.offset = a.offset;
}

// The tuplet context at the caret: the tuplets of the event starting there.
void refresh_context(InputData& in, const Score& s) {
    in.tuplets.clear();
    auto h = here(s, in);
    if (!h || !h->timeline.is_valid()) return;
    try {
        if (auto ev = event_at(s, h->bars, h->timeline, in.voice, h->t)) in.tuplets = ev->tuplets;
    } catch (...) {
    }
}

void clear_pending(InputData& in) {
    in.pending_accidental.reset();
    in.pending_tie = false;
    in.pending_rest = false;
    in.pending_dots.reset();
    in.chord = false;
}

template <class F>
Out guarded_out(F&& body) {
    return rd::guarded<Proposal>(std::forward<F>(body));
}

void push_set(Score& cur, std::vector<Primitive>& out, Id id, model::Property property, model::PropertyValue value) {
    auto set = model::make_set(cur, id, property, std::move(value));
    if (!set) throw rd::ArithmeticError{set.error().code()};
    if (set->old_value == set->new_value) return;
    rd::push(cur, std::move(set).value(), out);
}

// Ties every note of `from` that has no tie to the note of `to` with the
// same sound (R-045, R-046). Returns how many ties were set.
std::size_t tie_events(Score& cur, std::vector<Primitive>& out, Id from, Id to) {
    std::size_t count = 0;
    const auto targets = event_notes(cur, to);
    std::vector<Id> used;
    for (Id fn : event_notes(cur, from)) {
        const auto* a = rd::data_of<NoteData>(cur, fn);
        if (!a || a->tie_target.is_valid()) continue;
        for (Id tn : targets) {
            const auto* b = rd::data_of<NoteData>(cur, tn);
            if (!b || std::find(used.begin(), used.end(), tn) != used.end() || has_incoming_tie(cur, tn)) continue;
            if (!same_sound(*a, *b)) continue;
            used.push_back(tn);
            if (a->laissez_vibrer) push_set(cur, out, fn, model::Property::note_laissez_vibrer, false);
            push_set(cur, out, fn, model::Property::note_tie_target, tn);
            ++count;
            break;
        }
    }
    return count;
}

// The event of a voice that ends exactly at t.
std::optional<Ev> event_ending(const Score& s, const model::BarMap& bars, Id timeline, std::int64_t voice, Rational t) {
    if (t.sign() <= 0 || !timeline.is_valid()) return std::nullopt;
    const auto items = voice_items(s, bars, timeline, bar_index(bars, t, true), voice);
    for (const Ev& e : items.events)
        if (e.id.is_valid() && add(e.start, e.length) == t) return e;
    return std::nullopt;
}

// --- Entry (R-029, R-032, R-051, R-061, R-063) -----------------------------------------

struct Entry {
    std::optional<std::vector<NoteData>> notes; // none: a rest
    std::vector<SpelledPitch> displayed;        // for the octave reference
    std::int64_t voice = 0;                     // 0: the caret's voice
    bool tie_from_previous = false;
};

// The span an entry at the caret writes: (onset, length, inside a tuplet).
struct Span {
    Rational t;
    Rational length;
    std::optional<TupletSpan> tuplet;
    bool shortened = false;
    bool append = false; // bars to append at the end first
};

Span entry_span(const Score& s, const InputData& in, const Preferences& prefs, const Here& h, std::int64_t voice) {
    model::NoteValue v = in.duration;
    if (in.pending_dots) v.dots = *in.pending_dots;
    const Rational d = rd::checked(model::plain_duration(v));
    Span sp;
    sp.t = h.t;
    sp.length = d;
    if (h.timeline.is_valid()) {
        if (auto ev = event_at(s, h.bars, h.timeline, voice, h.t); ev && !ev->tuplets.empty()) {
            sp.tuplet = tuplet_span(s, h.bars, h.timeline, voice, ev->tuplets.back());
            if (sp.tuplet) {
                const Rational content_t = div(sub(h.t, sp.tuplet->start), sp.tuplet->scale);
                const Rational content = div(sp.tuplet->length, sp.tuplet->scale);
                if (add(content_t, d) > content) {
                    sp.length = sub(content, content_t);
                    sp.shortened = true;
                }
                return sp;
            }
        }
    }
    const Rational end = h.bars.length();
    if (add(h.t, d) > end) {
        if (prefs.append_bars_at_end == AppendBars::always) {
            sp.append = true;
        } else {
            // [confirm] R-029 item 5: "ask" is the interface's; the engine
            // shortens as for "never" until it asks.
            sp.length = sub(end, h.t);
            sp.shortened = true;
        }
    }
    return sp;
}

Out enter(const CommandContext& c, InputData in, const Preferences& prefs, Entry entry) {
    return guarded_out([&]() -> Out {
        const Score& s = c.snapshot;
        if (!in.active) return Fail(precondition());
        const std::int64_t voice = entry.voice ? entry.voice : in.voice;
        if (voice < 1 || voice > 8) return Fail(precondition(Reason::voice_limit));
        auto hr = here(s, in);
        if (!hr) return Fail(hr.error());
        const Here& h = *hr;
        if (h.t >= h.bars.length() && prefs.append_bars_at_end != AppendBars::always)
            return Fail(located(precondition(Reason::no_target), s, in, h.t));
        const rhythm::Options opts = rhythm::Options::from_preferences(c.preferences);
        model::NoteValue v = in.duration;
        if (in.pending_dots) v.dots = *in.pending_dots;
        auto typed_value = core::NotatedValue::make(v.base, static_cast<int>(v.dots));
        if (!typed_value) return Fail(precondition(Reason::not_notatable));
        const bool rest = !entry.notes;
        const SegmentKind kind = rest ? SegmentKind::rest : SegmentKind::sound;
        const std::vector<NoteData> notes = entry.notes ? *entry.notes : std::vector<NoteData>{};
        Span sp = entry_span(s, in, prefs, h, voice);
        Proposal p;
        std::vector<Primitive> prims;
        Score cur = s;
        if (sp.tuplet) {
            const Rational content_t = div(sub(h.t, sp.tuplet->start), sp.tuplet->scale);
            auto planned = plan_tuplet_write(s, sp.tuplet->id, content_t, sp.length, kind, notes,
                                             sp.shortened ? std::nullopt : std::optional<core::NotatedValue>(*typed_value), opts);
            if (!planned) return Fail(located(planned.error(), s, in, h.t));
            prims = std::move(planned).value();
            if (sp.shortened) p.messages.push_back(StepName{"input-shortened-to-fit-tuplet", {}});
            sp.length = mul(sp.length, sp.tuplet->scale);
        } else {
            if (sp.append) {
                const std::size_t last = h.bars.size() - 1;
                const Rational dur = h.bars.duration_of(last);
                const Rational q = div(sub(add(h.t, sp.length), h.bars.length()), dur);
                std::int64_t count = q.num() / q.den();
                if (count * q.den() != q.num()) ++count;
                auto plan = model::plan_insert_bars(cur, in.flow, h.bars.size(), static_cast<std::size_t>(count), dur);
                if (!plan) return Fail(failure(plan.error().code()));
                for (Primitive& pr : *plan) rd::push(cur, std::move(pr), prims);
                p.messages.push_back(StepName{"input-bars-appended", {NameParam{"count", count, false}}});
            }
            if (sp.shortened) p.messages.push_back(StepName{"input-shortened-to-fit-last-bar", {}});
            rhythm::WriteRequest req;
            req.voice = rhythm::VoiceRef{in.flow, in.staff, voice};
            req.onset = h.t;
            req.length = sp.length;
            req.kind = kind;
            req.notes = notes;
            if (!sp.shortened) req.typed = *typed_value;
            core::Result<std::vector<Primitive>, CommandFailure> planned = Fail(precondition());
            if (in.mode == Mode::step_insert) {
                std::vector<std::int64_t> others;
                if (prefs.insert_scope != InsertScope::voice) {
                    // [confirm] R-032 "selected staves" is treated as the
                    // caret's staff (all its voices).
                    for (std::int64_t n = 1; n <= 8; ++n)
                        if (n != voice) others.push_back(n);
                }
                planned = plan_insert(cur, req, opts, others);
            } else {
                planned = rhythm::plan_write(cur, req, opts);
            }
            if (!planned) return Fail(located(planned.error(), s, in, h.t));
            for (Primitive& pr : *planned) rd::push(cur, std::move(pr), prims);
        }
        cur = applied(s, prims);
        auto bars2 = model::BarMap::build(cur, in.flow);
        if (!bars2) return Fail(failure(bars2.error().code()));
        const Id timeline = rd::find_timeline(cur, in.flow, in.staff);
        const auto written = event_at(cur, *bars2, timeline, voice, h.t);
        if (!written || !written->id.is_valid()) rd::broken();
        // R-045 (input mode, extend) and R-046 (pending tie).
        if (!rest && (in.pending_tie || entry.tie_from_previous)) {
            if (auto prev = event_ending(cur, *bars2, timeline, voice, h.t)) tie_events(cur, prims, prev->id, written->id);
        }
        p.primitives = std::move(prims);
        // The input state afterwards.
        in.voice = voice;
        if (!(rest && prefs.rest_entry_keeps_caret)) set_caret(in, *bars2, add(h.t, sp.length));
        in.last_event = written->id;
        const auto ns = event_notes(cur, written->id);
        in.last_note = ns.empty() ? Id() : ns.back();
        if (!entry.displayed.empty()) in.octave_reference = entry.displayed.back();
        clear_pending(in);
        refresh_context(in, cur);
        p.input_after = to_state(in);
        p.selection_after = select_single(written->id);
        p.name = StepName{rest ? "enter-rest" : "enter-note", {}};
        return p;
    });
}

// --- Pitch from a letter (R-033, R-035) -------------------------------------------

// The displayed pitch for a typed letter at the caret.
core::Result<SpelledPitch, CommandFailure> letter_pitch(const Score& s, const InputData& in, const Preferences& prefs,
                                                        const Here& h, model::Letter letter,
                                                        std::optional<SpelledPitch> reference) {
    const model::KeySignature key = displayed_key(s, in, h, h.t);
    Rational alt = key_alteration(key, letter);
    const SpelledPitch ref = reference ? *reference : middle_line(clef_at(s, in, h, h.t));
    const std::int32_t oct = octave_for(letter, ref);
    if (prefs.letter_uses_bar_accidentals && h.timeline.is_valid() && h.t < h.bars.length()) {
        // The latest note on the same letter and octave earlier in the bar.
        const std::size_t bi = bar_index(h.bars, h.t);
        Rational best = Rational::integer(-1);
        for (std::int64_t vn = 1; vn <= 8; ++vn) {
            const auto items = voice_items(s, h.bars, h.timeline, bi, vn);
            for (const Ev& e : items.events) {
                if (!e.id.is_valid() || e.start >= h.t || e.start < best) continue;
                for (Id n : event_notes(s, e.id)) {
                    const auto* nd = rd::data_of<NoteData>(s, n);
                    if (!nd || nd->kind != model::PitchKind::pitched) continue;
                    auto disp = to_displayed(*nd, in, h);
                    if (disp && disp->letter() == letter && disp->octave() == oct) {
                        best = e.start;
                        alt = disp->alteration();
                    }
                }
            }
        }
    }
    if (in.pending_accidental) alt = *in.pending_accidental;
    auto p = SpelledPitch::make(letter, alt, oct);
    if (!p) return core::Unexpected<CommandFailure>(precondition(Reason::range_limit));
    return *p;
}

core::Result<NoteData, CommandFailure> pitched_note(const InputData& in, const Here& h, const SpelledPitch& displayed) {
    auto concert = to_concert(displayed, in, h);
    if (!concert || !in_range(*concert)) return core::Unexpected<CommandFailure>(precondition(Reason::range_limit));
    NoteData n;
    n.kind = model::PitchKind::pitched;
    n.pitch = *concert;
    return n;
}

// R-040, R-041, R-063: adds a note to an existing chord event without
// advancing the caret.
Out add_to_chord(const CommandContext& c, InputData in, const Preferences& prefs, Id event, NoteData note,
                 std::optional<SpelledPitch> displayed) {
    return guarded_out([&]() -> Out {
        const Score& s = c.snapshot;
        const auto* e = rd::data_of<EventData>(s, event);
        if (!e || e->variant != EventVariant::chord) return Fail(precondition(Reason::no_target));
        for (Id n : e->notes) {
            const auto* nd = rd::data_of<NoteData>(s, n);
            if (!nd || nd->kind != note.kind) continue;
            const bool same = note.kind == model::PitchKind::pitched ? nd->pitch == note.pitch
                                                                     : nd->component == note.component && nd->variant == note.variant;
            if (same) {
                // R-041: already in the chord; nothing changes.
                Proposal p = unchanged(c, in);
                p.messages.push_back(StepName{"input-already-in-chord", {}});
                return p;
            }
        }
        Id root;
        const Id voice = voice_of(s, event, &root);
        if (!voice.is_valid()) rd::broken();
        const Id fresh = Id::from_value(s.allocator().next_value());
        std::vector<Primitive> prims;
        Score cur = s;
        rd::push(cur, model::AllocateIdsPrimitive{1}, prims);
        auto sub_e = model::subtree_of(cur, event);
        if (!sub_e) rd::broken();
        Subtree ev = std::move(sub_e).value();
        std::get<EventData>(ev.front().data).notes.push_back(fresh);
        note.tie_target = Id();
        note.attachments.clear();
        // The note goes after the event's last descendant note subtree.
        std::size_t at = 1;
        for (std::size_t i = 1; i < ev.size(); ++i)
            if (ev[i].parent == event && ev[i].slot == Slot::event_notes) {
                at = i + 1;
                while (at < ev.size() && ev[at].parent != event) ++at;
            }
        ev.insert(ev.begin() + static_cast<std::ptrdiff_t>(at), Object{fresh, event, Slot::event_notes, note});
        Subtree whole = replace_inner(cur, root, event, std::move(ev));
        auto plan = replace_root(cur, voice, root, std::move(whole));
        if (!plan) return Fail(failure(plan.error().code()));
        for (Primitive& pr : *plan) rd::push(cur, std::move(pr), prims);
        Proposal p;
        p.primitives = std::move(prims);
        in.last_event = event;
        in.last_note = fresh;
        if (displayed) in.octave_reference = *displayed;
        clear_pending(in);
        if (prefs.auto_advance_after_chord_add && in.active) {
            // The caret moves past the chord if it is not already.
            auto h = here(cur, in);
            auto index = model::ContentIndex::build(cur);
            const model::EventPlace* pl = index ? index->find(event) : nullptr;
            if (h && pl) {
                const Rational end = add(pl->flow_start, pl->duration);
                if (h->t < end) set_caret(in, h->bars, end);
            }
        }
        refresh_context(in, cur);
        p.input_after = to_state(in);
        p.selection_after = in.active ? select_single(event) : c.selection;
        p.name = StepName{"add-pitch", {}};
        return p;
    });
}

// --- Repitch (R-062, R-066) -----------------------------------------------------------

// The first event of the next sounding tie chain at or after t, and the
// chain's events.
std::optional<std::vector<Ev>> next_sounding(const Score& s, const model::BarMap& bars, Id timeline, std::int64_t voice,
                                             Rational t) {
    if (!timeline.is_valid() || t >= bars.length()) return std::nullopt;
    std::vector<Ev> all;
    for (std::size_t b = bar_index(bars, t); b < bars.size(); ++b) {
        auto items = voice_items(s, bars, timeline, b, voice);
        for (Ev& e : items.events) all.push_back(std::move(e));
    }
    for (std::size_t i = 0; i < all.size(); ++i) {
        const Ev& e = all[i];
        if (!e.id.is_valid() || e.tremolo || e.start < t) continue;
        const auto* ed = rd::data_of<EventData>(s, e.id);
        if (!ed || ed->variant != EventVariant::chord) continue;
        if (i > 0 && all[i - 1].id.is_valid() && rd::continues(s, all[i - 1].id, e.id)) continue; // a continuation
        std::vector<Ev> chain{e};
        for (std::size_t j = i + 1; j < all.size() && all[j].id.is_valid() && rd::continues(s, chain.back().id, all[j].id); ++j)
            chain.push_back(all[j]);
        return chain;
    }
    return std::nullopt;
}

Out repitch(const CommandContext& c, InputData in, std::optional<std::vector<NoteData>> notes,
            std::vector<SpelledPitch> displayed) {
    return guarded_out([&]() -> Out {
        const Score& s = c.snapshot;
        auto hr = here(s, in);
        if (!hr) return Fail(hr.error());
        const Here& h = *hr;
        auto chain = next_sounding(s, h.bars, h.timeline, in.voice, h.t);
        if (!chain) {
            // R-066: repitch stays active; further pitches are refused.
            return Fail(located(precondition(Reason::no_target), s, in, h.t));
        }
        std::vector<Id> events;
        for (const Ev& e : *chain) events.push_back(e.id);
        const auto columns = rd::chain_notes(s, events); // columns[i][j]
        Score cur = s;
        std::vector<Primitive> prims;
        if (!notes) {
            // A rest: each event of the chain becomes a rest of its value.
            for (Id ev : events) {
                Id root;
                const Id voice = voice_of(cur, ev, &root);
                auto sub_e = model::subtree_of(cur, ev);
                if (!sub_e) rd::broken();
                Subtree tree{sub_e->front()};
                auto& ed = std::get<EventData>(tree.front().data);
                ed.variant = EventVariant::rest;
                ed.notes.clear();
                ed.grace_groups.clear();
                ed.attachments.clear();
                Subtree whole = replace_inner(cur, root, ev, std::move(tree));
                auto plan = replace_root(cur, voice, root, std::move(whole));
                if (!plan) return Fail(failure(plan.error().code()));
                for (Primitive& pr : *plan) rd::push(cur, std::move(pr), prims);
            }
        } else {
            const std::size_t old_count = columns.front().size();
            std::vector<NoteData> fresh = *notes;
            auto semis = [](const SpelledPitch& p) { return p.semitone().value(); };
            std::vector<std::size_t> order(fresh.size());
            for (std::size_t i = 0; i < order.size(); ++i) order[i] = i;
            std::stable_sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) { return semis(fresh[a].pitch) < semis(fresh[b].pitch); });
            // Old notes from lowest up.
            std::vector<std::size_t> old_order(old_count);
            for (std::size_t j = 0; j < old_count; ++j) old_order[j] = j;
            auto old_pitch = [&](std::size_t j) { return rd::data_of<NoteData>(s, columns.front()[j])->pitch; };
            std::stable_sort(old_order.begin(), old_order.end(), [&](std::size_t a, std::size_t b) { return semis(old_pitch(a)) < semis(old_pitch(b)); });
            if (old_count == fresh.size()) {
                for (std::size_t k = 0; k < old_count; ++k)
                    for (const auto& col : columns) {
                        const Id n = col[old_order[k]];
                        push_set(cur, prims, n, model::Property::note_pitch, fresh[order[k]].pitch);
                        push_set(cur, prims, n, model::Property::note_accidental, model::AccidentalDisplay::automatic);
                    }
            } else {
                // R-066: pairing of kept IDs by nearest pitch.
                // pairs: (old column, new index)
                std::vector<std::pair<std::size_t, std::size_t>> pairs;
                auto dist = [&](const SpelledPitch& a, const SpelledPitch& b) {
                    const Rational d = rd::sub(semis(a), semis(b));
                    return d.sign() < 0 ? rd::sub(Rational(), d) : d;
                };
                if (old_count == 1) {
                    std::size_t best = order.front();
                    for (std::size_t i : order)
                        if (dist(fresh[i].pitch, old_pitch(0)) < dist(fresh[best].pitch, old_pitch(0))) best = i;
                    pairs.push_back({0, best});
                } else if (fresh.size() == 1) {
                    std::size_t best = old_order.front();
                    for (std::size_t j : old_order)
                        if (dist(old_pitch(j), fresh[0].pitch) < dist(old_pitch(best), fresh[0].pitch)) best = j;
                    pairs.push_back({best, 0});
                } else {
                    // [confirm] R-066 names one-to-many and many-to-one only;
                    // otherwise notes are paired from the lowest up.
                    for (std::size_t k = 0; k < std::min(old_count, fresh.size()); ++k) pairs.push_back({old_order[k], order[k]});
                }
                const std::size_t n_events = events.size();
                std::uint64_t need = 0;
                for (std::size_t i = 0; i < fresh.size(); ++i)
                    if (std::none_of(pairs.begin(), pairs.end(), [&](auto& pr) { return pr.second == i; })) need += n_events;
                const std::uint64_t first_id = cur.allocator().next_value();
                if (need) rd::push(cur, model::AllocateIdsPrimitive{need}, prims);
                // new_ids[e][i]: the note of event e for new note i.
                std::vector<std::vector<Id>> new_ids(n_events, std::vector<Id>(fresh.size()));
                std::uint64_t next = first_id;
                for (std::size_t i = 0; i < fresh.size(); ++i) {
                    auto it = std::find_if(pairs.begin(), pairs.end(), [&](auto& pr) { return pr.second == i; });
                    for (std::size_t e = 0; e < n_events; ++e)
                        new_ids[e][i] = it != pairs.end() ? columns[e][it->first] : Id::from_value(next++);
                }
                for (std::size_t e = 0; e < n_events; ++e) {
                    Id root;
                    const Id voice = voice_of(cur, events[e], &root);
                    auto sub_e = model::subtree_of(cur, events[e]);
                    if (!sub_e) rd::broken();
                    Subtree old = std::move(sub_e).value();
                    Subtree tree{old.front()};
                    auto& ed = std::get<EventData>(tree.front().data);
                    ed.notes.clear();
                    // Event-level children other than notes are kept.
                    std::vector<Subtree> keep_children;
                    for (std::size_t i = 0; i < fresh.size(); ++i) {
                        const Id nid = new_ids[e][i];
                        ed.notes.push_back(nid);
                        NoteData nd;
                        Subtree note_tree;
                        if (model::ObjectRef o = cur.find(nid)) {
                            auto st = model::subtree_of(cur, nid);
                            if (!st) rd::broken();
                            note_tree = std::move(st).value();
                            nd = std::get<NoteData>(note_tree.front().data);
                        }
                        nd.kind = fresh[i].kind;
                        nd.pitch = fresh[i].pitch;
                        nd.component = fresh[i].component;
                        nd.variant = fresh[i].variant;
                        nd.written_override.reset();
                        nd.accidental = model::AccidentalDisplay::automatic;
                        nd.tie_target = e + 1 < n_events ? new_ids[e + 1][i] : nd.tie_target;
                        if (note_tree.empty()) note_tree.push_back(Object{nid, events[e], Slot::event_notes, nd});
                        else note_tree.front().data = nd;
                        keep_children.push_back(std::move(note_tree));
                    }
                    for (std::size_t i = 1; i < old.size(); ++i) {
                        if (old[i].parent != events[e] || old[i].slot == Slot::event_notes) continue;
                        auto st = model::subtree_of(cur, old[i].id);
                        if (!st) rd::broken();
                        keep_children.push_back(std::move(st).value());
                    }
                    for (auto& ch : keep_children) tree.insert(tree.end(), ch.begin(), ch.end());
                    Subtree whole = replace_inner(cur, root, events[e], std::move(tree));
                    auto plan = replace_root(cur, voice, root, std::move(whole));
                    if (!plan) return Fail(failure(plan.error().code()));
                    for (Primitive& pr : *plan) rd::push(cur, std::move(pr), prims);
                }
            }
        }
        Proposal p;
        p.primitives = std::move(prims);
        const Ev& last = chain->back();
        const Rational end = add(last.start, last.length);
        auto next = next_sounding(cur, h.bars, h.timeline, in.voice, end);
        set_caret(in, h.bars, next ? next->front().start : end);
        in.last_event = events.front();
        const auto ns = event_notes(cur, events.front());
        in.last_note = ns.empty() ? Id() : ns.back();
        if (!displayed.empty()) in.octave_reference = displayed.back();
        clear_pending(in);
        refresh_context(in, cur);
        p.input_after = to_state(in);
        p.selection_after = select_single(events.front());
        p.name = StepName{"repitch", {}};
        return p;
    });
}

// --- Grace notes (R-054) --------------------------------------------------------------

Out add_grace(const CommandContext& c, InputData in, Id principal, const GraceMode& g, std::vector<NoteData> notes,
              std::optional<SpelledPitch> displayed) {
    return guarded_out([&]() -> Out {
        const Score& s = c.snapshot;
        const auto* e = rd::data_of<EventData>(s, principal);
        // [confirm] R-054/R-055: rests take no grace notes.
        if (!e || e->variant != EventVariant::chord || notes.empty()) return Fail(precondition(Reason::no_target));
        Id group;
        for (Id gg : e->grace_groups) {
            const auto* gd = rd::data_of<model::GraceGroupData>(s, gg);
            if (gd && gd->position == g.position) group = gg;
        }
        const std::uint64_t need = 1 + notes.size() + (group.is_valid() ? 0 : 1);
        std::uint64_t next = s.allocator().next_value();
        std::vector<Primitive> prims;
        Score cur = s;
        rd::push(cur, model::AllocateIdsPrimitive{need}, prims);
        auto sub_e = model::subtree_of(cur, principal);
        if (!sub_e) rd::broken();
        Subtree ev = std::move(sub_e).value();
        const Id grace_event = Id::from_value(next++);
        EventData ge;
        ge.variant = EventVariant::chord;
        ge.value = g.value;
        Subtree grace_tree{Object{grace_event, Id(), Slot::grace_events, ge}};
        for (NoteData& n : notes) {
            const Id nid = Id::from_value(next++);
            n.tie_target = Id();
            n.attachments.clear();
            std::get<EventData>(grace_tree.front().data).notes.push_back(nid);
            grace_tree.push_back(Object{nid, grace_event, Slot::event_notes, n});
        }
        if (group.is_valid()) {
            auto it = std::find_if(ev.begin(), ev.end(), [&](const Object& o) { return o.id == group; });
            auto& gd = it->get<model::GraceGroupData>();
            gd.events.push_back(grace_event);
            // After the group's last descendant.
            std::size_t at = static_cast<std::size_t>(it - ev.begin()) + 1;
            auto gsub = model::subtree_of(cur, group);
            at = static_cast<std::size_t>(it - ev.begin()) + gsub->size();
            grace_tree.front().parent = group;
            ev.insert(ev.begin() + static_cast<std::ptrdiff_t>(at), grace_tree.begin(), grace_tree.end());
        } else {
            group = Id::from_value(next++);
            model::GraceGroupData gd;
            gd.position = g.position;
            gd.kind = g.kind;
            gd.events = {grace_event};
            auto& ed = std::get<EventData>(ev.front().data);
            ed.grace_groups.push_back(group);
            grace_tree.front().parent = group;
            // T-M01-14: in the event's pre-order (notes, grace groups,
            // attachments), so before the event's first attachment; appended
            // after the attachments, undo of this step failed.
            auto at = std::find_if(ev.begin(), ev.end(), [&](const Object& o) {
                return o.parent == principal && o.slot == Slot::event_attachments;
            });
            grace_tree.insert(grace_tree.begin(), Object{group, principal, Slot::event_grace_groups, gd});
            ev.insert(at, grace_tree.begin(), grace_tree.end());
        }
        Id root;
        const Id voice = voice_of(cur, principal, &root);
        Subtree whole = replace_inner(cur, root, principal, std::move(ev));
        auto plan = replace_root(cur, voice, root, std::move(whole));
        if (!plan) return Fail(failure(plan.error().code()));
        for (Primitive& pr : *plan) rd::push(cur, std::move(pr), prims);
        Proposal p;
        p.primitives = std::move(prims);
        if (displayed) in.octave_reference = *displayed;
        clear_pending(in);
        p.input_after = to_state(in);
        p.selection_after = c.selection;
        p.name = StepName{"add-grace-note", {}};
        return p;
    });
}

// The principal event for grace entry at the caret: the event starting
// there, else (end of a bar with no following event) the event ending
// there, with the after side (R-054).
std::optional<std::pair<Id, model::GracePosition>> grace_principal(const Score& s, const InputData& in, const Here& h,
                                                                  model::GracePosition wanted) {
    if (!h.timeline.is_valid()) return std::nullopt;
    if (auto ev = event_at(s, h.bars, h.timeline, in.voice, h.t); ev && ev->id.is_valid() && !ev->tremolo)
        return std::make_pair(ev->id, wanted);
    if (auto ev = event_ending(s, h.bars, h.timeline, in.voice, h.t); ev && !ev->tremolo)
        return std::make_pair(ev->id, model::GracePosition::after);
    return std::nullopt;
}

// --- A pitch (or chord) entered by any device ---------------------------------------

Out enter_pitches(const CommandContext& c, InputData in, const Preferences& prefs, std::vector<SpelledPitch> displayed,
                  bool chord) {
    return guarded_out([&]() -> Out {
        const Score& s = c.snapshot;
        auto hr = here(s, in);
        if (!hr) return Fail(hr.error());
        const Here& h = *hr;
        if (percussion(h)) return Fail(precondition(Reason::staff_kind));
        std::vector<NoteData> notes;
        for (const SpelledPitch& d : displayed) {
            auto n = pitched_note(in, h, d);
            if (!n) return Fail(located(n.error(), s, in, h.t));
            if (std::none_of(notes.begin(), notes.end(), [&](const NoteData& x) { return x.pitch == n->pitch; }))
                notes.push_back(*n);
        }
        if (notes.empty()) return Fail(precondition());
        if (in.grace) {
            auto pr = grace_principal(s, in, h, in.grace->position);
            if (!pr) return Fail(located(precondition(Reason::no_target), s, in, h.t));
            GraceMode g = *in.grace;
            g.position = pr->second;
            return add_grace(c, in, pr->first, g, notes, displayed.back());
        }
        if (chord || in.chord) {
            if (!rd::data_of<EventData>(s, in.last_event)) return Fail(located(precondition(Reason::no_target), s, in, h.t));
            if (notes.size() != 1) {
                // A held MIDI chord added to a chord: one note at a time.
                InputData cur_in = in;
                Proposal total;
                Score cur = s;
                for (std::size_t i = 0; i < notes.size(); ++i) {
                    CommandContext cc{cur, c.selection, to_state(cur_in), c.parameters, c.preferences};
                    auto r = add_to_chord(cc, cur_in, prefs, cur_in.last_event, notes[i], displayed[i]);
                    if (!r) return Fail(r.error());
                    cur = applied(cur, r->primitives);
                    total.primitives.insert(total.primitives.end(), r->primitives.begin(), r->primitives.end());
                    cur_in = from_state(r->input_after);
                    total.selection_after = r->selection_after;
                    total.input_after = r->input_after;
                }
                total.name = StepName{"add-pitch", {}};
                return total;
            }
            return add_to_chord(c, in, prefs, in.last_event, notes.front(), displayed.back());
        }
        if (in.mode == Mode::repitch) return repitch(c, in, notes, displayed);
        Entry entry;
        entry.notes = notes;
        entry.displayed = displayed;
        return enter(c, in, prefs, entry);
    });
}

// --- Pitch changes of existing notes (R-034 to R-038, R-064, R-232) -------------------

// Sets new pitches on notes and their tie chains.
template <class F>
Out change_pitches(const CommandContext& c, InputData in, bool last_note_only, F&& new_displayed) {
    return guarded_out([&]() -> Out {
        const Score& s = c.snapshot;
        const auto notes = target_notes(s, c.selection, in, last_note_only);
        if (notes.empty()) return Fail(precondition(Reason::no_target));
        std::vector<Primitive> prims;
        Score cur = s;
        std::set<Id> done;
        std::optional<SpelledPitch> last_displayed;
        for (Id n : notes) {
            if (done.count(n)) continue;
            const auto* nd = rd::data_of<NoteData>(cur, n);
            if (!nd || nd->kind != model::PitchKind::pitched) continue;
            // The note's own context: its flow and staff (it may lie outside
            // the caret's staff when acting on a selection).
            auto place = model::ContentIndex::build(cur);
            if (!place) return Fail(failure(place.error().code()));
            const model::EventPlace* ep = place->find(event_of_note(cur, n));
            if (!ep) continue;
            InputData at = in;
            at.flow = ep->flow;
            at.staff = ep->staff;
            at.bar = ep->bar;
            at.offset = ep->offset;
            auto hr = here(cur, at);
            if (!hr) return Fail(hr.error());
            auto disp = to_displayed(*nd, at, *hr);
            if (!disp) return Fail(failure(disp.error().code()));
            auto changed = new_displayed(*disp, cur, at, *hr);
            if (!changed) return Fail(changed.error());
            auto concert = to_concert(*changed, at, *hr);
            if (!concert || !in_range(*concert)) return Fail(located(precondition(Reason::range_limit), cur, at, hr->t));
            last_displayed = *changed;
            // R-038: the whole tie chain is re-pitched.
            for (Id m : tie_chain(cur, n)) {
                done.insert(m);
                const auto* found = rd::data_of<NoteData>(cur, m);
                if (!found) continue;
                const NoteData copy = *found; // cur changes below
                const NoteData* md = &copy;
                // INV-018: another note of the chord with this spelled pitch.
                for (Id other : event_notes(cur, event_of_note(cur, m))) {
                    const auto* od = rd::data_of<NoteData>(cur, other);
                    if (other != m && od && od->kind == model::PitchKind::pitched && od->pitch == *concert)
                        return Fail(located(precondition(Reason::no_target), cur, at, hr->t));
                }
                const bool spelling_changed = md->pitch != *concert;
                push_set(cur, prims, m, model::Property::note_pitch, *concert);
                if (md->written_override) push_set(cur, prims, m, model::Property::note_written_override, std::optional<SpelledPitch>());
                // R-232: the accidental display override goes back to auto.
                if (spelling_changed) {
                    push_set(cur, prims, m, model::Property::note_accidental, model::AccidentalDisplay::automatic);
                    const auto* md2 = rd::data_of<NoteData>(cur, m);
                    if (md2 && md2->accidental_glyph && md->pitch.alteration() != concert->alteration())
                        push_set(cur, prims, m, model::Property::note_accidental_glyph, std::optional<std::string>());
                }
            }
        }
        Proposal p;
        p.primitives = std::move(prims);
        if (last_displayed) in.octave_reference = *last_displayed;
        p.input_after = to_state(in);
        p.selection_after = c.selection;
        p.name = StepName{"change-pitch", {}};
        return p;
    });
}

using PitchResult = core::Result<SpelledPitch, CommandFailure>;

// R-064: the next component up or down the staff, or the next one at the
// same position (cycle).
Out percussion_move(const CommandContext& c, InputData in, int direction, bool cycle) {
    return guarded_out([&]() -> Out {
        const Score& s = c.snapshot;
        const auto notes = target_notes(s, c.selection, in, true);
        std::vector<Primitive> prims;
        Score cur = s;
        for (Id n : notes) {
            const auto* nd = rd::data_of<NoteData>(cur, n);
            if (!nd || nd->kind != model::PitchKind::unpitched) continue;
            model::ObjectRef comp = cur.find(nd->component);
            model::ObjectRef kit = comp ? cur.find(comp->parent) : nullptr;
            const auto* kd = kit ? kit->get_if<model::DrumKitData>() : nullptr;
            const auto* cd = comp ? comp->get_if<model::DrumComponentData>() : nullptr;
            if (!kd || !cd) continue;
            Id to_comp, to_var;
            if (cycle) {
                // (component, variant) entries at this staff position, kit order.
                std::vector<std::pair<Id, Id>> entries;
                for (Id k : kd->components) {
                    const auto* kc = rd::data_of<model::DrumComponentData>(cur, k);
                    if (!kc || kc->staff_position != cd->staff_position) continue;
                    entries.push_back({k, Id()});
                    for (Id v : kc->variants) entries.push_back({k, v});
                }
                auto it = std::find(entries.begin(), entries.end(), std::make_pair(nd->component, nd->variant));
                if (entries.size() < 2 || it == entries.end()) continue;
                ++it;
                if (it == entries.end()) it = entries.begin();
                to_comp = it->first;
                to_var = it->second;
            } else {
                std::optional<std::int64_t> best;
                for (Id k : kd->components) {
                    const auto* kc = rd::data_of<model::DrumComponentData>(cur, k);
                    if (!kc) continue;
                    const bool beyond = direction > 0 ? kc->staff_position > cd->staff_position : kc->staff_position < cd->staff_position;
                    if (!beyond) continue;
                    const bool closer = !best || (direction > 0 ? kc->staff_position < *best : kc->staff_position > *best);
                    if (closer) {
                        best = kc->staff_position;
                        to_comp = k;
                    }
                }
                if (!to_comp.is_valid()) continue;
            }
            for (Id other : event_notes(cur, event_of_note(cur, n))) {
                const auto* od = rd::data_of<NoteData>(cur, other);
                if (other != n && od && od->kind == model::PitchKind::unpitched && od->component == to_comp && od->variant == to_var)
                    return Fail(precondition(Reason::no_target));
            }
            push_set(cur, prims, n, model::Property::note_component, to_comp);
            push_set(cur, prims, n, model::Property::note_variant, to_var);
        }
        Proposal p;
        p.primitives = std::move(prims);
        p.input_after = to_state(in);
        p.selection_after = c.selection;
        p.name = StepName{"change-pitch", {}};
        return p;
    });
}

// --- Ties (R-045, R-047) ----------------------------------------------------------------

std::optional<Id> tie_target_of(const Score& s, Id note) {
    const auto* nd = rd::data_of<NoteData>(s, note);
    if (!nd) return std::nullopt;
    auto index = model::ContentIndex::build(s);
    if (!index) return std::nullopt;
    const model::EventPlace* from = index->find(event_of_note(s, note));
    if (!from || from->grace_slot != 0) return std::nullopt;
    const Rational end = add(from->flow_start, from->duration);
    std::optional<Id> other;
    for (const auto& pl : index->places()) {
        if (pl.flow != from->flow || pl.staff != from->staff || pl.grace_slot != 0 || pl.flow_start != end) continue;
        for (Id tn : event_notes(s, pl.event)) {
            const auto* td = rd::data_of<NoteData>(s, tn);
            if (!td || !same_sound(*nd, *td) || has_incoming_tie(s, tn)) continue;
            if (pl.voice_number == from->voice_number) return tn;
            if (!other) other = tn;
        }
    }
    return other;
}

Out tie(const CommandContext& c, InputData in, const Preferences& prefs) {
    return guarded_out([&]() -> Out {
        const Score& s = c.snapshot;
        const auto notes = target_notes(s, c.selection, in, false);
        std::vector<Primitive> prims;
        Score cur = s;
        bool any = false;
        for (Id n : notes) {
            const auto* nd = rd::data_of<NoteData>(cur, n);
            if (!nd || nd->tie_target.is_valid()) continue;
            if (auto target = tie_target_of(cur, n)) {
                if (nd->laissez_vibrer) push_set(cur, prims, n, model::Property::note_laissez_vibrer, false);
                push_set(cur, prims, n, model::Property::note_tie_target, *target);
                any = true;
            }
        }
        if (!any && in.active && prefs.tie_extends_in_input && !notes.empty()) {
            // R-045: "tie" extends the note: a new event with the same
            // pitches at the caret, tied from the last one.
            Entry entry;
            std::vector<NoteData> copy;
            for (Id n : notes) {
                const auto* nd = rd::data_of<NoteData>(s, n);
                if (!nd) continue;
                NoteData x;
                x.kind = nd->kind;
                x.pitch = nd->pitch;
                x.component = nd->component;
                x.variant = nd->variant;
                copy.push_back(x);
            }
            entry.notes = copy;
            entry.tie_from_previous = true;
            if (in.octave_reference) entry.displayed = {*in.octave_reference};
            InputData in2 = in;
            in2.pending_accidental.reset();
            auto r = enter(c, in2, prefs, entry);
            if (r) r->name = StepName{"tie", {}};
            return r;
        }
        if (!any) return Fail(precondition(Reason::no_target));
        Proposal p;
        p.primitives = std::move(prims);
        p.input_after = to_state(in);
        p.selection_after = c.selection;
        p.name = StepName{"tie", {}};
        return p;
    });
}

// R-048: "Tie into ending". [confirm] SPEC-001 Q-15: the later endings'
// notes carry the incoming flag; the source keeps its tie into the first.
Out tie_into_ending(const CommandContext& c, InputData in) {
    return guarded_out([&]() -> Out {
        const Score& s = c.snapshot;
        const auto notes = target_notes(s, c.selection, in, false);
        if (notes.empty()) return Fail(precondition(Reason::no_target));
        auto index = model::ContentIndex::build(s);
        if (!index) return Fail(failure(index.error().code()));
        std::vector<Primitive> prims;
        Score cur = s;
        bool any = false;
        for (Id n : notes) {
            const auto* nd = rd::data_of<NoteData>(cur, n);
            const model::EventPlace* pl = index->find(event_of_note(s, n));
            if (!nd || !pl || pl->grace_slot != 0) continue;
            auto bars = model::BarMap::build(s, pl->flow);
            if (!bars) continue;
            // The voltas of the flow: (start, end, first ending number).
            struct V { Rational start, end; bool first; };
            std::vector<V> voltas;
            for (Id sp : s.children(pl->flow, Slot::flow_spanners)) {
                const auto* sd = rd::data_of<model::SpannerData>(s, sp);
                const auto* vd = sd ? std::get_if<model::Volta>(&sd->content) : nullptr;
                if (!vd) continue;
                auto a = bars->flow_time(sd->ends.start.position);
                auto b = bars->flow_time(sd->ends.end.position);
                if (!a || !b) continue;
                voltas.push_back(V{*a, *b, std::find(vd->endings.begin(), vd->endings.end(), 1) != vd->endings.end()});
            }
            auto at = std::find_if(voltas.begin(), voltas.end(), [&](const V& v) { return v.start == pl->flow_start; });
            if (at == voltas.end() || at->first) continue;
            // Back through adjacent voltas to the group's first.
            Rational first = at->start;
            for (bool moved = true; moved;) {
                moved = false;
                for (const V& v : voltas)
                    if (v.end == first && v.start < first) {
                        first = v.start;
                        moved = true;
                    }
            }
            if (first == at->start) continue;
            // A note of the same pitch ending where the first ending starts.
            bool found = false;
            for (const auto& q : index->places()) {
                if (q.flow != pl->flow || q.staff != pl->staff || q.grace_slot != 0 || add(q.flow_start, q.duration) != first) continue;
                for (Id m : event_notes(s, q.event)) {
                    const auto* md = rd::data_of<NoteData>(s, m);
                    if (md && same_sound(*md, *nd)) found = true;
                }
            }
            if (!found) continue;
            push_set(cur, prims, n, model::Property::note_tie_from_elsewhere, true);
            any = true;
        }
        if (!any) return Fail(precondition(Reason::no_target));
        Proposal p;
        p.primitives = std::move(prims);
        p.input_after = to_state(in);
        p.selection_after = c.selection;
        p.name = StepName{"tie-into-ending", {}};
        return p;
    });
}

// --- Tuplets (R-050) ---------------------------------------------------------------------

Out create_tuplet(const CommandContext& c, InputData in, std::int64_t actual, std::int64_t normal) {
    return guarded_out([&]() -> Out {
        const Score& s = c.snapshot;
        if (actual < 1 || normal < 1 || actual > 64 || normal > 64) return Fail(precondition());
        // The event: the one at the caret (input mode, with the current
        // duration written first as a rest) or the selected one.
        std::vector<Primitive> prims;
        Score cur = s;
        Id event;
        model::NoteValue value;
        Rational at_t;
        if (in.active) {
            auto hr = here(s, in);
            if (!hr) return Fail(hr.error());
            InputData in2 = in;
            in2.pending_accidental.reset();
            Entry e; // a rest of the current duration at the caret
            auto r = enter(c, in2, Preferences::from_preferences(c.preferences), e);
            if (!r) return Fail(r.error());
            if (!r->messages.empty()) return Fail(located(precondition(Reason::not_notatable), s, in, hr->t)); // shortened
            prims = r->primitives;
            cur = applied(s, prims);
            event = from_state(r->input_after).last_event;
            at_t = hr->t;
        } else {
            const auto events = target_events(s, c.selection, in);
            if (events.size() != 1) return Fail(precondition(Reason::no_target));
            event = events.front();
        }
        const auto* ed = rd::data_of<EventData>(cur, event);
        if (!ed || ed->bar_rest || ed->explicit_duration || ed->variant == EventVariant::space) return Fail(precondition(Reason::no_target));
        value = ed->value;
        // R-050 item 2: unit = D / n, a notated value with at most one dot.
        const Rational d = rd::checked(model::plain_duration(value));
        const Rational unit_len = div(d, rat(normal));
        auto unit = rhythm::single_value(unit_len, 1);
        if (!unit) return Fail(located(precondition(Reason::not_notatable), s, in, at_t));
        Id root;
        const Id voice = voice_of(cur, event, &root);
        if (!voice.is_valid()) rd::broken();
        // [confirm] SPEC-001-R-042's nesting limit: four levels here (R-221
        // tests "tuplets nested 4 deep").
        {
            int depth = 0;
            for (Id x = cur.find(event)->parent; x.is_valid() && rd::data_of<model::TupletData>(cur, x); x = cur.find(x)->parent) ++depth;
            if (depth >= 4) return Fail(precondition(Reason::not_notatable));
        }
        model::TupletData td;
        td.actual = actual;
        td.normal = normal;
        td.unit = model::NoteValue{unit->base(), unit->dots()};
        auto h = rhythm::Hierarchy::for_tuplet(actual, normal, td.unit);
        if (!h) return Fail(precondition(Reason::not_notatable));
        rd::IdSource ids{cur.allocator().next_value(), 0};
        const Id tuplet = ids.take();
        // Content: the event at the unit value, then rests for the rest.
        auto sub_e = model::subtree_of(cur, event);
        if (!sub_e) rd::broken();
        Subtree first = std::move(sub_e).value();
        std::get<EventData>(first.front().data).value = td.unit;
        first.front().parent = tuplet;
        first.front().slot = Slot::tuplet_items;
        std::vector<Subtree> content{first};
        const Rational unit_plain = unit->plain_duration();
        const Rational rest_len = times(unit_plain, actual - 1);
        if (rest_len.sign() > 0) {
            auto values = rhythm::write_values(SegmentKind::rest, unit_plain, rest_len, *h, rhythm::Options::from_preferences(c.preferences));
            if (!values) return Fail(values.error());
            for (const auto& w : *values) {
                EventData r;
                r.variant = EventVariant::rest;
                r.value = model::NoteValue{w.value.base(), w.value.dots()};
                content.push_back(Subtree{Object{ids.take(), tuplet, Slot::tuplet_items, r}});
            }
        }
        for (const Subtree& sub : content) td.items.push_back(sub.front().id);
        Subtree tree{Object{tuplet, Id(), Slot::tuplet_items, td}};
        for (const Subtree& sub : content) tree.insert(tree.end(), sub.begin(), sub.end());
        Subtree whole = replace_inner(cur, root, event, std::move(tree));
        std::vector<Primitive> more;
        rd::push(cur, model::AllocateIdsPrimitive{ids.used}, more);
        auto plan = replace_root(cur, voice, root, std::move(whole));
        if (!plan) return Fail(failure(plan.error().code()));
        for (Primitive& pr : *plan) rd::push(cur, std::move(pr), more);
        prims.insert(prims.end(), more.begin(), more.end());
        Proposal p;
        p.primitives = std::move(prims);
        if (in.active) {
            // R-050 item 4: the caret at the first member, the duration the unit.
            in.duration = td.unit;
            in.last_event = event;
            auto bars = model::BarMap::build(cur, in.flow);
            if (bars) set_caret(in, *bars, at_t);
            refresh_context(in, cur);
        }
        p.input_after = to_state(in);
        p.selection_after = select_single(event);
        p.name = StepName{"create-tuplet", {NameParam{"actual", actual, false}, NameParam{"normal", normal, false}}};
        return p;
    });
}

// --- Rests (R-065, R-055) -----------------------------------------------------------------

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
    // [confirm] R-065 names articulations, ornaments and lyrics as kinds a
    // rest cannot carry; jazz articulations and arpeggios are added.
    const auto k = model::kind_of(content);
    return k != model::AttachmentKind::jazz_articulation && k != model::AttachmentKind::ornament &&
           k != model::AttachmentKind::lyric && k != model::AttachmentKind::arpeggio;
}

Out turn_into_rest(const CommandContext& c, InputData in) {
    return guarded_out([&]() -> Out {
        const Score& s = c.snapshot;
        const auto events = target_events(s, c.selection, in);
        std::vector<Primitive> prims;
        Score cur = s;
        Proposal p;
        for (Id ev : events) {
            const auto* ed = rd::data_of<EventData>(cur, ev);
            if (!ed || ed->variant != EventVariant::chord) continue;
            // Attachments a rest cannot carry are deleted (R-065).
            for (Id a : ed->attachments) {
                const auto* ad = rd::data_of<model::AttachmentData>(cur, a);
                if (ad && !rest_may_carry(ad->content)) {
                    auto del = model::make_delete(cur, a);
                    if (!del) return Fail(failure(del.error().code()));
                    rd::push(cur, std::move(del).value(), prims);
                }
            }
            // R-055: a grace group before moves to the next chord of the
            // voice; otherwise it is deleted and reported.
            ed = rd::data_of<EventData>(cur, ev);
            const std::vector<Id> groups = ed->grace_groups;
            for (Id g : groups) {
                const auto* gd = rd::data_of<model::GraceGroupData>(cur, g);
                if (!gd) continue;
                bool moved = false;
                if (gd->position == model::GracePosition::before) {
                    auto index = model::ContentIndex::build(cur);
                    const model::EventPlace* pl = index ? index->find(ev) : nullptr;
                    if (pl) {
                        const Rational end = add(pl->flow_start, pl->duration);
                        for (const auto& q : index->places()) {
                            if (q.flow != pl->flow || q.staff != pl->staff || q.voice_number != pl->voice_number ||
                                q.grace_slot != 0 || q.flow_start < end)
                                continue;
                            const auto* qd = rd::data_of<EventData>(cur, q.event);
                            if (!qd) continue;
                            if (qd->variant == EventVariant::chord) {
                                const bool has_before = std::any_of(qd->grace_groups.begin(), qd->grace_groups.end(), [&](Id x) {
                                    const auto* xd = rd::data_of<model::GraceGroupData>(cur, x);
                                    return xd && xd->position == model::GracePosition::before;
                                });
                                if (!has_before) {
                                    auto mv = model::make_move(cur, g, q.event, Slot::event_grace_groups, qd->grace_groups.size());
                                    if (!mv) return Fail(failure(mv.error().code()));
                                    rd::push(cur, std::move(mv).value(), prims);
                                    moved = true;
                                }
                            }
                            break;
                        }
                    }
                }
                if (!moved) {
                    auto del = model::make_delete(cur, g);
                    if (!del) return Fail(failure(del.error().code()));
                    rd::push(cur, std::move(del).value(), prims);
                    p.messages.push_back(StepName{"grace-notes-deleted", {}});
                }
            }
            Id root;
            const Id voice = voice_of(cur, ev, &root);
            auto sub_e = model::subtree_of(cur, ev);
            if (!sub_e) rd::broken();
            Subtree tree;
            for (const Object& o : *sub_e) {
                // Keep the event and its attachment subtrees; drop notes.
                if (o.id == ev) {
                    tree.push_back(o);
                    continue;
                }
                bool under_attachment = false;
                for (Id x = o.id; x.is_valid() && x != ev;) {
                    model::ObjectRef xo = cur.find(x);
                    if (!xo) break;
                    if (xo->parent == ev && xo->slot == Slot::event_attachments) under_attachment = true;
                    x = xo->parent;
                }
                if (under_attachment) tree.push_back(o);
            }
            auto& red = std::get<EventData>(tree.front().data);
            red.variant = EventVariant::rest;
            red.notes.clear();
            red.grace_groups.clear();
            red.tremolo = model::SingleTremolo{};
            Subtree whole = replace_inner(cur, root, ev, std::move(tree));
            auto plan = replace_root(cur, voice, root, std::move(whole));
            if (!plan) return Fail(failure(plan.error().code()));
            for (Primitive& pr : *plan) rd::push(cur, std::move(pr), prims);
        }
        if (prims.empty() && events.empty()) return Fail(precondition(Reason::no_target));
        p.primitives = std::move(prims);
        p.input_after = to_state(in);
        p.selection_after = c.selection;
        p.name = StepName{"turn-into-rest", {}};
        return p;
    });
}

Out rest_position(const CommandContext& c, InputData in, std::optional<std::int64_t> steps) {
    return guarded_out([&]() -> Out {
        const Score& s = c.snapshot;
        const auto events = target_events(s, c.selection, in);
        std::vector<Primitive> prims;
        Score cur = s;
        for (Id ev : events) {
            const auto* ed = rd::data_of<EventData>(cur, ev);
            if (!ed || ed->variant != EventVariant::rest) continue;
            std::optional<std::int64_t> v;
            if (steps) v = ed->rest_position.value_or(0) + *steps;
            push_set(cur, prims, ev, model::Property::event_rest_position, v);
        }
        Proposal p;
        p.primitives = std::move(prims);
        p.input_after = to_state(in);
        p.selection_after = c.selection;
        p.name = StepName{steps ? "move-rest" : "reset-rest-position", {}};
        return p;
    });
}

// --- Caret (R-027, R-028, R-043) -------------------------------------------------------

Out start(const CommandContext& c) {
    return guarded_out([&]() -> Out {
        const Score& s = c.snapshot;
        InputData in = from_state(c.input);
        in.active = true;
        in.tuplets.clear();
        in.grace.reset();
        clear_pending(in);
        in.midi_held.clear();
        in.midi_chord.clear();
        in.voice_chosen = false;
        in.last_note = Id();
        in.last_event = Id();
        in.octave_reference.reset();
        const std::string cv = param(c, "concertView");
        if (!cv.empty()) in.concert_view = cv == "on";
        const std::string mode = param(c, "mode");
        in.mode = mode == "insert" ? Mode::step_insert : mode == "repitch" ? Mode::repitch : Mode::step_overwrite;
        in.voice = 1;
        bool placed = false;
        const Selection& sel = c.selection;
        if ((sel.kind == SelectionKind::single || sel.kind == SelectionKind::list) && !sel.ids.empty()) {
            // The selected event's onset (a list: its first event).
            auto index = model::ContentIndex::build(s);
            if (index) {
                const model::EventPlace* best = nullptr;
                for (Id id : sel.ids) {
                    Id ev = rd::data_of<NoteData>(s, id) ? event_of_note(s, id) : id;
                    const model::EventPlace* pl = index->find(ev);
                    if (pl && pl->grace_slot == 0 && (!best || pl->flow_start < best->flow_start)) best = pl;
                }
                if (best) {
                    in.flow = best->flow;
                    in.staff = best->staff;
                    in.voice = best->voice_number;
                    in.bar = best->bar;
                    in.offset = best->offset;
                    const auto* ed = rd::data_of<EventData>(s, best->event);
                    if (ed && !ed->bar_rest) in.duration = ed->value;
                    for (Id n : event_notes(s, best->event)) {
                        auto hr = here(s, in);
                        const auto* nd = rd::data_of<NoteData>(s, n);
                        if (hr && nd && nd->kind == model::PitchKind::pitched)
                            if (auto d = to_displayed(*nd, in, *hr)) in.octave_reference = *d;
                    }
                    placed = true;
                }
            }
        } else if (sel.kind == SelectionKind::range && !sel.staves.empty()) {
            in.flow = sel.flow;
            in.staff = sel.staves.front();
            in.bar = sel.start.bar;
            in.offset = sel.start.offset;
            placed = true;
        }
        if (!placed) {
            // [confirm] R-027: the interface supplies the first visible bar
            // and staff (parameters); else the first bar of the first flow
            // on the first staff.
            Id flow, staff, bar;
            const std::string f = param(c, "flow"), st = param(c, "staff"), b = param(c, "bar");
            auto id_param = [](const std::string& v) {
                std::uint64_t x = 0;
                auto r = std::from_chars(v.data(), v.data() + v.size(), x);
                return r.ec == std::errc() ? Id::from_value(x) : Id();
            };
            if (!f.empty()) flow = id_param(f);
            if (!st.empty()) staff = id_param(st);
            if (!b.empty()) bar = id_param(b);
            if (!flow.is_valid()) {
                const auto flows = s.children(Id(), Slot::score_flows);
                if (flows.empty()) return Fail(precondition());
                flow = flows.front();
            }
            if (!staff.is_valid()) {
                const auto staves = all_staves(s);
                if (staves.empty()) return Fail(precondition());
                staff = staves.front();
            }
            if (!bar.is_valid()) {
                const auto bars = s.children(flow, Slot::flow_bars);
                if (bars.empty()) return Fail(precondition());
                bar = bars.front();
            }
            in.flow = flow;
            in.staff = staff;
            in.bar = bar;
            in.offset = Rational();
            const std::string last = param(c, "lastDuration");
            if (auto bv = base_of(last)) in.duration = model::NoteValue{*bv, 0};
            else in.duration = model::NoteValue{core::BaseValue::quarter, 0};
        }
        std::int64_t v = 0;
        if (param_int(c, "voice", v) && v >= 1 && v <= 8) in.voice = v;
        auto hr = here(s, in);
        if (!hr) return Fail(hr.error());
        refresh_context(in, s);
        return unchanged(c, in);
    });
}

std::int64_t voice_limit() { return 8; } // [confirm] SPEC-001 Q-03: the usable maximum

Out move_caret(const CommandContext& c, const std::string& how) {
    return guarded_out([&]() -> Out {
        const Score& s = c.snapshot;
        InputData in = from_state(c.input);
        if (!in.active) return Fail(precondition());
        auto hr = here(s, in);
        if (!hr) return Fail(hr.error());
        const Here& h = *hr;
        const Rational end = h.bars.length();
        Rational t = h.t;
        if (how == "next" || how == "previous") {
            // [confirm] R-028: over a bar rest or in a voice that is absent
            // in the bar, the caret moves by the current duration (within
            // the bar), so that entry on a bar rest can start anywhere
            // (R-031); elsewhere it moves by events.
            auto stepping = [&](const std::optional<Ev>& ev) {
                if (!ev || !ev->id.is_valid()) return true;
                const auto* ed = rd::data_of<EventData>(s, ev->id);
                return ed && ed->bar_rest;
            };
            const Rational step = rd::checked(model::plain_duration(in.duration));
            if (how == "next") {
                if (t >= end) return unchanged(c, in);
                auto ev = event_containing(s, h.bars, h.timeline, in.voice, t);
                if (!stepping(ev)) {
                    t = add(ev->start, ev->length);
                } else {
                    const std::size_t bi = bar_index(h.bars, t);
                    const Rational bar_end = add(h.bars.start_of(bi), h.bars.duration_of(bi));
                    t = std::min(add(t, step), bar_end);
                }
            } else {
                if (t.sign() <= 0) return unchanged(c, in);
                auto pe = event_ending(s, h.bars, h.timeline, in.voice, t);
                if (pe && !stepping(pe)) {
                    t = pe->start;
                } else {
                    auto inside = event_containing(s, h.bars, h.timeline, in.voice, t);
                    const std::size_t bi = bar_index(h.bars, t, true);
                    const Rational bar_start = h.bars.start_of(bi);
                    if (!stepping(inside) && inside->start < t) t = inside->start;
                    else t = std::max(sub(t, step), bar_start);
                }
            }
        } else if (how == "nextBar") {
            if (t >= end) return unchanged(c, in);
            const std::size_t b = bar_index(h.bars, t);
            t = b + 1 < h.bars.size() ? h.bars.start_of(b + 1) : end;
        } else if (how == "previousBar") {
            const std::size_t b = bar_index(h.bars, t, true);
            t = h.bars.start_of(b) < t ? h.bars.start_of(b) : (b > 0 ? h.bars.start_of(b - 1) : Rational());
        } else if (how == "nextStaff" || how == "previousStaff") {
            const auto staves = all_staves(s);
            auto it = std::find(staves.begin(), staves.end(), in.staff);
            if (it == staves.end()) return Fail(precondition());
            if (how == "nextStaff") {
                if (it + 1 == staves.end()) return unchanged(c, in);
                ++it;
            } else {
                if (it == staves.begin()) return unchanged(c, in);
                --it;
            }
            in.staff = *it;
            in.voice_chosen = false;
            // The event containing the caret's time in the target voice.
            auto h2 = here(s, in);
            if (h2 && h2->timeline.is_valid() && t < end)
                if (auto ev = event_containing(s, h2->bars, h2->timeline, in.voice, t)) t = ev->start;
            in.octave_reference.reset();
            in.last_event = Id();
            in.last_note = Id();
        }
        set_caret(in, h.bars, t);
        in.chord = false;
        refresh_context(in, s);
        return unchanged(c, in);
    });
}

// --- MIDI (R-056, R-057) ----------------------------------------------------------------

Out midi(const CommandContext& c, bool on) {
    return guarded_out([&]() -> Out {
        const Score& s = c.snapshot;
        InputData in = from_state(c.input);
        const Preferences prefs = Preferences::from_preferences(c.preferences);
        std::int64_t note = 0;
        if (!in.active || !param_int(c, "note", note) || note < 0 || note > 127) return Fail(precondition());
        if (on) {
            if (std::find(in.midi_held.begin(), in.midi_held.end(), note) == in.midi_held.end()) in.midi_held.push_back(note);
            if (std::find(in.midi_chord.begin(), in.midi_chord.end(), note) == in.midi_chord.end()) in.midi_chord.push_back(note);
            return unchanged(c, in);
        }
        auto it = std::find(in.midi_held.begin(), in.midi_held.end(), note);
        if (it == in.midi_held.end()) return unchanged(c, in);
        in.midi_held.erase(it);
        if (!in.midi_held.empty()) return unchanged(c, in);
        // The last key is released: the collected keys form one chord.
        // [confirm] R-056: midiChordWindowMs > 0 needs note timestamps from
        // the device layer; the hold-based rule is used for every value.
        std::vector<std::int64_t> keys = in.midi_chord;
        in.midi_chord.clear();
        std::sort(keys.begin(), keys.end());
        auto hr = here(s, in);
        if (!hr) return Fail(hr.error());
        const model::KeySignature key = displayed_key(s, in, *hr, hr->t);
        std::vector<SpelledPitch> displayed;
        for (std::int64_t k : keys) {
            auto p = spell_midi(k, key);
            if (!p) return Fail(precondition(Reason::range_limit));
            displayed.push_back(*p);
        }
        return enter_pitches(c, in, prefs, displayed, param_on(c, "chord"));
    });
}

// --- Registration -------------------------------------------------------------------------

CommandInfo make(const std::string& id, const std::string& name, EditClass cls, CommandCore core,
                 std::map<std::string, std::string> defaults = {}) {
    CommandInfo info;
    info.id = id;
    info.name = name;
    info.edit_class = cls;
    info.core = std::move(core);
    info.parameter_defaults = std::move(defaults);
    return info;
}

bool input_active(const CommandContext& c) { return c.input.note_input && from_state(c.input).active; }

bool pitched_staff(const CommandContext& c) {
    const InputData in = from_state(c.input);
    model::ObjectRef st = c.snapshot.find(in.staff);
    const auto* sd = st ? st->get_if<model::StaffData>() : nullptr;
    return sd && sd->type.kind != model::StaffKind::percussion && sd->type.kind != model::StaffKind::slash;
}

// The duration command (R-026: the current duration).
Out set_duration(const CommandContext& c) {
    InputData in = from_state(c.input);
    if (!in.active) return Fail(precondition());
    auto bv = base_of(param(c, "value"));
    if (!bv) return Fail(precondition());
    std::int64_t dots = 0;
    if (!param(c, "dots").empty() && (!param_int(c, "dots", dots) || dots < 0 || dots > 4)) return Fail(precondition());
    // [confirm] R-060 durationKeyFirst = no (pitch before duration) would
    // change the last entered note's duration ("Set duration", section 9.1,
    // a later task); here the duration is only the current one.
    in.duration = model::NoteValue{*bv, dots};
    in.pending_dots.reset();
    return unchanged(c, in);
}

} // namespace

std::vector<CommandInfo> commands() {
    std::vector<CommandInfo> out;
    const EditClass view = EditClass::view, music = EditClass::music;

    out.push_back(make("input.start", "start-note-input", view, [](const CommandContext& c) { return start(c); }));
    out.push_back(make("input.stop", "stop-note-input", view, [](const CommandContext& c) -> Out {
        InputData in = from_state(c.input);
        in.active = false;
        in.grace.reset();
        clear_pending(in);
        in.midi_held.clear();
        in.midi_chord.clear();
        in.tuplets.clear();
        return unchanged(c, in);
    }));
    out.push_back(make("input.mode", "note-input-mode", view, [](const CommandContext& c) -> Out {
        InputData in = from_state(c.input);
        const std::string m = param(c, "mode");
        if (m == "overwrite") in.mode = Mode::step_overwrite;
        else if (m == "insert") in.mode = Mode::step_insert;
        else if (m == "repitch") in.mode = Mode::repitch;
        else return Fail(precondition()); // realtime: a later milestone (R-059)
        return unchanged(c, in);
    }));
    out.push_back(make("input.duration", "note-duration", view, [](const CommandContext& c) { return set_duration(c); }));
    out.push_back(make("input.dots", "note-dots", view, [](const CommandContext& c) -> Out {
        InputData in = from_state(c.input);
        std::int64_t dots = 0;
        if (!in.active || !param_int(c, "dots", dots) || dots < 0 || dots > 4) return Fail(precondition());
        in.duration.dots = dots;
        return unchanged(c, in);
    }));
    out.push_back(make("input.voice", "note-input-voice", view, [](const CommandContext& c) -> Out {
        InputData in = from_state(c.input);
        std::int64_t v = 0;
        if (!in.active || !param_int(c, "voice", v)) return Fail(precondition());
        if (v < 1 || v > voice_limit()) return Fail(precondition(Reason::voice_limit));
        // R-043: no document change; the first entry creates the voice.
        in.voice = v;
        in.voice_chosen = true;
        in.chord = false;
        in.last_event = Id();
        in.last_note = Id();
        refresh_context(in, c.snapshot);
        return unchanged(c, in);
    }));
    for (const char* how : {"next", "previous", "nextBar", "previousBar", "nextStaff", "previousStaff"}) {
        const std::string h = how;
        out.push_back(make(std::string("input.") + how, "move-caret", view, [h](const CommandContext& c) { return move_caret(c, h); }));
    }
    out.push_back(make("input.chordMode", "chord-mode", view, [](const CommandContext& c) -> Out {
        InputData in = from_state(c.input);
        if (!in.active) return Fail(precondition());
        in.chord = param(c, "mode", "on") == "on";
        return unchanged(c, in);
    }));
    out.push_back(make("input.pendingTie", "pending-tie", view, [](const CommandContext& c) -> Out {
        InputData in = from_state(c.input);
        if (!in.active) return Fail(precondition());
        in.pending_tie = !in.pending_tie;
        return unchanged(c, in);
    }));
    out.push_back(make("input.grace", "grace-mode", view, [](const CommandContext& c) -> Out {
        InputData in = from_state(c.input);
        if (!in.active) return Fail(precondition());
        const std::string pos = param(c, "position", "before");
        if (pos == "off") {
            in.grace.reset();
            return unchanged(c, in);
        }
        GraceMode g;
        g.position = pos == "after" ? model::GracePosition::after : model::GracePosition::before;
        g.kind = param(c, "kind") == "appoggiatura" ? model::GraceKind::appoggiatura : model::GraceKind::acciaccatura;
        if (auto bv = base_of(param(c, "value", "8"))) g.value = model::NoteValue{*bv, 0};
        else return Fail(precondition());
        in.grace = g;
        return unchanged(c, in);
    }));

    CommandInfo enter_pitch = make("note.enterPitch", "enter-note", music, [](const CommandContext& c) -> Out {
        InputData in = from_state(c.input);
        const Preferences prefs = Preferences::from_preferences(c.preferences);
        if (!in.active) return Fail(precondition());
        auto letter = letter_of(param(c, "letter"));
        if (!letter) return Fail(precondition());
        auto hr = here(c.snapshot, in);
        if (!hr) return Fail(hr.error());
        if (percussion(*hr)) return Fail(precondition(Reason::staff_kind)); // R-063
        const bool chord = param_on(c, "chord") || in.chord;
        // R-040: a chord's added note is nearest to its last added note.
        std::optional<SpelledPitch> ref = in.octave_reference;
        auto disp = letter_pitch(c.snapshot, in, prefs, *hr, *letter, ref);
        if (!disp) return Fail(located(disp.error(), c.snapshot, in, hr->t));
        SpelledPitch d = *disp;
        // R-034: octaveModifierOnEntry.
        const std::string om = param(c, "octave");
        if (om == "up" || om == "down") {
            auto moved = SpelledPitch::make(d.letter(), d.alteration(), d.octave() + (om == "up" ? 1 : -1));
            if (!moved) return Fail(precondition(Reason::range_limit));
            d = *moved;
        }
        return enter_pitches(c, in, prefs, {d}, chord);
    });
    enter_pitch.enabled = [](const CommandContext& c) { return input_active(c) && pitched_staff(c); };
    out.push_back(enter_pitch);

    out.push_back(make("note.enterRest", "enter-rest", music, [](const CommandContext& c) -> Out {
        InputData in = from_state(c.input);
        const Preferences prefs = Preferences::from_preferences(c.preferences);
        if (!in.active) return Fail(precondition());
        if (in.mode == Mode::repitch) return repitch(c, in, std::nullopt, {});
        return enter(c, in, prefs, Entry{});
    }, {{rest_entry_parameter, "1"}}));

    out.push_back(make("input.space", "enter-rest", music, [](const CommandContext& c) -> Out {
        InputData in = from_state(c.input);
        const Preferences prefs = Preferences::from_preferences(c.preferences);
        if (!in.active) return Fail(precondition());
        if (!prefs.space_enters_rest) return move_caret(c, "next");
        if (in.mode == Mode::repitch) return repitch(c, in, std::nullopt, {});
        return enter(c, in, prefs, Entry{});
    }, {{rest_entry_parameter, "space"}}));

    CommandInfo midi_pitch = make("note.enterMidiPitch", "enter-note", music, [](const CommandContext& c) -> Out {
        InputData in = from_state(c.input);
        const Preferences prefs = Preferences::from_preferences(c.preferences);
        std::int64_t note = 0;
        if (!in.active || !param_int(c, "note", note)) return Fail(precondition());
        auto hr = here(c.snapshot, in);
        if (!hr) return Fail(hr.error());
        auto p = spell_midi(note, displayed_key(c.snapshot, in, *hr, hr->t));
        if (!p) return Fail(precondition(Reason::range_limit));
        return enter_pitches(c, in, prefs, {*p}, param_on(c, "chord"));
    });
    midi_pitch.enabled = [](const CommandContext& c) { return input_active(c) && pitched_staff(c); };
    out.push_back(midi_pitch);
    out.push_back(make("midi.noteOn", "enter-note", music, [](const CommandContext& c) { return midi(c, true); }));
    out.push_back(make("midi.noteOff", "enter-note", music, [](const CommandContext& c) { return midi(c, false); }));

    out.push_back(make("note.enterComponent", "enter-note", music, [](const CommandContext& c) -> Out {
        InputData in = from_state(c.input);
        const Preferences prefs = Preferences::from_preferences(c.preferences);
        if (!in.active) return Fail(precondition());
        auto hr = here(c.snapshot, in);
        if (!hr) return Fail(hr.error());
        if (!percussion(*hr) || !hr->instrument || !hr->instrument->drum_kit.is_valid()) return Fail(precondition(Reason::staff_kind));
        std::string letter = param(c, "letter");
        for (char& ch : letter) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
        const auto* kit = rd::data_of<model::DrumKitData>(c.snapshot, hr->instrument->drum_kit);
        if (!kit) return Fail(precondition(Reason::staff_kind));
        Id comp;
        std::int64_t default_voice = 1;
        for (Id k : kit->components) {
            const auto* kc = rd::data_of<model::DrumComponentData>(c.snapshot, k);
            if (kc && kc->shortcut && *kc->shortcut == letter) {
                comp = k;
                default_voice = kc->default_voice;
                break;
            }
        }
        if (!comp.is_valid()) return Fail(precondition(Reason::no_target));
        NoteData n;
        n.kind = model::PitchKind::unpitched;
        n.component = comp;
        if (param_on(c, "chord") || in.chord) return add_to_chord(c, in, prefs, in.last_event, n, std::nullopt);
        Entry e;
        e.notes = std::vector<NoteData>{n};
        e.voice = in.voice_chosen ? in.voice : default_voice; // R-063
        return enter(c, in, prefs, e);
    }));

    CommandInfo accidental = make("note.accidental", "change-accidental", music, [](const CommandContext& c) -> Out {
        InputData in = from_state(c.input);
        const Preferences prefs = Preferences::from_preferences(c.preferences);
        auto alt = alteration_of(param(c, "alteration"));
        if (!alt) return Fail(precondition());
        if (in.active && !prefs.accidental_target_last) {
            // R-035 "next": pending for the next entered note.
            in.pending_accidental = *alt;
            return unchanged(c, in);
        }
        const Rational a = *alt;
        return change_pitches(c, in, true, [a](const SpelledPitch& d, const Score&, const InputData&, const Here&) -> PitchResult {
            auto p = SpelledPitch::make(d.letter(), a, d.octave());
            if (!p) return core::Unexpected<CommandFailure>(precondition(Reason::range_limit));
            return *p;
        });
    });
    out.push_back(accidental);

    out.push_back(make("note.semitone", "change-pitch", music, [](const CommandContext& c) -> Out {
        InputData in = from_state(c.input);
        const int dir = param(c, "direction") == "down" ? -1 : 1;
        if (!target_notes(c.snapshot, c.selection, in, true).empty()) {
            const auto* nd = rd::data_of<NoteData>(c.snapshot, target_notes(c.snapshot, c.selection, in, true).front());
            if (nd && nd->kind == model::PitchKind::unpitched) return percussion_move(c, in, dir, false); // R-064
        }
        return change_pitches(c, in, true, [dir](const SpelledPitch& d, const Score& s, const InputData& at, const Here& h) -> PitchResult {
            auto p = chromatic_step(d, dir, displayed_key(s, at, h, h.t));
            if (!p) return core::Unexpected<CommandFailure>(precondition(Reason::range_limit));
            return *p;
        });
    }));
    out.push_back(make("note.diatonic", "change-pitch", music, [](const CommandContext& c) -> Out {
        InputData in = from_state(c.input);
        const int dir = param(c, "direction") == "down" ? -1 : 1;
        if (!target_notes(c.snapshot, c.selection, in, true).empty()) {
            const auto* nd = rd::data_of<NoteData>(c.snapshot, target_notes(c.snapshot, c.selection, in, true).front());
            if (nd && nd->kind == model::PitchKind::unpitched) return percussion_move(c, in, dir, false); // R-064
        }
        return change_pitches(c, in, true, [dir](const SpelledPitch& d, const Score& s, const InputData& at, const Here& h) -> PitchResult {
            const std::int64_t step = d.step() + dir;
            const std::int64_t oct = step >= 0 ? step / 7 : -((-step + 6) / 7);
            const auto letter = static_cast<model::Letter>(step - 7 * oct);
            auto p = SpelledPitch::make(letter, key_alteration(displayed_key(s, at, h, h.t), letter), static_cast<std::int32_t>(oct));
            if (!p) return core::Unexpected<CommandFailure>(precondition(Reason::range_limit));
            return *p;
        });
    }));
    out.push_back(make("note.octave", "change-pitch", music, [](const CommandContext& c) -> Out {
        InputData in = from_state(c.input);
        const int dir = param(c, "direction") == "down" ? -1 : 1;
        // R-034: the last entered or selected note(s): in input mode the
        // whole last event.
        return change_pitches(c, in, false, [dir](const SpelledPitch& d, const Score&, const InputData&, const Here&) -> PitchResult {
            auto p = SpelledPitch::make(d.letter(), d.alteration(), d.octave() + dir);
            if (!p) return core::Unexpected<CommandFailure>(precondition(Reason::range_limit));
            return *p;
        });
    }));

    CommandInfo interval = make("note.addInterval", "add-interval", music, [](const CommandContext& c) -> Out {
        return guarded_out([&]() -> Out {
            InputData in = from_state(c.input);
            const Preferences prefs = Preferences::from_preferences(c.preferences);
            std::int64_t number = 0;
            if (!param_int(c, "number", number) || number < 1 || number > 9) return Fail(precondition());
            const bool below = param(c, "direction") == "below";
            const std::string quality = param(c, "quality");
            std::optional<model::SpelledInterval> exact;
            if (!quality.empty()) {
                exact = interval_of(number, quality);
                if (!exact) return Fail(precondition());
                if (below) exact = exact->negated().value();
            }
            const auto events = target_events(c.snapshot, c.selection, in);
            if (events.empty()) return Fail(precondition(Reason::no_target));
            Score cur = c.snapshot;
            Proposal total;
            InputData state = in;
            for (Id ev : events) {
                auto index = model::ContentIndex::build(cur);
                const model::EventPlace* pl = index ? index->find(ev) : nullptr;
                if (!pl) continue;
                InputData at = state;
                at.flow = pl->flow;
                at.staff = pl->staff;
                at.bar = pl->bar;
                at.offset = pl->offset;
                auto hr = here(cur, at);
                if (!hr) return Fail(hr.error());
                // The chord's top (or bottom) note, displayed.
                std::optional<SpelledPitch> edge;
                for (Id n : event_notes(cur, ev)) {
                    const auto* nd = rd::data_of<NoteData>(cur, n);
                    if (!nd || nd->kind != model::PitchKind::pitched) continue;
                    auto d = to_displayed(*nd, at, *hr);
                    if (!d) continue;
                    if (!edge || (below ? d->semitone().value() < edge->semitone().value() : d->semitone().value() > edge->semitone().value()))
                        edge = *d;
                }
                if (!edge) continue;
                SpelledPitch np;
                if (exact) {
                    auto t = model::transpose(*edge, *exact);
                    if (!t) return Fail(precondition(Reason::range_limit));
                    np = *t;
                } else {
                    const std::int64_t step = edge->step() + (below ? -(number - 1) : (number - 1));
                    const std::int64_t oct = step >= 0 ? step / 7 : -((-step + 6) / 7);
                    const auto letter = static_cast<model::Letter>(step - 7 * oct);
                    auto t = SpelledPitch::make(letter, key_alteration(displayed_key(cur, at, *hr, hr->t), letter), static_cast<std::int32_t>(oct));
                    if (!t) return Fail(precondition(Reason::range_limit));
                    np = *t;
                }
                auto note = pitched_note(at, *hr, np);
                if (!note) return Fail(located(note.error(), cur, at, hr->t));
                CommandContext cc{cur, c.selection, to_state(state), c.parameters, c.preferences};
                InputData keep = state;
                auto r = add_to_chord(cc, state, prefs, ev, *note, np);
                if (!r) return Fail(r.error());
                cur = applied(cur, r->primitives);
                total.primitives.insert(total.primitives.end(), r->primitives.begin(), r->primitives.end());
                total.messages.insert(total.messages.end(), r->messages.begin(), r->messages.end());
                state = from_state(r->input_after);
                if (!keep.active) state = keep;
            }
            total.input_after = to_state(state);
            total.selection_after = c.selection;
            total.name = StepName{"add-interval", {NameParam{"number", number, false}}};
            return total;
        });
    });
    out.push_back(interval);

    out.push_back(make("note.tie", "tie", music, [](const CommandContext& c) {
        return tie(c, from_state(c.input), Preferences::from_preferences(c.preferences));
    }));
    out.push_back(make("note.laissezVibrer", "laissez-vibrer", music, [](const CommandContext& c) -> Out {
        return guarded_out([&]() -> Out {
            InputData in = from_state(c.input);
            const auto notes = target_notes(c.snapshot, c.selection, in, false);
            if (notes.empty()) return Fail(precondition(Reason::no_target));
            std::vector<Primitive> prims;
            Score cur = c.snapshot;
            for (Id n : notes) {
                push_set(cur, prims, n, model::Property::note_tie_target, Id());
                push_set(cur, prims, n, model::Property::note_laissez_vibrer, true);
            }
            Proposal p = unchanged(c, in);
            p.primitives = std::move(prims);
            return p;
        });
    }));
    out.push_back(make("note.tieIntoEnding", "tie-into-ending", music,
                       [](const CommandContext& c) { return tie_into_ending(c, from_state(c.input)); }));
    out.push_back(make("tuplet.create", "create-tuplet", music, [](const CommandContext& c) -> Out {
        std::int64_t a = 0, n = 0;
        if (!param_int(c, "actual", a) || !param_int(c, "normal", n)) return Fail(precondition());
        return create_tuplet(c, from_state(c.input), a, n);
    }));
    out.push_back(make("grace.add", "add-grace-note", music, [](const CommandContext& c) -> Out {
        return guarded_out([&]() -> Out {
            InputData in = from_state(c.input);
            const auto events = target_events(c.snapshot, c.selection, in);
            if (events.size() != 1) return Fail(precondition(Reason::no_target));
            GraceMode g;
            g.position = param(c, "position") == "after" ? model::GracePosition::after : model::GracePosition::before;
            g.kind = param(c, "kind") == "appoggiatura" ? model::GraceKind::appoggiatura : model::GraceKind::acciaccatura;
            if (auto bv = base_of(param(c, "value", "8"))) g.value = model::NoteValue{*bv, 0};
            auto index = model::ContentIndex::build(c.snapshot);
            const model::EventPlace* pl = index ? index->find(events.front()) : nullptr;
            if (!pl) return Fail(precondition(Reason::no_target));
            InputData at = in;
            at.flow = pl->flow;
            at.staff = pl->staff;
            at.bar = pl->bar;
            at.offset = pl->offset;
            auto hr = here(c.snapshot, at);
            if (!hr) return Fail(hr.error());
            std::vector<NoteData> notes;
            std::optional<SpelledPitch> last;
            std::string list = param(c, "pitches");
            for (std::size_t from = 0; from <= list.size();) {
                auto comma = list.find(',', from);
                if (comma == std::string::npos) comma = list.size();
                auto d = pitch_text(list.substr(from, comma - from));
                if (!d) return Fail(precondition());
                auto n = pitched_note(at, *hr, *d);
                if (!n) return Fail(n.error());
                notes.push_back(*n);
                last = *d;
                from = comma + 1;
            }
            return add_grace(c, in, events.front(), g, notes, last);
        });
    }));
    out.push_back(make("rest.turnInto", "turn-into-rest", music, [](const CommandContext& c) { return turn_into_rest(c, from_state(c.input)); }));
    out.push_back(make("rest.resetPosition", "reset-rest-position", music,
                       [](const CommandContext& c) { return rest_position(c, from_state(c.input), std::nullopt); }));
    out.push_back(make("rest.move", "move-rest", music, [](const CommandContext& c) -> Out {
        std::int64_t steps = 0;
        if (!param_int(c, "steps", steps)) return Fail(precondition());
        return rest_position(c, from_state(c.input), steps);
    }));
    out.push_back(make("percussion.cycle", "change-pitch", music,
                       [](const CommandContext& c) { return percussion_move(c, from_state(c.input), 0, true); }));
    return out;
}

core::Result<void> register_commands(CommandRegistry& registry) {
    for (CommandInfo& info : commands()) {
        auto r = registry.add(std::move(info));
        if (!r) return r;
    }
    return {};
}

// --- Pipeline stages ---------------------------------------------------------------------

rhythm::ExplicitRests explicit_rests() {
    return [](const StageContext& sc) -> std::set<Id> {
        auto it = sc.command.parameters.find(rest_entry_parameter);
        if (it == sc.command.parameters.end()) return {};
        const InputData in = from_state(sc.command.input);
        if (!in.active || in.mode == Mode::repitch || in.grace) return {};
        if (it->second == "space" && !Preferences::from_preferences(sc.command.preferences).space_enters_rest) return {};
        try {
            auto hr = here(sc.before, in);
            if (!hr) return {};
            const Span sp = entry_span(sc.before, in, Preferences::from_preferences(sc.command.preferences), *hr, in.voice);
            const Rational len = sp.tuplet ? mul(sp.length, sp.tuplet->scale) : sp.length;
            return rhythm::rests_in_span(sc.after, rhythm::VoiceRef{in.flow, in.staff, in.voice}, hr->t, len);
        } catch (...) {
            return {};
        }
    };
}

namespace {

// The existing edit-local placement routine is equivalent to ContentIndex
// for direct, positive-length events in a voice of ordinary items. It does
// not have identical semantics for all complex rhythmic structures (notably
// the individual members of a two-note tremolo); preserve the original
// index path for such cases rather than guessing their placement.
std::optional<edit::detail::BarPlace> direct_tie_place(const Score& score, Id note) {
    const auto n = score.find(note);
    const auto e = n ? score.find(n->parent) : model::ObjectRef{};
    const auto* data = e ? e->get_if<EventData>() : nullptr;
    if (!data || std::find(data->notes.begin(), data->notes.end(), note) == data->notes.end())
        return std::nullopt;
    const auto v = score.find(e->parent);
    if (!v || !v->get_if<model::VoiceData>()) return std::nullopt; // grace or nested event
    for (Id item : v->get<model::VoiceData>().items) {
        const auto* ordinary = rd::data_of<EventData>(score, item);
        if (!ordinary || ordinary->explicit_duration || ordinary->bar_rest) return std::nullopt;
    }
    try {
        auto place = edit::detail::bar_place(score, e.id);
        if (!place || place->length.sign() <= 0 || place->offset.sign() < 0) return std::nullopt;
        const auto* bar = rd::data_of<model::BarData>(score, place->bar);
        if (!bar || add(place->offset, place->length) > bar->actual_duration) return std::nullopt;
        return place;
    } catch (const rd::ArithmeticError&) {
        // Let the established whole-index path decide damaged placements.
        return std::nullopt;
    }
}

std::optional<bool> direct_tie_adjacent(const Score& score, Id source, Id target) {
    const auto from = direct_tie_place(score, source);
    const auto to = direct_tie_place(score, target);
    if (!from || !to) return std::nullopt;
    const auto fs = score.find(from->staff), ts = score.find(to->staff);
    if (!fs || !ts) return std::nullopt;
    if (fs->parent != ts->parent || score.find(source)->parent == score.find(target)->parent) return false;
    return edit::detail::adjacent(score, *from, *to);
}

} // namespace

Stage tie_repair_stage() {
    // R-049 (R-005 step 3): ties whose ends no longer meet INV-026/INV-027
    // are removed. Notes touched by the command's primitives, and the notes
    // tied into them, are checked.
    return [](const StageContext& sc, std::vector<Primitive>& primitives) -> core::Result<void, CommandFailure> {
        return rd::guarded<void>([&]() -> core::Result<void, CommandFailure> {
            const Score& after = sc.after;
            std::set<Id> touched;
            for (const Primitive& p : primitives) {
                if (const auto* r = std::get_if<model::ReplaceItemsPrimitive>(&p)) {
                    for (const Subtree& sub : r->new_items)
                        for (const Object& o : sub) touched.insert(o.id);
                } else if (const auto* s = std::get_if<model::SetPrimitive>(&p)) {
                    touched.insert(s->id);
                } else if (const auto* m = std::get_if<model::MovePrimitive>(&p)) {
                    auto sub = model::subtree_of(after, m->id);
                    if (sub)
                        for (const Object& o : *sub) touched.insert(o.id);
                } else if (const auto* c = std::get_if<model::CreatePrimitive>(&p)) {
                    for (const Object& o : c->subtree) touched.insert(o.id);
                }
            }
            std::set<Id> notes;
            for (Id id : touched) {
                const auto* nd = rd::data_of<NoteData>(after, id);
                if (!nd) {
                    for (Id n : event_notes(after, id)) touched.count(n) ? void() : void(notes.insert(n));
                    continue;
                }
                notes.insert(id);
            }
            std::set<Id> check;
            for (Id n : notes) {
                const auto* nd = rd::data_of<NoteData>(after, n);
                if (!nd) continue;
                if (nd->tie_target.is_valid()) check.insert(n);
                after.for_each_referrer(n, [&](Id referrer, std::uint32_t) {
                    const auto* rd2 = rd::data_of<NoteData>(after, referrer);
                    if (rd2 && rd2->tie_target == n) check.insert(referrer);
                });
            }
            if (check.empty()) return {};
            // Most note-entry edits only touch direct events in one or two
            // bars. Build the original index lazily, only for a tie whose
            // placement the conservative local path cannot establish.
            std::optional<model::ContentIndex> index;
            Score cur = after;
            for (Id n : check) {
                const auto* nd = rd::data_of<NoteData>(cur, n);
                const auto* td = nd ? rd::data_of<NoteData>(cur, nd->tie_target) : nullptr;
                if (!nd || !td) continue;
                bool ok = same_sound(*nd, *td);
                if (ok) {
                    if (auto local = direct_tie_adjacent(after, n, nd->tie_target)) {
                        ok = *local;
                    } else {
                        if (!index) {
                            auto built = model::ContentIndex::build(after);
                            if (!built) return core::Unexpected<CommandFailure>(failure(built.error().code()));
                            index.emplace(std::move(*built));
                        }
                        const model::EventPlace* from = index->find(index->event_of_note(n));
                        const model::EventPlace* to = index->find(index->event_of_note(nd->tie_target));
                        ok = from && to && from->flow == to->flow && from->event != to->event &&
                             add(from->flow_start, from->duration) == to->flow_start;
                        if (ok) {
                            model::ObjectRef fs = cur.find(from->staff);
                            model::ObjectRef ts = cur.find(to->staff);
                            ok = fs && ts && fs->parent == ts->parent;
                        }
                    }
                }
                if (!ok) push_set(cur, primitives, n, model::Property::note_tie_target, Id());
            }
            return {};
        });
    };
}

PipelineStages stages() {
    PipelineStages st;
    st.rhythm_tidy = rhythm::tidy_stage(explicit_rests());
    st.reference_repair = tie_repair_stage();
    return st;
}

} // namespace jubelle::editing::input
