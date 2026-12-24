// Note input unit tests by requirement (T-M02-03): input state, preferences,
// pitch helpers, selection operations and status text, ties, rests,
// percussion, failures and messages.
#include "input_support.h"

#include <catch2/catch_test_macros.hpp>

using namespace itest;

TEST_CASE("SPEC-021-R-026 the input state round-trips through the pipeline's InputState") {
    in::InputData a;
    a.active = true;
    a.mode = in::Mode::step_insert;
    a.flow = Id::from_value(7);
    a.staff = Id::from_value(9);
    a.voice = 3;
    a.bar = Id::from_value(11);
    a.offset = R(3, 8);
    a.tuplets = {Id::from_value(20), Id::from_value(21)};
    a.duration = NoteValue{BaseValue::eighth, 1};
    a.grace = in::GraceMode{GracePosition::after, GraceKind::appoggiatura, NoteValue{BaseValue::n16th, 0}};
    a.chord = true;
    a.pending_accidental = R(-1, 2);
    a.pending_tie = true;
    a.pending_rest = true;
    a.pending_dots = 2;
    a.pending_articulations = {"staccato", "accent"};
    a.octave_reference = pitch("Bb3");
    a.last_event = Id::from_value(30);
    a.last_note = Id::from_value(31);
    a.voice_chosen = true;
    a.midi_held = {60, 64};
    a.midi_chord = {60, 64, 67};
    a.concert_view = false;
    const InputState st = in::to_state(a);
    CHECK(st.note_input);
    CHECK(in::from_state(st) == a);
    CHECK(in::decode(in::encode(a)) == a);
    CHECK_FALSE(in::decode("garbage"));
    CHECK(in::from_state(InputState{}) == in::InputData{});
}

TEST_CASE("SPEC-021-R-060 input preferences, defaults and profile values") {
    const in::Preferences def = in::Preferences::from_preferences({});
    CHECK_FALSE(def.accidental_target_last);
    CHECK(def.duration_key_first);
    CHECK_FALSE(def.space_enters_rest);
    CHECK_FALSE(def.letter_uses_bar_accidentals);
    CHECK_FALSE(def.secondary_fill_spaces);
    CHECK(def.insert_scope == in::InsertScope::voice);
    CHECK_FALSE(def.auto_advance_after_chord_add);
    CHECK_FALSE(def.rest_entry_keeps_caret);
    CHECK(def.midi_chord_window_ms == 0);
    CHECK(def.play_note_on_entry);
    CHECK(def.tie_extends_in_input);
    CHECK(def.append_bars_at_end == in::AppendBars::never);
    const in::Preferences p = in::Preferences::from_preferences(
        {{"accidentalTarget", "last"}, {"spaceEntersRest", "on"}, {"insertScope", "staff"}, {"midiChordWindowMs", "300"},
         {"appendBarsAtEnd", "always"}, {"letterUsesBarAccidentals", "maybe"}});
    CHECK(p.accidental_target_last);
    CHECK(p.space_enters_rest);
    CHECK(p.insert_scope == in::InsertScope::staff);
    CHECK(p.midi_chord_window_ms == 0); // out of range: default kept
    CHECK(p.append_bars_at_end == in::AppendBars::always);
    CHECK_FALSE(p.letter_uses_bar_accidentals); // malformed: default kept
}

TEST_CASE("SPEC-021-R-060 spaceEntersRest and restEntryKeepsCaret") {
    Doc d = doc("4/4", 1);
    Session s(d.score);
    s.prefs = {{"spaceEntersRest", "on"}};
    CHECK(s.script("start d4 C") == 0);
    CHECK(s.cmd("input.space"));
    CHECK(s.script("D") == 0);
    CHECK(music(d, s.score()) == "4C5 4r 4D5 4r");
    Session t(d.score);
    CHECK(t.script("start d4 C") == 0);
    CHECK(t.cmd("input.space")); // off: moves the caret only
    CHECK(t.script("D") == 0);
    CHECK(music(d, t.score()) == "4C5 4r 4D5 4r");
    Session u(d.score);
    u.prefs = {{"restEntryKeepsCaret", "on"}};
    CHECK(u.script("start d4 r C") == 0);
    CHECK(music(d, u.score()) == "4C5 4r 2r");
}

