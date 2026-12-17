// Tests of attachments (SPEC-001 section 5.8): hosts, common properties,
// each kind's data and value rules, and the invariants INV-009, INV-013,
// INV-019, INV-029, INV-032 to INV-034. T-M01-06d.
#include "marking_support.h"

#include <catch2/catch_test_macros.hpp>

using namespace jm_test;

namespace {

ChordSymbol chord_symbol(Letter root, std::int64_t alteration = 0,
                         ChordQuality quality = ChordQuality::major) {
    ChordSymbol c;
    c.harmony.root = ChordStep{root, rat(alteration)};
    c.harmony.quality = quality;
    return c;
}

} // namespace

TEST_CASE("SPEC-001-R-063 SPEC-001-INV-029 every attachment has one host of an allowed kind",
          "[model][attachment]") {
    MarkFixture fx;
    MarkDoc& d = fx.d;
    const auto events = fx.quarters(fx.flute_staff, 0);
    const Id note = fx.note_of(events[0]);
    // Note-level, event-level, staff-position and system-position kinds on
    // their hosts.
    d.attach(note, Fingering{"2", std::nullopt});
    d.attach(note, StringNumber{3});
    d.attach(note, GuitarBend{});
    d.attach(note, Tapping{});
    d.attach(note, Articulation{ArticulationKind::harmonic});
    d.attach(events[0], Articulation{ArticulationKind::staccato});
    d.attach(events[1], JazzArticulation{});
    d.attach(events[1], Ornament{});
    d.attach(events[2], Arpeggio{ArpeggioDirection::up});
    LyricSyllable lyric;
    lyric.text = {run("la")};
    d.attach(events[3], lyric);
    d.staff_attach(fx.flow, fx.flute_staff, fx.at(0), Dynamic{DynamicKind::p, "", {}, {}, {}});
    d.staff_attach(fx.flow, fx.flute_staff, fx.at(0, rat(1, 4)), BreathMark{});
    d.staff_attach(fx.flow, fx.flute_staff, fx.at(1), Text{TextKind::expression, {run("dolce")}, {}});
    d.staff_attach(fx.flow, fx.flute_staff, fx.at(1),
                   PlayingTechnique{"strings.pizzicato", "strings.bowing", {}});
    d.staff_attach(fx.flow, fx.flute_staff, fx.at(2), chord_symbol(Letter::F));
    FretboardDiagram diagram;
    diagram.strings.assign(6, StringState{});
    d.staff_attach(fx.flow, fx.flute_staff, fx.at(2), diagram);
    d.system_attach(fx.flow, fx.at(0), RehearsalMark{});
    d.system_attach(fx.flow, fx.at(3), Text{TextKind::system_text, {run("Swing")}, {}});
    CHECK(valid_all(d.score));
    CHECK(d.score.children(note, Slot::note_attachments).size() == 5);
    CHECK(d.score.children(events[0], Slot::event_attachments).size() == 1);

    // The host kinds of the owner slots.
    CHECK(host_of_slot(Slot::note_attachments) == AttachmentHost::note);
    CHECK(host_of_slot(Slot::timeline_attachments) == AttachmentHost::staff_position);
    CHECK_FALSE(host_of_slot(Slot::event_notes).has_value());
    CHECK(slot_of_host(AttachmentHost::system_position) == Slot::flow_attachments);

    // A kind on a host it does not allow: the primitive applies (hosts are
    // checked by the validator, like every invariant), the validator
    // reports SPEC-001-INV-029.
    {
        MarkDoc w(d.score);
        w.attach(events[0], Dynamic{});
        CHECK(violates_all(w.score, "SPEC-001-INV-029"));
    }
    {
        MarkDoc w(d.score);
        w.attach(note, Ornament{});
        CHECK(violates_all(w.score, "SPEC-001-INV-029"));
    }
    {
        MarkDoc w(d.score);
        w.staff_attach(fx.flow, fx.flute_staff, fx.at(0), RehearsalMark{});
        CHECK(violates_all(w.score, "SPEC-001-INV-029"));
    }
    {
        MarkDoc w(d.score);
        w.system_attach(fx.flow, fx.at(0), Text{TextKind::staff_text, {run("x")}, {}});
        CHECK(violates_all(w.score, "SPEC-001-INV-029"));
    }
    // A position stored on an event host.
    {
        MarkDoc w(d.score);
        w.attach(events[0], att(Articulation{}, fx.at(1)));
        CHECK(violates_all(w.score, "SPEC-001-INV-029"));
    }
    // A capo change on a staff whose instrument has no tablature tuning.
    {
        MarkDoc w(d.score);
        w.staff_attach(fx.flow, fx.flute_staff, fx.at(0), CapoChange{2});
        CHECK(violates_all(w.score, "SPEC-001-INV-029"));
    }
    // A move of an attachment to a slot of another kind is refused.
    const Id staccato = d.score.children(events[0], Slot::event_attachments)[0];
    CHECK_FALSE(apply_primitive(d.score, make_move(d.score, staccato, events[1], Slot::event_notes, 0).value())
                    .has_value());
    // Moving it to another event keeps its ID (SPEC-001-R-157).
    MarkDoc m(d.score);
    m.apply(make_move(m.score, staccato, events[2], Slot::event_attachments, 0).value());
    CHECK(m.score.find(staccato)->parent == events[2]);
    CHECK(valid_all(m.score));
}

