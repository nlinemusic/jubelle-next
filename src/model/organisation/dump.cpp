// jubelle_model: canonical text dump of a score (SPEC-001-R-208).
#include "jubelle/model/dump.h"

#include "jubelle/model/property.h"
#include "score_internal.h"
#include "../attachments/print_internal.h"
#include "../structure/print_internal.h"
#include "../layouts/layouts_internal.h"
#include "../jubelle/jubelle_internal.h"

#include <algorithm>
#include <set>

namespace jubelle::model {

using core::Result;

namespace {

void put_int(std::string& out, std::int64_t v) {
    out += std::to_string(v);
}

void put_rational(std::string& out, const Rational& r) {
    char buf[48];
    char* end = core::to_chars(buf, buf + sizeof buf, r);
    out.append(buf, end);
}

void put_string(std::string& out, const std::string& s) {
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

void put_id(std::string& out, Id id) {
    if (id.is_valid()) {
        out += '#';
        out += std::to_string(id.value());
    } else {
        out += '-';
    }
}

void put_pitch(std::string& out, const SpelledPitch& p) {
    out += "CDEFGAB"[static_cast<std::size_t>(p.letter())];
    out += '(';
    put_rational(out, p.alteration());
    out += ')';
    put_int(out, p.octave());
}

template <class E>
void put_enum(std::string& out, E e) {
    out += "e";
    put_int(out, static_cast<std::int64_t>(e));
}

struct ValuePrinter {
    std::string& out;
    void operator()(bool v) const { out += v ? "true" : "false"; }
    void operator()(std::int64_t v) const { put_int(out, v); }
    void operator()(const std::optional<std::int64_t>& v) const {
        if (v) {
            put_int(out, *v);
        } else {
            out += '-';
        }
    }
    void operator()(const std::string& v) const { put_string(out, v); }
    void operator()(const std::optional<std::string>& v) const {
        if (v) {
            put_string(out, *v);
        } else {
            out += '-';
        }
    }
    void operator()(const Rational& v) const { put_rational(out, v); }
    void operator()(Id v) const { put_id(out, v); }
    void operator()(const std::vector<Id>& v) const {
        out += '[';
        for (std::size_t i = 0; i < v.size(); ++i) {
            if (i) {
                out += ' ';
            }
            put_id(out, v[i]);
        }
        out += ']';
    }
    void operator()(const SpelledInterval& v) const {
        out += "steps=";
        put_int(out, v.steps());
        out += " semitones=";
        put_rational(out, v.semitones());
    }
    void operator()(const std::optional<InstrumentRanges>& v) const {
        if (!v) {
            out += '-';
            return;
        }
        put_pitch(out, v->professional_low);
        out += "..";
        put_pitch(out, v->professional_high);
        out += " comfortable ";
        put_pitch(out, v->comfortable_low);
        out += "..";
        put_pitch(out, v->comfortable_high);
    }
    void operator()(const Clef& v) const {
        put_enum(out, v.kind);
        out += " line=";
        put_int(out, v.line);
        out += " octave=";
        put_int(out, v.octave);
    }
    void operator()(const StaffTypeSpec& v) const {
        put_enum(out, v.kind);
        out += " noteheads=";
        put_string(out, v.notehead_set);
        out += " fret_style=";
        put_enum(out, v.fret_style);
        out += " rhythm=";
        put_enum(out, v.rhythm_display);
        out += v.show_tab_clef ? " tab_clef" : " no_tab_clef";
    }
    void operator()(const Anchor& v) const {
        put_id(out, v.bar);
        out += '+';
        put_rational(out, v.offset);
        out += " grace=";
        put_int(out, v.grace_slot);
    }
    void operator()(const StemExportCategory& v) const {
        put_enum(out, v.kind);
        out += ' ';
        put_string(out, v.user_name);
    }
    void operator()(const std::vector<std::string>& v) const {
        out += '[';
        for (std::size_t i = 0; i < v.size(); ++i) {
            if (i) {
                out += ' ';
            }
            put_string(out, v[i]);
        }
        out += ']';
    }
    void operator()(const std::vector<CustomField>& v) const {
        out += '[';
        for (std::size_t i = 0; i < v.size(); ++i) {
            if (i) {
                out += ' ';
            }
            put_string(out, v[i].name);
            out += '=';
            put_string(out, v[i].value);
        }
        out += ']';
    }
    void operator()(const std::vector<TuningString>& v) const {
        out += '[';
        for (std::size_t i = 0; i < v.size(); ++i) {
            if (i) {
                out += ' ';
            }
            put_pitch(out, v[i].pitch);
            out += '@';
            put_int(out, v[i].first_fret);
        }
        out += ']';
    }
    void operator()(const std::vector<ImportOption>& v) const {
        out += '[';
        for (std::size_t i = 0; i < v.size(); ++i) {
            if (i) {
                out += ' ';
            }
            put_string(out, v[i].option_id);
            out += '=';
            std::visit(
                [this](const auto& x) {
                    using T = std::remove_cvref_t<decltype(x)>;
                    if constexpr (std::is_same_v<T, bool>) {
                        out += x ? "true" : "false";
                    } else if constexpr (std::is_same_v<T, std::int64_t>) {
                        put_int(out, x);
                    } else if constexpr (std::is_same_v<T, Rational>) {
                        put_rational(out, x);
                    } else {
                        put_string(out, x);
                    }
                },
                v[i].value);
        }
        out += ']';
    }
    void operator()(const std::optional<InstrumentFamily>& v) const {
        if (v) {
            put_enum(out, *v);
        } else {
            out += '-';
        }
    }
    template <class E>
        requires std::is_enum_v<E>
    void operator()(E e) const {
        put_enum(out, e);
    }
    // T-M01-06c.
    void operator()(const std::optional<Rational>& v) const {
        if (v) {
            put_rational(out, *v);
        } else {
            out += '-';
        }
    }
    void operator()(const Meter& v) const {
        for (std::size_t g = 0; g < v.groups.size(); ++g) {
            out += g ? " | " : "";
            for (std::size_t i = 0; i < v.groups[g].numerators.size(); ++i) {
                if (i) {
                    out += '+';
                }
                put_int(out, v.groups[g].numerators[i]);
            }
            out += '/';
            put_int(out, v.groups[g].denominator);
        }
        out += " beats=[";
        for (std::size_t i = 0; i < v.beats.size(); ++i) {
            if (i) {
                out += ' ';
            }
            put_rational(out, v.beats[i]);
        }
        out += "] display=";
        put_enum(out, v.display);
        out += " glyphs=";
        (*this)(v.custom_glyphs);
        out += v.open ? " open" : " metered";
    }
    void operator()(const NoteValue& v) const {
        put_enum(out, v.base);
        out += " dots=";
        put_int(out, v.dots);
    }
    void operator()(const BeamMode& v) const {
        put_enum(out, v.kind);
        out += " level=";
        put_int(out, v.level);
    }
    void operator()(const SingleTremolo& v) const {
        put_enum(out, v.kind);
        out += " strokes=";
        put_int(out, v.strokes);
    }
    void operator()(const std::optional<Colour>& v) const {
        if (!v) {
            out += '-';
            return;
        }
        out += "rgba(";
        put_int(out, v->red);
        out += ',';
        put_int(out, v->green);
        out += ',';
        put_int(out, v->blue);
        out += ',';
        put_int(out, v->alpha);
        out += ')';
    }
    void operator()(const std::optional<GraceDuration>& v) const {
        if (!v) {
            out += '-';
            return;
        }
        out += v->of_principal ? "of_principal " : "whole_notes ";
        put_rational(out, v->value);
    }
    void operator()(const SpelledPitch& v) const { put_pitch(out, v); }
    // T-M01-06d: attachment and spanner values.
    template <class T>
        requires detail::is_marking_value<T>
    void operator()(const T& v) const {
        detail::print_marking_value(out, v);
    }
    // T-M01-06e: structure, tempo, swing and key values.
    template <class T>
        requires detail::is_structure_value<T>
    void operator()(const T& v) const {
        detail::print_structure_value(out, v);
    }
    // T-M01-06f: layout and condensing values.
    template <class T>
        requires detail::is_layout_value<T>
    void operator()(const T& v) const {
        detail::print_layout_value(out, v);
    }
    // T-M01-06g: the Jubelle-specific values.
    template <class T>
        requires detail::is_jubelle_value<T>
    void operator()(const T& v) const {
        detail::print_jubelle_value(out, v);
    }
    void operator()(const std::optional<SpelledPitch>& v) const {
        if (v) {
            put_pitch(out, *v);
        } else {
            out += '-';
        }
    }
};

constexpr Slot root_slots[] = {Slot::score_players, Slot::score_player_groups,
                               Slot::score_flows,   Slot::score_drum_kits,
                               Slot::score_tunings, Slot::score_import_records,
                               // T-M01-06e: libraries and playback settings.
                               Slot::score_swing_feels, Slot::score_text_styles,
                               Slot::score_chord_conventions, Slot::score_techniques,
                               Slot::score_playback_settings,
                               // T-M01-06f: layouts.
                               Slot::score_layouts,
                               // T-M01-06g: the Jubelle-specific root slots.
                               Slot::score_dismissals, Slot::score_style,
                               Slot::score_engraving_rules, Slot::score_applied_styles,
                               Slot::score_playback_setups, Slot::score_stem_exports,
                               Slot::score_articulation_playback};

struct Dumper {
    const Score& s;
    std::string out;
    std::set<Id> printed;

    void indent(int depth) { out.append(static_cast<std::size_t>(depth) * 2, ' '); }

    void property_line(int depth, Id id, Property p) {
        auto v = get_property(s, id, p);
        if (!v) {
            return;
        }
        indent(depth);
        out += property_info(p).name;
        out += ' ';
        std::visit(ValuePrinter{out}, *v);
        out += '\n';
    }

    void object(int depth, const Object& o) {
        printed.insert(o.id);
        indent(depth);
        out += object_kind_name(o.kind());
        out += ' ';
        put_id(out, o.id);
        out += " in ";
        put_id(out, o.parent);
        out += ' ';
        out += slot_name(o.slot);
        out += '\n';
        for (std::size_t i = 0; i < jubelle_property_count; ++i) { // T-M01-06g
            const auto p = static_cast<Property>(i);
            const PropertyInfo& info = property_info(p);
            if (!info.on_root && info.owner == o.kind()) {
                property_line(depth + 1, o.id, p);
            }
        }
        for (Slot slot : slots_of(o.kind())) {
            list(depth + 1, slot, *children_of(o.data, slot));
        }
    }

    void list(int depth, Slot slot, std::span<const Id> ids) {
        indent(depth);
        out += '[';
        out += slot_name(slot);
        out += "]\n";
        for (Id id : ids) {
            const Object* c = s.find(id);
            if (c == nullptr || printed.count(id) != 0) {
                indent(depth + 1);
                out += c == nullptr ? "missing " : "again ";
                put_id(out, id);
                out += '\n';
                continue;
            }
            object(depth + 1, *c);
        }
    }
};

} // namespace

Result<std::string> canonical_dump(const Score& score, CompareAllocator allocator,
                                   CompareSaveStamps stamps) noexcept {
    return detail::guarded<Result<std::string>>("canonical_dump", [&]() -> Result<std::string> {
        Dumper d{score, {}, {}};
        d.out += "score\n";
        if (stamps == CompareSaveStamps::yes) {
            d.out += "  document_id " + score.document_id().to_string() + "\n";
        }
        d.out += "  schema " + std::to_string(score.schema_version().major) + "." +
                 std::to_string(score.schema_version().minor) + "\n";
        if (allocator == CompareAllocator::yes) {
            d.out += "  allocator.next " + std::to_string(score.allocator().next_value()) + "\n";
        }
        for (std::size_t i = 0; i < jubelle_property_count; ++i) { // T-M01-06g
            const auto p = static_cast<Property>(i);
            if (!property_info(p).on_root) {
                continue;
            }
            // The project metadata is a save stamp (SPEC-001-R-008).
            const bool project = p == Property::project_composition_name ||
                                 p == Property::project_tags ||
                                 p == Property::project_category_hint;
            if (project && stamps == CompareSaveStamps::no) {
                continue;
            }
            d.property_line(1, Id(), p);
        }
        if (stamps == CompareSaveStamps::yes) {
            ValuePrinter print{d.out};
            d.out += "  score.last_modified ";
            print(score.metadata().last_modified);
            d.out += "\n  score.saved_by ";
            print(score.metadata().saved_by);
            d.out += '\n';
            // T-M01-06g: the last-resolved font records (SPEC-001-R-219).
            for (const FontRecord& r : score.font_records()) {
                d.out += "  score.font_record ";
                detail::print_font_record(d.out, r);
                d.out += '\n';
            }
        }
        for (Slot slot : root_slots) {
            d.list(1, slot, score.children(Id(), slot));
        }
        // Objects not reachable from the Score (only in a damaged document).
        std::vector<Id> rest;
        score.for_each_object([&](const Object& o) {
            if (d.printed.count(o.id) == 0) {
                rest.push_back(o.id);
            }
        });
        std::sort(rest.begin(), rest.end());
        for (Id id : rest) {
            d.out += "unowned\n";
            d.object(1, *score.find(id));
        }
        return std::move(d.out);
    });
}

} // namespace jubelle::model
