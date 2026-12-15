// Tests of the score root, metadata, flows, players, instruments, staves,
// drum kits, tunings and import records (SPEC-001 sections 5.2 to 5.5, 6.1,
// 6.2).
#include "jubelle/model/property.h"
#include "support.h"

#include <catch2/catch_test_macros.hpp>

using namespace jm_test;

TEST_CASE("SPEC-001-R-006 a document has one Score with identifier, schema version and allocator",
          "[model][organisation]") {
    const DocumentId id = doc_id(7);
    CHECK(id.is_valid());
    CHECK(id.to_string().size() == 36);
    CHECK(id.to_string()[14] == '4'); // version 4
    auto s = Score::create(id);
    REQUIRE(s.has_value());
    CHECK(s->document_id() == id);
    CHECK(s->schema_version() == current_schema_version);
    CHECK(s->allocator().next_value() == 1);
    CHECK(s->object_count() == 0);
    CHECK(s->children(Id(), Slot::score_players).empty());
    CHECK(s->children(Id(), Slot::score_flows).empty());
    CHECK(validate(*s).has_value());

    auto bad = Score::create(DocumentId{});
    REQUIRE_FALSE(bad.has_value());
    CHECK(bad.error().code() == ErrorCode::model_precondition);
}

TEST_CASE("SPEC-001-R-007 score metadata fields are optional text set through primitives",
          "[model][organisation]") {
    Builder b;
    const Property text[] = {
        Property::score_title,       Property::score_subtitle,   Property::score_composer,
        Property::score_arranger,    Property::score_lyricist,   Property::score_orchestrator,
        Property::score_copyright,   Property::score_publisher,  Property::score_opus,
        Property::score_work_number, Property::score_dedication, Property::score_instructions};
    for (Property p : text) {
        b.set(Id(), p, std::optional<std::string>(std::string(property_info(p).name)));
    }
    CHECK(b.score.metadata().title == std::optional<std::string>("score.title"));
    CHECK(b.score.metadata().instructions == std::optional<std::string>("score.instructions"));
    b.set(Id(), Property::score_creation_date, std::optional<std::string>("2026-12-15T10:30:00Z"));
    b.set(Id(), Property::score_custom_fields,
          std::vector<CustomField>{{"Key", "Bb"}, {"Tempo", "Swing"}});
    CHECK(b.score.metadata().custom_fields.size() == 2);
    CHECK(b.score.metadata().custom_fields[1].name == "Tempo");

    // Dates must be ISO 8601.
    auto bad = make_set(b.score, Id(), Property::score_creation_date,
                        std::optional<std::string>("15/12/2026"));
    REQUIRE(bad.has_value());
    CHECK_FALSE(apply_primitive(b.score, *bad).has_value());
    CHECK(is_iso8601_date("2026-12-15"));
    CHECK(is_iso8601_date("2026-12-15T10:30+01:00"));
    CHECK(is_iso8601_date("2026-12-15T10:30:59.250Z"));
    CHECK_FALSE(is_iso8601_date("2026-13-01"));
    CHECK_FALSE(is_iso8601_date("2026-12-15 10:30"));
}

TEST_CASE("SPEC-001-R-007 save stamps change outside the primitives and are excluded from undo "
          "equality",
          "[model][organisation]") {
    Builder b;
    b.add_player("Flute");
    const Score before = b.score;
    SaveStamps st;
    st.last_modified = "2026-12-15T12:00:00Z";
    st.saved_by = "Jubelle Next 0.0.1";
    auto saved = apply_save_stamps(before, st);
    REQUIRE(saved.has_value());
    CHECK(saved->metadata().last_modified == st.last_modified);
    CHECK(saved->metadata().saved_by == st.saved_by);
    CHECK(saved->allocator() == before.allocator()); // no undo step, no ID
    CHECK_FALSE(canonically_equal(*saved, before, CompareAllocator::yes, CompareSaveStamps::yes));
    CHECK(canonically_equal(*saved, before, CompareAllocator::yes, CompareSaveStamps::no));
    // No primitive can address a save stamp: there is no property for them.
    for (std::size_t i = 0; i < property_count; ++i) {
        const std::string_view name = property_info(static_cast<Property>(i)).name;
        CHECK(name != "score.last_modified");
        CHECK(name != "score.saved_by");
    }
    st.last_modified = "yesterday";
    CHECK_FALSE(apply_save_stamps(before, st).has_value());
}