TEST_CASE("SPEC-001-R-221 SPEC-001-INV-029 guitar bends and tapping only on pitched notes",
          "[model][attachment]") {
    MarkFixture fx;
    MarkDoc& d = fx.d;
    NoteData slash;
    slash.kind = PitchKind::slash;
    const auto events = d.fill(fx.flow, fx.flute_staff, fx.bar(0), {note_item(nv(whole), slash)});
    const Id note = fx.note_of(events[0]);
    MarkDoc w(d.score);
    w.attach(note, Tapping{});
    CHECK(violates_all(w.score, "SPEC-001-INV-029"));
    MarkDoc v(d.score);
    v.attach(note, GuitarBend{});
    CHECK(violates_all(v.score, "SPEC-001-INV-029"));
    // Bend amount: > 0 and <= 4 semitones, default 2 (OD-912).
    CHECK(GuitarBend{}.amount == rat(2));
    CHECK(create_error(d, note, Slot::note_attachments, att(GuitarBend{rat(0), false, false})) ==
          ErrorCode::model_precondition);
    CHECK(create_error(d, note, Slot::note_attachments, att(GuitarBend{rat(9, 2), false, false})) ==
          ErrorCode::model_precondition);
    CHECK(creates(d, note, Slot::note_attachments, att(GuitarBend{rat(1, 2), true, true})));
}

TEST_CASE("SPEC-001-R-064 SPEC-001-R-065 SPEC-001-R-005 common properties: placement, visibility, layout scope, "
          "colour, playback block, voice",
          "[model][attachment]") {
    MarkFixture fx;
    MarkDoc& d = fx.d;
    const Id dyn = d.staff_attach(fx.flow, fx.flute_staff, fx.at(0), Dynamic{}, 2);
    CHECK(std::get<AttachmentData>(d.score.find(dyn)->data).voice == std::optional<std::int64_t>(2));
    d.set(dyn, Property::attachment_placement, Placement::below);
    d.set(dyn, Property::attachment_visible, false);
    d.set(dyn, Property::attachment_colour, std::optional<Colour>(Colour{10, 20, 30, 255}));
    d.set(dyn, Property::attachment_layout_scope, LayoutScope{LayoutScopeKind::parts_only, {}});
    d.set(dyn, Property::attachment_playback,
          PlaybackOverrides{{"length", rat(1, 2)}, {"velocity", rat(90)}});
    d.set(dyn, Property::attachment_voice, std::optional<std::int64_t>());
    CHECK(valid_all(d.score));
    // An empty explicit set applies to no layout (OD-913) and is valid.
    d.set(dyn, Property::attachment_layout_scope, LayoutScope{LayoutScopeKind::explicit_set, {}});
    CHECK(valid_all(d.score));
    // A non-empty explicit set refers to layouts (T-M01-06g): a flow is not one.
    auto layouts = make_set(d.score, dyn, Property::attachment_layout_scope,
                            LayoutScope{LayoutScopeKind::explicit_set, {fx.flow}});
    CHECK(violates_all(apply_primitive(d.score, *layouts).value(), "SPEC-001-INV-003"));
    // Layouts listed without an explicit set; an unsorted playback block; a
    // voice outside 1-8; a placement outside the enumeration.
    CHECK(d.fails_with(make_set(d.score, dyn, Property::attachment_layout_scope,
                                LayoutScope{LayoutScopeKind::all, {fx.flow}})
                           .value()) == ErrorCode::model_precondition);
    CHECK(d.fails_with(make_set(d.score, dyn, Property::attachment_playback,
                                PlaybackOverrides{{"velocity", rat(1)}, {"length", rat(1)}})
                           .value()) == ErrorCode::model_precondition);
    CHECK(d.fails_with(make_set(d.score, dyn, Property::attachment_playback,
                                PlaybackOverrides{{"Bad Id", rat(1)}})
                           .value()) == ErrorCode::model_precondition);
    CHECK(d.fails_with(make_set(d.score, dyn, Property::attachment_voice,
                                std::optional<std::int64_t>(9))
                           .value()) == ErrorCode::model_precondition);
    CHECK(d.fails_with(make_set(d.score, dyn, Property::attachment_placement,
                                static_cast<Placement>(7))
                           .value()) == ErrorCode::model_precondition);
}

