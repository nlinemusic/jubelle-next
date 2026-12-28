// jubelle_model (T-M01-06d): canonical text of attachment and spanner values
// (SPEC-001-R-208).
#include "print_internal.h"
#include "../structure/print_internal.h"

#include <type_traits>

namespace jubelle::model::detail {

namespace {

struct P {
    std::string& out;

    void raw(const char* s) { out += s; }
    void sep(const char* name) {
        out += ' ';
        out += name;
        out += '=';
    }

    void value(bool v) { out += v ? "true" : "false"; }
    void value(std::int64_t v) { out += std::to_string(v); }
    void value(const Rational& r) {
        char buf[48];
        char* end = core::to_chars(buf, buf + sizeof buf, r);
        out.append(buf, end);
    }
    void value(const std::string& s) {
        static constexpr char hex[] = "0123456789abcdef";
        out += '"';
        for (const char ch : s) {
            const auto c = static_cast<unsigned char>(ch);
            if (c == '"' || c == '\\') {
                out += '\\';
                out += ch;
            } else if (c < 0x20) {
                out += "\\x";
                out += hex[c >> 4];
                out += hex[c & 0x0Fu];
            } else {
                out += ch;
            }
        }
        out += '"';
    }
    void value(Id id) {
        if (id.is_valid()) {
            out += '#';
            out += std::to_string(id.value());
        } else {
            out += '-';
        }
    }
    void value(const Anchor& a) {
        value(a.bar);
        out += '+';
        value(a.offset);
        out += " grace ";
        value(static_cast<std::int64_t>(a.grace_slot));
    }
    void value(const SpelledPitch& p) {
        out += "CDEFGAB"[static_cast<std::size_t>(p.letter())];
        out += '(';
        value(p.alteration());
        out += ')';
        value(static_cast<std::int64_t>(p.octave()));
    }
    void value(const Clef& c) {
        out += 'e';
        value(static_cast<std::int64_t>(c.kind));
        out += " line ";
        value(static_cast<std::int64_t>(c.line));
        out += " octave ";
        value(static_cast<std::int64_t>(c.octave));
    }
    template <class E>
        requires std::is_enum_v<E>
    void value(E e) {
        out += 'e';
        value(static_cast<std::int64_t>(e));
    }
    template <class T>
    void value(const std::optional<T>& v) {
        if (v) {
            value(*v);
        } else {
            out += '-';
        }
    }
    template <class T>
    void value(const std::vector<T>& v) {
        out += '[';
        for (std::size_t i = 0; i < v.size(); ++i) {
            if (i) {
                out += ", ";
            }
            value(v[i]);
        }
        out += ']';
    }

    template <class T>
    void f(const char* name, const T& v) {
        sep(name);
        value(v);
    }

    // --- Structs ---------------------------------------------------------------------
    void value(const TextRun& r) {
        out += '{';
        value(r.kind);
        f("value", r.value);
        f("bold", r.bold);
        f("italic", r.italic);
        f("underline", r.underline);
        f("font", r.font_family);
        f("size", r.size);
        f("script", r.script);
        f("style", r.style);
        out += '}';
    }
    void value(const PlaybackParam& p) {
        value(p.id);
        out += ':';
        value(p.value);
    }
    void value(const ChordStep& s) {
        out += "CDEFGAB"[static_cast<std::size_t>(s.letter)];
        out += '(';
        value(s.alteration);
        out += ')';
    }
    void value(const ChordDegree& d) {
        value(d.degree);
        out += '(';
        value(d.alteration);
        out += ')';
    }
    void value(const ChordHarmony& h) {
        out += '{';
        f("root", h.root);
        f("quality", h.quality);
        f("quality_text", h.quality_text);
        f("extension", h.extension);
        f("alterations", h.alterations);
        f("omissions", h.omissions);
        f("additions", h.additions);
        f("bass", h.bass);
        out += '}';
    }
    void value(const StringState& s) {
        out += '{';
        value(s.kind);
        f("fret", s.fret);
        f("finger", s.finger);
        out += '}';
    }
    void value(const Barre& b) {
        out += '{';
        f("fret", b.fret);
        f("from", b.from_string);
        f("to", b.to_string);
        f("finger", b.finger);
        out += '}';
    }
    void value(const DiagramDot& d) {
        out += '{';
        f("string", d.string);
        f("fret", d.fret);
        f("shape", d.shape);
        out += '}';
    }
    void value(const GlissandoStart& g) {
        out += g.of_note ? "of_note " : "whole_notes ";
        value(g.value);
    }

