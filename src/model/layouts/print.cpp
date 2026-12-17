// jubelle_model (T-M01-06f): canonical text of the property values of
// layouts, layout marks, staff and element overrides, frames, frame items and
// condensing data (SPEC-001-R-208). Every stored field is printed, so two
// values print alike exactly when they are equal.
#include "layouts_internal.h"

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
        put("[");
        for (std::size_t i = 0; i < list.size(); ++i) {
            if (i > 0) {
                put(",");
            }
            v(list[i]);
        }
        put("]");
    }
    void v(const TextRun& r) {
        put("{");
        name("kind");
        v(r.kind);
        name("value");
        v(r.value);
        name("bold");
        v(r.bold);
        name("italic");
        v(r.italic);
        name("underline");
        v(r.underline);
        name("font");
        v(r.font_family);
        name("size");
        v(r.size);
        name("script");
        v(r.script);
        name("style");
        v(r.style);
        put(" }");
    }
    void v(const Anchor& a) {
        v(a.bar);
        out += '+';
        v(a.offset);
        out += " grace ";
        out += std::to_string(a.grace_slot);
    }
    void v(const PageMargins& m) {
        put("{");
        name("top");
        v(m.top);
        name("bottom");
        v(m.bottom);
        name("inner");
        v(m.inner);
        name("outer");
        v(m.outer);
        put(" }");
    }
    void v(const PageTemplate& t) {
        put("{");
        name("header_left");
        v(t.header_left);
        name("header_centre");
        v(t.header_centre);
        name("header_right");
        v(t.header_right);
        name("footer_left");
        v(t.footer_left);
        name("footer_centre");
        v(t.footer_centre);
        name("footer_right");
        v(t.footer_right);
        put(" }");
    }
    void v(const SpaceOffset& o) {
        put("(");
        v(o.x);
        put(",");
        v(o.y);
        put(")");
    }
    void v(const PhraseRestThreshold& t) {
        put("{");
        name("all_players_beats");
        v(t.all_players_beats);
        name("one_player_bars");
        v(t.one_player_bars);
        put(" }");
    }
};

} // namespace

void print_layout_value(std::string& out, const PageSetup& p) {
    W w{out};
    w.put("{");
    w.name("class");
    w.v(p.page_class);
    w.name("orientation");
    w.v(p.orientation);
    w.name("width");
    w.v(p.width);
    w.name("height");
    w.v(p.height);
    w.name("odd");
    w.v(p.odd);
    w.name("even");
    w.v(p.even);
    w.name("staff_height");
    w.v(p.staff_height);
    w.name("two_sided");
    w.v(p.two_sided);
    w.put(" }");
}

void print_layout_value(std::string& out, const InstrumentNameSettings& v) {
    W w{out};
    w.put("{");
    w.name("first");
    w.v(v.first);
    w.name("later");
    w.v(v.later);
    w.put(" }");
}

void print_layout_value(std::string& out, const PageTemplates& v) {
    W w{out};
    w.put("{");
    w.name("first");
    w.v(v.first);
    w.name("odd");
    w.v(v.odd);
    w.name("even");
    w.v(v.even);
    w.put(" }");
}

void print_layout_value(std::string& out, const LayoutMarkContent& c) {
    W w{out};
    std::visit(
        [&](const auto& m) {
            using C = std::remove_cvref_t<decltype(m)>;
            if constexpr (std::is_same_v<C, LayoutBreak>) {
                w.put("break{");
                w.name("bar");
                w.v(m.bar);
                w.name("kind");
                w.v(m.kind);
                w.name("origin");
                w.v(m.origin);
            } else if constexpr (std::is_same_v<C, SystemLock>) {
                w.put("system_lock{");
                w.name("start");
                w.v(m.start);
                w.name("end");
                w.v(m.end);
            } else if constexpr (std::is_same_v<C, KeepTogether>) {
                w.put("keep_together{");
                w.name("start");
                w.v(m.start);
                w.name("end");
                w.v(m.end);
            } else if constexpr (std::is_same_v<C, BarsPerSystem>) {
                w.put("bars_per_system{");
                w.name("start");
                w.v(m.start);
                w.name("end");
                w.v(m.end);
                w.name("min");
                w.v(m.min);
                w.name("max");
                w.v(m.max);
            } else if constexpr (std::is_same_v<C, WidthFactor>) {
                w.put("width_factor{");
                w.name("bar");
                w.v(m.bar);
                w.name("thousandths");
                w.v(m.thousandths);
            } else if constexpr (std::is_same_v<C, StaffSpacer>) {
                w.put("spacer{");
                w.name("bar");
                w.v(m.bar);
                w.name("staff");
                w.v(m.staff);
                w.name("kind");
                w.v(m.kind);
                w.name("distance");
                w.v(m.distance);
            } else if constexpr (std::is_same_v<C, StaffVisibilityRange>) {
                w.put("staff_visibility_range{");
                w.name("staff");
                w.v(m.staff);
                w.name("start");
                w.v(m.start);
                w.name("end");
                w.v(m.end);
            } else if constexpr (std::is_same_v<C, SystemVisibilityOverride>) {
                w.put("system_visibility{");
                w.name("staff");
                w.v(m.staff);
                w.name("bar");
                w.v(m.bar);
                w.name("value");
                w.v(m.value);
            } else {
                w.put("multibar_rest_break{");
                w.name("bar");
                w.v(m.bar);
            }
            w.put(" }");
        },
        c);
}