TEST_CASE("SPEC-001-R-066 articulations are kind identifiers with SMuFL glyphs derived from kind "
          "and placement",
          "[model][attachment]") {
    MarkFixture fx;
    const auto events = fx.quarters(fx.flute_staff, 0);
    for (int k = 0; k <= static_cast<int>(ArticulationKind::left_hand_pizzicato); ++k) {
        const auto kind = static_cast<ArticulationKind>(k);
        fx.d.attach(events[0], Articulation{kind});
        const std::string above = articulation_glyph(kind, true);
        const std::string below = articulation_glyph(kind, false);
        CHECK_FALSE(above.empty());
        CHECK_FALSE(below.empty());
    }
    CHECK(valid_all(fx.d.score));
    CHECK(std::string(articulation_glyph(ArticulationKind::staccato, true)) == "articStaccatoAbove");
    CHECK(std::string(articulation_glyph(ArticulationKind::staccato, false)) == "articStaccatoBelow");
    CHECK(std::string(articulation_glyph(ArticulationKind::portato, true)) ==
          "articTenutoStaccatoAbove");
    CHECK(std::string(articulation_glyph(ArticulationKind::marcato, false)) == "articMarcatoBelow");
    CHECK(create_error(fx.d, events[0], Slot::event_attachments,
                       att(Articulation{static_cast<ArticulationKind>(40)})) ==
          ErrorCode::model_precondition);
}

TEST_CASE("SPEC-001-R-067 jazz articulations carry direction, style and the owner's playback "
          "overrides",
          "[model][attachment]") {
    MarkFixture fx;
    MarkDoc& d = fx.d;
    const auto events = fx.quarters(fx.flute_staff, 0);
    JazzArticulation fall;
    fall.kind = JazzKind::fall;
    fall.length = JazzLength::long_length;
    fall.style = JazzStyle::rough;
    fall.start = rat(1, 2);
    fall.range = rat(5);
    fall.contour_length = rat(1, 4);
    fall.curve = rat(-1, 2);
    d.attach(events[0], fall);
    JazzArticulation bend;
    bend.kind = JazzKind::bend;
    bend.depth = rat(1, 2);
    d.attach(events[1], bend);
    JazzArticulation turn;
    turn.kind = JazzKind::jazz_turn;
    turn.turn_speed = rat(8);
    turn.turn_width = TurnWidth::whole_step;
    turn.turn_start = TurnStart::before_beat;
    d.attach(events[2], turn);
    CHECK(valid_all(d.score));
    // Turn overrides on a fall; contour overrides on a turn; a style on a
    // doit; a depth on a fall; a start outside 0..1.
    JazzArticulation bad1 = fall;
    bad1.turn_speed = rat(1);
    JazzArticulation bad2 = turn;
    bad2.curve = rat(0);
    JazzArticulation bad3;
    bad3.kind = JazzKind::doit;
    bad3.style = JazzStyle::rough;
    JazzArticulation bad4 = fall;
    bad4.depth = rat(1);
    JazzArticulation bad5 = fall;
    bad5.start = rat(3, 2);
    for (const JazzArticulation& bad : {bad1, bad2, bad3, bad4, bad5}) {
        CHECK(create_error(d, events[3], Slot::event_attachments, att(bad)) ==
              ErrorCode::model_precondition);
    }
}

TEST_CASE("SPEC-001-R-068 ornaments: kinds, accidentals, trill auxiliary, playback overrides",
          "[model][attachment]") {
    MarkFixture fx;
    MarkDoc& d = fx.d;
    const auto events = fx.quarters(fx.flute_staff, 0);
    Ornament trill;
    trill.auxiliary = pitch(Letter::D, -1, 5);
    trill.speed = rat(12);
    trill.start = OrnamentStart::upper;
    d.attach(events[0], trill);
    Ornament turn;
    turn.kind = OrnamentKind::turn_with_slash;
    turn.above = rat(1);
    turn.below = rat(-1);
    d.attach(events[1], turn);
    for (OrnamentKind k : {OrnamentKind::mordent, OrnamentKind::inverted_mordent,
                           OrnamentKind::long_mordent, OrnamentKind::long_inverted_mordent,
                           OrnamentKind::inverted_turn}) {
        Ornament o;
        o.kind = k;
        d.attach(events[2], o);
    }
    CHECK(valid_all(d.score));
    Ornament both = trill;
    both.above = rat(1);
    Ornament mordent_aux;
    mordent_aux.kind = OrnamentKind::mordent;
    mordent_aux.auxiliary = pitch(Letter::E, 0, 5);
    Ornament wide;
    wide.above = rat(4);
    for (const Ornament& bad : {both, mordent_aux, wide}) {
        CHECK(create_error(d, events[3], Slot::event_attachments, att(bad)) ==
              ErrorCode::model_precondition);
    }
}