    // --- Attachment contents ---------------------------------------------------------
    void content(const Articulation& a) {
        raw("articulation");
        f("kind", a.kind);
    }
    void content(const JazzArticulation& j) {
        raw("jazz");
        f("kind", j.kind);
        f("length", j.length);
        f("style", j.style);
        f("depth", j.depth);
        f("start", j.start);
        f("range", j.range);
        f("contour_length", j.contour_length);
        f("curve", j.curve);
        f("turn_speed", j.turn_speed);
        f("turn_width", j.turn_width);
        f("turn_start", j.turn_start);
    }
    void content(const Ornament& o) {
        raw("ornament");
        f("kind", o.kind);
        f("above", o.above);
        f("below", o.below);
        f("auxiliary", o.auxiliary);
        f("speed", o.speed);
        f("start", o.start);
    }
    void content(const Arpeggio& a) {
        raw("arpeggio");
        f("direction", a.direction);
    }
    void content(const BreathMark& b) {
        raw("breath");
        f("kind", b.kind);
        f("pause", b.pause);
    }
    void content(const Dynamic& d) {
        raw("dynamic");
        f("kind", d.kind);
        f("custom", d.custom_text);
        f("prefix", d.prefix);
        f("suffix", d.suffix);
        f("level_db", d.level_db);
    }
    void content(const Text& t) {
        raw("text");
        f("kind", t.kind);
        f("runs", t.runs);
        f("technique_link", t.technique_link);
    }
    void content(const PlayingTechnique& t) {
        raw("technique");
        f("id", t.technique);
        f("cancel_group", t.cancel_group);
        f("display", t.display);
    }
    void content(const RehearsalMark& r) {
        raw("rehearsal");
        f("label", r.label);
        f("enclosure", r.enclosure);
    }
    void content(const LyricSyllable& l) {
        raw("lyric");
        f("line", l.line);
        f("line_kind", l.line_kind);
        f("text", l.text);
        f("syllabic", l.syllabic);
        f("elision", l.elision);
        f("extender", l.extender);
        f("verse_label", l.verse_label);
    }
    void content(const ChordSymbol& c) {
        raw("chord");
        f("harmony", c.harmony);
        f("upper", c.upper);
        f("polychord", c.polychord_display);
        f("optional", c.optional_chord);
        f("typed", c.typed);
        f("convention", c.convention);
        f("identified_by", c.identified_by);
    }
    void content(const FretboardDiagram& d) {
        raw("fretboard");
        f("strings", d.string_count);
        f("frets_shown", d.frets_shown);
        f("base_fret", d.base_fret);
        f("states", d.strings);
        f("barres", d.barres);
        f("dots", d.dots);
        f("chord_symbol", d.chord_symbol);
    }
    void content(const Fingering& x) {
        raw("fingering");
        f("finger", x.finger);
        f("substitution", x.substitution);
    }
    void content(const StringNumber& x) {
        raw("string_number");
        f("string", x.string);
    }
    void content(const GuitarBend& b) {
        raw("bend");
        f("amount", b.amount);
        f("pre_bend", b.pre_bend);
        f("release", b.release);
    }
    void content(const Tapping&) { raw("tapping"); }
    void content(const CapoChange& c) {
        raw("capo");
        f("fret", c.fret);
    }

    // --- Spanner contents ------------------------------------------------------------
    void content(const Slur& x) {
        raw("slur");
        f("direction", x.direction);
        f("style", x.style);
    }
    void content(const Hairpin& x) {
        raw("hairpin");
        f("kind", x.kind);
        f("niente", x.niente);
        f("style", x.style);
        f("target", x.target);
    }
    void content(const OctaveLine& x) {
        raw("octave_line");
        f("kind", x.kind);
    }
    void content(const Pedal& x) {
        raw("pedal");
        f("kind", x.kind);
        f("style", x.style);
        f("changes", x.changes);
    }
    void content(const TrillLine& x) {
        raw("trill_line");
        f("own_symbol", x.own_symbol);
    }
    void content(const Glissando& x) {
        raw("glissando");
        f("kind", x.kind);
        f("line", x.line);
        f("text", x.text);
        f("playback", x.playback);
        f("start", x.start);
        f("speed", x.speed);
    }
    void content(const GenericLine& x) {
        raw("line");
        f("start_text", x.start_text);
        f("continuation_text", x.continuation_text);
        f("end_text", x.end_text);
        f("end", x.end);
        f("style", x.line);
    }
    void content(const Ossia&) { raw("ossia"); }
    void content(const Cue& x) {
        raw("cue");
        f("player", x.player);
        f("instrument", x.instrument);
        f("staff", x.staff);
        f("voices", x.voices);
        f("clef", x.clef);
        f("octave", x.octave);
        f("label", x.label);
    }
    void content(const HammerOn& x) {
        raw("hammer_on");
        f("label", x.label);
    }
    void content(const PullOff& x) {
        raw("pull_off");
        f("label", x.label);
    }
    void content(const StaffArpeggio& x) {
        raw("staff_arpeggio");
        f("direction", x.direction);
    }
    void content(const CrossStaffTremolo& x) {
        raw("cross_staff_tremolo");
        f("strokes", x.strokes);
    }
    void content(const SlashRegion&) { raw("slash_region"); }
    // T-M01-06e.
    void content(const Volta& x) { print_structure_content(out, x); }
    void content(const TempoChange& x) { print_structure_content(out, x); }
    void content(const BarRepeat& x) { print_structure_content(out, x); }
    void content(const PlaybackPassage& x) { print_structure_content(out, x); }
};

} // namespace

void print_marking_value(std::string& out, const AttachmentContent& v) {
    P p{out};
    visit_unboxed([&](const auto& c) { p.content(c); }, v);
}

void print_marking_value(std::string& out, const SpannerContent& v) {
    P p{out};
    visit_data([&](const auto& c) { p.content(c); }, v);
}

void print_marking_value(std::string& out, const LayoutScope& v) {
    P p{out};
    p.value(v.kind);
    p.out += ' ';
    p.value(v.layouts);
}

void print_marking_value(std::string& out, const PlaybackOverrides& v) {
    P p{out};
    p.value(v);
}

void print_marking_value(std::string& out, const SpannerEnds& v) {
    P p{out};
    p.value(v.kind);
    p.out += " start ";
    p.value(v.start.element);
    p.out += ' ';
    p.value(v.start.position);
    p.out += " end ";
    p.value(v.end.element);
    p.out += ' ';
    p.value(v.end.position);
}

} // namespace jubelle::model::detail
