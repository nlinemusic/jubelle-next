// jubelle_model: property table and access for the Set primitive
// (SPEC-001-R-168).
#include "jubelle/model/property.h"
#include "../transactions/remap_internal.h"

#include "errors.h"
#include "../events/fields_internal.h"
#include "jubelle/model/score.h"

#include <array>
#include <type_traits>

namespace jubelle::model {

namespace {

template <class T>
constexpr std::size_t type_index() {
    return []<std::size_t... I>(std::index_sequence<I...>) {
        std::size_t result = std::variant_size_v<PropertyValue>;
        ((std::is_same_v<std::variant_alternative_t<I, PropertyValue>, T> ? (result = I) : 0), ...);
        return result;
    }(std::make_index_sequence<std::variant_size_v<PropertyValue>>{});
}

using OptString = std::optional<std::string>;
using OptInt = std::optional<std::int64_t>;
using OptRational = std::optional<Rational>;
using OptColour = std::optional<Colour>;
using OptGraceDuration = std::optional<GraceDuration>;
using OptPitch = std::optional<SpelledPitch>;

// Root properties have no owner kind; the field holds an unused value.
constexpr ObjectKind R = ObjectKind::player;

constexpr std::array<PropertyInfo, jubelle_property_count> table = {{ // T-M01-06g
    {Property::score_title, true, R, type_index<OptString>(), "score.title"},
    {Property::score_subtitle, true, R, type_index<OptString>(), "score.subtitle"},
    {Property::score_composer, true, R, type_index<OptString>(), "score.composer"},
    {Property::score_arranger, true, R, type_index<OptString>(), "score.arranger"},
    {Property::score_lyricist, true, R, type_index<OptString>(), "score.lyricist"},
    {Property::score_orchestrator, true, R, type_index<OptString>(), "score.orchestrator"},
    {Property::score_copyright, true, R, type_index<OptString>(), "score.copyright"},
    {Property::score_publisher, true, R, type_index<OptString>(), "score.publisher"},
    {Property::score_opus, true, R, type_index<OptString>(), "score.opus"},
    {Property::score_work_number, true, R, type_index<OptString>(), "score.work_number"},
    {Property::score_dedication, true, R, type_index<OptString>(), "score.dedication"},
    {Property::score_instructions, true, R, type_index<OptString>(), "score.instructions"},
    {Property::score_creation_date, true, R, type_index<OptString>(), "score.creation_date"},
    {Property::score_custom_fields, true, R, type_index<std::vector<CustomField>>(),
     "score.custom_fields"},
    {Property::project_composition_name, true, R, type_index<OptString>(),
     "project.composition_name"},
    {Property::project_tags, true, R, type_index<std::vector<std::string>>(), "project.tags"},
    {Property::project_category_hint, true, R, type_index<OptString>(), "project.category_hint"},
    {Property::player_name_full, false, ObjectKind::player, type_index<std::string>(),
     "player.name_full"},
    {Property::player_name_short, false, ObjectKind::player, type_index<std::string>(),
     "player.name_short"},
    {Property::player_number, false, ObjectKind::player, type_index<OptInt>(), "player.number"},
    {Property::player_kind, false, ObjectKind::player, type_index<PlayerKind>(), "player.kind"},
    {Property::player_family_hint, false, ObjectKind::player,
     type_index<std::optional<InstrumentFamily>>(), "player.family_hint"},
    {Property::group_name, false, ObjectKind::player_group, type_index<std::string>(),
     "group.name"},
    {Property::group_members, false, ObjectKind::player_group, type_index<std::vector<Id>>(),
     "group.members"},
    {Property::group_bracket, false, ObjectKind::player_group, type_index<BracketHint>(),
     "group.bracket"},
    {Property::group_join_barlines, false, ObjectKind::player_group, type_index<bool>(),
     "group.join_barlines"},
    {Property::instrument_type_id, false, ObjectKind::instrument, type_index<std::string>(),
     "instrument.type_id"},
    {Property::instrument_family, false, ObjectKind::instrument, type_index<InstrumentFamily>(),
     "instrument.family"},
    {Property::instrument_name_full, false, ObjectKind::instrument, type_index<std::string>(),
     "instrument.name_full"},
    {Property::instrument_name_short, false, ObjectKind::instrument, type_index<std::string>(),
     "instrument.name_short"},
    {Property::instrument_change_name, false, ObjectKind::instrument, type_index<OptString>(),
     "instrument.change_name"},
    {Property::instrument_transposition, false, ObjectKind::instrument,
     type_index<SpelledInterval>(), "instrument.transposition"},
    {Property::instrument_keep_octave_in_concert, false, ObjectKind::instrument, type_index<bool>(),
     "instrument.keep_octave_in_concert"},
    {Property::instrument_ranges, false, ObjectKind::instrument,
     type_index<std::optional<InstrumentRanges>>(), "instrument.ranges"},
    {Property::instrument_key_signature_policy, false, ObjectKind::instrument,
     type_index<KeySignaturePolicy>(), "instrument.key_signature_policy"},
    {Property::instrument_drum_kit, false, ObjectKind::instrument, type_index<Id>(),
     "instrument.drum_kit"},
    {Property::instrument_tuning, false, ObjectKind::instrument, type_index<Id>(),
     "instrument.tuning"},
    {Property::staff_type, false, ObjectKind::staff, type_index<StaffTypeSpec>(), "staff.type"},
    {Property::staff_line_count, false, ObjectKind::staff, type_index<std::int64_t>(),
     "staff.line_count"},
    {Property::staff_initial_clef, false, ObjectKind::staff, type_index<Clef>(),
     "staff.initial_clef"},
    {Property::staff_mirror_source, false, ObjectKind::staff, type_index<Id>(),
     "staff.mirror_source"},
    {Property::staff_size_factor, false, ObjectKind::staff, type_index<Rational>(),
     "staff.size_factor"},
    {Property::flow_title, false, ObjectKind::flow, type_index<OptString>(), "flow.title"},
    {Property::flow_subtitle, false, ObjectKind::flow, type_index<OptString>(), "flow.subtitle"},
    {Property::flow_number, false, ObjectKind::flow, type_index<OptInt>(), "flow.number"},
    {Property::flow_players, false, ObjectKind::flow, type_index<std::vector<Id>>(),
     "flow.players"},
    {Property::change_player, false, ObjectKind::instrument_change, type_index<Id>(),
     "instrument_change.player"},
    {Property::change_position, false, ObjectKind::instrument_change, type_index<Anchor>(),
     "instrument_change.position"},
    {Property::change_instrument, false, ObjectKind::instrument_change, type_index<Id>(),
     "instrument_change.instrument"},
    {Property::component_name, false, ObjectKind::drum_component, type_index<std::string>(),
     "component.name"},
    {Property::component_short_name, false, ObjectKind::drum_component, type_index<std::string>(),
     "component.short_name"},
    {Property::component_category, false, ObjectKind::drum_component,
     type_index<StemExportCategory>(), "component.category"},
    {Property::component_staff_position, false, ObjectKind::drum_component,
     type_index<std::int64_t>(), "component.staff_position"},
    {Property::component_notehead, false, ObjectKind::drum_component, type_index<std::string>(),
     "component.notehead"},
    {Property::component_stem, false, ObjectKind::drum_component, type_index<StemDirection>(),
     "component.stem"},
    {Property::component_default_voice, false, ObjectKind::drum_component,
     type_index<std::int64_t>(), "component.default_voice"},
    {Property::component_midi_note, false, ObjectKind::drum_component, type_index<std::int64_t>(),
     "component.midi_note"},
    {Property::component_shortcut, false, ObjectKind::drum_component, type_index<OptString>(),
     "component.shortcut"},
    {Property::variant_name, false, ObjectKind::drum_variant, type_index<std::string>(),
     "variant.name"},
    {Property::variant_notehead, false, ObjectKind::drum_variant, type_index<std::string>(),
     "variant.notehead"},
    {Property::variant_articulation, false, ObjectKind::drum_variant, type_index<OptString>(),
     "variant.articulation"},
    {Property::variant_midi_note, false, ObjectKind::drum_variant, type_index<std::int64_t>(),
     "variant.midi_note"},
    {Property::tuning_strings, false, ObjectKind::tuning, type_index<std::vector<TuningString>>(),
     "tuning.strings"},
    {Property::tuning_frets, false, ObjectKind::tuning, type_index<std::int64_t>(), "tuning.frets"},
    {Property::tuning_capo, false, ObjectKind::tuning, type_index<OptInt>(), "tuning.capo"},
    {Property::import_source, false, ObjectKind::import_record, type_index<ImportSourceKind>(),
     "import.source"},
    {Property::import_options, false, ObjectKind::import_record,
     type_index<std::vector<ImportOption>>(), "import.options"},
    {Property::import_app_version, false, ObjectKind::import_record, type_index<std::string>(),
     "import.app_version"},
    {Property::import_date, false, ObjectKind::import_record, type_index<std::string>(),
     "import.date"},
    // T-M01-06c.
    {Property::bar_actual_duration, false, ObjectKind::bar, type_index<Rational>(), "bar.actual_duration"},
    {Property::bar_irregular, false, ObjectKind::bar, type_index<bool>(), "bar.irregular"},
    {Property::bar_counts_for_numbering, false, ObjectKind::bar, type_index<bool>(), "bar.counts_for_numbering"},
    {Property::bar_numbering_restart, false, ObjectKind::bar, type_index<OptInt>(), "bar.numbering_restart"},
    {Property::bar_display_text, false, ObjectKind::bar, type_index<OptString>(), "bar.display_text"},
    {Property::bar_section_start, false, ObjectKind::bar, type_index<bool>(), "bar.section_start"},
    {Property::bar_section_pause, false, ObjectKind::bar, type_index<OptRational>(), "bar.section_pause"},
    {Property::bar_end_barline, false, ObjectKind::bar, type_index<BarlineKind>(), "bar.end_barline"},
    {Property::bar_start_barline, false, ObjectKind::bar, type_index<BarlineKind>(), "bar.start_barline"},
    {Property::meter_position, false, ObjectKind::meter_change, type_index<Anchor>(), "meter_change.position"},
    {Property::meter_value, false, ObjectKind::meter_change, type_index<Meter>(), "meter_change.meter"},
    {Property::timeline_staff, false, ObjectKind::staff_timeline, type_index<Id>(), "timeline.staff"},
    {Property::timeline_independent_barlines, false, ObjectKind::staff_timeline, type_index<bool>(), "timeline.independent_barlines"},
    {Property::clef_position, false, ObjectKind::clef_change, type_index<Anchor>(), "clef_change.position"},
    {Property::clef_value, false, ObjectKind::clef_change, type_index<Clef>(), "clef_change.clef"},
    {Property::clef_applies_to, false, ObjectKind::clef_change, type_index<ClefAppliesTo>(), "clef_change.applies_to"},
    {Property::local_meter_position, false, ObjectKind::local_meter_change, type_index<Anchor>(), "local_meter.position"},
    {Property::local_meter_value, false, ObjectKind::local_meter_change, type_index<Meter>(), "local_meter.meter"},
    {Property::cell_bar, false, ObjectKind::cell, type_index<Id>(), "cell.bar"},
    {Property::voice_number, false, ObjectKind::voice, type_index<std::int64_t>(), "voice.number"},
    {Property::voice_stem, false, ObjectKind::voice, type_index<StemChoice>(), "voice.stem"},
    {Property::event_variant, false, ObjectKind::event, type_index<EventVariant>(), "event.variant"},
    {Property::event_value, false, ObjectKind::event, type_index<NoteValue>(), "event.value"},
    {Property::event_bar_rest, false, ObjectKind::event, type_index<bool>(), "event.bar_rest"},
    {Property::event_explicit_duration, false, ObjectKind::event, type_index<OptRational>(), "event.explicit_duration"},
    {Property::event_visible, false, ObjectKind::event, type_index<bool>(), "event.visible"},
    {Property::event_cue, false, ObjectKind::event, type_index<bool>(), "event.cue"},
    {Property::event_stem, false, ObjectKind::event, type_index<StemChoice>(), "event.stem"},
    {Property::event_beam, false, ObjectKind::event, type_index<BeamMode>(), "event.beam"},
    {Property::event_feather, false, ObjectKind::event, type_index<Feather>(), "event.feather"},
    {Property::event_staff_shift, false, ObjectKind::event, type_index<std::int64_t>(), "event.staff_shift"},
    {Property::event_rest_position, false, ObjectKind::event, type_index<OptInt>(), "event.rest_position"},
    {Property::event_tremolo, false, ObjectKind::event, type_index<SingleTremolo>(), "event.tremolo"},
    {Property::event_colour, false, ObjectKind::event, type_index<OptColour>(), "event.colour"},
    {Property::tuplet_actual, false, ObjectKind::tuplet, type_index<std::int64_t>(), "tuplet.actual"},
    {Property::tuplet_normal, false, ObjectKind::tuplet, type_index<std::int64_t>(), "tuplet.normal"},
    {Property::tuplet_unit, false, ObjectKind::tuplet, type_index<NoteValue>(), "tuplet.unit"},
    {Property::tuplet_number, false, ObjectKind::tuplet, type_index<TupletNumber>(), "tuplet.number"},
    {Property::tuplet_bracket, false, ObjectKind::tuplet, type_index<TupletBracket>(), "tuplet.bracket"},
    {Property::tremolo_strokes, false, ObjectKind::tremolo, type_index<std::int64_t>(), "tremolo.strokes"},
    {Property::grace_position, false, ObjectKind::grace_group, type_index<GracePosition>(), "grace_group.position"},
    {Property::grace_kind, false, ObjectKind::grace_group, type_index<GraceKind>(), "grace_group.kind"},
    {Property::grace_slur, false, ObjectKind::grace_group, type_index<bool>(), "grace_group.slur_to_principal"},
    {Property::grace_playback, false, ObjectKind::grace_group, type_index<GracePlayback>(), "grace_group.playback"},
    {Property::grace_playback_duration, false, ObjectKind::grace_group, type_index<OptGraceDuration>(), "grace_group.playback_duration"},
    {Property::note_kind, false, ObjectKind::note, type_index<PitchKind>(), "note.kind"},
    {Property::note_pitch, false, ObjectKind::note, type_index<SpelledPitch>(), "note.pitch"},
    {Property::note_written_override, false, ObjectKind::note, type_index<OptPitch>(), "note.written_override"},
    {Property::note_tuning_cents, false, ObjectKind::note, type_index<OptRational>(), "note.tuning_cents"},
    {Property::note_accidental, false, ObjectKind::note, type_index<AccidentalDisplay>(), "note.accidental"},
    {Property::note_accidental_glyph, false, ObjectKind::note, type_index<OptString>(), "note.accidental_glyph"},
    {Property::note_notehead, false, ObjectKind::note, type_index<OptString>(), "note.notehead"},
    {Property::note_parenthesised, false, ObjectKind::note, type_index<bool>(), "note.parenthesised"},
    {Property::note_tie_target, false, ObjectKind::note, type_index<Id>(), "note.tie_target"},
    {Property::note_laissez_vibrer, false, ObjectKind::note, type_index<bool>(), "note.laissez_vibrer"},
    {Property::note_tie_from_elsewhere, false, ObjectKind::note, type_index<bool>(), "note.tie_from_elsewhere"},
    {Property::note_string, false, ObjectKind::note, type_index<OptInt>(), "note.string_index"},
    {Property::note_visible, false, ObjectKind::note, type_index<bool>(), "note.visible"},
    {Property::note_cue, false, ObjectKind::note, type_index<bool>(), "note.cue"},
    {Property::note_colour, false, ObjectKind::note, type_index<OptColour>(), "note.colour"},
    {Property::note_velocity, false, ObjectKind::note, type_index<OptInt>(), "note.velocity"},
    {Property::note_playback_skip, false, ObjectKind::note, type_index<bool>(), "note.playback_skip"},
    {Property::note_component, false, ObjectKind::note, type_index<Id>(), "note.component"},
    {Property::note_variant, false, ObjectKind::note, type_index<Id>(), "note.variant"},
    // T-M01-06d.
    {Property::event_generation_tag, false, ObjectKind::event, type_index<Id>(), "event.generation_tag"},
    {Property::attachment_content, false, ObjectKind::attachment, type_index<AttachmentContent>(), "attachment.content"},
    {Property::attachment_position, false, ObjectKind::attachment, type_index<Anchor>(), "attachment.position"},
    {Property::attachment_voice, false, ObjectKind::attachment, type_index<OptInt>(), "attachment.voice"},
    {Property::attachment_placement, false, ObjectKind::attachment, type_index<Placement>(), "attachment.placement"},
    {Property::attachment_visible, false, ObjectKind::attachment, type_index<bool>(), "attachment.visible"},
    {Property::attachment_layout_scope, false, ObjectKind::attachment, type_index<LayoutScope>(), "attachment.layout_scope"},
    {Property::attachment_colour, false, ObjectKind::attachment, type_index<OptColour>(), "attachment.colour"},
    {Property::attachment_playback, false, ObjectKind::attachment, type_index<PlaybackOverrides>(), "attachment.playback"},
    {Property::spanner_content, false, ObjectKind::spanner, type_index<SpannerContent>(), "spanner.content"},
    {Property::spanner_ends, false, ObjectKind::spanner, type_index<SpannerEnds>(), "spanner.ends"},
    {Property::spanner_scope, false, ObjectKind::spanner, type_index<SpannerScope>(), "spanner.scope"},
    {Property::spanner_staff, false, ObjectKind::spanner, type_index<Id>(), "spanner.staff"},
    {Property::spanner_voice, false, ObjectKind::spanner, type_index<OptInt>(), "spanner.voice"},
    {Property::spanner_placement, false, ObjectKind::spanner, type_index<Placement>(), "spanner.placement"},
    {Property::spanner_visible, false, ObjectKind::spanner, type_index<bool>(), "spanner.visible"},
    {Property::spanner_layout_scope, false, ObjectKind::spanner, type_index<LayoutScope>(), "spanner.layout_scope"},
    {Property::spanner_colour, false, ObjectKind::spanner, type_index<OptColour>(), "spanner.colour"},
    {Property::spanner_playback, false, ObjectKind::spanner, type_index<PlaybackOverrides>(), "spanner.playback"},    // T-M01-06e.
    {Property::bar_start_repeat, false, ObjectKind::bar, type_index<bool>(), "bar.start_repeat"},
    {Property::bar_end_repeat, false, ObjectKind::bar, type_index<std::optional<EndRepeat>>(), "bar.end_repeat"},
    {Property::marker_position, false, ObjectKind::marker, type_index<Anchor>(), "marker.position"},
    {Property::marker_kind, false, ObjectKind::marker, type_index<MarkerKind>(), "marker.kind"},
    {Property::marker_label, false, ObjectKind::marker, type_index<std::string>(), "marker.label"},
    {Property::marker_glyph, false, ObjectKind::marker, type_index<OptString>(), "marker.glyph"},
    {Property::marker_text, false, ObjectKind::marker, type_index<OptString>(), "marker.text"},
    {Property::jump_position, false, ObjectKind::jump, type_index<Anchor>(), "jump.position"},
    {Property::jump_kind, false, ObjectKind::jump, type_index<JumpKind>(), "jump.kind"},
    {Property::jump_ending, false, ObjectKind::jump, type_index<JumpEnding>(), "jump.ending"},
    {Property::jump_target, false, ObjectKind::jump, type_index<Id>(), "jump.target"},
    {Property::jump_play_until, false, ObjectKind::jump, type_index<Id>(), "jump.play_until"},
    {Property::jump_continue_at, false, ObjectKind::jump, type_index<Id>(), "jump.continue_at"},
    {Property::jump_play_repeats, false, ObjectKind::jump, type_index<bool>(), "jump.play_repeats"},
    {Property::jump_play, false, ObjectKind::jump, type_index<bool>(), "jump.play"},
    {Property::jump_text, false, ObjectKind::jump, type_index<OptString>(), "jump.text"},
    {Property::tempo_position, false, ObjectKind::tempo_mark, type_index<Anchor>(), "tempo.position"},
    {Property::tempo_bpm, false, ObjectKind::tempo_mark, type_index<Rational>(), "tempo.bpm"},
    {Property::tempo_beat_unit, false, ObjectKind::tempo_mark, type_index<NoteValue>(), "tempo.beat_unit"},
    {Property::tempo_text, false, ObjectKind::tempo_mark, type_index<OptString>(), "tempo.text"},
    {Property::tempo_display, false, ObjectKind::tempo_mark, type_index<TempoDisplay>(), "tempo.display"},
    {Property::tempo_parenthesised, false, ObjectKind::tempo_mark, type_index<bool>(), "tempo.parenthesised"},
    {Property::tempo_relative, false, ObjectKind::tempo_mark, type_index<std::optional<RelativeTempo>>(), "tempo.relative"},
    {Property::tempo_equation, false, ObjectKind::tempo_mark, type_index<std::optional<BeatEquation>>(), "tempo.equation"},
    {Property::track_enabled, false, ObjectKind::tempo_track, type_index<bool>(), "track.enabled"},
    {Property::take_start, false, ObjectKind::tempo_take, type_index<Anchor>(), "take.start"},
    {Property::take_end, false, ObjectKind::tempo_take, type_index<Anchor>(), "take.end"},
    {Property::take_smoothing, false, ObjectKind::tempo_take, type_index<OptRational>(), "take.smoothing"},
    {Property::take_source, false, ObjectKind::tempo_take, type_index<TakeSource>(), "take.source"},
    {Property::take_date, false, ObjectKind::tempo_take, type_index<std::string>(), "take.date"},
    {Property::point_position, false, ObjectKind::tempo_point, type_index<Anchor>(), "point.position"},
    {Property::point_bpm, false, ObjectKind::tempo_point, type_index<Rational>(), "point.bpm"},
    {Property::point_transition, false, ObjectKind::tempo_point, type_index<TempoTransition>(), "point.transition"},
    {Property::point_shape, false, ObjectKind::tempo_point, type_index<Rational>(), "point.shape"},
    {Property::point_pass, false, ObjectKind::tempo_point, type_index<OptInt>(), "point.pass"},
    {Property::feel_name, false, ObjectKind::swing_feel, type_index<std::string>(), "feel.name"},
    {Property::feel_subdivision, false, ObjectKind::swing_feel, type_index<SwingSubdivision>(), "feel.subdivision"},
    {Property::feel_fixed_ratio, false, ObjectKind::swing_feel, type_index<OptRational>(), "feel.fixed_ratio"},
    {Property::feel_tempo_ratio, false, ObjectKind::swing_feel, type_index<std::optional<TempoDependentRatio>>(), "feel.tempo_ratio"},
    {Property::feel_roles, false, ObjectKind::swing_feel, type_index<std::vector<RoleAdjustment>>(), "feel.roles"},
    {Property::swing_change_position, false, ObjectKind::swing_change, type_index<Anchor>(), "swing_change.position"},
    {Property::swing_change_feel, false, ObjectKind::swing_change, type_index<FeelRef>(), "swing_change.feel"},
    {Property::swing_change_players, false, ObjectKind::swing_change, type_index<std::vector<Id>>(), "swing_change.players"},
    {Property::swing_override_instrument, false, ObjectKind::swing_override, type_index<Id>(), "swing_override.instrument"},
    {Property::swing_override_feel, false, ObjectKind::swing_override, type_index<FeelRef>(), "swing_override.feel"},
    {Property::swing_override_from, false, ObjectKind::swing_override, type_index<std::optional<Anchor>>(), "swing_override.from"},
    {Property::swing_marking_position, false, ObjectKind::swing_marking, type_index<Anchor>(), "swing_marking.position"},
    {Property::swing_marking_change, false, ObjectKind::swing_marking, type_index<Id>(), "swing_marking.change"},
    {Property::swing_marking_generated, false, ObjectKind::swing_marking, type_index<bool>(), "swing_marking.generated"},
    {Property::swing_marking_style, false, ObjectKind::swing_marking, type_index<SwingMarkingStyle>(), "swing_marking.style"},
    {Property::swing_marking_custom_text, false, ObjectKind::swing_marking, type_index<OptString>(), "swing_marking.custom_text"},
    {Property::swing_marking_visible, false, ObjectKind::swing_marking, type_index<bool>(), "swing_marking.visible"},
    {Property::settings_default_feel, false, ObjectKind::playback_settings, type_index<FeelRef>(), "settings.default_feel"},
    {Property::settings_auto_marking, false, ObjectKind::playback_settings, type_index<AutoSwingMarking>(), "settings.auto_swing_marking"},
    {Property::key_position, false, ObjectKind::key_change, type_index<Anchor>(), "key.position"},
    {Property::key_value, false, ObjectKind::key_change, type_index<KeySignature>(), "key.key"},
    {Property::key_cancellation, false, ObjectKind::key_change, type_index<CancellationDisplay>(), "key.cancellation"},
    {Property::key_written, false, ObjectKind::key_change, type_index<std::vector<WrittenKeyOverride>>(), "key.written"},
    {Property::local_key_position, false, ObjectKind::local_key_change, type_index<Anchor>(), "local_key.position"},
    {Property::local_key_value, false, ObjectKind::local_key_change, type_index<KeySignature>(), "local_key.key"},
    {Property::local_key_cancellation, false, ObjectKind::local_key_change, type_index<CancellationDisplay>(), "local_key.cancellation"},
    {Property::local_key_yields, false, ObjectKind::local_key_change, type_index<bool>(), "local_key.yields_to_global"},
    {Property::local_key_written, false, ObjectKind::local_key_change, type_index<std::optional<KeySignature>>(), "local_key.written"},
    {Property::style_name, false, ObjectKind::text_style, type_index<std::string>(), "style.name"},
    {Property::style_font_family, false, ObjectKind::text_style, type_index<OptString>(), "style.font_family"},
    {Property::style_size, false, ObjectKind::text_style, type_index<OptRational>(), "style.size"},
    {Property::style_bold, false, ObjectKind::text_style, type_index<bool>(), "style.bold"},
    {Property::style_italic, false, ObjectKind::text_style, type_index<bool>(), "style.italic"},
    {Property::style_underline, false, ObjectKind::text_style, type_index<bool>(), "style.underline"},
    {Property::convention_name, false, ObjectKind::chord_convention, type_index<std::string>(), "convention.name"},
    {Property::convention_symbols, false, ObjectKind::chord_convention, type_index<std::vector<ConventionSymbol>>(), "convention.symbols"},
    {Property::convention_superscript, false, ObjectKind::chord_convention, type_index<bool>(), "convention.superscript_extensions"},
    {Property::convention_parentheses, false, ObjectKind::chord_convention, type_index<bool>(), "convention.parenthesised_alterations"},
    {Property::convention_alteration_order, false, ObjectKind::chord_convention, type_index<AlterationOrder>(), "convention.alteration_order"},
    {Property::convention_alt, false, ObjectKind::chord_convention, type_index<bool>(), "convention.use_alt"},
    {Property::convention_handwritten, false, ObjectKind::chord_convention, type_index<bool>(), "convention.handwritten"},
    {Property::technique_identifier, false, ObjectKind::technique, type_index<std::string>(), "technique.identifier"},
    {Property::technique_cancel_group, false, ObjectKind::technique, type_index<std::string>(), "technique.cancel_group"},
    {Property::technique_name, false, ObjectKind::technique, type_index<std::string>(), "technique.name"},
    // T-M01-06f.
    {Property::layout_name, false, ObjectKind::layout, type_index<std::string>(), "layout.name"},
    {Property::layout_kind, false, ObjectKind::layout, type_index<LayoutKind>(), "layout.kind"},
    {Property::layout_players, false, ObjectKind::layout, type_index<std::vector<Id>>(), "layout.players"},
    {Property::layout_concert_pitch, false, ObjectKind::layout, type_index<bool>(), "layout.concert_pitch"},
    {Property::layout_hidden_flows, false, ObjectKind::layout, type_index<std::vector<Id>>(), "layout.hidden_flows"},
    {Property::layout_new_page_flows, false, ObjectKind::layout, type_index<std::vector<Id>>(), "layout.new_page_flows"},
    {Property::layout_page_setup, false, ObjectKind::layout, type_index<PageSetup>(), "layout.page_setup"},
    {Property::layout_multibar_rests, false, ObjectKind::layout, type_index<bool>(), "layout.multibar_rests"},
    {Property::layout_bar_numbers, false, ObjectKind::layout, type_index<BarNumberShow>(), "layout.bar_numbers"},
    {Property::layout_instrument_names, false, ObjectKind::layout, type_index<InstrumentNameSettings>(), "layout.instrument_names"},
    {Property::layout_system_item_players, false, ObjectKind::layout, type_index<std::vector<Id>>(), "layout.system_item_players"},
    {Property::layout_page_templates, false, ObjectKind::layout, type_index<PageTemplates>(), "layout.page_templates"},
    {Property::layout_mark_content, false, ObjectKind::layout_mark, type_index<LayoutMarkContent>(), "layout_mark.content"},
    {Property::staff_override_staff, false, ObjectKind::staff_override, type_index<Id>(), "staff_override.staff"},
    {Property::staff_override_values, false, ObjectKind::staff_override, type_index<StaffOverrideValues>(), "staff_override.values"},
    {Property::element_override_target, false, ObjectKind::element_override, type_index<OverrideTarget>(), "element_override.target"},
    {Property::element_override_values, false, ObjectKind::element_override, type_index<OverrideValues>(), "element_override.values"},
    {Property::frame_kind, false, ObjectKind::frame, type_index<FrameKind>(), "frame.kind"},
    {Property::frame_placement, false, ObjectKind::frame, type_index<FramePlacement>(), "frame.placement"},
    {Property::frame_size, false, ObjectKind::frame, type_index<FrameSize>(), "frame.size"},
    {Property::frame_item_content, false, ObjectKind::frame_item, type_index<FrameItemContent>(), "frame_item.content"},
    {Property::frame_item_placement, false, ObjectKind::frame_item, type_index<FrameItemPlacement>(), "frame_item.placement"},
    {Property::condensing_enabled, false, ObjectKind::condensing_settings, type_index<bool>(), "condensing.enabled"},
    {Property::condensing_options, false, ObjectKind::condensing_settings, type_index<CondensingOptions>(), "condensing.options"},
    {Property::condensing_group_players, false, ObjectKind::condensing_group, type_index<std::vector<Id>>(), "condensing_group.players"},
    {Property::condensing_change_position, false, ObjectKind::condensing_change, type_index<Anchor>(), "condensing_change.position"},
    {Property::condensing_change_end, false, ObjectKind::condensing_change, type_index<std::optional<Anchor>>(), "condensing_change.end"},
    {Property::condensing_change_group, false, ObjectKind::condensing_change, type_index<Id>(), "condensing_change.group"},
    {Property::condensing_change_players, false, ObjectKind::condensing_change, type_index<std::vector<Id>>(), "condensing_change.players"},
    {Property::condensing_change_action, false, ObjectKind::condensing_change, type_index<CondensingAction>(), "condensing_change.action"},
    {Property::condensing_change_overrides, false, ObjectKind::condensing_change, type_index<CondensingOptionOverrides>(), "condensing_change.overrides"},
    // T-M01-06g.
    {Property::link_group_categories, false, ObjectKind::link_group, type_index<JubelleValue>(), "link_group.categories"},
    {Property::link_group_restored_from, false, ObjectKind::link_group, type_index<Id>(), "link_group.restored_from"},
    {Property::link_passage_staff, false, ObjectKind::link_passage, type_index<Id>(), "link_passage.staff"},
    {Property::link_passage_voices, false, ObjectKind::link_passage, type_index<JubelleValue>(), "link_passage.voices"},
    {Property::link_passage_start, false, ObjectKind::link_passage, type_index<Anchor>(), "link_passage.start"},
    {Property::link_passage_end, false, ObjectKind::link_passage, type_index<Anchor>(), "link_passage.end"},
    {Property::link_follower_categories, false, ObjectKind::link_follower, type_index<JubelleValue>(), "link_follower.categories"},
    {Property::link_follower_pitch, false, ObjectKind::link_follower, type_index<JubelleValue>(), "link_follower.pitch"},
    {Property::link_follower_correspondence, false, ObjectKind::link_follower, type_index<JubelleValue>(), "link_follower.correspondence"},
    {Property::link_follower_own_marks, false, ObjectKind::link_follower, type_index<JubelleValue>(), "link_follower.own_marks"},
    {Property::link_follower_guessed_notes, false, ObjectKind::link_follower, type_index<std::vector<Id>>(), "link_follower.guessed_notes"},
    {Property::timeline_marker_name, false, ObjectKind::timeline_marker, type_index<std::string>(), "timeline_marker.name"},
    {Property::timeline_marker_position, false, ObjectKind::timeline_marker, type_index<Anchor>(), "timeline_marker.position"},
    {Property::timeline_marker_colour, false, ObjectKind::timeline_marker, type_index<std::optional<Colour>>(), "timeline_marker.colour"},
    {Property::timeline_marker_comment, false, ObjectKind::timeline_marker, type_index<std::optional<std::string>>(), "timeline_marker.comment"},
    {Property::timeline_marker_created, false, ObjectKind::timeline_marker, type_index<std::string>(), "timeline_marker.created"},
    {Property::dismissal_check, false, ObjectKind::dismissal, type_index<std::string>(), "dismissal.check"},
    {Property::dismissal_check_version, false, ObjectKind::dismissal, type_index<std::int64_t>(), "dismissal.check_version"},
    {Property::dismissal_elements, false, ObjectKind::dismissal, type_index<std::vector<Id>>(), "dismissal.elements"},
    {Property::dismissal_position, false, ObjectKind::dismissal, type_index<std::optional<Anchor>>(), "dismissal.position"},
    {Property::dismissal_kind, false, ObjectKind::dismissal, type_index<JubelleValue>(), "dismissal.kind"},
    {Property::dismissal_fingerprint, false, ObjectKind::dismissal, type_index<std::string>(), "dismissal.fingerprint"},
    {Property::style_settings, false, ObjectKind::style, type_index<JubelleValue>(), "style.settings"},
    {Property::rule_scope, false, ObjectKind::engraving_rule, type_index<JubelleValue>(), "engraving_rule.scope"},
    {Property::rule_target, false, ObjectKind::engraving_rule, type_index<std::string>(), "engraving_rule.target"},
    {Property::rule_setting, false, ObjectKind::engraving_rule, type_index<std::string>(), "engraving_rule.setting"},
    {Property::rule_value, false, ObjectKind::engraving_rule, type_index<JubelleValue>(), "engraving_rule.value"},
    {Property::rule_enabled, false, ObjectKind::engraving_rule, type_index<bool>(), "engraving_rule.enabled"},
    {Property::rule_layouts, false, ObjectKind::engraving_rule, type_index<LayoutScope>(), "engraving_rule.layouts"},
    {Property::applied_style_kind, false, ObjectKind::applied_style, type_index<JubelleValue>(), "applied_style.kind"},
    {Property::applied_style_name, false, ObjectKind::applied_style, type_index<std::string>(), "applied_style.name"},
    {Property::applied_style_library_id, false, ObjectKind::applied_style, type_index<std::string>(), "applied_style.library_id"},
    {Property::applied_style_version, false, ObjectKind::applied_style, type_index<std::string>(), "applied_style.version"},
    {Property::applied_style_date, false, ObjectKind::applied_style, type_index<std::string>(), "applied_style.date"},
    {Property::generation_technique, false, ObjectKind::generation_record, type_index<std::string>(), "generation.technique"},
    {Property::generation_options, false, ObjectKind::generation_record, type_index<std::vector<ImportOption>>(), "generation.options"},
    {Property::generation_melody, false, ObjectKind::generation_record, type_index<JubelleValue>(), "generation.melody"},
    {Property::generation_targets, false, ObjectKind::generation_record, type_index<JubelleValue>(), "generation.targets"},
    {Property::generation_chord_sources, false, ObjectKind::generation_record, type_index<std::vector<Id>>(), "generation.chord_sources"},
    {Property::generation_rule_set_version, false, ObjectKind::generation_record, type_index<std::string>(), "generation.rule_set_version"},
    {Property::generation_created, false, ObjectKind::generation_record, type_index<std::string>(), "generation.created"},
    {Property::generation_report, false, ObjectKind::generation_record, type_index<std::string>(), "generation.report"},
    {Property::playback_setup_instrument, false, ObjectKind::playback_setup, type_index<Id>(), "playback_setup.instrument"},
    {Property::playback_setup_source, false, ObjectKind::playback_setup, type_index<JubelleValue>(), "playback_setup.source"},
    {Property::playback_setup_plugin_state, false, ObjectKind::playback_setup, type_index<JubelleValue>(), "playback_setup.plugin_state"},
    {Property::playback_setup_mixer, false, ObjectKind::playback_setup, type_index<JubelleValue>(), "playback_setup.mixer"},
    {Property::playback_setup_trim, false, ObjectKind::playback_setup, type_index<Rational>(), "playback_setup.trim"},
    {Property::playback_setup_bend_range, false, ObjectKind::playback_setup, type_index<std::optional<std::int64_t>>(), "playback_setup.bend_range"},
    {Property::playback_setup_keyswitch_map, false, ObjectKind::playback_setup, type_index<std::optional<std::string>>(), "playback_setup.keyswitch_map"},
    {Property::stem_export_instrument, false, ObjectKind::stem_export, type_index<Id>(), "stem_export.instrument"},
    {Property::stem_export_groups, false, ObjectKind::stem_export, type_index<JubelleValue>(), "stem_export.groups"},
    {Property::articulation_playback_instrument, false, ObjectKind::articulation_playback, type_index<Id>(), "articulation_playback.instrument"},
    {Property::articulation_playback_blocks, false, ObjectKind::articulation_playback, type_index<JubelleValue>(), "articulation_playback.blocks"},
    {Property::articulation_playback_dynamic_levels, false, ObjectKind::articulation_playback, type_index<JubelleValue>(), "articulation_playback.dynamic_levels"},
    {Property::articulation_playback_dynamic_trim, false, ObjectKind::articulation_playback, type_index<std::optional<Rational>>(), "articulation_playback.dynamic_trim"},
}};

constexpr bool table_in_order() {
    for (std::size_t i = 0; i < table.size(); ++i) {
        if (static_cast<std::size_t>(table[i].property) != i ||
            table[i].type >= std::variant_size_v<PropertyValue>) {
            return false;
        }
    }
    return true;
}
static_assert(table_in_order(), "property table must list every property in order");

// Visits the field a property names, as a reference, if the data is of the
// property's kind. f(field&) returns void.
template <class Data, class F>
bool with_field(Data& data, Property p, F&& f) {
    return visit_data(
        [&](auto& d) -> bool {
            using T = std::remove_cvref_t<decltype(d)>;
            if constexpr (std::is_same_v<T, PlayerData>) {
                switch (p) {
                case Property::player_name_full:
                    f(d.name_full);
                    return true;
                case Property::player_name_short:
                    f(d.name_short);
                    return true;
                case Property::player_number:
                    f(d.number);
                    return true;
                case Property::player_kind:
                    f(d.kind);
                    return true;
                case Property::player_family_hint:
                    f(d.family_hint);
                    return true;
                default:
                    return false;
                }
            } else if constexpr (std::is_same_v<T, PlayerGroupData>) {
                switch (p) {
                case Property::group_name:
                    f(d.name);
                    return true;
                case Property::group_members:
                    f(d.members);
                    return true;
                case Property::group_bracket:
                    f(d.bracket);
                    return true;
                case Property::group_join_barlines:
                    f(d.join_barlines);
                    return true;
                default:
                    return false;
                }
            } else if constexpr (std::is_same_v<T, InstrumentData>) {
                switch (p) {
                case Property::instrument_type_id:
                    f(d.type_id);
                    return true;
                case Property::instrument_family:
                    f(d.family);
                    return true;
                case Property::instrument_name_full:
                    f(d.name_full);
                    return true;
                case Property::instrument_name_short:
                    f(d.name_short);
                    return true;
                case Property::instrument_change_name:
                    f(d.change_name);
                    return true;
                case Property::instrument_transposition:
                    f(d.transposition);
                    return true;
                case Property::instrument_keep_octave_in_concert:
                    f(d.keep_octave_in_concert);
                    return true;
                case Property::instrument_ranges:
                    f(d.ranges);
                    return true;
                case Property::instrument_key_signature_policy:
                    f(d.key_signature_policy);
                    return true;
                case Property::instrument_drum_kit:
                    f(d.drum_kit);
                    return true;
                case Property::instrument_tuning:
                    f(d.tuning);
                    return true;
                default:
                    return false;
                }
            } else if constexpr (std::is_same_v<T, StaffData>) {
                switch (p) {
                case Property::staff_type:
                    f(d.type);
                    return true;
                case Property::staff_line_count:
                    f(d.line_count);
                    return true;
                case Property::staff_initial_clef:
                    f(d.initial_clef);
                    return true;
                case Property::staff_mirror_source:
                    f(d.mirror_source);
                    return true;
                case Property::staff_size_factor:
                    f(d.size_factor);
                    return true;
                default:
                    return false;
                }
            } else if constexpr (std::is_same_v<T, FlowData>) {
                switch (p) {
                case Property::flow_title:
                    f(d.title);
                    return true;
                case Property::flow_subtitle:
                    f(d.subtitle);
                    return true;
                case Property::flow_number:
                    f(d.number);
                    return true;
                case Property::flow_players:
                    f(d.players);
                    return true;
                default:
                    return false;
                }
            } else if constexpr (std::is_same_v<T, InstrumentChangeData>) {
                switch (p) {
                case Property::change_player:
                    f(d.player);
                    return true;
                case Property::change_position:
                    f(d.position);
                    return true;
                case Property::change_instrument:
                    f(d.instrument);
                    return true;
                default:
                    return false;
                }
            } else if constexpr (std::is_same_v<T, DrumComponentData>) {
                switch (p) {
                case Property::component_name:
                    f(d.name);
                    return true;
                case Property::component_short_name:
                    f(d.short_name);
                    return true;
                case Property::component_category:
                    f(d.category);
                    return true;
                case Property::component_staff_position:
                    f(d.staff_position);
                    return true;
                case Property::component_notehead:
                    f(d.notehead);
                    return true;
                case Property::component_stem:
                    f(d.stem);
                    return true;
                case Property::component_default_voice:
                    f(d.default_voice);
                    return true;
                case Property::component_midi_note:
                    f(d.midi_note);
                    return true;
                case Property::component_shortcut:
                    f(d.shortcut);
                    return true;
                default:
                    return false;
                }
            } else if constexpr (std::is_same_v<T, DrumVariantData>) {
                switch (p) {
                case Property::variant_name:
                    f(d.name);
                    return true;
                case Property::variant_notehead:
                    f(d.notehead);
                    return true;
                case Property::variant_articulation:
                    f(d.articulation);
                    return true;
                case Property::variant_midi_note:
                    f(d.midi_note);
                    return true;
                default:
                    return false;
                }
            } else if constexpr (std::is_same_v<T, TuningData>) {
                switch (p) {
                case Property::tuning_strings:
                    f(d.strings);
                    return true;
                case Property::tuning_frets:
                    f(d.frets);
                    return true;
                case Property::tuning_capo:
                    f(d.capo);
                    return true;
                default:
                    return false;
                }
            } else if constexpr (std::is_same_v<T, ImportRecordData>) {
                switch (p) {
                case Property::import_source:
                    f(d.source);
                    return true;
                case Property::import_options:
                    f(d.options);
                    return true;
                case Property::import_app_version:
                    f(d.app_version);
                    return true;
                case Property::import_date:
                    f(d.date);
                    return true;
                default:
                    return false;
                }
            } else {
                // T-M01-06c: the time and content kinds (and T-M01-06d:
                // attachments and spanners); drum kits have no settable
                // properties.
                return detail::with_extended_field(d, p, f);
            }
        },
        data);
}

template <class Meta, class Project, class F>
bool with_root_field(Meta& m, Project& pr, Property p, F&& f) {
    switch (p) {
    case Property::score_title:
        f(m.title);
        return true;
    case Property::score_subtitle:
        f(m.subtitle);
        return true;
    case Property::score_composer:
        f(m.composer);
        return true;
    case Property::score_arranger:
        f(m.arranger);
        return true;
    case Property::score_lyricist:
        f(m.lyricist);
        return true;
    case Property::score_orchestrator:
        f(m.orchestrator);
        return true;
    case Property::score_copyright:
        f(m.copyright);
        return true;
    case Property::score_publisher:
        f(m.publisher);
        return true;
    case Property::score_opus:
        f(m.opus);
        return true;
    case Property::score_work_number:
        f(m.work_number);
        return true;
    case Property::score_dedication:
        f(m.dedication);
        return true;
    case Property::score_instructions:
        f(m.instructions);
        return true;
    case Property::score_creation_date:
        f(m.creation_date);
        return true;
    case Property::score_custom_fields:
        f(m.custom_fields);
        return true;
    case Property::project_composition_name:
        f(pr.composition_name);
        return true;
    case Property::project_tags:
        f(pr.tags);
        return true;
    case Property::project_category_hint:
        f(pr.category_hint);
        return true;
    default:
        return false;
    }
}

template <class V>
bool assign_from(V& field, const PropertyValue& value) {
    if constexpr (detail::is_optional_box<V>::value) {
        // T-M01-13: a field held out of line takes the std::optional value.
        using O = typename detail::field_value<V>::type;
        if (const O* v = std::get_if<O>(&value)) {
            field = *v;
            return true;
        }
    } else if constexpr (is_property_value_type<V>) {
        if (const V* v = std::get_if<V>(&value)) {
            field = *v;
            return true;
        }
    } else {
        // T-M01-06g: a value inside JubelleValue.
        if (const auto* j = std::get_if<JubelleValue>(&value)) {
            if (const V* v = std::get_if<V>(&j->value())) {
                field = *v;
                return true;
            }
        }
    }
    return false;
}

} // namespace

const PropertyInfo& property_info(Property property) noexcept {
    return table[static_cast<std::size_t>(property)];
}

core::Result<PropertyValue> get_property(const Score& score, Id id, Property property) noexcept {
    if (static_cast<std::size_t>(property) >= jubelle_property_count) { // T-M01-06g
        return core::fail(detail::precondition("get_property"));
    }
    return detail::guarded<core::Result<PropertyValue>>(
        "get_property", [&]() -> core::Result<PropertyValue> {
            std::optional<PropertyValue> out;
            auto take = [&out](const auto& field) {
                // T-M01-13: an OptionalBox field reads as std::optional.
                using F = typename detail::field_value<std::remove_cvref_t<decltype(field)>>::type;
                if constexpr (is_property_value_type<F>) {
                    out.emplace(std::in_place_type<F>, field);
                } else {
                    out.emplace(std::in_place_type<JubelleValue>, field); // T-M01-06g
                }
            };
            if (!id.is_valid()) {
                with_root_field(score.metadata(), score.project(), property, take);
            } else if (ObjectRef o = score.find(id)) {
                with_field(o->data, property, take);
            }
            if (!out) {
                return core::fail(detail::precondition_at("get_property", id));
            }
            return std::move(*out);
        });
}

core::Result<PropertyValue> detail::read_data_property(const DataRef& data,
                                                        Property property) noexcept {
    return detail::guarded<core::Result<PropertyValue>>(
        "read_data_property", [&]() -> core::Result<PropertyValue> {
            std::optional<PropertyValue> out;
            with_field(data, property, [&out](const auto& field) {
                // T-M01-13: an OptionalBox field reads as std::optional.
                using F = typename detail::field_value<std::remove_cvref_t<decltype(field)>>::type;
                if constexpr (is_property_value_type<F>) {
                    out.emplace(std::in_place_type<F>, field);
                } else {
                    out.emplace(std::in_place_type<JubelleValue>, field);
                }
            });
            if (!out) return core::fail(detail::precondition("read_data_property"));
            return std::move(*out);
        });
}

bool write_property(ObjectData& data, Property property, const PropertyValue& value) {
    bool ok = false;
    const bool found =
        with_field(data, property, [&](auto& field) { ok = assign_from(field, value); });
    return found && ok;
}

bool write_root_property(ScoreMetadata& metadata, ProjectMetadata& project, Property property,
                         const PropertyValue& value) {
    bool ok = false;
    const bool found = with_root_field(metadata, project, property,
                                       [&](auto& field) { ok = assign_from(field, value); });
    return found && ok;
}

} // namespace jubelle::model