TEST_CASE("SPEC-001-R-069 SPEC-001-R-070 arpeggios on events; breath marks and caesuras at staff "
          "positions with an optional pause",
          "[model][attachment]") {
    MarkFixture fx;
    MarkDoc& d = fx.d;
    const auto events = fx.quarters(fx.flute_staff, 0);
    for (int k = 0; k <= static_cast<int>(ArpeggioDirection::non_arpeggio); ++k) {
        d.attach(events[0], Arpeggio{static_cast<ArpeggioDirection>(k)});
    }
    for (int k = 0; k <= static_cast<int>(BreathKind::short_caesura); ++k) {
        d.staff_attach(fx.flow, fx.flute_staff, fx.at(1), BreathMark{static_cast<BreathKind>(k), rat(1, 2)});
    }
    CHECK(valid_all(d.score));
    CHECK(create_error(d, d.timeline(fx.flow, fx.flute_staff), Slot::timeline_attachments,
                       att(BreathMark{BreathKind::caesura, rat(-1)}, fx.at(0))) ==
          ErrorCode::model_precondition);
}

TEST_CASE("SPEC-001-R-071 dynamics: kinds or custom text, prefix and suffix, playback level",
          "[model][attachment]") {
    MarkFixture fx;
    MarkDoc& d = fx.d;
    for (int k = 0; k < static_cast<int>(DynamicKind::custom); ++k) {
        d.staff_attach(fx.flow, fx.flute_staff, fx.at(0),
                       Dynamic{static_cast<DynamicKind>(k), "", {}, {}, {}});
    }
    const Id sub = d.staff_attach(fx.flow, fx.flute_staff, fx.at(1),
                                  Dynamic{DynamicKind::p, "", std::string("subito"), std::nullopt, rat(-6)});
    d.staff_attach(fx.flow, fx.flute_staff, fx.at(2),
                   Dynamic{DynamicKind::custom, "poco f", std::string("più"), std::string("molto"), {}});
    CHECK(valid_all(d.score));
    CHECK(d.content_of<Dynamic>(sub).level_db == rat(-6));
    const Id tl = d.timeline(fx.flow, fx.flute_staff);
    CHECK(create_error(d, tl, Slot::timeline_attachments,
                       att(Dynamic{DynamicKind::custom, "", {}, {}, {}}, fx.at(0))) ==
          ErrorCode::model_precondition);
    CHECK(create_error(d, tl, Slot::timeline_attachments,
                       att(Dynamic{DynamicKind::mf, "text", {}, {}, {}}, fx.at(0))) ==
          ErrorCode::model_precondition);
}

