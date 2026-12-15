// A score holding at least one object of every organisation kind, built
// through primitives, and a valid alternative value for every property.
#pragma once

#include "jubelle/model/property.h"
#include "support.h"

#include <utility>
#include <vector>

namespace jm_test {

struct Fixture {
    Builder b;
    Id player, sax, perc, instrument, flute, staff, staff2, mirror, flow, change, group, subgroup,
        kit, component, variant, tuning, tuning2, import;

    Fixture() {
        player = b.add_player("Guitar", PlayerKind::individual, interval(-7, -12));
        instrument = b.first_instrument(player);
        staff = b.first_staff(instrument);
        staff2 = b.add_staff(instrument);
        sax = b.add_player("Alto Sax", PlayerKind::individual, interval(-5, -9));
        flute = b.add_instrument(sax, "Flute");
        perc = b.add_player("Percussion", PlayerKind::percussion_multi);
        kit = b.add_kit();
        component = b.score.children(kit, Slot::kit_components)[0];
        variant = b.score.children(component, Slot::component_variants)[0];
        tuning = b.add_tuning();
        tuning2 = b.add_tuning();
        b.set(instrument, Property::instrument_tuning, tuning);
        b.set(b.first_instrument(perc), Property::instrument_drum_kit, kit);
        StaffData tab;
        tab.type.kind = StaffKind::tablature;
        tab.line_count = 6;
        tab.initial_clef = Clef{ClefKind::tab, 3, 0};
        tab.mirror_source = staff;
        mirror = b.add_staff(instrument, tab);
        flow = b.add_flow({player, sax, perc}, "Movement");
        b.add_flow({sax}, "Interlude");
        change = b.add_change(flow, sax, b.first_instrument(sax));
        b.add_change(flow, sax, flute, rat(2));
        group = b.add_group({player, sax, perc}, "Band");
        subgroup = b.add_group({player, sax}, "Front", group);
        import = b.allocate(1);
        ImportRecordData d;
        d.app_version = "0.0.1";
        d.date = "2026-12-15";
        b.apply(CreatePrimitive{Id(),
                                Slot::score_import_records,
                                0,
                                {Object{import, Id(), Slot::score_import_records, d}}});
        REQUIRE(validate(b.score).has_value());
    }

    // For every property: an object holding it and a valid, different value.
    std::vector<std::tuple<Id, Property, PropertyValue>> alternatives() const {
        using OS = std::optional<std::string>;
        using OI = std::optional<std::int64_t>;
        StaffTypeSpec slash;
        slash.kind = StaffKind::slash;
        return {
            {Id(), Property::score_title, OS("Title")},
            {Id(), Property::score_subtitle, OS("Sub")},
            {Id(), Property::score_composer, OS("Composer")},
            {Id(), Property::score_arranger, OS("Arranger")},
            {Id(), Property::score_lyricist, OS("Lyricist")},
            {Id(), Property::score_orchestrator, OS("Orchestrator")},
            {Id(), Property::score_copyright, OS("(c) 2026")},
            {Id(), Property::score_publisher, OS("Publisher")},
            {Id(), Property::score_opus, OS("Op. 1")},
            {Id(), Property::score_work_number, OS("No. 2")},
            {Id(), Property::score_dedication, OS("For R.")},
            {Id(), Property::score_instructions, OS("Swing")},
            {Id(), Property::score_creation_date, OS("2026-12-01")},
            {Id(), Property::score_custom_fields, std::vector<CustomField>{{"Key", "F"}}},
            {Id(), Property::project_composition_name, OS("Song")},
            {Id(), Property::project_tags, std::vector<std::string>{"jazz"}},
            {Id(), Property::project_category_hint, OS("Charts")},
            {player, Property::player_name_full, std::string("Guitar 2")},
            {player, Property::player_name_short, std::string("Gtr. 2")},
            {player, Property::player_number, OI(2)},
            {player, Property::player_kind, PlayerKind::section},
            {player, Property::player_family_hint,
             std::optional<InstrumentFamily>(InstrumentFamily::plucked)},
            {group, Property::group_name, std::string("Ensemble")},
            {subgroup, Property::group_members, std::vector<Id>{player}},
            {group, Property::group_bracket, BracketHint::brace},
            {group, Property::group_join_barlines, true},
            {instrument, Property::instrument_type_id, std::string("plucked.guitar.electric")},
            {instrument, Property::instrument_family, InstrumentFamily::plucked},
            {instrument, Property::instrument_name_full, std::string("Electric Guitar")},
            {instrument, Property::instrument_name_short, std::string("E. Gtr.")},
            {instrument, Property::instrument_change_name, OS("E. Guitar")},
            {instrument, Property::instrument_transposition, interval(-14, -24)},
            {instrument, Property::instrument_keep_octave_in_concert, true},
            {instrument, Property::instrument_ranges,
             std::optional<InstrumentRanges>(
                 InstrumentRanges{pitch(Letter::E, 0, 2), pitch(Letter::E, 0, 6),
                                  pitch(Letter::E, 0, 2), pitch(Letter::B, 0, 5)})},
            {instrument, Property::instrument_key_signature_policy, KeySignaturePolicy::none},
            {instrument, Property::instrument_drum_kit, kit},
            {instrument, Property::instrument_tuning, tuning2},
            {staff2, Property::staff_type, slash},
            {staff, Property::staff_line_count, std::int64_t{4}},
            {staff, Property::staff_initial_clef, Clef{ClefKind::g, 2, -1}},
            {mirror, Property::staff_mirror_source, staff2},
            {staff, Property::staff_size_factor, rat(3, 4)},
            {flow, Property::flow_title, OS("Finale")},
            {flow, Property::flow_subtitle, OS("Presto")},
            {flow, Property::flow_number, OI(3)},
            {flow, Property::flow_players, std::vector<Id>{player, sax}},
            {change, Property::change_player, player},
            {change, Property::change_position, Anchor{Id::from_value(999999), rat(1, 2), -1}},
            {change, Property::change_instrument, flute},
            {component, Property::component_name, std::string("Snare drum")},
            {component, Property::component_short_name, std::string("Sn.")},
            {component, Property::component_category,
             StemExportCategory{StemExportCategoryKind::user_defined, "Brushes"}},
            {component, Property::component_staff_position, std::int64_t{-2}},
            {component, Property::component_notehead, std::string("noteheadDiamondBlack")},
            {component, Property::component_stem, StemDirection::down},
            {component, Property::component_default_voice, std::int64_t{2}},
            {component, Property::component_midi_note, std::int64_t{40}},
            {component, Property::component_shortcut, OS("D")},
            {variant, Property::variant_name, std::string("Cross-stick")},
            {variant, Property::variant_notehead, std::string("noteheadCircleX")},
            {variant, Property::variant_articulation, OS("articAccentAbove")},
            {variant, Property::variant_midi_note, std::int64_t{39}},
            {tuning, Property::tuning_strings,
             std::vector<TuningString>{{pitch(Letter::D, 0, 4), 0}, {pitch(Letter::A, 0, 3), 0}}},
            {tuning, Property::tuning_frets, std::int64_t{19}},
            {tuning, Property::tuning_capo, OI(3)},
            {import, Property::import_source, ImportSourceKind::musicxml_compressed},
            {import, Property::import_options,
             std::vector<ImportOption>{{"a", true}, {"b", std::string("x")}}},
            {import, Property::import_app_version, std::string("0.0.2")},
            {import, Property::import_date, std::string("2026-12-14T09:00:00Z")},
        };
    }
};

} // namespace jm_test