TEST_CASE("SPEC-021-R-033 key alterations of standard, custom and open keys") {
    KeySignature k;
    k.fifths = 3;
    CHECK(in::key_alteration(k, Letter::F) == R(1));
    CHECK(in::key_alteration(k, Letter::G) == R(1));
    CHECK(in::key_alteration(k, Letter::D) == R(0));
    k.fifths = -2;
    CHECK(in::key_alteration(k, Letter::B) == R(-1));
    CHECK(in::key_alteration(k, Letter::E) == R(-1));
    CHECK(in::key_alteration(k, Letter::A) == R(0));
    k.fifths = 9; // F## and C## after seven sharps
    CHECK(in::key_alteration(k, Letter::F) == R(2));
    k.form = KeyForm::custom;
    k.accidentals = {KeyAccidental{Letter::A, R(-1, 2), std::nullopt}};
    CHECK(in::key_alteration(k, Letter::A) == R(-1, 2));
    CHECK(in::key_alteration(k, Letter::F) == R(0));
    k.form = KeyForm::open;
    CHECK(in::key_alteration(k, Letter::A) == R(0));
}

TEST_CASE("SPEC-021-R-033 letterUsesBarAccidentals follows the bar's accidental") {
    Doc d = doc("4/4", 1);
    Session s(d.score);
    s.prefs = {{"letterUsesBarAccidentals", "on"}};
    CHECK(s.script("start d4 F# G F") == 0);
    CHECK(music(d, s.score()) == "4F#4 4G4 4F#4 4r");
}

TEST_CASE("SPEC-021-R-036 chromatic step spelling rules") {
    KeySignature c;
    KeySignature f;
    f.fifths = -1;
    auto up = [&](const char* p, const KeySignature& k) { return pitch_name(in::chromatic_step(pitch(p), 1, k).value()); };
    auto down = [&](const char* p, const KeySignature& k) { return pitch_name(in::chromatic_step(pitch(p), -1, k).value()); };
    CHECK(up("C4", c) == "C#4");   // (2) a sharp
    CHECK(up("E4", c) == "F4");    // (1) diatonic
    CHECK(up("B4", c) == "C5");    // (1) across the octave
    CHECK(up("Bb4", c) == "B4");   // (3) the natural, removing the flat
    CHECK(up("A4", f) == "Bb4");   // (1) diatonic in F
    CHECK(up("F#4", c) == "G4");   // diatonic before a double sharp
    CHECK(down("D4", c) == "Db4"); // flats descending
    CHECK(down("F4", c) == "E4");
    CHECK(down("C#4", c) == "C4");
    CHECK(down("Bb4", f) == "A4");
}

TEST_CASE("SPEC-021-R-039 exactly spelled intervals by quality") {
    auto with = [](const char* from, std::int64_t n, const char* q) {
        return pitch_name(transpose(pitch(from), *in::interval_of(n, q)).value());
    };
    CHECK(with("C4", 3, "major") == "E4");
    CHECK(with("C4", 3, "minor") == "Eb4");
    CHECK(with("C4", 5, "perfect") == "G4");
    CHECK(with("C4", 4, "augmented") == "F#4");
    CHECK(with("C4", 5, "diminished") == "Gb4");
    CHECK(with("C4", 9, "major") == "D5");
    CHECK(with("C4", 8, "perfect") == "C5");
    CHECK_FALSE(in::interval_of(3, "perfect"));
    CHECK_FALSE(in::interval_of(5, "major"));
    CHECK_FALSE(in::interval_of(1, "diminished"));
}

TEST_CASE("SPEC-021-R-039 quality variant of add interval") {
    Doc d = doc("4/4", 1);
    Session s(d.score);
    CHECK(s.script("start d1 C") == 0);
    CHECK(s.cmd("note.addInterval", {{"number", "3"}, {"quality", "minor"}}));
    CHECK(music(d, s.score()) == "1C5,Eb5");
}