TEST_CASE("SPEC-001-R-072 SPEC-001-R-073 SPEC-001-R-215 text kinds, rich text runs and playing "
          "techniques by identifier",
          "[model][attachment]") {
    MarkFixture fx;
    MarkDoc& d = fx.d;
    TextRun bold = run("dolce");
    bold.bold = true;
    bold.italic = true;
    bold.font_family = "Serif";
    bold.size = rat(12);
    TextRun symbol = run("segno");
    symbol.kind = RunKind::symbol;
    TextRun field = run("part.name");
    field.kind = RunKind::field;
    field.script = RunScript::superscript;
    d.staff_attach(fx.flow, fx.flute_staff, fx.at(0), Text{TextKind::staff_text, {bold, symbol, field}, {}});
    // An expression with an explicit playing-technique link.
    const Id expr = d.staff_attach(fx.flow, fx.flute_staff, fx.at(1),
                                   Text{TextKind::expression, {run("with mute")}, std::string("brass.mute.straight")});
    // Playing techniques: identifier and cancel group; displayed text
    // derived (empty) or overridden.
    d.staff_attach(fx.flow, fx.flute_staff, fx.at(2), PlayingTechnique{"strings.pizzicato", "strings.bowing", {}});
    const Id arco = d.staff_attach(fx.flow, fx.flute_staff, fx.at(3),
                                   PlayingTechnique{"strings.arco", "strings.bowing", {run("arco")}});
    CHECK(valid_all(d.score));
    CHECK(d.content_of<Text>(expr).technique_link == std::optional<std::string>("brass.mute.straight"));
    CHECK(d.content_of<PlayingTechnique>(arco).cancel_group == "strings.bowing");
    const Id tl = d.timeline(fx.flow, fx.flute_staff);
    // No run; an empty run; a symbol that is not a glyph name; a field
    // token with braces; a link on staff text; a technique without an
    // identifier; a text style reference (the library is a later task's).
    TextRun bad_symbol = run("not a glyph");
    bad_symbol.kind = RunKind::symbol;
    TextRun bad_field = run("{title}");
    bad_field.kind = RunKind::field;
    const std::vector<AttachmentContent> bad = {
        Text{TextKind::staff_text, {}, {}},
        Text{TextKind::staff_text, {run("")}, {}},
        Text{TextKind::staff_text, {bad_symbol}, {}},
        Text{TextKind::staff_text, {bad_field}, {}},
        Text{TextKind::staff_text, {run("x")}, std::string("brass.mute.straight")},
        PlayingTechnique{"", "strings.bowing", {}},
        PlayingTechnique{"Strings Pizz", "strings.bowing", {}},
    };
    for (const AttachmentContent& c : bad) {
        CHECK(create_error(d, tl, Slot::timeline_attachments, att(c, fx.at(0))) ==
              ErrorCode::model_precondition);
    }
    TextRun styled = run("x");
    styled.style = fx.flow;
    // T-M01-06f: a style is a reference to the text-style library; the value
    // check accepts it, and a reference to a flow is SPEC-001-INV-003.
    MarkDoc styled_doc(d.score);
    styled_doc.staff_attach(fx.flow, fx.flute_staff, fx.at(0),
                            Text{TextKind::staff_text, {styled}, {}});
    CHECK(violates_all(styled_doc.score, "SPEC-001-INV-003"));
}

TEST_CASE("SPEC-001-R-074 SPEC-001-R-187 rehearsal marks: automatic or explicit label, enclosure; the automatic "
          "label is not stored",
          "[model][attachment]") {
    MarkFixture fx;
    MarkDoc& d = fx.d;
    const Id a = d.system_attach(fx.flow, fx.at(0), RehearsalMark{});
    const Id b = d.system_attach(fx.flow, fx.at(2), RehearsalMark{std::string("Intro"), Enclosure::circle});
    CHECK(valid_all(d.score));
    CHECK_FALSE(d.content_of<RehearsalMark>(a).label.has_value());
    CHECK(d.content_of<RehearsalMark>(b).label == std::optional<std::string>("Intro"));
    CHECK(create_error(d, fx.flow, Slot::flow_attachments,
                       att(RehearsalMark{std::string(""), Enclosure::box}, fx.at(0))) ==
          ErrorCode::model_precondition);
}

TEST_CASE("SPEC-001-R-075 SPEC-001-R-076 SPEC-001-INV-032 lyrics: lines, syllabic types, "
          "elision and extenders on one staff and voice",
          "[model][attachment]") {
    MarkFixture fx;
    MarkDoc& d = fx.d;
    const auto v1 = fx.quarters(fx.flute_staff, 0, 1);
    const auto v2 = d.fill(fx.flow, fx.flute_staff, fx.bar(0), {rest(nv(half)), chord(nv(half), {pitch(Letter::A, 0, 4)})}, 2);
    LyricSyllable first;
    first.text = {run("Glo")};
    first.syllabic = Syllabic::begin;
    first.verse_label = "1.";
    first.extender = v1[2];
    d.attach(v1[0], first);
    LyricSyllable second;
    second.line = 2;
    second.line_kind = LyricLineKind::translation;
    second.text = {run("ri")};
    second.syllabic = Syllabic::middle;
    second.elision = true;
    d.attach(v1[1], second);
    // A verse following voice 2 (R-076).
    LyricSyllable alto;
    alto.text = {run("a")};
    d.attach(v2[1], alto);
    CHECK(valid_all(d.score));
    CHECK(hyphen_after(Syllabic::begin));
    CHECK(hyphen_after(Syllabic::middle));
    CHECK_FALSE(hyphen_after(Syllabic::end));
    CHECK_FALSE(hyphen_after(Syllabic::single));
    // Extenders ending before the host, or on another voice: INV-032.
    {
        MarkDoc w(d.score);
        LyricSyllable back;
        back.text = {run("x")};
        back.extender = v1[0];
        w.attach(v1[3], back);
        CHECK(violates_all(w.score, "SPEC-001-INV-032"));
    }
    {
        MarkDoc w(d.score);
        LyricSyllable other;
        other.text = {run("x")};
        other.extender = v2[1];
        w.attach(v1[0], other);
        CHECK(violates_all(w.score, "SPEC-001-INV-032"));
    }
    // Line numbers start at 1; text is required.
    LyricSyllable zero;
    zero.line = 0;
    zero.text = {run("x")};
    CHECK(create_error(d, v1[3], Slot::event_attachments, att(zero)) == ErrorCode::model_precondition);
    CHECK(create_error(d, v1[3], Slot::event_attachments, att(LyricSyllable{})) ==
          ErrorCode::model_precondition);
}