TEST_CASE("SPEC-001-R-008 project metadata travels with the file and is refreshed as a save stamp",
          "[model][organisation]") {
    Builder b;
    b.set(Id(), Property::project_composition_name, std::optional<std::string>("Blue Hour"));
    b.set(Id(), Property::project_tags, std::vector<std::string>{"big band", "ballad"});
    b.set(Id(), Property::project_category_hint, std::optional<std::string>("Arrangements"));
    CHECK(b.score.project().composition_name == std::optional<std::string>("Blue Hour"));
    CHECK(b.score.project().tags.size() == 2);
    SaveStamps st;
    st.project = ProjectMetadata{std::string("Blue Hour (rev)"), {"ballad"}, std::nullopt};
    auto saved = apply_save_stamps(b.score, st);
    REQUIRE(saved.has_value());
    CHECK(saved->project().composition_name == std::optional<std::string>("Blue Hour (rev)"));
    CHECK(canonically_equal(*saved, b.score, CompareAllocator::yes, CompareSaveStamps::no));
}

TEST_CASE("SPEC-001-R-217 Save As gives a new document identifier as a save stamp",
          "[model][organisation]") {
    Builder b;
    SaveStamps st;
    st.new_document_id = doc_id(99);
    auto saved = apply_save_stamps(b.score, st);
    REQUIRE(saved.has_value());
    CHECK(saved->document_id() == doc_id(99));
    CHECK_FALSE(saved->document_id() == b.score.document_id());
    st.new_document_id = DocumentId{};
    CHECK_FALSE(apply_save_stamps(b.score, st).has_value());
}

TEST_CASE("SPEC-001-R-220 import records: ordered, sparse sorted options, no source path",
          "[model][organisation]") {
    Builder b;
    const Id r = b.allocate(1);
    ImportRecordData d;
    d.source = ImportSourceKind::midi_file;
    d.options = {{"quantise", Rational::make(1, 16).value()}, {"split_point", std::int64_t{60}}};
    d.app_version = "0.0.1";
    d.date = "2026-12-15";
    b.apply(CreatePrimitive{
        Id(), Slot::score_import_records, 0, {Object{r, Id(), Slot::score_import_records, d}}});
    CHECK(b.score.children(Id(), Slot::score_import_records).size() == 1);
    CHECK(validate(b.score).has_value());

    // Unsorted options and a non-ISO date are refused.
    const Id r2 = b.allocate(1);
    ImportRecordData unsorted = d;
    std::swap(unsorted.options[0], unsorted.options[1]);
    CHECK_FALSE(
        apply_primitive(b.score,
                        CreatePrimitive{Id(),
                                        Slot::score_import_records,
                                        1,
                                        {Object{r2, Id(), Slot::score_import_records, unsorted}}})
            .has_value());
    ImportRecordData undated = d;
    undated.date = "today";
    CHECK_FALSE(
        apply_primitive(b.score,
                        CreatePrimitive{Id(),
                                        Slot::score_import_records,
                                        1,
                                        {Object{r2, Id(), Slot::score_import_records, undated}}})
            .has_value());
}