TEST_CASE("SPEC-021-R-056 MIDI spelling in keys (provisional section 12.6 rule)") {
    KeySignature c, ef, a;
    ef.fifths = -3;
    a.fifths = 3;
    auto sp = [](std::int64_t n, const KeySignature& k) { return pitch_name(in::spell_midi(n, k).value()); };
    CHECK(sp(60, c) == "C4");
    CHECK(sp(61, c) == "C#4");
    CHECK(sp(63, c) == "Eb4");
    CHECK(sp(66, c) == "F#4");
    CHECK(sp(68, c) == "Ab4");
    CHECK(sp(70, c) == "Bb4");
    CHECK(sp(63, ef) == "Eb4");
    CHECK(sp(66, ef) == "Gb4");
    CHECK(sp(61, a) == "C#4");
    CHECK(sp(68, a) == "G#4");
    CHECK(sp(0, c) == "C-1");
    CHECK(sp(127, c) == "G9");
    CHECK_FALSE(in::spell_midi(128, c));
}

TEST_CASE("SPEC-021-R-057 repitch with a MIDI chord") {
    Doc d = doc("4/4", 1);
    Session s(d.score);
    CHECK(s.script("start d2 C D << rep m60 m64 m64. m60.") == 0);
    CHECK(music(d, s.score()) == "2C4,E4 2D5");
}

TEST_CASE("SPEC-021-R-058 on-screen keyboard uses the pitch-entry commands") {
    Doc d = doc("4/4", 1);
    Session s(d.score);
    CHECK(s.script("start d2 k72 k74") == 0);
    CHECK(music(d, s.score()) == "2C5 2D5");
}

TEST_CASE("SPEC-021-R-017 R-022 selection building operations") {
    const Id a = Id::from_value(5), b = Id::from_value(6);
    Selection s = in::select_single(a);
    CHECK(s.kind == SelectionKind::single);
    s = in::add_to_list(s, b);
    CHECK(s.kind == SelectionKind::list);
    CHECK(s.ids == std::vector<Id>{a, b}); // anchor last
    s = in::toggle_in_list(s, a);
    CHECK(s.ids == std::vector<Id>{b});
    s = in::toggle_in_list(s, b);
    CHECK(s.kind == SelectionKind::none);
}

TEST_CASE("SPEC-021-R-024 remap after a commit; SPEC-021-INV-10") {
    Doc d = doc("4/4", 2);
    Session s(d.score);
    CHECK(s.script("start d2 C D") == 0);
    const Score first = s.score();
    const Id c_event = first.children(first.children(cell_of(d, first, 0, 0), Slot::cell_voices).front(), Slot::voice_items).front();
    Selection sel = in::select_single(c_event);
    CHECK(in::remap(sel, first) == sel);
    // C is overwritten by a rest: the selection's element is gone.
    CHECK(s.script("<< r") == 0);
    const Score now = s.score();
    REQUIRE_FALSE(now.find(c_event));
    CHECK(in::remap(sel, now).kind == SelectionKind::none);
    const Id rest = now.children(now.children(cell_of(d, now, 0, 0), Slot::cell_voices).front(), Slot::voice_items).front();
    CHECK(in::remap(sel, now, {{c_event, rest}}) == in::select_single(rest));
    // A range keeps its bars; a removed staff empties it.
    Selection range;
    range.kind = SelectionKind::range;
    range.flow = d.flow;
    range.start = RangeEnd{d.bars[0], R(0)};
    range.end = RangeEnd{d.bars[1], R(1)};
    range.staves = {d.staves[0]};
    CHECK(in::remap(range, now) == range);
    range.staves = {Id::from_value(999999)};
    CHECK(in::remap(range, now).kind == SelectionKind::none);
}