TEST_CASE("SPEC-001-R-077 SPEC-001-R-079 SPEC-001-R-080 SPEC-001-INV-033 chord symbols are stored "
          "semantically in concert pitch",
          "[model][attachment]") {
    MarkFixture fx;
    MarkDoc& d = fx.d;
    ChordSymbol c = chord_symbol(Letter::B, -1, ChordQuality::dominant);
    c.harmony.extension = ChordExtension::thirteenth;
    c.harmony.alterations = {ChordDegree{9, rat(-1)}, ChordDegree{11, rat(1)}};
    c.harmony.omissions = {5};
    c.harmony.additions = {ChordDegree{2, rat(0)}};
    c.harmony.bass = ChordStep{Letter::D, rat(0)};
    c.upper = chord_symbol(Letter::A, 0, ChordQuality::major).harmony;
    c.polychord_display = PolychordDisplay::slash;
    c.optional_chord = true;
    c.typed = "Bb13(b9#11)/D";
    c.identified_by = "identifier 1.0";
    const Id sym = d.staff_attach(fx.flow, fx.flute_staff, fx.at(0), c);
    ChordSymbol nc;
    nc.harmony.quality = ChordQuality::no_chord;
    d.staff_attach(fx.flow, fx.flute_staff, fx.at(1), nc);
    ChordSymbol other = chord_symbol(Letter::C);
    other.harmony.quality = ChordQuality::other;
    other.harmony.quality_text = "Tristan";
    d.staff_attach(fx.flow, fx.flute_staff, fx.at(2), other);
    CHECK(valid_all(d.score));
    CHECK(d.content_of<ChordSymbol>(sym) == c);
    // R-079: written for a B-flat instrument (concert = written - M2): the
    // root Bb becomes C, the bass D becomes E.
    auto written = written_harmony(c.harmony, interval(-1, -2));
    REQUIRE(written.has_value());
    CHECK(written->root == std::optional<ChordStep>(ChordStep{Letter::C, rat(0)}));
    CHECK(written->bass == std::optional<ChordStep>(ChordStep{Letter::E, rat(0)}));
    CHECK(written->alterations == c.harmony.alterations);
    // INV-033: alterations of root and bass within [-2, +2]; N.C. without a
    // root; every other quality with one.
    {
        MarkDoc w(d.score);
        w.staff_attach(fx.flow, fx.flute_staff, fx.at(3), chord_symbol(Letter::C, 3));
        CHECK(violates_all(w.score, "SPEC-001-INV-033"));
    }
    {
        MarkDoc w(d.score);
        ChordSymbol bad = nc;
        bad.harmony.root = ChordStep{Letter::C, rat(0)};
        w.staff_attach(fx.flow, fx.flute_staff, fx.at(3), bad);
        CHECK(violates_all(w.score, "SPEC-001-INV-033"));
    }
    {
        MarkDoc w(d.score);
        ChordSymbol bad = chord_symbol(Letter::C);
        bad.harmony.root.reset();
        w.staff_attach(fx.flow, fx.flute_staff, fx.at(3), bad);
        CHECK(violates_all(w.score, "SPEC-001-INV-033"));
    }
    {
        MarkDoc w(d.score);
        ChordSymbol bad = chord_symbol(Letter::C);
        bad.harmony.bass = ChordStep{static_cast<Letter>(9), rat(0)};
        w.staff_attach(fx.flow, fx.flute_staff, fx.at(3), bad);
        CHECK(violates_all(w.score, "SPEC-001-INV-033"));
    }
    // Value rules: "other" needs its text; degrees 1-15; a display
    // convention is a reference to a later task's library.
    const Id tl = d.timeline(fx.flow, fx.flute_staff);
    ChordSymbol no_text = chord_symbol(Letter::C, 0, ChordQuality::other);
    ChordSymbol bad_degree = chord_symbol(Letter::C);
    bad_degree.harmony.alterations = {ChordDegree{16, rat(1)}};
    CHECK(create_error(d, tl, Slot::timeline_attachments, att(no_text, fx.at(0))) ==
          ErrorCode::model_precondition);
    CHECK(create_error(d, tl, Slot::timeline_attachments, att(bad_degree, fx.at(0))) ==
          ErrorCode::model_precondition);
    ChordSymbol conv = chord_symbol(Letter::C);
    conv.convention = fx.flow;
    // T-M01-06f: a convention is a reference to the conventions library; the
    // value check accepts it, and a reference to a flow is SPEC-001-INV-003.
    MarkDoc conv_doc(d.score);
    conv_doc.staff_attach(fx.flow, fx.flute_staff, fx.at(0), conv);
    CHECK(violates_all(conv_doc.score, "SPEC-001-INV-003"));
}

