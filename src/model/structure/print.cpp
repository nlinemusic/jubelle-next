// jubelle_model (T-M01-06e): canonical text of the property values of
// structure, tempo, swing and key objects and of the spanner kinds of
// T-M01-06e (SPEC-001-R-208). Every stored field is printed.
#include "print_internal.h"

#include <type_traits>

namespace jubelle::model::detail {

namespace {

struct W {
    std::string& out;

    void put(const char* s) { out += s; }
    void name(const char* n) {
        out += ' ';
        out += n;
        out += '=';
    }
    void v(bool b) { out += b ? "true" : "false"; }
    void v(std::int64_t x) { out += std::to_string(x); }
    void v(std::int32_t x) { out += std::to_string(x); }
    void v(const Rational& r) {
        char buf[48];
        char* end = core::to_chars(buf, buf + sizeof buf, r);
        out.append(buf, end);
    }
    void v(const std::string& s) {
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
    void v(Id id) {
        if (id.is_valid()) {
            out += '#';
            out += std::to_string(id.value());
        } else {
            out += '-';
        }
    }
    template <class E>
        requires std::is_enum_v<E>
    void v(E e) {
        out += 'e';
        out += std::to_string(static_cast<std::int64_t>(e));
    }
    void v(const Anchor& a) {
        v(a.bar);
        out += '+';
        v(a.offset);
        out += " grace ";
        v(a.grace_slot);
    }
    void v(const NoteValue& n) {
        v(n.base);
        out += " dots ";
        v(n.dots);
    }
    void v(const EndRepeat& e) {
        put("{");
        name("play_count");
        v(e.play_count);
        name("play");
        v(e.play);
        put(" }");
    }
    void v(const RelativeTempo& r) {
        put("{");
        name("kind");
        v(r.kind);
        name("mark");
        v(r.mark);
        put(" }");
    }
    void v(const BeatEquation& e) {
        put("{ ");
        v(e.left);
        put(" = ");
        v(e.right);
        put(" }");
    }
    void v(const TempoDependentRatio& t) {
        put("{");
        name("low_tempo");
        v(t.low_tempo);
        name("low_ratio");
        v(t.low_ratio);
        name("high_tempo");
        v(t.high_tempo);
        name("high_ratio");
        v(t.high_ratio);
        name("interpolation");
        v(t.interpolation);
        put(" }");
    }
    void v(const RoleAdjustment& r) {
        put("{");
        name("role");
        v(r.role);
        name("onset");
        v(r.onset_offset);
        name("length");
        v(r.length);
        name("velocity");
        v(r.velocity);
        put(" }");
    }
    void v(const FeelRef& f) {
        put("{");
        name("builtin");
        v(f.builtin);
        name("custom");
        v(f.custom);
        put(" }");
    }
    void v(const AutoSwingMarking& a) {
        put("{");
        name("enabled");
        v(a.enabled);
        name("style");
        v(a.style);
        name("custom_text");
        v(a.custom_text);
        name("placement");
        v(a.placement);
        put(" }");
    }
    void v(const KeyAccidental& a) {
        out += "CDEFGAB"[static_cast<std::size_t>(a.letter) % 7];
        out += '(';
        v(a.alteration);
        out += ')';
        v(a.octave);
    }
    void v(const KeySignature& k) {
        put("{");
        name("form");
        v(k.form);
        name("fifths");
        v(k.fifths);
        name("mode");
        v(k.mode);
        name("accidentals");
        v(k.accidentals);
        put(" }");
    }
    void v(const WrittenKeyOverride& w) {
        v(w.instrument);
        out += ':';
        v(w.key);
    }
    void v(const ConventionSymbol& c) {
        v(c.element);
        out += ':';
        v(c.text);
    }
    void v(const PlaybackParam& p) {
        v(p.id);
        out += ':';
        v(p.value);
    }
    void v(const ArticulationOverrideBlock& b) {
        v(b.articulation);
        out += ':';
        v(b.parameters);
    }
    void v(const TempoTarget& t) {
        v(t.kind);
        out += ' ';
        v(t.value);
    }
    void v(const TempoCurve& c) {
        v(c.kind);
        out += ' ';
        v(c.exponent);
    }
    template <class T>
    void v(const std::optional<T>& o) {
        if (o) {
            v(*o);
        } else {
            out += '-';
        }
    }
    template <class T>
    void v(const std::vector<T>& list) {
        out += '[';
        for (std::size_t i = 0; i < list.size(); ++i) {
            if (i) {
                out += ", ";
            }
            v(list[i]);
        }
        out += ']';
    }
    template <class T>
    void f(const char* n, const T& x) {
        name(n);
        v(x);
    }
};

} // namespace

void print_structure_value(std::string& out, const std::optional<EndRepeat>& v) { W{out}.v(v); }
void print_structure_value(std::string& out, const std::optional<RelativeTempo>& v) {
    W{out}.v(v);
}
void print_structure_value(std::string& out, const std::optional<BeatEquation>& v) {
    W{out}.v(v);
}
void print_structure_value(std::string& out, const std::optional<TempoDependentRatio>& v) {
    W{out}.v(v);
}
void print_structure_value(std::string& out, const std::vector<RoleAdjustment>& v) {
    W{out}.v(v);
}
void print_structure_value(std::string& out, const FeelRef& v) { W{out}.v(v); }
void print_structure_value(std::string& out, const std::optional<Anchor>& v) { W{out}.v(v); }
void print_structure_value(std::string& out, const AutoSwingMarking& v) { W{out}.v(v); }
void print_structure_value(std::string& out, const KeySignature& v) { W{out}.v(v); }
void print_structure_value(std::string& out, const std::vector<WrittenKeyOverride>& v) {
    W{out}.v(v);
}
void print_structure_value(std::string& out, const std::optional<KeySignature>& v) {
    W{out}.v(v);
}
void print_structure_value(std::string& out, const std::vector<ConventionSymbol>& v) {
    W{out}.v(v);
}

void print_structure_content(std::string& out, const Volta& x) {
    W w{out};
    w.put("volta");
    w.f("endings", x.endings);
    w.f("text", x.text);
    w.f("hook", x.hook);
    w.f("play", x.play);
}
void print_structure_content(std::string& out, const TempoChange& x) {
    W w{out};
    w.put("tempo_change");
    w.f("direction", x.direction);
    w.f("text", x.text);
    w.f("target", x.target);
    w.f("curve", x.curve);
}
void print_structure_content(std::string& out, const BarRepeat& x) {
    W w{out};
    w.put("bar_repeat");
    w.f("group_size", x.group_size);
    w.f("count_every", x.count_every);
}
void print_structure_content(std::string& out, const PlaybackPassage& x) {
    W w{out};
    w.put("playback_passage");
    w.f("instrument", x.instrument);
    w.f("blocks", x.blocks);
}

} // namespace jubelle::model::detail