TEST_CASE("SPEC-021-R-025 status text: plain language, no IDs") {
    Doc d = doc("4/4", 2);
    Session s(d.score);
    CHECK(s.script("start d4 C D r d2 E") == 0);
    const Score now = s.score();
    const std::string one = in::describe_selection(s.selection, now);
    CHECK(one == "Piano \u00B7 E5 \u00B7 quarter \u00B7 voice 1 \u00B7 bar 1, beat 4");
    Selection range;
    range.kind = SelectionKind::range;
    range.flow = d.flow;
    range.start = RangeEnd{d.bars[0], R(0)};
    range.end = RangeEnd{d.bars[1], R(1)};
    range.staves = {d.staves[0]};
    const std::string many = in::describe_selection(range, now);
    CHECK(many.find("4 notes") != std::string::npos);
    CHECK(many.find("rest") != std::string::npos);
    CHECK(in::describe_selection(Selection{}, now) == "Nothing selected");
}

TEST_CASE("SPEC-021-R-025 status text in a transposed view") {
    Doc d = doc("4/4", 1);
    set_transposition(d, -1, -2);
    Session s(d.score);
    CHECK(s.cmd("input.start", {{"concertView", "off"}}));
    CHECK(s.script("d4 E") == 0);
    const std::string text = in::describe_selection(s.selection, s.score(), false);
    CHECK(text.find("written E5 (sounds D5)") != std::string::npos);
}

TEST_CASE("SPEC-021-R-027 start positions: selection, range, default") {
    Doc d = doc("4/4", 2, 2);
    Session s(d.score);
    CHECK(s.script("start d8 C D") == 0);
    CHECK(s.cmd("input.stop"));
    CHECK_FALSE(s.data().active);
    // Starting from a selected eighth: its onset, voice and value.
    const Id second = s.selection.ids.front();
    s.selection = in::select_single(second);
    CHECK(s.cmd("input.start"));
    CHECK(s.data().offset == R(1, 8));
    CHECK(s.data().duration == NoteValue{BaseValue::eighth, 0});
    // From a range on staff 2, bar 2.
    Selection r;
    r.kind = SelectionKind::range;
    r.flow = d.flow;
    r.start = RangeEnd{d.bars[1], R(0)};
    r.end = RangeEnd{d.bars[1], R(1)};
    r.staves = {d.staves[1]};
    s.selection = r;
    CHECK(s.cmd("input.start"));
    CHECK(s.data().staff == d.staves[1]);
    CHECK(s.data().bar == d.bars[1]);
    CHECK(s.data().voice == 1);
}

TEST_CASE("SPEC-021-R-028 caret movement changes no document") {
    Doc d = doc("4/4", 2, 2);
    Session s(d.score);
    CHECK(s.script("start d4 C D E F") == 0);
    const std::string before = Harness::dump_of(s.score());
    CHECK(s.script("< < >> << _ ^ > <") == 0);
    CHECK(Harness::dump_of(s.score()) == before);
    CHECK(s.script("_") == 0);
    CHECK(s.data().staff == d.staves[1]);
    CHECK(s.script("^") == 0);
    CHECK(s.data().staff == d.staves[0]);
}

TEST_CASE("SPEC-021-R-030 overwriting part of a tuplet fails; the whole tuplet may be replaced") {
    Doc d = doc("4/4", 1);
    Session s(d.score);
    // A quarter triplet on beats 2-3, then a half from beat 1 would cut it.
    CHECK(s.script("start d4 > d2 3:2 C D E <<") == 0);
    CHECK(music(d, s.score()) == "4r 3:2[4C5 4D5 4E5] 4r");
    const std::string before = Harness::dump_of(s.score());
    CHECK(s.key("d2"));
    CHECK_FALSE(s.key("F"));
    CHECK(s.last_failure.reason == Reason::splits_atomic);
    CHECK(Harness::dump_of(s.score()) == before);
    // A whole note covers it entirely: allowed.
    CHECK(s.script("d1 G") == 0);
    CHECK(music(d, s.score()) == "1G5");
}

TEST_CASE("SPEC-021-R-031 entering on a bar rest") {
    Doc d = doc("3/4", 1);
    CHECK(music(d, d.score) == "R");
    Session s(d.score);
    CHECK(s.script("start d4 > C") == 0);
    CHECK(music(d, s.score()) == "4r 4C5 4r");
}

