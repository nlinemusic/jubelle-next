// Test support for note input (T-M02-03): an editor with the note-input
// commands and stages, a key-press session driver with a compact script,
// and a printer of a voice with pitches, ties, tuplets and grace notes.
//
// Script tokens (one key press each, separated by spaces):
//   start            input.start (no selection: first bar, first staff)
//   d4 d8. d16 d2    input.duration (value with dots)
//   C D# Eb F        note.enterPitch letter (an accidental before the letter
//                    is pressed first as note.accidental: "#C" = sharp, C)
//   +E               note.enterPitch letter E with chord = on
//   r                note.enterRest
//   # b n x bb       note.accidental 1 / -1 / 0 / 2 / -2
//   v1 .. v8         input.voice
//   t                note.tie
//   ~                input.pendingTie
//   3:2              tuplet.create actual normal
//   g8 g-            input.grace (before, acciaccatura, eighth) / off
//   o+ o-            note.octave up / down
//   s+ s-            note.semitone up / down
//   a+ a-            note.diatonic up / down
//   i3 i-3           note.addInterval number (above / below)
//   ins ovr rep      input.mode insert / overwrite / repitch
//   > <              input.next / input.previous
//   >> <<            input.nextBar / input.previousBar
//   ^ _              input.previousStaff / input.nextStaff
//   m60 m60.         midi.noteOn / midi.noteOff
//   k64              note.enterMidiPitch
//   pX               note.enterComponent letter X
#pragma once

#include "rhythm_support.h"

#include "jubelle/editing/command.h"
#include "jubelle/editing/note_input.h"

#include <memory>
#include <sstream>

namespace itest {

using namespace rtest;
namespace in = jubelle::editing::input;

struct Run {
    NullServices services;
    ManualClock clock;
    std::unique_ptr<ModelDocument> document;
    std::unique_ptr<ModelDocumentPort> port;
    std::unique_ptr<Editor> editor;
    explicit Run(const Score& s) {
        document = ModelDocument::create(s, services).value();
        port = std::make_unique<ModelDocumentPort>(*document);
        EditorOptions o;
        o.assert_on_move_failure = false;
        o.min_budget = 0;
        editor = std::make_unique<Editor>(*port, clock, o);
    }
    ~Run() {
        editor.reset();
        port.reset();
        document->close();
        while (document->backlog()) document->collect();
    }
    Run(const Run&) = delete;
    Run& operator=(const Run&) = delete;
    Score score() { return document->acquire({1, 0})->score; }
};

struct Session {
    std::unique_ptr<Run> run;
    CommandRegistry registry;
    std::unique_ptr<Pipeline> pipeline;
    InputState input;
    Selection selection;
    std::map<std::string, std::string> prefs;
    std::vector<std::string> messages;
    CommandFailure last_failure;
    int failures = 0;

    explicit Session(const Score& s) {
        run = std::make_unique<Run>(s);
        require(static_cast<bool>(in::register_commands(registry)), "register");
        require(static_cast<bool>(registry.add(rh::regroup_command())), "regroup");
        pipeline = std::make_unique<Pipeline>(registry, *run->editor, in::stages());
    }
    ~Session() { pipeline.reset(); }

    // Runs one command; on success the input state and selection follow.
    bool cmd(const std::string& id, std::map<std::string, std::string> params = {}) {
        auto r = pipeline->run(id, selection, input, std::move(params), prefs);
        if (!r) {
            last_failure = r.error();
            ++failures;
            return false;
        }
        input = r->input;
        selection = r->selection;
        for (const auto& m : r->messages) messages.push_back(m.key);
        return true;
    }