void print_layout_value(std::string& out, const StaffOverrideValues& v) {
    W w{out};
    w.put("{");
    w.name("visibility");
    w.v(v.visibility);
    w.name("size_factor");
    w.v(v.size_factor);
    w.name("line_count");
    w.v(v.line_count);
    w.name("name");
    w.v(v.name);
    w.name("bracket");
    w.v(v.bracket);
    w.name("distance_to_next");
    w.v(v.distance_to_next);
    w.put(" }");
}

void print_layout_value(std::string& out, const OverrideTarget& v) {
    W w{out};
    w.put("{");
    w.name("element");
    w.v(v.element);
    w.name("role");
    w.v(v.role);
    w.name("ordinal");
    w.v(v.ordinal);
    w.put(" }");
}

void print_layout_value(std::string& out, const OverrideValues& v) {
    W w{out};
    w.put("{");
    w.name("offset");
    w.v(v.offset);
    w.name("keep_position");
    w.v(v.keep_position);
    w.name("auto_place");
    w.v(v.auto_place);
    w.name("visible");
    w.v(v.visible);
    w.name("placement");
    w.v(v.placement);
    w.name("curve");
    w.v(v.curve);
    w.name("beam_slope");
    w.v(v.beam_slope);
    w.name("stem_length");
    w.v(v.stem_length);
    w.name("alignment");
    w.v(v.alignment);
    w.put(" }");
}

void print_layout_value(std::string& out, const FramePlacement& v) {
    W w{out};
    w.put("{");
    w.name("position");
    w.v(v.position);
    w.name("bar");
    w.v(v.bar);
    w.name("flow");
    w.v(v.flow);
    w.put(" }");
}

void print_layout_value(std::string& out, const FrameSize& v) {
    W w{out};
    w.put("{");
    w.name("height");
    w.v(v.height);
    w.name("width");
    w.v(v.width);
    w.put(" }");
}

void print_layout_value(std::string& out, const FrameItemContent& c) {
    W w{out};
    if (const auto* text = std::get_if<FrameText>(&c)) {
        w.put("text{");
        w.name("runs");
        w.v(text->runs);
    } else {
        w.put("image{");
        w.name("asset");
        w.v(std::get<FrameImage>(c).asset);
    }
    w.put(" }");
}

void print_layout_value(std::string& out, const FrameItemPlacement& v) {
    W w{out};
    w.put("{");
    w.name("horizontal");
    w.v(v.horizontal);
    w.name("vertical");
    w.v(v.vertical);
    w.name("offset_x");
    w.v(v.offset_x);
    w.name("offset_y");
    w.v(v.offset_y);
    w.put(" }");
}

void print_layout_value(std::string& out, const CondensingOptions& o) {
    W w{out};
    w.put("{");
    w.name("families");
    w.v(o.families);
    w.name("max_chord_span");
    w.v(o.max_chord_span);
    w.name("allow_crossing");
    w.v(o.allow_crossing);
    w.name("phrase_rest");
    w.v(o.phrase_rest);
    w.name("min_phrase_bars");
    w.v(o.min_phrase_bars);
    w.name("unison_label");
    w.v(o.unison_label);
    w.name("solo_labels");
    w.v(o.solo_labels);
    w.name("rests_in_two_voice");
    w.v(o.rests_in_two_voice);
    w.name("rests_in_solo");
    w.v(o.rests_in_solo);
    w.name("horn_pairing");
    w.v(o.horn_pairing);
    w.name("label_style");
    w.v(o.label_style);
    w.name("condense_when_tacet");
    w.v(o.condense_when_tacet);
    w.name("mix_transpositions");
    w.v(o.mix_transpositions);
    w.put(" }");
}

void print_layout_value(std::string& out, const CondensingOptionOverrides& o) {
    W w{out};
    w.put("{");
    w.name("families");
    w.v(o.families);
    w.name("max_chord_span");
    w.v(o.max_chord_span);
    w.name("allow_crossing");
    w.v(o.allow_crossing);
    w.name("phrase_rest");
    w.v(o.phrase_rest);
    w.name("min_phrase_bars");
    w.v(o.min_phrase_bars);
    w.name("unison_label");
    w.v(o.unison_label);
    w.name("solo_labels");
    w.v(o.solo_labels);
    w.name("rests_in_two_voice");
    w.v(o.rests_in_two_voice);
    w.name("rests_in_solo");
    w.v(o.rests_in_solo);
    w.name("horn_pairing");
    w.v(o.horn_pairing);
    w.name("label_style");
    w.v(o.label_style);
    w.name("condense_when_tacet");
    w.v(o.condense_when_tacet);
    w.name("mix_transpositions");
    w.v(o.mix_transpositions);
    w.put(" }");
}

} // namespace jubelle::model::detail