TEST_CASE("SPEC-021-R-038 a pitch change re-pitches the whole tie chain") {
    Doc d = doc("4/4", 2);
    Session s(d.score);
    CHECK(s.script("start d2. C d2 C") == 0);
    // tie the two with the tie command on the first
    Session t(d.score);
    CHECK(t.script("start d2. C ~ d2 C") == 0);
    CHECK(t.script("s+") == 0); // acts on the last entered: the chain
    CHECK(music(d, t.score()) == "2.C#5~ 4C#5~ | 4C#5 4r 2r");
}

TEST_CASE("SPEC-021-R-232 a pitch change resets the accidental display override") {
    Doc d = doc("4/4", 1);
    Session s(d.score);
    CHECK(s.script("start d1 C") == 0);
    const Id note = s.data().last_note;
    Score sc = s.score();
    auto set = make_set(sc, note, Property::note_accidental, AccidentalDisplay::force_show).value();
    CommitRequest req;
    req.transaction.primitives = {set};
    req.name = StepName{"x", {}};
    auto r = s.run->editor->commit(std::move(req));
    REQUIRE(r);
    CHECK(s.script("s+") == 0);
    const auto& nd = std::get<NoteData>(s.score().find(note)->data);
    CHECK(nd.accidental == AccidentalDisplay::automatic);
    CHECK(pitch_name(nd.pitch) == "C#5");
}

TEST_CASE("SPEC-021-R-045 tie command on a selection: same voice, then other voices; X-NO-TARGET") {
    Doc d = doc("4/4", 1);
    Session s(d.score);
    CHECK(s.script("start d2 C C") == 0);
    CHECK(s.cmd("input.stop"));
    const Score sc = s.score();
    const auto items = sc.children(sc.children(cell_of(d, sc, 0, 0), Slot::cell_voices).front(), Slot::voice_items);
    s.selection = in::select_single(items[0]);
    CHECK(s.cmd("note.tie"));
    CHECK(music(d, s.score()) == "2C5~ 2C5");
    s.selection = in::select_single(items[1]);
    CHECK_FALSE(s.cmd("note.tie"));
    CHECK(s.last_failure.reason == Reason::no_target);
    CHECK_FALSE(message(s.last_failure).empty());
}

TEST_CASE("SPEC-021-R-047 laissez vibrer") {
    Doc d = doc("4/4", 1);
    Session s(d.score);
    CHECK(s.script("start d1 C") == 0);
    CHECK(s.cmd("note.laissezVibrer"));
    CHECK(std::get<NoteData>(s.score().find(s.data().last_note)->data).laissez_vibrer);
}

TEST_CASE("SPEC-021-R-049 the repair stage removes ties whose ends no longer meet") {
    Doc d = doc("4/4", 1);
    Session s(d.score);
    CHECK(s.script("start d2 C ~ C") == 0);
    CHECK(music(d, s.score()) == "2C5~ 2C5");
    const Score before = s.score();
    const Id second = s.data().last_note;
    // A change of the target's pitch alone (as another command might make).
    std::vector<Primitive> ps{make_set(before, second, Property::note_pitch, pitch("D5")).value()};
    Score mid = before;
    apply_all_to(mid, ps);
    std::map<std::string, std::string> none;
    InputState is;
    Selection sel;
    CommandContext cc{before, sel, is, none, none};
    StageContext sc{before, mid, cc};
    REQUIRE(in::tie_repair_stage()(sc, ps));
    REQUIRE(ps.size() == 2);
    Score out = before;
    apply_all_to(out, ps);
    must_be_valid(out);
    CHECK(music(d, out) == "2C5 2D5");
}

TEST_CASE("SPEC-021-R-054 grace.add on a selected event; after side") {
    Doc d = doc("4/4", 1);
    Session s(d.score);
    CHECK(s.script("start d1 C") == 0);
    CHECK(s.cmd("input.stop"));
    s.selection = in::select_single(s.data().last_event);
    CHECK(s.cmd("grace.add", {{"pitches", "D5,F5"}, {"position", "after"}, {"value", "16"}}));
    CHECK(music(d, s.score()) == "1C5a(16D5,F5)");
}