TEST_CASE("SPEC-001-R-009 SPEC-001-R-010 SPEC-001-R-011 flows: header, players taking part, order",
          "[model][organisation]") {
    Builder b;
    const Id p1 = b.add_player("Trumpet");
    const Id p2 = b.add_player("Piano");
    const Id f1 = b.add_flow({p1, p2}, "I. Allegro");
    const Id f2 = b.add_flow({p2}, "II. Adagio");
    b.set(f1, Property::flow_subtitle, std::optional<std::string>("Fast"));
    b.set(f1, Property::flow_number, std::optional<std::int64_t>(1));
    const auto* fd = std::get_if<FlowData>(&b.score.find(f1)->data);
    REQUIRE(fd != nullptr);
    CHECK(fd->title == std::optional<std::string>("I. Allegro"));
    CHECK(fd->subtitle == std::optional<std::string>("Fast"));
    CHECK(fd->number == std::optional<std::int64_t>(1));
    // p1 is tacet in flow 2.
    CHECK(std::get<FlowData>(b.score.find(f2)->data).players == std::vector<Id>{p2});
    // Flows are ordered; Move reorders them and keeps their IDs.
    auto mv = make_move(b.score, f2, Id(), Slot::score_flows, 0);
    REQUIRE(mv.has_value());
    b.apply(*mv);
    CHECK(b.score.children(Id(), Slot::score_flows)[0] == f2);
    CHECK(b.score.children(Id(), Slot::score_flows)[1] == f1);
    CHECK(validate(b.score).has_value());
    // The players-taking-part set is stored sorted (a set): unsorted is refused.
    auto unsorted = make_set(b.score, f1, Property::flow_players, std::vector<Id>{p2, p1});
    REQUIRE(unsorted.has_value());
    CHECK_FALSE(apply_primitive(b.score, *unsorted).has_value());
}

TEST_CASE("SPEC-001-R-013 players: names, number, kind, instruments, family hint, score order",
          "[model][organisation]") {
    Builder b;
    const Id a = b.add_player("Trumpet 1");
    const Id c = b.add_player("Violins I", PlayerKind::section);
    b.set(a, Property::player_number, std::optional<std::int64_t>(1));
    b.set(a, Property::player_family_hint,
          std::optional<InstrumentFamily>(InstrumentFamily::brass));
    const auto& pd = std::get<PlayerData>(b.score.find(a)->data);
    CHECK(pd.name_full == "Trumpet 1");
    CHECK(pd.name_short == "Tru.");
    CHECK(pd.number == std::optional<std::int64_t>(1));
    CHECK(pd.family_hint == std::optional<InstrumentFamily>(InstrumentFamily::brass));
    CHECK(std::get<PlayerData>(b.score.find(c)->data).kind == PlayerKind::section);
    CHECK(b.score.children(Id(), Slot::score_players)[0] == a);
    auto zero = make_set(b.score, a, Property::player_number, std::optional<std::int64_t>(0));
    REQUIRE(zero.has_value());
    CHECK_FALSE(apply_primitive(b.score, *zero).has_value());
}

TEST_CASE("SPEC-001-R-014 player groups: named, nestable, adjacent players",
          "[model][organisation]") {
    Builder b;
    const Id a1 = b.add_player("Alto 1");
    const Id a2 = b.add_player("Alto 2");
    const Id t1 = b.add_player("Tenor 1");
    const Id saxes = b.add_group({a1, a2, t1}, "Saxophones");
    b.set(saxes, Property::group_join_barlines, true);
    b.add_group({a1, a2}, "Altos", saxes);
    CHECK(validate(b.score).has_value());
    CHECK(b.score.children(saxes, Slot::group_subgroups).size() == 1);
    // Non-adjacent members break the rule.
    b.set(saxes, Property::group_members, std::vector<Id>{a1, t1});
    CHECK(violates(b.score, "SPEC-001-R-014"));
}

