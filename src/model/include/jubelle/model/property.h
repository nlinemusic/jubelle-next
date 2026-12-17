// jubelle_model: the properties of the Score root and of the organisation
// objects, as the `Set` primitive addresses them (SPEC-001-R-168: "change one
// scalar or value-typed property (including references)").
#pragma once

#include "jubelle/core/result.h"
#include "jubelle/model/organisation.h"

#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace jubelle::model {

class Score;

// Every settable property. A property belongs to one object kind, or to the
// Score root (addressed with Id()). The child lists are not properties: they
// change through Create, Delete and Move.
// T-M01-06f: the underlying type is 16 bits wide (the properties of
// T-M01-06f take the count past 255); every enumerator keeps its value.
enum class Property : std::uint16_t {
    // Score root: metadata (SPEC-001-R-007) and project metadata (R-008).
    score_title,
    score_subtitle,
    score_composer,
    score_arranger,
    score_lyricist,
    score_orchestrator,
    score_copyright,
    score_publisher,
    score_opus,
    score_work_number,
    score_dedication,
    score_instructions,
    score_creation_date,
    score_custom_fields,
    project_composition_name,
    project_tags,
    project_category_hint,
    // Player (R-013).
    player_name_full,
    player_name_short,
    player_number,
    player_kind,
    player_family_hint,
    // Player group (R-014).
    group_name,
    group_members,
    group_bracket,
    group_join_barlines,
    // Instrument (R-015).
    instrument_type_id,
    instrument_family,
    instrument_name_full,
    instrument_name_short,
    instrument_change_name,
    instrument_transposition,
    instrument_keep_octave_in_concert,
    instrument_ranges,
    instrument_key_signature_policy,
    instrument_drum_kit,
    instrument_tuning,
    // Staff (R-019 to R-021).
    staff_type,
    staff_line_count,
    staff_initial_clef,
    staff_mirror_source,
    staff_size_factor,
    // Flow (R-009, R-010).
    flow_title,
    flow_subtitle,
    flow_number,
    flow_players,
    // Instrument change (R-016).
    change_player,
    change_position,
    change_instrument,
    // Drum component (R-025).
    component_name,
    component_short_name,
    component_category,
    component_staff_position,
    component_notehead,
    component_stem,
    component_default_voice,
    component_midi_note,
    component_shortcut,
    // Drum variant (R-026).
    variant_name,
    variant_notehead,
    variant_articulation,
    variant_midi_note,
    // Tuning (R-027).
    tuning_strings,
    tuning_frets,
    tuning_capo,
    // Import record (R-220).
    import_source,
    import_options,
    import_app_version,
    import_date,
    // T-M01-06c: bars (SPEC-001-R-028, R-031), meter changes (R-032 to
    // R-034), staff timelines (R-044), clef changes (R-023), cells, voices
    // (R-045 to R-047), events (R-048 to R-051, R-061), tuplets (R-041),
    // two-note tremolos (R-062), grace groups (R-052) and notes (R-054 to
    // R-060).
    bar_actual_duration,
    bar_irregular,
    bar_counts_for_numbering,
    bar_numbering_restart,
    bar_display_text,
    bar_section_start,
    bar_section_pause,
    bar_end_barline,
    bar_start_barline,
    meter_position,
    meter_value,
    timeline_staff,
    timeline_independent_barlines,
    clef_position,
    clef_value,
    clef_applies_to,
    local_meter_position,
    local_meter_value,
    cell_bar,
    voice_number,
    voice_stem,
    event_variant,
    event_value,
    event_bar_rest,
    event_explicit_duration,
    event_visible,
    event_cue,
    event_stem,
    event_beam,
    event_feather,
    event_staff_shift,
    event_rest_position,
    event_tremolo,
    event_colour,
    tuplet_actual,
    tuplet_normal,
    tuplet_unit,
    tuplet_number,
    tuplet_bracket,
    tremolo_strokes,
    grace_position,
    grace_kind,
    grace_slur,
    grace_playback,
    grace_playback_duration,
    note_kind,
    note_pitch,
    note_written_override,
    note_tuning_cents,
    note_accidental,
    note_accidental_glyph,
    note_notehead,
    note_parenthesised,
    note_tie_target,
    note_laissez_vibrer,
    note_tie_from_elsewhere,
    note_string,
    note_visible,
    note_cue,
    note_colour,
    note_velocity,
    note_playback_skip,
    note_component,
    note_variant,
    // T-M01-06d: the event's generation tag (SPEC-001-R-048, R-149),
    // attachments (SPEC-001-R-063 to R-082, R-215, R-221) and spanners
    // (R-083 to R-089).
    event_generation_tag,
    attachment_content,
    attachment_position,
    attachment_voice,
    attachment_placement,
    attachment_visible,
    attachment_layout_scope,
    attachment_colour,
    attachment_playback,
    spanner_content,
    spanner_ends,
    spanner_scope,
    spanner_staff,
    spanner_voice,
    spanner_placement,
    spanner_visible,
    spanner_layout_scope,
    spanner_colour,
    spanner_playback,
    // T-M01-06e: repeat flags of bars (SPEC-001-R-090), navigation markers
    // (R-092), jumps (R-093), tempo marks (R-097), the recorded tempo track,
    // takes and points (R-101 to R-103), swing feels, changes, overrides
    // and markings (R-104 to R-107), playback settings (R-105, R-214), key
    // changes (R-108 to R-111) and the library objects (R-073, R-078,
    // R-215).
    bar_start_repeat,
    bar_end_repeat,
    marker_position,
    marker_kind,
    marker_label,
    marker_glyph,
    marker_text,
    jump_position,
    jump_kind,
    jump_ending,
    jump_target,
    jump_play_until,
    jump_continue_at,
    jump_play_repeats,
    jump_play,
    jump_text,
    tempo_position,
    tempo_bpm,
    tempo_beat_unit,
    tempo_text,
    tempo_display,
    tempo_parenthesised,
    tempo_relative,
    tempo_equation,
    track_enabled,
    take_start,
    take_end,
    take_smoothing,
    take_source,
    take_date,
    point_position,
    point_bpm,
    point_transition,
    point_shape,
    point_pass,
    feel_name,
    feel_subdivision,
    feel_fixed_ratio,
    feel_tempo_ratio,
    feel_roles,
    swing_change_position,
    swing_change_feel,
    swing_change_players,
    swing_override_instrument,
    swing_override_feel,
    swing_override_from,
    swing_marking_position,
    swing_marking_change,
    swing_marking_generated,
    swing_marking_style,
    swing_marking_custom_text,
    swing_marking_visible,
    settings_default_feel,
    settings_auto_marking,
    key_position,
    key_value,
    key_cancellation,
    key_written,
    local_key_position,
    local_key_value,
    local_key_cancellation,
    local_key_yields,
    local_key_written,
    style_name,
    style_font_family,
    style_size,
    style_bold,
    style_italic,
    style_underline,
    convention_name,
    convention_symbols,
    convention_superscript,
    convention_parentheses,
    convention_alteration_order,
    convention_alt,
    convention_handwritten,
    technique_identifier,
    technique_cancel_group,
    technique_name,
    // T-M01-06f: layouts (SPEC-001-R-112, R-125), layout marks (R-116 to
    // R-120, R-123), staff overrides (R-120), element overrides (R-121,
    // R-213), frames and frame items (R-124), condensing settings (R-126),
    // groups (R-127) and changes (R-128).
    layout_name,
    layout_kind,
    layout_players,
    layout_concert_pitch,
    layout_hidden_flows,
    layout_new_page_flows,
    layout_page_setup,
    layout_multibar_rests,
    layout_bar_numbers,
    layout_instrument_names,
    layout_system_item_players,
    layout_page_templates,
    layout_mark_content,
    staff_override_staff,
    staff_override_values,
    element_override_target,
    element_override_values,
    frame_kind,
    frame_placement,
    frame_size,
    frame_item_content,
    frame_item_placement,
    condensing_enabled,
    condensing_options,
    condensing_group_players,
    condensing_change_position,
    condensing_change_end,
    condensing_change_group,
    condensing_change_players,
    condensing_change_action,
    condensing_change_overrides,
    // T-M01-06g: linked-passage groups, passages and followers (SPEC-001-R-131,
    // SPEC-141-R-03 to R-05), timeline markers (R-141), dismissals (R-142),
    // styles (R-143), engraving rules (R-145), applied-style records (R-146),
    // generation records (R-149), playback setups (R-152), stem-export
    // setups (R-153) and articulation-playback levels (R-134, R-139).
    link_group_categories,
    link_group_restored_from,
    link_passage_staff,
    link_passage_voices,
    link_passage_start,
    link_passage_end,
    link_follower_categories,
    link_follower_pitch,
    link_follower_correspondence,
    link_follower_own_marks,
    link_follower_guessed_notes,
    timeline_marker_name,
    timeline_marker_position,
    timeline_marker_colour,
    timeline_marker_comment,
    timeline_marker_created,
    dismissal_check,
    dismissal_check_version,
    dismissal_elements,
    dismissal_position,
    dismissal_kind,
    dismissal_fingerprint,
    style_settings,
    rule_scope,
    rule_target,
    rule_setting,
    rule_value,
    rule_enabled,
    rule_layouts,
    applied_style_kind,
    applied_style_name,
    applied_style_library_id,
    applied_style_version,
    applied_style_date,
    generation_technique,
    generation_options,
    generation_melody,
    generation_targets,
    generation_chord_sources,
    generation_rule_set_version,
    generation_created,
    generation_report,
    playback_setup_instrument,
    playback_setup_source,
    playback_setup_plugin_state,
    playback_setup_mixer,
    playback_setup_trim,
    playback_setup_bend_range,
    playback_setup_keyswitch_map,
    stem_export_instrument,
    stem_export_groups,
    articulation_playback_instrument,
    articulation_playback_blocks,
    articulation_playback_dynamic_levels,
    articulation_playback_dynamic_trim,
};
// The number of the organisation properties (T-M01-06b, score_title to
// import_date).
inline constexpr std::size_t property_count = static_cast<std::size_t>(Property::import_date) + 1;
// The number of all properties, those of the time and content objects of
// T-M01-06c included.
inline constexpr std::size_t all_property_count = static_cast<std::size_t>(Property::note_variant) + 1;
// The number of every property, those of T-M01-06d included (the
// generation tag, attachments and spanners). all_property_count keeps its
// T-M01-06c value (up to note_variant), because the tests of T-M01-06c use
// it as the bound of the time and content properties.
inline constexpr std::size_t model_property_count =
    static_cast<std::size_t>(Property::spanner_playback) + 1;