TEST_CASE("SPEC-021-R-055 turning a note with a grace group into a rest moves the group") {
    Doc d = doc("4/4", 1);
    Session s(d.score);
    CHECK(s.script("start d2 C D < < g8 E g-") == 0);
    CHECK(music(d, s.score()) == "g(8E5)2C5 2D5");
    CHECK(s.cmd("input.stop"));
    const Score sc = s.score();
    const auto items = sc.children(sc.children(cell_of(d, sc, 0, 0), Slot::cell_voices).front(), Slot::voice_items);
    s.selection = in::select_single(items[0]);
    CHECK(s.cmd("rest.turnInto"));
    CHECK(music(d, s.score()) == "2r g(8E5)2D5");
}

TEST_CASE("SPEC-021-R-065 turn into rest keeps the event's ID; rest position") {
    Doc d = doc("4/4", 1);
    Session s(d.score);
    CHECK(s.script("start d2 C D") == 0);
    const Id ev = s.data().last_event;
    CHECK(s.cmd("input.stop"));
    s.selection = in::select_single(ev);
    CHECK(s.cmd("rest.turnInto"));
    CHECK(music(d, s.score()) == "2C5 2r");
    CHECK(s.score().find(ev) != nullptr);
    CHECK(s.cmd("rest.move", {{"steps", "2"}}));
    CHECK(std::get<EventData>(s.score().find(ev)->data).rest_position == std::optional<std::int64_t>(2));
    CHECK(s.cmd("rest.resetPosition"));
    CHECK_FALSE(std::get<EventData>(s.score().find(ev)->data).rest_position);
    // Both rests: the bar becomes a bar rest (R-065).
    const Score sc = s.score();
    const auto items = sc.children(sc.children(cell_of(d, sc, 0, 0), Slot::cell_voices).front(), Slot::voice_items);
    s.selection = in::select_single(items[0]);
    CHECK(s.cmd("rest.turnInto"));
    CHECK(music(d, s.score()) == "R");
}

TEST_CASE("SPEC-021-R-064 percussion up and down by staff position; cycle at one position") {
    Doc d = doc("4/4", 1);
    const Kit k = make_percussion(d);
    Session s(d.score);
    CHECK(s.script("start d1 pS") == 0);
    const Id note = s.data().last_note;
    CHECK(s.script("s+") == 0);
    CHECK(std::get<NoteData>(s.score().find(note)->data).component == k.hat);
    CHECK(s.script("a-") == 0);
    CHECK(std::get<NoteData>(s.score().find(note)->data).component == k.snare);
    CHECK(s.cmd("percussion.cycle"));
    CHECK(std::get<NoteData>(s.score().find(note)->data).component == k.tom);
    CHECK(s.script("s-") == 0);
    CHECK(std::get<NoteData>(s.score().find(note)->data).component == k.kick);
}

TEST_CASE("SPEC-021-R-011 R-229 failure messages: location, no IDs, no technical terms") {
    Doc d = doc("4/4", 1);
    Session s(d.score);
    CHECK(s.script("start d1 C") == 0);
    CHECK_FALSE(s.key("D")); // the end of the flow
    REQUIRE(s.last_failure.location);
    CHECK(s.last_failure.location->bar == "1");
    CHECK(s.last_failure.location->staff == "Piano");
    const std::string text = message(s.last_failure);
    for (const char* bad : {"transaction", "primitive", " ID", "voice stream", "fragment", "segment"})
        CHECK(text.find(bad) == std::string::npos);
    CHECK_FALSE(s.key("v9"));
    CHECK(s.last_failure.reason == Reason::voice_limit);
}

TEST_CASE("SPEC-021-R-201 note entry emits only the listed primitive kinds") {
    Doc d = doc("4/4", 2);
    Session s(d.score);
    CHECK(s.script("start d2. C d2 D") == 0);
    // Every history step of note entry holds ReplaceItems, Set, Create,
    // Delete or AllocateIds only (no Move outside insert mode).
    const auto& h = s.run->editor->history();
    std::size_t steps = 0;
    for (NodeNumber n = h.current(); n != no_node && h.node(n); n = h.node(n)->parent) {
        if (!h.node(n)->step) continue;
        ++steps;
        for (const Primitive& p : *h.node(n)->step->primitives) {
            CHECK_FALSE(std::holds_alternative<MovePrimitive>(p));
        }
    }
    CHECK(steps == 2);
}