TEST_CASE("SPEC-001-R-015 instruments: type, names, transposition, ranges, policies, references",
          "[model][organisation]") {
    Builder b;
    const Id p = b.add_player("Trumpet", PlayerKind::individual, interval(-1, -2));
    const Id i = b.first_instrument(p);
    b.set(i, Property::instrument_family, InstrumentFamily::brass);
    b.set(i, Property::instrument_change_name, std::optional<std::string>("Trumpet in B flat"));
    b.set(i, Property::instrument_ranges,
          std::optional<InstrumentRanges>(
              InstrumentRanges{pitch(Letter::E, 0, 3), pitch(Letter::B, -1, 5),
                               pitch(Letter::G, 0, 3), pitch(Letter::C, 0, 5)}));
    b.set(i, Property::instrument_key_signature_policy, KeySignaturePolicy::normal);
    const auto& d = std::get<InstrumentData>(b.score.find(i)->data);
    CHECK(d.transposition == interval(-1, -2)); // concert = written - M2
    CHECK(transpose(pitch(Letter::D, 0, 5), d.transposition).value() == pitch(Letter::C, 0, 5));
    CHECK(d.family == InstrumentFamily::brass);
    CHECK(d.ranges.has_value());
    CHECK(validate(b.score).has_value());
    // A range whose low note is above its high note is refused.
    auto inverted = make_set(b.score, i, Property::instrument_ranges,
                             std::optional<InstrumentRanges>(
                                 InstrumentRanges{pitch(Letter::C, 0, 6), pitch(Letter::C, 0, 5),
                                                  pitch(Letter::C, 0, 5), pitch(Letter::C, 0, 5)}));
    REQUIRE(inverted.has_value());
    CHECK_FALSE(apply_primitive(b.score, *inverted).has_value());
    // Drum kit and tuning references.
    const Id kit = b.add_kit();
    const Id tuning = b.add_tuning();
    b.set(i, Property::instrument_drum_kit, kit);
    b.set(i, Property::instrument_tuning, tuning);
    CHECK(validate(b.score).has_value());
}

TEST_CASE("SPEC-001-R-016 SPEC-001-R-017 instrument changes per player; percussion-multi players",
          "[model][organisation]") {
    Builder b;
    const Id sax = b.add_player("Alto Sax", PlayerKind::individual, interval(-5, -9));
    const Id alto = b.first_instrument(sax);
    const Id flute = b.add_instrument(sax, "Flute");
    const Id perc = b.add_player("Percussion 1", PlayerKind::percussion_multi);
    const Id f = b.add_flow({sax, perc});
    b.add_change(f, sax, alto);
    b.add_change(f, sax, flute, rat(4));
    CHECK(validate(b.score).has_value());
    CHECK(b.score.children(f, Slot::flow_instrument_changes).size() == 2);
    CHECK(std::get<PlayerData>(b.score.find(perc)->data).kind == PlayerKind::percussion_multi);
}

TEST_CASE("SPEC-001-R-019 SPEC-001-R-021 staves: staff types, line counts, clef, size factor",
          "[model][organisation]") {
    Builder b;
    const Id p = b.add_player("Piano");
    const Id i = b.first_instrument(p);
    StaffData lower;
    lower.initial_clef = Clef{ClefKind::f, 4, 0};
    const Id lh = b.add_staff(i, lower);
    CHECK(b.score.children(i, Slot::instrument_staves).size() == 2);
    CHECK(std::get<StaffData>(b.score.find(lh)->data).initial_clef.kind == ClefKind::f);
    const Id rh = b.first_staff(i);
    b.set(rh, Property::staff_size_factor, rat(4, 5));
    CHECK(std::get<StaffData>(b.score.find(rh)->data).size_factor == rat(4, 5));
    // A 1-line percussion staff.
    StaffTypeSpec percussion;
    percussion.kind = StaffKind::percussion;
    b.set(rh, Property::staff_type, percussion);
    b.set(rh, Property::staff_line_count, std::int64_t{1});
    CHECK(validate(b.score).has_value());
    // Clef octave outside -2..+2 and a size factor <= 0 are refused.
    auto clef = make_set(b.score, rh, Property::staff_initial_clef, Clef{ClefKind::g, 2, 3});
    REQUIRE(clef.has_value());
    CHECK_FALSE(apply_primitive(b.score, *clef).has_value());
    auto size = make_set(b.score, rh, Property::staff_size_factor, rat(0));
    REQUIRE(size.has_value());
    CHECK_FALSE(apply_primitive(b.score, *size).has_value());
}

