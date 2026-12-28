// jubelle_model (T-M01-06d): per-object value checks of attachments (the
// rules documented in attachment_data.h), their hosts (SPEC-001-R-063) and
// derived values (R-066 glyphs, R-075 hyphens, R-079 written chord symbols).
#include "jubelle/model/attachments.h"

#include "../organisation/score_internal.h"
#include "../time/extension_internal.h"
#include "values_internal.h"
#include "../structure/structure_internal.h"

#include <algorithm>

namespace jubelle::model {

namespace detail {

using core::Result;

namespace {

Result<void> bad(core::StaticText what) {
    return core::fail(precondition(what));
}

template <class E>
bool enum_le(E value, E last) noexcept {
    return static_cast<std::uint32_t>(value) <= static_cast<std::uint32_t>(last);
}

bool in_range(const std::optional<Rational>& r, std::int32_t lo, std::int32_t hi) {
    return !r || (*r >= Rational::integer(lo) && *r <= Rational::integer(hi));
}

bool positive(const std::optional<Rational>& r) {
    return !r || r->sign() > 0;
}

bool alteration_ok(const Rational& a, std::int32_t limit) {
    return a >= Rational::integer(-limit) && a <= Rational::integer(limit);
}

bool finger_token(const std::string& s) {
    static constexpr const char* tokens[] = {"0", "1", "2", "3", "4", "5", "T",
                                             "p", "i", "m", "a", "c"};
    return std::any_of(std::begin(tokens), std::end(tokens),
                       [&](const char* t) { return s == t; });
}

Result<void> check_harmony(const ChordHarmony& h) {
    if (!enum_le(h.quality, ChordQuality::other) ||
        !enum_le(h.extension, ChordExtension::six_nine)) {
        return bad("chord_symbol.enumeration");
    }
    if ((h.quality == ChordQuality::other) == h.quality_text.empty()) {
        return bad("chord_symbol.quality_text");
    }
    // Letters and alterations of root and bass (SPEC-001-INV-033) are the
    // validator's; here only what any value must satisfy.
    for (const ChordDegree& d : h.alterations) {
        if (d.degree < 1 || d.degree > 15 || !alteration_ok(d.alteration, 2) ||
            d.alteration.is_zero()) {
            return bad("chord_symbol.alterations");
        }
    }
    for (const ChordDegree& d : h.additions) {
        if (d.degree < 1 || d.degree > 15 || !alteration_ok(d.alteration, 2)) {
            return bad("chord_symbol.additions");
        }
    }
    for (std::int64_t d : h.omissions) {
        if (d < 1 || d > 15) {
            return bad("chord_symbol.omissions");
        }
    }
    return {};
}

Result<void> check_content(const Articulation& a) {
    return enum_le(a.kind, ArticulationKind::left_hand_pizzicato) ? Result<void>{}
                                                                    : bad("articulation.kind");
}

bool is_contour(JazzKind k) {
    switch (k) {
    case JazzKind::fall:
    case JazzKind::doit:
    case JazzKind::scoop:
    case JazzKind::plop:
    case JazzKind::lift:
    case JazzKind::smear:
    case JazzKind::bend:
        return true;
    default:
        return false;
    }
}

Result<void> check_content(const JazzArticulation& j) {
    if (!enum_le(j.kind, JazzKind::valve_trill) || !enum_le(j.length, JazzLength::long_length) ||
        !enum_le(j.style, JazzStyle::rough) ||
        (j.turn_width && !enum_le(*j.turn_width, TurnWidth::whole_step)) ||
        (j.turn_start && !enum_le(*j.turn_start, TurnStart::before_beat))) {
        return bad("jazz.enumeration");
    }
    const bool fall_or_doit = j.kind == JazzKind::fall || j.kind == JazzKind::doit;
    if ((!fall_or_doit && j.length != JazzLength::short_length) ||
        (j.kind != JazzKind::fall && j.style != JazzStyle::smooth)) {
        return bad("jazz: length or style on a kind without them");
    }
    if (j.depth && (j.kind != JazzKind::bend || j.depth->sign() <= 0)) {
        return bad("jazz.depth");
    }
    const bool contour = j.start || j.range || j.contour_length || j.curve;
    if (contour && !is_contour(j.kind)) {
        return bad("jazz: contour overrides on a kind without them");
    }
    if (!in_range(j.start, 0, 1) || !positive(j.range) || !in_range(j.contour_length, 0, 1) ||
        !in_range(j.curve, -1, 1)) {
        return bad("jazz: contour override out of range");
    }
    const bool turn = j.turn_speed || j.turn_width || j.turn_start;
    if (turn && j.kind != JazzKind::jazz_turn) {
        return bad("jazz: turn overrides on a kind other than the jazz turn");
    }
    if (!positive(j.turn_speed)) {
        return bad("jazz.turn_speed");
    }
    return {};
}

Result<void> check_content(const Ornament& o) {
    if (!enum_le(o.kind, OrnamentKind::turn_with_slash) ||
        (o.start && !enum_le(*o.start, OrnamentStart::lower))) {
        return bad("ornament.enumeration");
    }
    if ((o.above && !alteration_ok(*o.above, 3)) || (o.below && !alteration_ok(*o.below, 3))) {
        return bad("ornament: accidental outside [-3, +3]");
    }
    if (o.auxiliary && (o.kind != OrnamentKind::trill || o.above)) {
        return bad("ornament.auxiliary: trills only, not with an accidental");
    }
    if (!positive(o.speed)) {
        return bad("ornament.speed");
    }
    return {};
}

Result<void> check_content(const Arpeggio& a) {
    return enum_le(a.direction, ArpeggioDirection::non_arpeggio) ? Result<void>{}
                                                                 : bad("arpeggio.direction");
}

Result<void> check_content(const BreathMark& b) {
    if (!enum_le(b.kind, BreathKind::short_caesura)) {
        return bad("breath.kind");
    }
    if (b.pause && b.pause->sign() < 0) {
        return bad("breath.pause");
    }
    return {};
}

Result<void> check_content(const Dynamic& d) {
    if (!enum_le(d.kind, DynamicKind::custom)) {
        return bad("dynamic.kind");
    }
    if ((d.kind == DynamicKind::custom) == d.custom_text.empty()) {
        return bad("dynamic.custom_text");
    }
    if ((d.prefix && d.prefix->empty()) || (d.suffix && d.suffix->empty())) {
        return bad("dynamic: empty prefix or suffix");
    }
    return {};
}

Result<void> check_content(const Text& t) {
    if (!enum_le(t.kind, TextKind::system_text)) {
        return bad("text.kind");
    }
    if (t.runs.empty()) {
        return bad("text: no run");
    }
    JM_TRY(check_runs(t.runs));
    if (t.technique_link &&
        (t.kind != TextKind::expression || !is_identifier(*t.technique_link))) {
        return bad("text.technique_link: expressions only, an identifier");
    }
    return {};
}

Result<void> check_content(const PlayingTechnique& t) {
    if (!is_identifier(t.technique) || !is_identifier(t.cancel_group)) {
        return bad("technique: identifier or cancel group");
    }
    return check_runs(t.display);
}

Result<void> check_content(const RehearsalMark& r) {
    if (!enum_le(r.enclosure, Enclosure::circle) || (r.label && r.label->empty())) {
        return bad("rehearsal_mark");
    }
    return {};
}

Result<void> check_content(const LyricSyllable& l) {
    if (l.line < 1 || !enum_le(l.line_kind, LyricLineKind::translation) ||
        !enum_le(l.syllabic, Syllabic::end)) {
        return bad("lyric: line or enumeration");
    }
    if (l.text.empty()) {
        return bad("lyric: no text");
    }
    if (l.verse_label && l.verse_label->empty()) {
        return bad("lyric.verse_label");
    }
    return check_runs(l.text);
}

Result<void> check_content(const ChordSymbol& c) {
    JM_TRY(check_harmony(c.harmony));
    if (c.upper) {
        JM_TRY(check_harmony(*c.upper));
    }
    if (!enum_le(c.polychord_display, PolychordDisplay::slash) || (c.typed && c.typed->empty()) ||
        (c.identified_by && c.identified_by->empty())) {
        return bad("chord_symbol values");
    }
    // T-M01-06f: a convention is a reference to the conventions library
    // (RefField::chord_convention, checked by SPEC-001-INV-003).
    return {};
}

Result<void> check_content(const FretboardDiagram& d) {
    if (d.string_count < 1 || d.string_count > 16 || d.frets_shown < 1 || d.frets_shown > 36 ||
        d.base_fret < 1) {
        return bad("fretboard: string count, frets shown or base fret");
    }
    // The per-string data length and the barres' string range are
    // SPEC-001-INV-034 (the validator's); here the values themselves.
    for (const StringState& st : d.strings) {
        if (!enum_le(st.kind, StringStateKind::fretted) || !enum_le(st.finger, FretFinger::thumb) ||
            (st.kind == StringStateKind::fretted ? st.fret < 1 : st.fret != 0) ||
            (st.kind != StringStateKind::fretted && st.finger != FretFinger::none)) {
            return bad("fretboard.strings");
        }
    }
    for (const Barre& b : d.barres) {
        if (b.fret < 1 || !enum_le(b.finger, FretFinger::thumb)) {
            return bad("fretboard.barres");
        }
    }
    for (const DiagramDot& dot : d.dots) {
        if (dot.fret < 0 || !enum_le(dot.shape, DotShape::cross)) {
            return bad("fretboard.dots");
        }
    }
    return {};
}

Result<void> check_content(const Fingering& f) {
    if (!finger_token(f.finger) || (f.substitution && !finger_token(*f.substitution))) {
        return bad("fingering");
    }
    return {};
}

Result<void> check_content(const StringNumber& s) {
    return s.string >= 1 && s.string <= 16 ? Result<void>{} : bad("string_number");
}

Result<void> check_content(const GuitarBend& b) {
    if (b.amount.sign() <= 0 || b.amount > Rational::integer(4)) {
        return bad("bend.amount: > 0 and <= 4 semitones");
    }
    return {};
}

Result<void> check_content(const Tapping&) {
    return {};
}

Result<void> check_content(const CapoChange& c) {
    if (c.fret && (*c.fret < 1 || *c.fret > 36)) {
        return bad("capo.fret");
    }
    return {};
}

} // namespace

bool is_identifier(const std::string& s) noexcept {
    if (s.empty()) {
        return false;
    }
    return std::all_of(s.begin(), s.end(), [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' || c == '_' ||
               c == '-';
    });
}

bool is_glyph_name(const std::string& s) noexcept {
    if (s.empty() || s[0] < 'a' || s[0] > 'z') {
        return false;
    }
    return std::all_of(s.begin(), s.end(), [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
    });
}

Result<void> check_runs(const std::vector<TextRun>& runs) {
    for (const TextRun& r : runs) {
        if (!enum_le(r.kind, RunKind::field) || !enum_le(r.script, RunScript::subscript) ||
            r.value.empty()) {
            return bad("text run: kind, script or empty value");
        }
        if (r.kind == RunKind::symbol && !is_glyph_name(r.value)) {
            return bad("text run: symbol is not a SMuFL glyph name");
        }
        if (r.kind == RunKind::field &&
            !std::all_of(r.value.begin(), r.value.end(), [](char c) {
                return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' || c == '_';
            })) {
            return bad("text run: field token");
        }
        if ((r.font_family && r.font_family->empty()) || (r.size && r.size->sign() <= 0)) {
            return bad("text run: font family or size");
        }
        // T-M01-06f: a style is a reference to the text-style library
        // (RefField::run_style, checked by SPEC-001-INV-003).
    }
    return {};
}

Result<void> check_common(Placement placement, const LayoutScope& scope,
                          const PlaybackOverrides& playback) {
    if (!enum_le(placement, Placement::below) ||
        !enum_le(scope.kind, LayoutScopeKind::explicit_set)) {
        return bad("marking: placement or layout scope");
    }
    if (scope.kind != LayoutScopeKind::explicit_set && !scope.layouts.empty()) {
        return bad("marking.layout_scope: layouts listed without an explicit set");
    }
    // T-M01-06g (SPEC-001-R-064): an explicit set holds layout IDs, sorted,
    // without duplicates; they are references (RefField::attachment_layouts,
    // spanner_layouts: nullify), checked by SPEC-001-INV-003.
    for (std::size_t i = 0; i < scope.layouts.size(); ++i) {
        if (!scope.layouts[i].is_valid() ||
            (i > 0 && !(scope.layouts[i - 1] < scope.layouts[i]))) {
            return bad("marking.layout_scope: layouts sorted, unique");
        }
    }
    for (std::size_t i = 0; i < playback.size(); ++i) {
        if (!is_identifier(playback[i].id) ||
            (i > 0 && !(playback[i - 1].id < playback[i].id))) {
            return bad("marking.playback: identifiers sorted, unique");
        }
    }
    return {};
}

Result<void> check_extended_values(const AttachmentData& d) {
    JM_TRY(check_common(d.placement, d.layout_scope, d.playback));
    if (d.position.offset.sign() < 0 || d.position.grace_slot > 0) {
        return bad("attachment.position: offset < 0 or grace slot > 0");
    }
    if (d.voice && (*d.voice < 1 || *d.voice > 8)) {
        return bad("attachment.voice");
    }
    JM_TRY(check_fermata(d)); // T-M01-06e (SPEC-001-R-099)
    return visit_unboxed([](const auto& c) { return check_content(c); }, d.content);
}

} // namespace detail

// --- Hosts (SPEC-001-R-063) --------------------------------------------------------------

std::optional<AttachmentHost> host_of_slot(Slot slot) noexcept {
    switch (slot) {
    case Slot::note_attachments:
        return AttachmentHost::note;
    case Slot::event_attachments:
        return AttachmentHost::event;
    case Slot::timeline_attachments:
        return AttachmentHost::staff_position;
    case Slot::flow_attachments:
        return AttachmentHost::system_position;
    default:
        return std::nullopt;
    }
}

Slot slot_of_host(AttachmentHost host) noexcept {
    switch (host) {
    case AttachmentHost::note:
        return Slot::note_attachments;
    case AttachmentHost::event:
        return Slot::event_attachments;
    case AttachmentHost::staff_position:
        return Slot::timeline_attachments;
    case AttachmentHost::system_position:
        break;
    }
    return Slot::flow_attachments;
}

bool host_allowed(const AttachmentContent& content, AttachmentHost host) noexcept {
    using H = AttachmentHost;
    switch (kind_of(content)) {
    case AttachmentKind::articulation:
        return host == H::note || host == H::event;
    case AttachmentKind::jazz_articulation:
    case AttachmentKind::ornament:
    case AttachmentKind::arpeggio:
    case AttachmentKind::lyric:
        return host == H::event;
    case AttachmentKind::breath_mark:
    case AttachmentKind::dynamic:
    case AttachmentKind::playing_technique:
    case AttachmentKind::chord_symbol:
    case AttachmentKind::fretboard:
    case AttachmentKind::capo_change:
        return host == H::staff_position;
    case AttachmentKind::text:
        return alt_get<Text>(content).kind == TextKind::system_text ? host == H::system_position
                                                                     : host == H::staff_position;
    case AttachmentKind::rehearsal_mark:
        return host == H::system_position;
    case AttachmentKind::fingering:
    case AttachmentKind::string_number:
    case AttachmentKind::guitar_bend:
    case AttachmentKind::tapping:
        return host == H::note;
    }
    return false;
}

// --- Derived values -----------------------------------------------------------------------

const char* articulation_glyph(ArticulationKind kind, bool above) noexcept {
    // Names from the SMuFL specification. The artic* names were checked
    // against its articulation table in this session; the others
    // [confirm] (holds and pauses, string techniques, brass techniques,
    // plucked techniques tables).
    switch (kind) {
    case ArticulationKind::staccato:
        return above ? "articStaccatoAbove" : "articStaccatoBelow";
    case ArticulationKind::staccatissimo_wedge:
        return above ? "articStaccatissimoWedgeAbove" : "articStaccatissimoWedgeBelow";
    case ArticulationKind::staccatissimo_stroke:
        return above ? "articStaccatissimoStrokeAbove" : "articStaccatissimoStrokeBelow";
    case ArticulationKind::tenuto:
        return above ? "articTenutoAbove" : "articTenutoBelow";
    case ArticulationKind::portato:
        return above ? "articTenutoStaccatoAbove" : "articTenutoStaccatoBelow";
    case ArticulationKind::accent:
        return above ? "articAccentAbove" : "articAccentBelow";
    case ArticulationKind::marcato:
        return above ? "articMarcatoAbove" : "articMarcatoBelow";
    case ArticulationKind::stress:
        return above ? "articStressAbove" : "articStressBelow";
    case ArticulationKind::unstress:
        return above ? "articUnstressAbove" : "articUnstressBelow";
    case ArticulationKind::soft_accent:
        return above ? "articSoftAccentAbove" : "articSoftAccentBelow";
    case ArticulationKind::fermata_short:
        return above ? "fermataShortAbove" : "fermataShortBelow";
    case ArticulationKind::fermata:
        return above ? "fermataAbove" : "fermataBelow";
    case ArticulationKind::fermata_long:
        return above ? "fermataLongAbove" : "fermataLongBelow";
    case ArticulationKind::fermata_very_long:
        return above ? "fermataVeryLongAbove" : "fermataVeryLongBelow";
    case ArticulationKind::fermata_short_henze:
        return above ? "fermataShortHenzeAbove" : "fermataShortHenzeBelow";
    case ArticulationKind::fermata_long_henze:
        return above ? "fermataLongHenzeAbove" : "fermataLongHenzeBelow";
    case ArticulationKind::up_bow:
        return above ? "stringsUpBow" : "stringsUpBowTurned";
    case ArticulationKind::down_bow:
        return above ? "stringsDownBow" : "stringsDownBowTurned";
    case ArticulationKind::harmonic:
        return "stringsHarmonic";
    case ArticulationKind::open:
        return "brassMuteOpen";
    case ArticulationKind::stopped:
        return "brassMuteClosed";
    case ArticulationKind::snap_pizzicato:
        return above ? "pluckedSnapPizzicatoAbove" : "pluckedSnapPizzicatoBelow";
    case ArticulationKind::left_hand_pizzicato:
        return "pluckedLeftHandPizzicato";
    }
    return "";
}

bool hyphen_after(Syllabic syllabic) noexcept {
    return syllabic == Syllabic::begin || syllabic == Syllabic::middle;
}

namespace {

core::Result<ChordStep> written_step(const ChordStep& concert, const SpelledInterval& inverse) {
    SpelledPitch p = SpelledPitch::make(Letter::C, Rational(), 4).value();
    JM_ASSIGN(p, SpelledPitch::make(concert.letter, concert.alteration, 4));
    JM_ASSIGN(p, transpose(p, inverse));
    return ChordStep{p.letter(), p.alteration()};
}

core::Result<ChordHarmony> written_one(const ChordHarmony& h, const SpelledInterval& inverse) {
    ChordHarmony out = h;
    if (h.root) {
        JM_ASSIGN(out.root, written_step(*h.root, inverse));
    }
    if (h.bass) {
        JM_ASSIGN(out.bass, written_step(*h.bass, inverse));
    }
    return out;
}

} // namespace

core::Result<ChordHarmony> written_harmony(const ChordHarmony& concert,
                                           const SpelledInterval& transposition) noexcept {
    return detail::guarded<core::Result<ChordHarmony>>(
        "written_harmony", [&]() -> core::Result<ChordHarmony> {
            SpelledInterval inverse;
            JM_ASSIGN(inverse, transposition.negated());
            return written_one(concert, inverse);
        });
}

} // namespace jubelle::model