TEST_CASE("SPEC-021-R-231 insert mode moves kept events between cells with Move") {
    Doc d = doc("4/4", 2);
    Session s(d.score);
    CHECK(s.script("start d4 C D E F") == 0);
    const Score before = s.score();
    const auto items = before.children(before.children(cell_of(d, before, 0, 0), Slot::cell_voices).front(), Slot::voice_items);
    const Id f_event = items[3];
    CHECK(s.script("<< ins G") == 0);
    CHECK(music(d, s.score()) == "4G5 4C5 4D5 4E5 | 4F5 4r 2r");
    // F keeps its ID in bar 2.
    const Score now = s.score();
    const auto bar2 = now.children(now.children(cell_of(d, now, 0, 1), Slot::cell_voices).front(), Slot::voice_items);
    CHECK(bar2.front() == f_event);
    // Undo restores exactly.
    REQUIRE(s.run->editor->undo());
    CHECK(Harness::dump_of(s.score()) == Harness::dump_of(before));
}

TEST_CASE("SPEC-021-R-032 insertScope staff shifts every voice of the staff") {
    Doc d = doc("4/4", 2);
    Session s(d.score);
    s.prefs = {{"insertScope", "staff"}};
    CHECK(s.script("start d4 C D E F << v2 d2 A G << v1 ins d4 B") == 0);
    CHECK(music(d, s.score(), 0, 1) == "4B5 4C5 4D5 4E5 | 4F5 4r 2r");
    CHECK(music(d, s.score(), 0, 2) == "4r 2A5 4G5~ | 4G5 4r 2r");
}

TEST_CASE("SPEC-021-INV-12 profiles differ only by preferences") {
    Doc d = doc("4/4", 1);
    const char* script = "start d4 C D # E F";
    Session a(d.score), b(d.score);
    a.prefs = {{"accidentalTarget", "next"}};
    b.prefs = {{"accidentalTarget", "next"}, {"playNoteOnEntry", "off"}};
    a.script(script);
    b.script(script);
    CHECK(Harness::dump_of(a.score()) == Harness::dump_of(b.score()));
}

TEST_CASE("SPEC-021-R-048 tie into a later ending") {
    Doc d = doc("4/4", 3);
    // Bar 1 ends with a whole C5; the 1st ending is bar 2, the 2nd bar 3.
    auto volta = [&](std::size_t bar, std::int64_t ending) {
        SpannerData sd;
        Volta v;
        v.endings = {ending};
        sd.content = v;
        sd.scope = SpannerScope::system;
        sd.ends.kind = AnchorKind::time;
        sd.ends.start.position = Anchor{d.bars[bar], R(0), 0};
        sd.ends.end.position = Anchor{d.bars[bar], R(1), 0};
        const Id id = Id::from_value(d.score.allocator().next_value());
        apply_all_to(d.score, {AllocateIdsPrimitive{1}});
        apply_all_to(d.score, {CreatePrimitive{d.flow, Slot::flow_spanners, d.score.children(d.flow, Slot::flow_spanners).size(),
                                               {{id, d.flow, Slot::flow_spanners, sd}}}});
    };
    volta(1, 1);
    volta(2, 2);
    apply_all_to(d.score, {make_set(d.score, d.bars[1], Property::bar_end_repeat, std::optional<EndRepeat>(EndRepeat{})).value()});
    must_be_valid(d.score);
    Session s(d.score);
    CHECK(s.script("start d1 C C C") == 0);
    // The note at the start of the 2nd ending.
    const Id third = s.data().last_note;
    CHECK(s.cmd("note.tieIntoEnding"));
    CHECK(std::get<NoteData>(s.score().find(third)->data).tie_from_elsewhere);
    must_be_valid(s.score());
    // In the 1st ending: refused.
    CHECK(s.script("< <") == 0);
    CHECK(s.script("D") == 0);
    CHECK_FALSE(s.cmd("note.tieIntoEnding"));
    CHECK(s.last_failure.reason == Reason::no_target);
}