TEST_CASE("SPEC-001-R-020 SPEC-001-R-021 mirror staff: tablature presenting a notation staff",
          "[model][organisation]") {
    Builder b;
    const Id p = b.add_player("Guitar", PlayerKind::individual, interval(-7, -12));
    const Id i = b.first_instrument(p);
    const Id notation = b.first_staff(i);
    const Id tuning = b.add_tuning();
    b.set(i, Property::instrument_tuning, tuning);
    StaffData tab;
    tab.type.kind = StaffKind::tablature;
    tab.type.rhythm_display = TabRhythmDisplay::stems;
    tab.type.fret_style = FretNumberStyle::numbers;
    tab.line_count = 6;
    tab.initial_clef = Clef{ClefKind::tab, 3, 0};
    tab.mirror_source = notation;
    const Id t = b.add_staff(i, tab);
    CHECK(validate(b.score).has_value());
    CHECK(std::get<StaffData>(b.score.find(t)->data).mirror_source == notation);
}

TEST_CASE("SPEC-001-R-025 SPEC-001-R-026 drum kits: components with categories and variants",
          "[model][organisation]") {
    Builder b;
    const Id kit = b.add_kit();
    const Id comp = b.score.children(kit, Slot::kit_components)[0];
    const Id var = b.score.children(comp, Slot::component_variants)[0];
    const auto& cd = std::get<DrumComponentData>(b.score.find(comp)->data);
    CHECK(cd.category.kind == StemExportCategoryKind::snare);
    CHECK(cd.midi_note == 38);
    CHECK(std::get<DrumVariantData>(b.score.find(var)->data).midi_note == 37);
    b.set(comp, Property::component_shortcut, std::optional<std::string>("S"));
    b.set(comp, Property::component_category,
          StemExportCategory{StemExportCategoryKind::user_defined, "Cowbell"});
    // Values outside their ranges are refused.
    const std::pair<Property, PropertyValue> bad[] = {
        {Property::component_midi_note, std::int64_t{128}},
        {Property::component_midi_note, std::int64_t{-1}},
        {Property::component_default_voice, std::int64_t{9}},
        {Property::component_shortcut, std::optional<std::string>("ss")},
        {Property::component_notehead, std::string("not a glyph")},
        {Property::component_category,
         StemExportCategory{StemExportCategoryKind::user_defined, ""}},
        {Property::component_category, StemExportCategory{StemExportCategoryKind::kick, "x"}},
    };
    for (const auto& [prop, value] : bad) {
        auto set = make_set(b.score, comp, prop, value);
        REQUIRE(set.has_value());
        CHECK_FALSE(apply_primitive(b.score, *set).has_value());
    }
    auto vbad = make_set(b.score, var, Property::variant_midi_note, std::int64_t{200});
    REQUIRE(vbad.has_value());
    CHECK_FALSE(apply_primitive(b.score, *vbad).has_value());
}

TEST_CASE("SPEC-001-R-027 tablature tunings: strings, frets, capo, per-string first fret",
          "[model][organisation]") {
    Builder b;
    const Id t = b.add_tuning();
    b.set(t, Property::tuning_capo, std::optional<std::int64_t>(2));
    // Five-string banjo (open G): the fifth string starts at fret 5.
    b.set(t, Property::tuning_strings,
          std::vector<TuningString>{{pitch(Letter::D, 0, 4), 0},
                                    {pitch(Letter::B, 0, 3), 0},
                                    {pitch(Letter::G, 0, 3), 0},
                                    {pitch(Letter::D, 0, 3), 0},
                                    {pitch(Letter::G, 0, 4), 5}});
    CHECK(std::get<TuningData>(b.score.find(t)->data).strings[4].first_fret == 5);
    CHECK(validate(b.score).has_value());
    const std::pair<Property, PropertyValue> bad[] = {
        {Property::tuning_capo, std::optional<std::int64_t>(30)},
        {Property::tuning_frets, std::int64_t{0}},
        {Property::tuning_strings, std::vector<TuningString>{}},
        {Property::tuning_strings, std::vector<TuningString>{{pitch(Letter::E, 0, 2), 23}}},
    };
    for (const auto& [prop, value] : bad) {
        auto set = make_set(b.score, t, prop, value);
        REQUIRE(set.has_value());
        CHECK_FALSE(apply_primitive(b.score, *set).has_value());
    }
}