TEST_CASE("SPEC-001-R-081 SPEC-001-INV-034 fretboard diagrams: strings, barres, dots and the link "
          "to the chord symbol at the same position",
          "[model][attachment]") {
    MarkFixture fx;
    MarkDoc& d = fx.d;
    const Id sym = d.staff_attach(fx.flow, fx.flute_staff, fx.at(0), chord_symbol(Letter::F));
    FretboardDiagram f;
    f.base_fret = 1;
    f.strings = {StringState{StringStateKind::fretted, 1, FretFinger::one},
                 StringState{StringStateKind::fretted, 3, FretFinger::three},
                 StringState{StringStateKind::fretted, 3, FretFinger::four},
                 StringState{StringStateKind::fretted, 2, FretFinger::two},
                 StringState{StringStateKind::fretted, 1, FretFinger::one},
                 StringState{StringStateKind::open, 0, FretFinger::none}};
    f.barres = {Barre{1, 1, 5, FretFinger::one}};
    f.dots = {DiagramDot{2, 5, DotShape::square}};
    f.chord_symbol = sym;
    const Id diagram = d.staff_attach(fx.flow, fx.flute_staff, fx.at(0), f);
    CHECK(valid_all(d.score));
    // INV-034: per-string data length and barre range.
    {
        FretboardDiagram bad = f;
        bad.strings.pop_back();
        Score s = with_data(d.score, diagram, [&](ObjectData& data) {
            std::get<AttachmentData>(data).content = bad;
        });
        CHECK(violates_all(s, "SPEC-001-INV-034"));
    }
    {
        FretboardDiagram bad = f;
        bad.barres = {Barre{1, 2, 7, FretFinger::none}};
        Score s = with_data(d.score, diagram, [&](ObjectData& data) {
            std::get<AttachmentData>(data).content = bad;
        });
        CHECK(violates_all(s, "SPEC-001-INV-034"));
    }
    // The link names the chord symbol at the same position (R-081).
    {
        MarkDoc w(d.score);
        FretboardDiagram moved = f;
        w.staff_attach(fx.flow, fx.flute_staff, fx.at(1), moved);
        CHECK(violates_all(w.score, "SPEC-001-R-081"));
    }
    // Value rules: a fretted string needs a fret >= 1; an open string has
    // no finger; at most 16 strings.
    const Id tl = d.timeline(fx.flow, fx.flute_staff);
    FretboardDiagram v1 = f;
    v1.strings[0] = StringState{StringStateKind::fretted, 0, FretFinger::none};
    FretboardDiagram v2 = f;
    v2.strings[5] = StringState{StringStateKind::open, 0, FretFinger::two};
    FretboardDiagram v3 = f;
    v3.string_count = 17;
    v1.chord_symbol = v2.chord_symbol = v3.chord_symbol = Id();
    for (const FretboardDiagram& bad : {v1, v2, v3}) {
        CHECK(create_error(d, tl, Slot::timeline_attachments, att(bad, fx.at(0))) ==
              ErrorCode::model_precondition);
    }
}

TEST_CASE("SPEC-001-R-082 SPEC-001-R-054 fingerings and string numbers are note-level attachments",
          "[model][attachment]") {
    MarkFixture fx;
    MarkDoc& d = fx.d;
    const auto events = fx.quarters(fx.flute_staff, 0);
    const Id note = fx.note_of(events[0]);
    d.attach(note, Fingering{"4", std::string("3")});
    d.attach(note, Fingering{"p", std::nullopt});
    d.attach(note, StringNumber{2});
    CHECK(valid_all(d.score));
    CHECK(create_error(d, note, Slot::note_attachments, att(Fingering{"6", std::nullopt})) ==
          ErrorCode::model_precondition);
    CHECK(create_error(d, note, Slot::note_attachments, att(Fingering{"4", std::string("x")})) ==
          ErrorCode::model_precondition);
    CHECK(create_error(d, note, Slot::note_attachments, att(StringNumber{0})) ==
          ErrorCode::model_precondition);
}