// The number of every property, those of T-M01-06e included.
// model_property_count keeps its T-M01-06d value, because the tests of
// T-M01-06d use it as the bound of their properties.
inline constexpr std::size_t structure_property_count =
    static_cast<std::size_t>(Property::technique_name) + 1;
// The number of every property, those of T-M01-06f included.
// structure_property_count keeps its T-M01-06e value, because the tests of
// T-M01-06e use it as the bound of their properties.
inline constexpr std::size_t layout_property_count =
    static_cast<std::size_t>(Property::condensing_change_overrides) + 1;
// The number of every property, those of T-M01-06g included.
// layout_property_count keeps its T-M01-06f value, because the tests of
// T-M01-06f use it as the bound of their properties.
inline constexpr std::size_t jubelle_property_count =
    static_cast<std::size_t>(Property::articulation_playback_dynamic_trim) + 1;

// A property value. Enumerations travel as their own types; references as Id
// (Id() = none); reference lists as std::vector<Id>.
using PropertyValue =
    std::variant<bool, std::int64_t, std::optional<std::int64_t>, std::string,
                 std::optional<std::string>, Rational, Id, std::vector<Id>, SpelledInterval,
                 std::optional<InstrumentRanges>, Clef, StaffTypeSpec, Anchor, StemExportCategory,
                 std::vector<std::string>, std::vector<CustomField>, std::vector<TuningString>,
                 std::vector<ImportOption>, PlayerKind, std::optional<InstrumentFamily>,
                 InstrumentFamily, BracketHint, KeySignaturePolicy, StemDirection,
                 ImportSourceKind,
                 // T-M01-06c (appended; the indices above are unchanged).
                 BarlineKind, std::optional<Rational>, Meter, ClefAppliesTo, StemChoice,
                 EventVariant, NoteValue, BeamMode, Feather, SingleTremolo,
                 std::optional<Colour>, TupletNumber, TupletBracket, GracePosition, GraceKind,
                 GracePlayback, std::optional<GraceDuration>, PitchKind, SpelledPitch,
                 std::optional<SpelledPitch>, AccidentalDisplay,
                 // T-M01-06d (appended; the indices above are unchanged).
                 AttachmentContent, Placement, LayoutScope, PlaybackOverrides,
                 SpannerContent, SpannerEnds, SpannerScope,
                 // T-M01-06e (appended; the indices above are unchanged).
                 std::optional<EndRepeat>, MarkerKind, JumpKind, JumpEnding, TempoDisplay,
                 std::optional<RelativeTempo>, std::optional<BeatEquation>, TakeSource,
                 TempoTransition, SwingSubdivision, std::optional<TempoDependentRatio>,
                 std::vector<RoleAdjustment>, FeelRef, std::optional<Anchor>,
                 SwingMarkingStyle, AutoSwingMarking, KeySignature, CancellationDisplay,
                 std::vector<WrittenKeyOverride>, std::optional<KeySignature>,
                 std::vector<ConventionSymbol>, AlterationOrder,
                 // T-M01-06f (appended; the indices above are unchanged).
                 LayoutKind, PageSetup, BarNumberShow, InstrumentNameSettings, PageTemplates,
                 LayoutMarkContent, StaffOverrideValues, OverrideTarget, OverrideValues,
                 FrameKind, FramePlacement, FrameSize, FrameItemContent, FrameItemPlacement,
                 CondensingOptions, CondensingAction, CondensingOptionOverrides,
                 // T-M01-06g (appended; the indices above are unchanged).
                 CategorySet, std::vector<std::int64_t>, std::optional<CategorySet>,
                 PitchRelation, std::vector<CorrespondenceEntry>, std::vector<OwnMark>,
                 DismissalKind, StyleSettings, RuleScope, StyleValue, AppliedStyleKind,
                 GenerationRange, std::vector<GenerationRange>, SoundSource,
                 std::optional<PluginState>, MixerState, std::vector<StemGroup>,
                 std::vector<ArticulationOverrideBlock>, std::vector<DynamicLevel>>;

struct PropertyInfo {
    Property property;
    bool on_root;     // a property of the Score root
    ObjectKind owner; // the object kind (meaningless when on_root)
    std::size_t type; // PropertyValue alternative index
    const char* name;
};
const PropertyInfo& property_info(Property property) noexcept;

// The current value of a property. model.E-PRECONDITION if the object does
// not exist or the property is not one of its kind's (Id() for root ones).
[[nodiscard]] core::Result<PropertyValue> get_property(const Score& score, Id id,
                                                       Property property) noexcept;

// Writes value into a copy of the data (no checks beyond the value's type;
// false if the property is not of this data's kind or the type differs).
bool write_property(ObjectData& data, Property property, const PropertyValue& value);
bool write_root_property(ScoreMetadata& metadata, ProjectMetadata& project, Property property,
                         const PropertyValue& value);

} // namespace jubelle::model