TEST_CASE("SPEC-001-R-155 SPEC-001-R-156 IDs come from the document counter and are never reused",
          "[model][organisation]") {
    Builder b;
    const Id p = b.add_player("Flute");
    CHECK(p.value() == 1);
    CHECK(b.score.allocator().next_value() == 4);
    // Delete the player; the counter does not go back, and a new player gets
    // fresh IDs.
    auto del = make_delete(b.score, p);
    REQUIRE(del.has_value());
    b.apply(*del);
    CHECK(b.score.allocator().next_value() == 4);
    const Id q = b.add_player("Oboe");
    CHECK(q.value() == 4);
    // An ID that the counter has not handed out cannot be created.
    PlayerData pd;
    pd.instruments = {};
    auto unallocated = apply_primitive(
        b.score, CreatePrimitive{Id(),
                                 Slot::score_players,
                                 0,
                                 {Object{Id::from_value(1000), Id(), Slot::score_players, pd}}});
    REQUIRE_FALSE(unallocated.has_value());
    CHECK(unallocated.error().code() == ErrorCode::model_precondition);
    // Re-creating the deleted subtree with its recorded IDs (redo) is allowed.
    auto redo = apply_primitive(b.score, *inverse(*del).value());
    CHECK(redo.has_value());
}

TEST_CASE("SPEC-001-R-157 moving objects keeps their IDs", "[model][organisation]") {
    Builder b;
    const Id a = b.add_player("A");
    const Id c = b.add_player("C");
    const Id flute = b.add_instrument(a, "Flute");
    auto mv = make_move(b.score, flute, c, Slot::player_instruments, 1);
    REQUIRE(mv.has_value());
    b.apply(*mv);
    CHECK(b.score.find(flute)->parent == c);
    CHECK(b.score.children(c, Slot::player_instruments)[1] == flute);
    CHECK(b.score.children(a, Slot::player_instruments).size() == 1);
    auto reorder = make_move(b.score, c, Id(), Slot::score_players, 0);
    REQUIRE(reorder.has_value());
    b.apply(*reorder);
    CHECK(b.score.children(Id(), Slot::score_players)[0] == c);
    CHECK(validate(b.score).has_value());
}

TEST_CASE("SPEC-001-R-159 SPEC-001-R-160 references are typed IDs with a reverse index",
          "[model][organisation]") {
    Builder b;
    const Id p = b.add_player("Drums");
    const Id i = b.first_instrument(p);
    const Id kit = b.add_kit();
    b.set(i, Property::instrument_drum_kit, kit);
    const Id f = b.add_flow({p});
    std::vector<Id> referrers;
    b.score.for_each_referrer(kit, [&](Id r, std::uint32_t n) {
        referrers.push_back(r);
        CHECK(n == 1);
    });
    CHECK(referrers == std::vector<Id>{i});
    CHECK(b.score.referrer_count(p) == 1); // the flow
    b.score.for_each_referrer(p, [&](Id r, std::uint32_t) { CHECK(r == f); });
    CHECK(ref_field_info(RefField::instrument_drum_kit).target == ObjectKind::drum_kit);
    // A reference to an object of the wrong kind is an invariant violation.
    b.set(i, Property::instrument_drum_kit, p);
    CHECK(violates(b.score, "SPEC-001-INV-003"));
    // Clearing the reference empties the index entry.
    b.set(i, Property::instrument_drum_kit, Id());
    CHECK(b.score.referrer_count(kit) == 0);
}