    bool key(const std::string& tok) {
        auto value_of = [](const std::string& t) {
            std::string v = t;
            std::size_t dots = 0;
            while (!v.empty() && v.back() == '.') v.pop_back(), ++dots;
            return std::make_pair(v, std::to_string(dots));
        };
        if (tok == "start") return cmd("input.start");
        if (tok == "r") return cmd("note.enterRest");
        if (tok == "#") return cmd("note.accidental", {{"alteration", "1"}});
        if (tok == "b") return cmd("note.accidental", {{"alteration", "-1"}});
        if (tok == "n") return cmd("note.accidental", {{"alteration", "0"}});
        if (tok == "x") return cmd("note.accidental", {{"alteration", "2"}});
        if (tok == "bb") return cmd("note.accidental", {{"alteration", "-2"}});
        if (tok == "t") return cmd("note.tie");
        if (tok == "~") return cmd("input.pendingTie");
        if (tok == "g-") return cmd("input.grace", {{"position", "off"}});
        if (tok == "o+") return cmd("note.octave", {{"direction", "up"}});
        if (tok == "o-") return cmd("note.octave", {{"direction", "down"}});
        if (tok == "s+") return cmd("note.semitone", {{"direction", "up"}});
        if (tok == "s-") return cmd("note.semitone", {{"direction", "down"}});
        if (tok == "a+") return cmd("note.diatonic", {{"direction", "up"}});
        if (tok == "a-") return cmd("note.diatonic", {{"direction", "down"}});
        if (tok == "ins") return cmd("input.mode", {{"mode", "insert"}});
        if (tok == "ovr") return cmd("input.mode", {{"mode", "overwrite"}});
        if (tok == "rep") return cmd("input.mode", {{"mode", "repitch"}});
        if (tok == ">") return cmd("input.next");
        if (tok == "<") return cmd("input.previous");
        if (tok == ">>") return cmd("input.nextBar");
        if (tok == "<<") return cmd("input.previousBar");
        if (tok == "^") return cmd("input.previousStaff");
        if (tok == "_") return cmd("input.nextStaff");
        if (tok[0] == 'd') {
            auto [v, dots] = value_of(tok.substr(1));
            return cmd("input.duration", {{"value", v}, {"dots", dots}});
        }
        if (tok[0] == 'v') return cmd("input.voice", {{"voice", tok.substr(1)}});
        if (tok[0] == 'g') return cmd("input.grace", {{"position", "before"}, {"value", tok.substr(1)}});
        if (tok[0] == 'i') {
            const bool below = tok[1] == '-';
            return cmd("note.addInterval", {{"number", tok.substr(below ? 2 : 1)}, {"direction", below ? "below" : "above"}});
        }
        if (tok[0] == 'm') {
            const bool off = tok.back() == '.';
            return cmd(off ? "midi.noteOff" : "midi.noteOn", {{"note", tok.substr(1, tok.size() - 1 - (off ? 1 : 0))}});
        }
        if (tok[0] == 'k') return cmd("note.enterMidiPitch", {{"note", tok.substr(1)}});
        if (tok[0] == 'p') return cmd("note.enterComponent", {{"letter", tok.substr(1)}});
        if (tok.find(':') != std::string::npos) {
            const auto c = tok.find(':');
            return cmd("tuplet.create", {{"actual", tok.substr(0, c)}, {"normal", tok.substr(c + 1)}});
        }
        std::string letter = tok;
        bool chord = false;
        if (letter[0] == '+') {
            chord = true;
            letter = letter.substr(1);
        }
        if (letter.size() >= 2 && (letter.back() == '#' || letter.back() == 'b')) {
            if (!cmd("note.accidental", {{"alteration", letter.back() == '#' ? "1" : "-1"}})) return false;
            letter.pop_back();
        }
        if (letter.size() >= 2 && letter[0] == '#') {
            if (!cmd("note.accidental", {{"alteration", "1"}})) return false;
            letter = letter.substr(1);
        }
        return cmd("note.enterPitch", {{"letter", letter}, {"chord", chord ? "on" : "off"}});
    }

    // Runs a script; returns the number of refused key presses.
    int script(const std::string& text) {
        std::stringstream ss(text);
        int refused = 0;
        for (std::string t; ss >> t;)
            if (!key(t)) ++refused;
        return refused;
    }

