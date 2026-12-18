// jubelle_model (T-M01-06g): canonical text of the property values of the
// Jubelle-specific records and of the last-resolved font records
// (SPEC-001-R-208). Every stored field is printed, so two values print alike
// exactly when they are equal.
#include "jubelle_internal.h"

#include <type_traits>

namespace jubelle::model::detail {

namespace {

struct W {
    std::string& out;

    void name(const char* n) {
        out += ' ';
        out += n;
        out += '=';
    }
    void v(bool b) { out += b ? "true" : "false"; }
    void v(std::int64_t x) { out += std::to_string(x); }
    void v(std::uint8_t x) { out += std::to_string(static_cast<unsigned>(x)); }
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
        out += '@';
        v(a.bar);
        out += '+';
        v(a.offset);
        out += 'g';
        out += std::to_string(a.grace_slot);
    }
    void v(const Colour& c) {
        out += "rgba(";
        out += std::to_string(c.red) + "," + std::to_string(c.green) + "," +
               std::to_string(c.blue) + "," + std::to_string(c.alpha) + ")";
    }
    void v(CategorySet c) {
        out += 'c';
        v(c.bits);
    }
    void v(const SpelledInterval& i) {
        out += "steps ";
        v(i.steps());
        out += " semitones ";
        v(i.semitones());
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
                out += ' ';
            }
            v(list[i]);
        }
        out += ']';
    }
    void v(const FontReference& f) {
        out += "font(";
        v(f.family);
        name("weight");
        v(f.weight);
        name("italic");
        v(f.italic);
        name("width");
        v(f.width);
        name("instance");
        v(f.instance);
        out += ')';
    }
    void v(const LibraryRef& r) {
        out += "ref ";
        v(r.target);
    }
    void v(const StyleValue& value) {
        out += 'v';
        out += std::to_string(value.index());
        out += ':';
        std::visit([&](const auto& x) { v(x); }, value);
    }
    void v(const StyleSetting& s) {
        out += '(';
        v(s.id);
        out += ' ';
        v(s.value);
        out += ')';
    }
    void v(const CorrespondenceEntry& e) {
        out += '(';
        v(e.leader);
        out += "->";
        v(e.followers);
        out += ')';
    }
    void v(const OwnMark& m) {
        out += '(';
        v(m.element);
        out += ' ';
        v(m.categories);
        out += ')';
    }
    void v(const GenerationRange& r) {
        out += "(staff ";
        v(r.staff);
        out += ' ';
        v(r.start);
        out += ' ';
        v(r.end);
        out += ')';
    }
    void v(const MixerSend& m) {
        out += '(';
        v(m.bus);
        out += ' ';
        v(m.level);
        out += ')';
    }
    void v(const StemGroup& g) {
        out += '(';
        v(g.name);
        out += ' ';
        v(g.components);
        out += ')';
    }
    void v(const PlaybackParam& p) {
        v(p.id);
        out += '=';
        v(p.value);
    }
    void v(const ArticulationOverrideBlock& b) {
        out += '(';
        v(b.articulation);
        out += ' ';
        v(b.parameters);
        out += ')';
    }
    void v(const DynamicLevel& d) {
        out += '(';
        v(d.family);
        out += ' ';
        v(d.dynamic);
        out += ' ';
        v(d.decibels);
        out += ')';
    }
    void v(const PluginState& p) {
        out += "plugin(";
        v(p.plugin);
        name("version");
        v(p.version);
        name("blob");
        static constexpr char hex[] = "0123456789abcdef";
        for (const std::uint8_t byte : p.blob) {
            out += hex[byte >> 4];
            out += hex[byte & 0x0Fu];
        }
        out += ')';
    }
    void v(const ResolvedFace& f) {
        out += "face(";
        v(f.family);
        name("subfamily");
        v(f.subfamily);
        name("postscript");
        v(f.postscript_name);
        name("version");
        v(f.version);
        name("hash");
        v(f.content_hash);
        name("source");
        v(f.source);
        name("smufl_version");
        v(f.smufl_font_version);
        name("smufl_coverage");
        v(f.smufl_coverage);
        out += ')';
    }
};

} // namespace

void print_jubelle_value(std::string& out, const CategorySet& v) {
    W{out}.v(v);
}
void print_jubelle_value(std::string& out, const std::vector<std::int64_t>& v) {
    W{out}.v(v);
}
void print_jubelle_value(std::string& out, const std::optional<CategorySet>& v) {
    if (v) {
        W{out}.v(*v);
    } else {
        out += "inherit";
    }
}
void print_jubelle_value(std::string& out, const PitchRelation& v) {
    W w{out};
    w.v(v.kind);
    w.name("interval");
    w.v(v.interval);
    w.name("steps");
    w.v(v.steps);
}
void print_jubelle_value(std::string& out, const std::vector<CorrespondenceEntry>& v) {
    W{out}.v(v);
}
void print_jubelle_value(std::string& out, const std::vector<OwnMark>& v) {
    W{out}.v(v);
}
void print_jubelle_value(std::string& out, const StyleSettings& v) {
    W{out}.v(v);
}
void print_jubelle_value(std::string& out, const RuleScope& v) {
    W w{out};
    w.v(v.kind);
    w.name("group");
    w.v(v.group);
    w.name("family");
    w.v(v.family);
    w.name("type");
    w.v(v.instrument_type);
    w.name("instrument");
    w.v(v.instrument);
}
void print_jubelle_value(std::string& out, const StyleValue& v) {
    W{out}.v(v);
}
void print_jubelle_value(std::string& out, const GenerationRange& v) {
    W{out}.v(v);
}
void print_jubelle_value(std::string& out, const std::vector<GenerationRange>& v) {
    W{out}.v(v);
}
void print_jubelle_value(std::string& out, const SoundSource& v) {
    W w{out};
    w.v(v.kind);
    w.name("id");
    w.v(v.id);
    w.name("bank");
    w.v(v.bank);
    w.name("program");
    w.v(v.program);
}
void print_jubelle_value(std::string& out, const std::optional<PluginState>& v) {
    W{out}.v(v);
}
void print_jubelle_value(std::string& out, const MixerState& v) {
    W w{out};
    out += "volume=";
    w.v(v.volume);
    w.name("pan");
    w.v(v.pan);
    w.name("mute");
    w.v(v.mute);
    w.name("solo");
    w.v(v.solo);
    w.name("sends");
    w.v(v.sends);
}
void print_jubelle_value(std::string& out, const std::vector<StemGroup>& v) {
    W{out}.v(v);
}
void print_jubelle_value(std::string& out, const std::vector<ArticulationOverrideBlock>& v) {
    W{out}.v(v);
}
void print_jubelle_value(std::string& out, const std::vector<DynamicLevel>& v) {
    W{out}.v(v);
}
void print_jubelle_value(std::string& out, const JubelleValue& v) {
    std::visit(
        [&](const auto& x) {
            using T = std::remove_cvref_t<decltype(x)>;
            if constexpr (std::is_enum_v<T>) {
                W{out}.v(x);
            } else {
                print_jubelle_value(out, x);
            }
        },
        v.value());
}
void print_font_record(std::string& out, const FontRecord& r) {
    W w{out};
    w.v(r.reference);
    w.name("roles");
    w.v(r.roles);
    w.name("class");
    w.v(r.class_hint);
    w.name("category");
    w.v(r.category);
    w.name("face");
    w.v(r.face);
}

} // namespace jubelle::model::detail
