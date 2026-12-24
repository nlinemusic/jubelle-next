// Note input: the input state's encoding (SPEC-021-R-026) and the input
// preferences (R-060), T-M02-03.
#include "jubelle/editing/note_input.h"

#include <charconv>
#include <sstream>

namespace jubelle::editing::input {

namespace {

bool on_off(const std::string& v, bool& out) {
    if (v == "on" || v == "yes" || v == "true") {
        out = true;
        return true;
    }
    if (v == "off" || v == "no" || v == "false") {
        out = false;
        return true;
    }
    return false;
}

bool to_int(const std::string& s, std::int64_t& out) {
    if (s.empty()) return false;
    const char* b = s.data();
    const char* e = s.data() + s.size();
    auto r = std::from_chars(b, e, out);
    return r.ec == std::errc() && r.ptr == e;
}

bool to_uint(const std::string& s, std::uint64_t& out) {
    if (s.empty()) return false;
    const char* b = s.data();
    const char* e = s.data() + s.size();
    auto r = std::from_chars(b, e, out);
    return r.ec == std::errc() && r.ptr == e;
}

std::vector<std::string> split(const std::string& s, char sep) {
    std::vector<std::string> out;
    if (s.empty()) return out;
    std::size_t at = 0;
    for (;;) {
        const auto next = s.find(sep, at);
        out.push_back(s.substr(at, next == std::string::npos ? std::string::npos : next - at));
        if (next == std::string::npos) break;
        at = next + 1;
    }
    return out;
}

std::string rat_text(Rational r) { return std::to_string(r.num()) + "/" + std::to_string(r.den()); }
bool rat_parse(const std::string& s, Rational& out) {
    const auto parts = split(s, '/');
    std::int64_t n = 0, d = 0;
    if (parts.size() != 2 || !to_int(parts[0], n) || !to_int(parts[1], d)) return false;
    auto r = Rational::make(n, d);
    if (!r) return false;
    out = *r;
    return true;
}

std::string id_text(Id id) { return std::to_string(id.value()); }
bool id_parse(const std::string& s, Id& out) {
    std::uint64_t v = 0;
    if (!to_uint(s, v)) return false;
    out = Id::from_value(v);
    return true;
}

std::string value_text(model::NoteValue v) {
    return std::to_string(static_cast<int>(v.base)) + "." + std::to_string(v.dots);
}
bool value_parse(const std::string& s, model::NoteValue& out) {
    const auto parts = split(s, '.');
    std::int64_t b = 0, d = 0;
    if (parts.size() != 2 || !to_int(parts[0], b) || !to_int(parts[1], d)) return false;
    if (b < 0 || b > static_cast<int>(core::BaseValue::n1024th) || d < 0 || d > 4) return false;
    out = model::NoteValue{static_cast<core::BaseValue>(b), d};
    return true;
}

std::string pitch_text(const model::SpelledPitch& p) {
    return std::to_string(static_cast<int>(p.letter())) + "," + rat_text(p.alteration()) + "," +
           std::to_string(p.octave());
}
bool pitch_parse(const std::string& s, model::SpelledPitch& out) {
    const auto parts = split(s, ',');
    std::int64_t l = 0, o = 0;
    Rational a;
    if (parts.size() != 3 || !to_int(parts[0], l) || l < 0 || l > 6 || !rat_parse(parts[1], a) || !to_int(parts[2], o))
        return false;
    if (o < -100 || o > 100) return false;
    auto p = model::SpelledPitch::make(static_cast<model::Letter>(l), a, static_cast<std::int32_t>(o));
    if (!p) return false;
    out = *p;
    return true;
}

template <class T, class F>
std::string list_text(const std::vector<T>& v, F&& f) {
    std::string out;
    for (std::size_t i = 0; i < v.size(); ++i) {
        if (i) out += ',';
        out += f(v[i]);
    }
    return out;
}

} // namespace

Preferences Preferences::from_preferences(const std::map<std::string, std::string>& prefs) {
    Preferences p;
    auto get = [&](const char* key) -> const std::string* {
        auto it = prefs.find(key);
        return it == prefs.end() ? nullptr : &it->second;
    };
    if (const auto* v = get("accidentalTarget")) {
        if (*v == "last") p.accidental_target_last = true;
        else if (*v == "next") p.accidental_target_last = false;
    }
    if (const auto* v = get("durationKeyFirst")) on_off(*v, p.duration_key_first);
    if (const auto* v = get("spaceEntersRest")) on_off(*v, p.space_enters_rest);
    if (const auto* v = get("letterUsesBarAccidentals")) on_off(*v, p.letter_uses_bar_accidentals);
    if (const auto* v = get("secondaryVoiceFill")) {
        if (*v == "spaces") p.secondary_fill_spaces = true;
        else if (*v == "rests") p.secondary_fill_spaces = false;
    }
    if (const auto* v = get("insertScope")) {
        if (*v == "voice") p.insert_scope = InsertScope::voice;
        else if (*v == "staff") p.insert_scope = InsertScope::staff;
        else if (*v == "selected" || *v == "selected staves") p.insert_scope = InsertScope::selected_staves;
    }
    if (const auto* v = get("autoAdvanceAfterChordAdd")) on_off(*v, p.auto_advance_after_chord_add);
    if (const auto* v = get("restEntryKeepsCaret")) on_off(*v, p.rest_entry_keeps_caret);
    if (const auto* v = get("midiChordWindowMs")) {
        std::int64_t ms = 0;
        if (to_int(*v, ms) && ms >= 0 && ms <= 200) p.midi_chord_window_ms = ms;
    }
    if (const auto* v = get("playNoteOnEntry")) on_off(*v, p.play_note_on_entry);
    if (const auto* v = get("tieExtendsInInput")) on_off(*v, p.tie_extends_in_input);
    if (const auto* v = get("appendBarsAtEnd")) {
        if (*v == "ask") p.append_bars_at_end = AppendBars::ask;
        else if (*v == "always") p.append_bars_at_end = AppendBars::always;
        else if (*v == "never") p.append_bars_at_end = AppendBars::never;
    }
    return p;
}

std::string encode(const InputData& d) {
    std::ostringstream o;
    o << "v=1\n";
    o << "active=" << (d.active ? 1 : 0) << "\n";
    o << "mode=" << static_cast<int>(d.mode) << "\n";
    o << "flow=" << id_text(d.flow) << "\nstaff=" << id_text(d.staff) << "\nvoice=" << d.voice << "\n";
    o << "bar=" << id_text(d.bar) << "\noffset=" << rat_text(d.offset) << "\n";
    o << "tuplets=" << list_text(d.tuplets, id_text) << "\n";
    o << "duration=" << value_text(d.duration) << "\n";
    if (d.grace)
        o << "grace=" << static_cast<int>(d.grace->position) << "," << static_cast<int>(d.grace->kind) << ","
          << value_text(d.grace->value) << "\n";
    o << "chord=" << (d.chord ? 1 : 0) << "\n";
    if (d.pending_accidental) o << "acc=" << rat_text(*d.pending_accidental) << "\n";
    o << "tie=" << (d.pending_tie ? 1 : 0) << "\nrest=" << (d.pending_rest ? 1 : 0) << "\n";
    if (d.pending_dots) o << "dots=" << *d.pending_dots << "\n";
    o << "arts=" << list_text(d.pending_articulations, [](const std::string& s) { return s; }) << "\n";
    o << "spanners=" << list_text(d.open_spanners, id_text) << "\n";
    if (d.octave_reference) o << "ref=" << pitch_text(*d.octave_reference) << "\n";
    o << "last=" << id_text(d.last_event) << "\nlastnote=" << id_text(d.last_note) << "\n";
    o << "chosen=" << (d.voice_chosen ? 1 : 0) << "\n";
    auto num = [](std::int64_t v) { return std::to_string(v); };
    o << "held=" << list_text(d.midi_held, num) << "\nmchord=" << list_text(d.midi_chord, num) << "\n";
    o << "concert=" << (d.concert_view ? 1 : 0) << "\n";
    return o.str();
}

std::optional<InputData> decode(const std::string& text) {
    InputData d;
    std::istringstream in(text);
    std::string line;
    bool version = false;
    auto flag = [](const std::string& v, bool& out) {
        if (v == "1") out = true;
        else if (v == "0") out = false;
        else return false;
        return true;
    };
    while (std::getline(in, line)) {
        const auto eq = line.find('=');
        if (eq == std::string::npos) return std::nullopt;
        const std::string k = line.substr(0, eq), v = line.substr(eq + 1);
        std::int64_t n = 0;
        bool ok = true;
        if (k == "v") version = v == "1";
        else if (k == "active") ok = flag(v, d.active);
        else if (k == "mode") {
            ok = to_int(v, n) && n >= 0 && n <= 3;
            d.mode = static_cast<Mode>(n);
        } else if (k == "flow") ok = id_parse(v, d.flow);
        else if (k == "staff") ok = id_parse(v, d.staff);
        else if (k == "voice") ok = to_int(v, d.voice) && d.voice >= 1 && d.voice <= 8;
        else if (k == "bar") ok = id_parse(v, d.bar);
        else if (k == "offset") ok = rat_parse(v, d.offset);
        else if (k == "tuplets") {
            for (const auto& s : split(v, ',')) {
                Id id;
                ok = ok && id_parse(s, id);
                d.tuplets.push_back(id);
            }
        } else if (k == "duration") ok = value_parse(v, d.duration);
        else if (k == "grace") {
            const auto parts = split(v, ',');
            std::int64_t a = 0, b = 0;
            GraceMode g;
            ok = parts.size() == 3 && to_int(parts[0], a) && a >= 0 && a <= 1 && to_int(parts[1], b) && b >= 0 &&
                 b <= 1 && value_parse(parts[2], g.value);
            g.position = static_cast<model::GracePosition>(a);
            g.kind = static_cast<model::GraceKind>(b);
            d.grace = g;
        } else if (k == "chord") ok = flag(v, d.chord);
        else if (k == "acc") {
            Rational r;
            ok = rat_parse(v, r);
            d.pending_accidental = r;
        } else if (k == "tie") ok = flag(v, d.pending_tie);
        else if (k == "rest") ok = flag(v, d.pending_rest);
        else if (k == "dots") {
            ok = to_int(v, n) && n >= 0 && n <= 4;
            d.pending_dots = n;
        } else if (k == "arts") d.pending_articulations = split(v, ',');
        else if (k == "spanners") {
            for (const auto& s : split(v, ',')) {
                Id id;
                ok = ok && id_parse(s, id);
                d.open_spanners.push_back(id);
            }
        } else if (k == "ref") {
            model::SpelledPitch p;
            ok = pitch_parse(v, p);
            d.octave_reference = p;
        } else if (k == "last") ok = id_parse(v, d.last_event);
        else if (k == "lastnote") ok = id_parse(v, d.last_note);
        else if (k == "chosen") ok = flag(v, d.voice_chosen);
        else if (k == "held" || k == "mchord") {
            auto& list = k == "held" ? d.midi_held : d.midi_chord;
            for (const auto& s : split(v, ',')) {
                ok = ok && to_int(s, n) && n >= 0 && n <= 127;
                list.push_back(n);
            }
        } else if (k == "concert") ok = flag(v, d.concert_view);
        if (!ok) return std::nullopt;
    }
    if (!version) return std::nullopt;
    return d;
}

InputState to_state(const InputData& data) {
    InputState s;
    s.note_input = data.active;
    s.state = encode(data);
    return s;
}

InputData from_state(const InputState& state) {
    if (state.state.empty()) return InputData{};
    auto d = decode(state.state);
    return d ? *d : InputData{};
}

} // namespace jubelle::editing::input