    in::InputData data() const { return in::from_state(input); }
    Score score() { return run->score(); }
};

inline std::string pitch_name(const SpelledPitch& p) {
    std::string out(1, "CDEFGAB"[static_cast<int>(p.letter())]);
    const auto a = p.alteration();
    for (std::int64_t i = 0; i < a.num() / a.den(); ++i) out += '#';
    for (std::int64_t i = 0; i < -a.num() / a.den(); ++i) out += 'b';
    return out + std::to_string(p.octave());
}

inline std::string show_with_pitches(const Score& s, const std::vector<Id>& items);

inline std::string show_event(const Score& s, Id item) {
    const Object* o = s.find(item);
    if (const auto* t = std::get_if<TupletData>(&o->data))
        return std::to_string(t->actual) + ":" + std::to_string(t->normal) + "[" + show_with_pitches(s, t->items) + "]";
    const auto& e = std::get<EventData>(o->data);
    if (e.bar_rest) return "R";
    std::string out;
    for (Id g : e.grace_groups) {
        const auto& gd = std::get<GraceGroupData>(s.find(g)->data);
        if (gd.position == GracePosition::before) out += "g(" + show_with_pitches(s, gd.events) + ")";
    }
    out += value_text(e.value.base, e.value.dots);
    if (e.variant == EventVariant::rest) out += "r";
    else if (e.variant == EventVariant::space) out += "s";
    else {
        bool first = true, tied = !e.notes.empty();
        for (Id n : e.notes) {
            const auto& nd = std::get<NoteData>(s.find(n)->data);
            out += (first ? "" : ",");
            first = false;
            if (nd.kind == PitchKind::unpitched) out += "x";
            else out += pitch_name(nd.pitch);
            if (!nd.tie_target.is_valid()) tied = false;
        }
        if (tied) out += "~";
    }
    for (Id g : e.grace_groups) {
        const auto& gd = std::get<GraceGroupData>(s.find(g)->data);
        if (gd.position == GracePosition::after) out += "a(" + show_with_pitches(s, gd.events) + ")";
    }
    return out;
}

inline std::string show_with_pitches(const Score& s, const std::vector<Id>& items) {
    std::string out;
    for (Id item : items) {
        if (!out.empty()) out += ' ';
        out += show_event(s, item);
    }
    return out;
}

// The voice, bar by bar ("R" for a bar rest, "-" for an absent voice).
inline std::string music(const Doc& d, const Score& s, std::size_t staff = 0, std::int64_t voice = 1) {
    std::string out;
    // Bars may have been appended: read the flow's bars.
    const auto bars = s.children(d.flow, Slot::flow_bars);
    for (std::size_t b = 0; b < bars.size(); ++b) {
        if (b) out += " | ";
        Id cell, v;
        for (Id c : s.children(d.timelines[staff], Slot::timeline_cells))
            if (std::get<CellData>(s.find(c)->data).bar == bars[b]) cell = c;
        if (cell.is_valid())
            for (Id x : s.children(cell, Slot::cell_voices))
                if (std::get<VoiceData>(s.find(x)->data).number == voice) v = x;
        if (!v.is_valid()) {
            out += voice == 1 ? "R" : "-";
            continue;
        }
        const auto items = s.children(v, Slot::voice_items);
        out += show_with_pitches(s, {items.begin(), items.end()});
    }
    return out;
}

// Sets the global key at the flow start (fifths).
inline void set_key(Doc& d, std::int64_t fifths) {
    const Id key = d.score.children(d.flow, Slot::flow_key_changes).front();
    KeySignature k;
    k.fifths = fifths;
    apply_all_to(d.score, {make_set(d.score, key, Property::key_value, k).value()});
}

// Makes the instrument transposing (concert = written + interval).
inline void set_transposition(Doc& d, std::int64_t steps, std::int64_t semitones) {
    apply_all_to(d.score, {make_set(d.score, d.instrument, Property::instrument_transposition,
                                    SpelledInterval::make(steps, R(semitones)))
                               .value()});
}

// A drum kit (kick F on position -4 voice 2, snare S on 1 voice 1, hi-hat H
// on 5 voice 1, a second component T at position 1) on staff 0.
struct Kit {
    Id kit, kick, snare, hat, tom;
};
inline Kit make_percussion(Doc& d) {
    Kit k;
    k.kit = Id::from_value(d.score.allocator().next_value());
    apply_all_to(d.score, {AllocateIdsPrimitive{5}});
    k.kick = Id::from_value(k.kit.value() + 1);
    k.snare = Id::from_value(k.kit.value() + 2);
    k.hat = Id::from_value(k.kit.value() + 3);
    k.tom = Id::from_value(k.kit.value() + 4);
    DrumKitData kd;
    kd.components = {k.kick, k.snare, k.hat, k.tom};
    auto comp = [](const char* name, std::int64_t pos, std::int64_t voice, const char* key) {
        DrumComponentData c;
        c.name = name;
        c.short_name = name;
        c.staff_position = pos;
        c.default_voice = voice;
        c.shortcut = std::string(key);
        return c;
    };
    Subtree tree{{k.kit, Id(), Slot::score_drum_kits, kd},
                 {k.kick, k.kit, Slot::kit_components, comp("Kick", -4, 2, "F")},
                 {k.snare, k.kit, Slot::kit_components, comp("Snare", 1, 1, "S")},
                 {k.hat, k.kit, Slot::kit_components, comp("Hi-hat", 5, 1, "H")},
                 {k.tom, k.kit, Slot::kit_components, comp("Tom", 1, 1, "T")}};
    apply_all_to(d.score, {CreatePrimitive{Id(), Slot::score_drum_kits, d.score.children(Id(), Slot::score_drum_kits).size(), tree}});
    apply_all_to(d.score, {make_set(d.score, d.instrument, Property::instrument_drum_kit, k.kit).value()});
    StaffTypeSpec spec;
    spec.kind = StaffKind::percussion;
    for (Id st : d.staves) apply_all_to(d.score, {make_set(d.score, st, Property::staff_type, spec).value()});
    must_be_valid(d.score);
    return k;
}

} // namespace itest