TEST_CASE("SPEC-001-R-027 SPEC-001-R-063 capo changes at staff positions of fretted instruments",
          "[model][attachment]") {
    MarkDoc d;
    const Id guitar = d.add_player("Guitar");
    const Id inst = d.first_instrument(guitar);
    const Id tuning = d.allocate(1);
    TuningData td;
    td.strings = {TuningString{pitch(Letter::E, 0, 4), 0}, TuningString{pitch(Letter::B, 0, 3), 0}};
    td.frets = 20;
    d.apply(CreatePrimitive{Id(), Slot::score_tunings, 0, {Object{tuning, Id(), Slot::score_tunings, td}}});
    d.set(inst, Property::instrument_tuning, tuning);
    const Id staff = d.first_staff(inst);
    const Id flow = d.flow({guitar}, 2);
    const Id bar = d.bar(flow, 1);
    const Id capo = d.staff_attach(flow, staff, Anchor{bar, Rational(), 0}, CapoChange{5});
    d.staff_attach(flow, staff, Anchor{bar, rat(1, 2), 0}, CapoChange{});
    CHECK(valid_all(d.score));
    // Past the tuning's frets.
    d.set(capo, Property::attachment_content, AttachmentContent(CapoChange{21}));
    CHECK(violates_all(d.score, "SPEC-001-INV-029"));
}

TEST_CASE("SPEC-001-R-048 SPEC-001-INV-019 events hold attachments, spaces none; the generation "
          "tag is a reference",
          "[model][attachment]") {
    MarkFixture fx;
    MarkDoc& d = fx.d;
    const auto events = d.fill(fx.flow, fx.flute_staff, fx.bar(0),
                               {rest(nv(half)), space(nv(half))});
    // A fermata on a rest is allowed.
    d.attach(events[0], Articulation{ArticulationKind::fermata});
    CHECK(valid_all(d.score));
    MarkDoc w(d.score);
    w.attach(events[1], Articulation{ArticulationKind::staccato});
    CHECK(violates_all(w.score, "SPEC-001-INV-019"));
    // Changing an event to a space while it holds an attachment: the
    // command must delete the attachment in the same transaction (R-048).
    MarkDoc v(d.score);
    v.set(events[0], Property::event_variant, EventVariant::space);
    CHECK(violates_all(v.score, "SPEC-001-INV-019"));
    // The generation tag: none until generation records exist.
    CHECK(std::get<EventData>(d.score.find(events[0])->data).generation_tag == Id());
    CHECK(d.fails_with(make_set(d.score, events[0], Property::event_generation_tag, fx.flow).value()) ==
          ErrorCode::model_unsupported);
}

TEST_CASE("SPEC-001-INV-013 staff and system attachment positions lie in a bar of their flow",
          "[model][attachment][invariant]") {
    MarkFixture fx;
    MarkDoc& d = fx.d;
    d.fill(fx.flow, fx.flute_staff, fx.bar(0),
           {with_grace(chord(nv(whole), {pitch(Letter::C, 0, 5)}), GracePosition::before,
                       {chord(nv(eighth), {pitch(Letter::D, 0, 5)})})});
    const Id dyn = d.staff_attach(fx.flow, fx.flute_staff, fx.at(0, rat(0), -1), Dynamic{});
    const Id mark = d.system_attach(fx.flow, fx.at(0, rat(0), -1), RehearsalMark{});
    CHECK(valid_all(d.score));
    MarkDoc w(d.score);
    w.set(dyn, Property::attachment_position, fx.at(1, rat(0), -1));
    CHECK(violates_all(w.score, "SPEC-001-INV-013"));
    MarkDoc x(d.score);
    x.set(mark, Property::attachment_position, fx.at(0, rat(1)));
    CHECK(violates_all(x.score, "SPEC-001-INV-013"));
    MarkDoc y(d.score);
    y.set(dyn, Property::attachment_position, Anchor{fx.flow, rat(0), 0});
    CHECK(violates_all(y.score, "SPEC-001-INV-013"));
    // The position property refuses negative offsets and positive grace
    // slots outright.
    CHECK(d.fails_with(make_set(d.score, dyn, Property::attachment_position, fx.at(0, rat(-1, 4))).value()) ==
          ErrorCode::model_precondition);
}

TEST_CASE("SPEC-001-INV-009 rationals stored in attachments are normalised",
          "[model][attachment][invariant]") {
    MarkFixture fx;
    MarkDoc& d = fx.d;
    const auto events = fx.quarters(fx.flute_staff, 0);
    d.attach(fx.note_of(events[0]), GuitarBend{Rational::make(6, 4).value(), false, false});
    d.staff_attach(fx.flow, fx.flute_staff, fx.at(0, Rational::make(2, 8).value()), Dynamic{});
    const Id bend = d.score.children(fx.note_of(events[0]), Slot::note_attachments)[0];
    CHECK(d.content_of<GuitarBend>(bend).amount.den() == 2);
    CHECK_FALSE(violates_all(d.score, "SPEC-001-INV-009"));
}
