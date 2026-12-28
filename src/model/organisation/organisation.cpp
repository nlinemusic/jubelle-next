// jubelle_model: organisation value types, slots and per-object value checks
// (SPEC-001 sections 5.2 to 5.5).
#include "jubelle/model/organisation.h"

#include "errors.h"
#include "../time/extension_internal.h"

#include <algorithm>
#include <array>

namespace jubelle::model {

namespace {

template <class E>
bool enum_le(E value, E last) noexcept {
    return static_cast<std::uint32_t>(value) <= static_cast<std::uint32_t>(last);
}

bool is_digit(char c) noexcept {
    return c >= '0' && c <= '9';
}

bool digits(std::string_view s, std::size_t at, std::size_t n) noexcept {
    if (at + n > s.size()) {
        return false;
    }
    for (std::size_t i = 0; i < n; ++i) {
        if (!is_digit(s[at + i])) {
            return false;
        }
    }
    return true;
}

int number(std::string_view s, std::size_t at, std::size_t n) noexcept {
    int v = 0;
    for (std::size_t i = 0; i < n; ++i) {
        v = v * 10 + (s[at + i] - '0');
    }
    return v;
}

// A SMuFL glyph name: a letter followed by letters and digits (SMuFL names
// are lower camel case ASCII, e.g. noteheadXBlack).
bool is_glyph_name(std::string_view s) noexcept {
    if (s.empty() || !((s[0] >= 'a' && s[0] <= 'z'))) {
        return false;
    }
    return std::all_of(s.begin(), s.end(), [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || is_digit(c);
    });
}

bool midi_note_ok(std::int64_t n) noexcept {
    return n >= 0 && n <= 127;
}

struct SlotInfo {
    bool root;
    ObjectKind owner;
    ObjectKind child;
    const char* name;
};

constexpr std::array<SlotInfo, slot_count> slot_table = {{
    {true, ObjectKind::player, ObjectKind::player, "score.players"},
    {true, ObjectKind::player, ObjectKind::player_group, "score.player_groups"},
    {true, ObjectKind::player, ObjectKind::flow, "score.flows"},
    {true, ObjectKind::player, ObjectKind::drum_kit, "score.drum_kits"},
    {true, ObjectKind::player, ObjectKind::tuning, "score.tunings"},
    {true, ObjectKind::player, ObjectKind::import_record, "score.import_records"},
    {false, ObjectKind::player, ObjectKind::instrument, "player.instruments"},
    {false, ObjectKind::player_group, ObjectKind::player_group, "group.subgroups"},
    {false, ObjectKind::instrument, ObjectKind::staff, "instrument.staves"},
    {false, ObjectKind::flow, ObjectKind::instrument_change, "flow.instrument_changes"},
    {false, ObjectKind::drum_kit, ObjectKind::drum_component, "kit.components"},
    {false, ObjectKind::drum_component, ObjectKind::drum_variant, "component.variants"},
    // T-M01-06c.
    {false, ObjectKind::flow, ObjectKind::bar, "flow.bars"},
    {false, ObjectKind::flow, ObjectKind::meter_change, "flow.meter_changes"},
    {false, ObjectKind::flow, ObjectKind::staff_timeline, "flow.staff_timelines"},
    {false, ObjectKind::staff_timeline, ObjectKind::clef_change, "timeline.clef_changes"},
    {false, ObjectKind::staff_timeline, ObjectKind::local_meter_change, "timeline.local_meters"},
    {false, ObjectKind::staff_timeline, ObjectKind::cell, "timeline.cells"},
    {false, ObjectKind::cell, ObjectKind::voice, "cell.voices"},
    {false, ObjectKind::voice, ObjectKind::event, "voice.items"},
    {false, ObjectKind::tuplet, ObjectKind::event, "tuplet.items"},
    {false, ObjectKind::tremolo, ObjectKind::event, "tremolo.items"},
    {false, ObjectKind::event, ObjectKind::note, "event.notes"},
    {false, ObjectKind::event, ObjectKind::grace_group, "event.grace_groups"},
    {false, ObjectKind::grace_group, ObjectKind::event, "grace_group.events"},
    // T-M01-06d.
    {false, ObjectKind::note, ObjectKind::attachment, "note.attachments"},
    {false, ObjectKind::event, ObjectKind::attachment, "event.attachments"},
    {false, ObjectKind::staff_timeline, ObjectKind::attachment, "timeline.attachments"},
    {false, ObjectKind::flow, ObjectKind::attachment, "flow.attachments"},
    {false, ObjectKind::flow, ObjectKind::spanner, "flow.spanners"},
    {false, ObjectKind::spanner, ObjectKind::cell, "spanner.cells"},
    // T-M01-06e.
    {true, ObjectKind::player, ObjectKind::swing_feel, "score.swing_feels"},
    {true, ObjectKind::player, ObjectKind::text_style, "score.text_styles"},
    {true, ObjectKind::player, ObjectKind::chord_convention, "score.chord_conventions"},
    {true, ObjectKind::player, ObjectKind::technique, "score.techniques"},
    {true, ObjectKind::player, ObjectKind::playback_settings, "score.playback_settings"},
    {false, ObjectKind::flow, ObjectKind::marker, "flow.markers"},
    {false, ObjectKind::flow, ObjectKind::jump, "flow.jumps"},
    {false, ObjectKind::flow, ObjectKind::tempo_mark, "flow.tempo_marks"},
    {false, ObjectKind::flow, ObjectKind::tempo_track, "flow.tempo_tracks"},
    {false, ObjectKind::flow, ObjectKind::swing_change, "flow.swing_changes"},
    {false, ObjectKind::flow, ObjectKind::swing_override, "flow.swing_overrides"},
    {false, ObjectKind::flow, ObjectKind::swing_marking, "flow.swing_markings"},
    {false, ObjectKind::flow, ObjectKind::key_change, "flow.key_changes"},
    {false, ObjectKind::staff_timeline, ObjectKind::local_key_change, "timeline.local_keys"},
    {false, ObjectKind::tempo_track, ObjectKind::tempo_take, "track.takes"},
    {false, ObjectKind::tempo_take, ObjectKind::tempo_point, "take.points"},
    // T-M01-06f.
    {true, ObjectKind::player, ObjectKind::layout, "score.layouts"},
    {false, ObjectKind::layout, ObjectKind::layout_mark, "layout.marks"},
    {false, ObjectKind::layout, ObjectKind::staff_override, "layout.staff_overrides"},
    {false, ObjectKind::layout, ObjectKind::element_override, "layout.element_overrides"},
    {false, ObjectKind::layout, ObjectKind::frame, "layout.frames"},
    {false, ObjectKind::frame, ObjectKind::frame_item, "frame.items"},
    {false, ObjectKind::layout, ObjectKind::condensing_settings, "layout.condensing_settings"},
    {false, ObjectKind::layout, ObjectKind::condensing_group, "layout.condensing_groups"},
    {false, ObjectKind::layout, ObjectKind::condensing_change, "layout.condensing_changes"},
    // T-M01-06g.
    {false, ObjectKind::flow, ObjectKind::link_group, "flow.link_groups"},
    {false, ObjectKind::link_group, ObjectKind::link_passage, "link_group.leader"},
    {false, ObjectKind::link_group, ObjectKind::link_follower, "link_group.followers"},
    {false, ObjectKind::link_follower, ObjectKind::link_passage, "link_follower.passage"},
    {false, ObjectKind::flow, ObjectKind::timeline_marker, "flow.timeline_markers"},
    {false, ObjectKind::flow, ObjectKind::generation_record, "flow.generation_records"},
    {true, ObjectKind::player, ObjectKind::dismissal, "score.dismissals"},
    {true, ObjectKind::player, ObjectKind::style, "score.style"},
    {true, ObjectKind::player, ObjectKind::engraving_rule, "score.engraving_rules"},
    {true, ObjectKind::player, ObjectKind::applied_style, "score.applied_styles"},
    {true, ObjectKind::player, ObjectKind::playback_setup, "score.playback_setups"},
    {true, ObjectKind::player, ObjectKind::stem_export, "score.stem_exports"},
    {true, ObjectKind::player, ObjectKind::articulation_playback, "score.articulation_playback"},
    {false, ObjectKind::layout, ObjectKind::style, "layout.style"},
}};

constexpr std::array<const char*, jubelle_object_kind_count> kind_names = { // T-M01-06g
    "player",   "player_group",   "instrument",   "staff",  "flow",         "instrument_change",
    "drum_kit", "drum_component", "drum_variant", "tuning", "import_record",
    // T-M01-06c.
    "bar", "meter_change", "staff_timeline", "clef_change", "local_meter_change", "cell", "voice",
    "event", "tuplet", "tremolo", "grace_group", "note",
    // T-M01-06d.
    "attachment", "spanner",
    // T-M01-06e.
    "marker", "jump", "tempo_mark", "tempo_track", "tempo_take", "tempo_point", "swing_feel",
    "swing_change", "swing_override", "swing_marking", "playback_settings", "key_change",
    "local_key_change", "text_style", "chord_convention", "technique",
    // T-M01-06f.
    "layout", "layout_mark", "staff_override", "element_override", "frame", "frame_item",
    "condensing_settings", "condensing_group", "condensing_change",
    // T-M01-06g.
    "link_group", "link_passage", "link_follower", "timeline_marker", "dismissal", "style",
    "engraving_rule", "applied_style", "generation_record", "playback_setup", "stem_export",
    "articulation_playback"};

constexpr Slot player_slots[] = {Slot::player_instruments};
constexpr Slot group_slots[] = {Slot::group_subgroups};
constexpr Slot instrument_slots[] = {Slot::instrument_staves};
constexpr Slot flow_slots[] = {Slot::flow_instrument_changes, Slot::flow_bars,
                               Slot::flow_meter_changes, Slot::flow_staff_timelines,
                               // T-M01-06d.
                               Slot::flow_attachments, Slot::flow_spanners,
                               // T-M01-06e.
                               Slot::flow_markers, Slot::flow_jumps, Slot::flow_tempo_marks,
                               Slot::flow_tempo_tracks, Slot::flow_swing_changes,
                               Slot::flow_swing_overrides, Slot::flow_swing_markings,
                               Slot::flow_key_changes,
                               // T-M01-06g.
                               Slot::flow_link_groups, Slot::flow_timeline_markers,
                               Slot::flow_generation_records};
constexpr Slot kit_slots[] = {Slot::kit_components};
constexpr Slot component_slots[] = {Slot::component_variants};
// T-M01-06c.
constexpr Slot timeline_slots[] = {Slot::timeline_clef_changes, Slot::timeline_local_meters,
                                   Slot::timeline_cells,
                                   // T-M01-06d.
                                   Slot::timeline_attachments,
                                   // T-M01-06e.
                                   Slot::timeline_local_keys};
constexpr Slot cell_slots[] = {Slot::cell_voices};
constexpr Slot voice_slots[] = {Slot::voice_items};
constexpr Slot tuplet_slots[] = {Slot::tuplet_items};
constexpr Slot tremolo_slots[] = {Slot::tremolo_items};
constexpr Slot event_slots[] = {Slot::event_notes, Slot::event_grace_groups,
                                // T-M01-06d.
                                Slot::event_attachments};
constexpr Slot grace_slots[] = {Slot::grace_events};
// T-M01-06d.
constexpr Slot note_slots[] = {Slot::note_attachments};
constexpr Slot spanner_slots[] = {Slot::spanner_cells};
// T-M01-06e.
constexpr Slot track_slots[] = {Slot::track_takes};
constexpr Slot take_slots[] = {Slot::take_points};
// T-M01-06f.
constexpr Slot layout_slots[] = {Slot::layout_marks,
                                 Slot::layout_staff_overrides,
                                 Slot::layout_element_overrides,
                                 Slot::layout_frames,
                                 Slot::layout_condensing_settings,
                                 Slot::layout_condensing_groups,
                                 Slot::layout_condensing_changes,
                                 Slot::layout_style}; // T-M01-06g
constexpr Slot frame_slots[] = {Slot::frame_items};
// T-M01-06g.
constexpr Slot link_group_slots[] = {Slot::link_group_leader, Slot::link_group_followers};
constexpr Slot link_follower_slots[] = {Slot::link_follower_passage};

core::Result<void> bad(core::StaticText what) noexcept {
    return core::fail(detail::precondition(what));
}

bool optional_date_ok(const std::optional<std::string>& s) noexcept {
    return !s || is_iso8601_date(*s);
}

} // namespace

// --- DocumentId --------------------------------------------------------------

DocumentId DocumentId::from_random_bytes(const std::array<std::uint8_t, 16>& bytes) noexcept {
    std::array<std::uint8_t, 16> b = bytes;
    b[6] = static_cast<std::uint8_t>((b[6] & 0x0Fu) | 0x40u); // version 4
    b[8] = static_cast<std::uint8_t>((b[8] & 0x3Fu) | 0x80u); // RFC 4122 variant
    return from_bytes(b);
}

bool DocumentId::is_valid() const noexcept {
    return (bytes_[6] & 0xF0u) == 0x40u && (bytes_[8] & 0xC0u) == 0x80u;
}

std::string DocumentId::to_string() const {
    static constexpr char hex[] = "0123456789abcdef";
    std::string out;
    out.reserve(36);
    for (std::size_t i = 0; i < bytes_.size(); ++i) {
        if (i == 4 || i == 6 || i == 8 || i == 10) {
            out.push_back('-');
        }
        out.push_back(hex[bytes_[i] >> 4]);
        out.push_back(hex[bytes_[i] & 0x0Fu]);
    }
    return out;
}

// --- ISO 8601 ----------------------------------------------------------------

bool is_iso8601_date(std::string_view s) noexcept {
    // YYYY-MM-DD
    if (!digits(s, 0, 4) || s.size() < 10 || s[4] != '-' || !digits(s, 5, 2) || s[7] != '-' ||
        !digits(s, 8, 2)) {
        return false;
    }
    const int month = number(s, 5, 2);
    const int day = number(s, 8, 2);
    if (month < 1 || month > 12 || day < 1 || day > 31) {
        return false;
    }
    if (s.size() == 10) {
        return true;
    }
    // THH:MM[:SS[.fraction]]
    if (s[10] != 'T' || !digits(s, 11, 2) || s.size() < 16 || s[13] != ':' || !digits(s, 14, 2)) {
        return false;
    }
    if (number(s, 11, 2) > 23 || number(s, 14, 2) > 59) {
        return false;
    }
    std::size_t at = 16;
    if (at < s.size() && s[at] == ':') {
        if (!digits(s, at + 1, 2) || number(s, at + 1, 2) > 60) {
            return false;
        }
        at += 3;
        if (at < s.size() && s[at] == '.') {
            ++at;
            const std::size_t start = at;
            while (at < s.size() && is_digit(s[at])) {
                ++at;
            }
            if (at == start) {
                return false;
            }
        }
    }
    if (at == s.size()) {
        return true;
    }
    if (s[at] == 'Z') {
        return at + 1 == s.size();
    }
    if (s[at] == '+' || s[at] == '-') {
        return s.size() == at + 6 && digits(s, at + 1, 2) && s[at + 3] == ':' &&
               digits(s, at + 4, 2) && number(s, at + 1, 2) <= 23 && number(s, at + 4, 2) <= 59;
    }
    return false;
}

// --- Staff types ---------------------------------------------------------------

LineCountRange line_count_range(StaffKind kind) noexcept {
    switch (kind) {
    case StaffKind::standard:
    case StaffKind::percussion:
    case StaffKind::slash:
        return {1, 5};
    case StaffKind::tablature:
        return {1, 16}; // further: equal to the tuning's string count
    }
    return {1, 5};
}

// --- Slots ---------------------------------------------------------------------

bool slot_is_root(Slot slot) noexcept {
    return slot_table[static_cast<std::size_t>(slot)].root;
}
// T-M01-06e.
std::size_t root_slot_index(Slot slot) noexcept {
    const auto value = static_cast<std::size_t>(slot);
    const auto first_library = static_cast<std::size_t>(Slot::score_swing_feels);
    if (slot == Slot::score_layouts) { // T-M01-06f
        return 11;
    }
    if (slot >= Slot::score_dismissals && slot <= Slot::score_articulation_playback) { // T-M01-06g
        return 12 + (value - static_cast<std::size_t>(Slot::score_dismissals));
    }
    if (value >= first_library) {
        return 6 + (value - first_library);
    }
    return value;
}
ObjectKind slot_owner_kind(Slot slot) noexcept {
    return slot_table[static_cast<std::size_t>(slot)].owner;
}
ObjectKind slot_child_kind(Slot slot) noexcept {
    return slot_table[static_cast<std::size_t>(slot)].child;
}
const char* slot_name(Slot slot) noexcept {
    return slot_table[static_cast<std::size_t>(slot)].name;
}
bool slot_accepts(Slot slot, ObjectKind kind) noexcept {
    if (slot == Slot::voice_items || slot == Slot::tuplet_items) {
        return kind == ObjectKind::event || kind == ObjectKind::tuplet ||
               kind == ObjectKind::tremolo;
    }
    return kind == slot_child_kind(slot);
}
const char* object_kind_name(ObjectKind kind) noexcept {
    return kind_names[static_cast<std::size_t>(kind)];
}

namespace {
template <class Data, class Vec>
Vec* children_impl(Data& data, Slot slot) noexcept {
    return visit_data(
        [slot](auto& d) -> Vec* {
            using T = std::remove_cvref_t<decltype(d)>;
            if constexpr (std::is_same_v<T, PlayerData>) {
                return slot == Slot::player_instruments ? &d.instruments : nullptr;
            } else if constexpr (std::is_same_v<T, PlayerGroupData>) {
                return slot == Slot::group_subgroups ? &d.subgroups : nullptr;
            } else if constexpr (std::is_same_v<T, InstrumentData>) {
                return slot == Slot::instrument_staves ? &d.staves : nullptr;
            } else if constexpr (std::is_same_v<T, FlowData>) {
                switch (slot) {
                case Slot::flow_instrument_changes:
                    return &d.instrument_changes;
                case Slot::flow_bars:
                    return &d.bars;
                case Slot::flow_meter_changes:
                    return &d.meter_changes;
                case Slot::flow_staff_timelines:
                    return &d.staff_timelines;
                case Slot::flow_attachments: // T-M01-06d
                    return &d.system_attachments;
                case Slot::flow_spanners: // T-M01-06d
                    return &d.spanners;
                // T-M01-06e.
                case Slot::flow_markers:
                    return &d.markers;
                case Slot::flow_jumps:
                    return &d.jumps;
                case Slot::flow_tempo_marks:
                    return &d.tempo_marks;
                case Slot::flow_tempo_tracks:
                    return &d.tempo_tracks;
                case Slot::flow_swing_changes:
                    return &d.swing_changes;
                case Slot::flow_swing_overrides:
                    return &d.swing_overrides;
                case Slot::flow_swing_markings:
                    return &d.swing_markings;
                case Slot::flow_key_changes:
                    return &d.key_changes;
                // T-M01-06g.
                case Slot::flow_link_groups:
                    return &d.link_groups;
                case Slot::flow_timeline_markers:
                    return &d.timeline_markers;
                case Slot::flow_generation_records:
                    return &d.generation_records;
                default:
                    return nullptr;
                }
            } else if constexpr (std::is_same_v<T, DrumKitData>) {
                return slot == Slot::kit_components ? &d.components : nullptr;
            } else if constexpr (std::is_same_v<T, DrumComponentData>) {
                return slot == Slot::component_variants ? &d.variants : nullptr;
            } else if constexpr (std::is_same_v<T, StaffTimelineData>) {
                switch (slot) {
                case Slot::timeline_clef_changes:
                    return &d.clef_changes;
                case Slot::timeline_local_meters:
                    return &d.local_meters;
                case Slot::timeline_cells:
                    return &d.cells;
                case Slot::timeline_attachments: // T-M01-06d
                    return &d.attachments;
                case Slot::timeline_local_keys: // T-M01-06e
                    return &d.local_keys;
                default:
                    return nullptr;
                }
            } else if constexpr (std::is_same_v<T, CellData>) {
                return slot == Slot::cell_voices ? &d.voices : nullptr;
            } else if constexpr (std::is_same_v<T, VoiceData>) {
                return slot == Slot::voice_items ? &d.items : nullptr;
            } else if constexpr (std::is_same_v<T, TupletData>) {
                return slot == Slot::tuplet_items ? &d.items : nullptr;
            } else if constexpr (std::is_same_v<T, TremoloData>) {
                return slot == Slot::tremolo_items ? &d.items : nullptr;
            } else if constexpr (std::is_same_v<T, EventData>) {
                if (slot == Slot::event_notes) {
                    return &d.notes;
                }
                if (slot == Slot::event_attachments) { // T-M01-06d
                    return &d.attachments;
                }
                return slot == Slot::event_grace_groups ? &d.grace_groups : nullptr;
            } else if constexpr (std::is_same_v<T, GraceGroupData>) {
                return slot == Slot::grace_events ? &d.events : nullptr;
            } else if constexpr (std::is_same_v<T, NoteData>) { // T-M01-06d
                return slot == Slot::note_attachments ? &d.attachments : nullptr;
            } else if constexpr (std::is_same_v<T, SpannerData>) { // T-M01-06d
                return slot == Slot::spanner_cells ? &d.cells : nullptr;
            } else if constexpr (std::is_same_v<T, TempoTrackData>) { // T-M01-06e
                return slot == Slot::track_takes ? &d.takes : nullptr;
            } else if constexpr (std::is_same_v<T, TempoTakeData>) { // T-M01-06e
                return slot == Slot::take_points ? &d.points : nullptr;
            } else if constexpr (std::is_same_v<T, LayoutData>) { // T-M01-06f
                switch (slot) {
                case Slot::layout_marks:
                    return &d.marks;
                case Slot::layout_staff_overrides:
                    return &d.staff_overrides;
                case Slot::layout_element_overrides:
                    return &d.element_overrides;
                case Slot::layout_frames:
                    return &d.frames;
                case Slot::layout_condensing_settings:
                    return &d.condensing_settings;
                case Slot::layout_condensing_groups:
                    return &d.condensing_groups;
                case Slot::layout_condensing_changes:
                    return &d.condensing_changes;
                case Slot::layout_style: // T-M01-06g
                    return &d.style;
                default:
                    return nullptr;
                }
            } else if constexpr (std::is_same_v<T, FrameData>) { // T-M01-06f
                return slot == Slot::frame_items ? &d.items : nullptr;
            } else if constexpr (std::is_same_v<T, JubelleData>) { // T-M01-06g
                return visit_data(
                    [&](auto& inner) -> Vec* {
                        using I = std::remove_cvref_t<decltype(inner)>;
                        if constexpr (std::is_same_v<I, LinkGroupData>) {
                            return slot == Slot::link_group_leader      ? &inner.leader
                                   : slot == Slot::link_group_followers ? &inner.followers
                                                                        : nullptr;
                        } else if constexpr (std::is_same_v<I, LinkFollowerData>) {
                            return slot == Slot::link_follower_passage ? &inner.passage : nullptr;
                        } else {
                            return nullptr;
                        }
                    },
                    content_of(d));
            } else {
                return nullptr;
            }
        },
        data);
}
} // namespace

const std::vector<Id>* children_of(const ObjectData& data, Slot slot) noexcept {
    return children_impl<const ObjectData, const std::vector<Id>>(data, slot);
}
std::vector<Id>* children_of(ObjectData& data, Slot slot) noexcept {
    return children_impl<ObjectData, std::vector<Id>>(data, slot);
}
const std::vector<Id>* children_of(const DataRef& data, Slot slot) noexcept {
    return children_impl<const DataRef, const std::vector<Id>>(data, slot);
}

// --- DataRef (T-M01-13) -------------------------------------------------------------

namespace detail {
void bad_data_access() { throw std::bad_variant_access(); }
} // namespace detail

ObjectData DataRef::to_data() const {
    return visit([](const auto& x) {
        return ObjectData(std::in_place_type<std::remove_cvref_t<decltype(x)>>, x);
    });
}

bool operator==(const DataRef& a, const DataRef& b) {
    if (a.index_ != b.index_) {
        return false;
    }
    if (a.ptr_ == b.ptr_) {
        return true;
    }
    return a.visit([&](const auto& x) {
        using T = std::remove_cvref_t<decltype(x)>;
        return x == *static_cast<const T*>(b.ptr_);
    });
}

std::span<const Slot> slots_of(ObjectKind kind) noexcept {
    switch (kind) {
    case ObjectKind::player:
        return player_slots;
    case ObjectKind::player_group:
        return group_slots;
    case ObjectKind::instrument:
        return instrument_slots;
    case ObjectKind::flow:
        return flow_slots;
    case ObjectKind::drum_kit:
        return kit_slots;
    case ObjectKind::drum_component:
        return component_slots;
    case ObjectKind::staff_timeline:
        return timeline_slots;
    case ObjectKind::cell:
        return cell_slots;
    case ObjectKind::voice:
        return voice_slots;
    case ObjectKind::tuplet:
        return tuplet_slots;
    case ObjectKind::tremolo:
        return tremolo_slots;
    case ObjectKind::event:
        return event_slots;
    case ObjectKind::grace_group:
        return grace_slots;
    case ObjectKind::note: // T-M01-06d
        return note_slots;
    case ObjectKind::spanner: // T-M01-06d
        return spanner_slots;
    case ObjectKind::tempo_track: // T-M01-06e
        return track_slots;
    case ObjectKind::tempo_take: // T-M01-06e
        return take_slots;
    case ObjectKind::layout: // T-M01-06f
        return layout_slots;
    case ObjectKind::frame: // T-M01-06f
        return frame_slots;
    case ObjectKind::link_group: // T-M01-06g
        return link_group_slots;
    case ObjectKind::link_follower: // T-M01-06g
        return link_follower_slots;
    default:
        return {};
    }
}

// --- Value checks ---------------------------------------------------------------

namespace {

core::Result<void> check(const PlayerData& d) {
    if (d.number && *d.number < 1) {
        return bad("player.number");
    }
    if (!enum_le(d.kind, PlayerKind::percussion_multi) ||
        (d.family_hint && !enum_le(*d.family_hint, InstrumentFamily::other))) {
        return bad("player.enumeration");
    }
    return {};
}

core::Result<void> check(const PlayerGroupData& d) {
    if (!enum_le(d.bracket, BracketHint::sub_bracket)) {
        return bad("group.bracket");
    }
    std::vector<Id> sorted = d.members;
    std::sort(sorted.begin(), sorted.end());
    if (std::adjacent_find(sorted.begin(), sorted.end()) != sorted.end()) {
        return bad("group.members duplicate");
    }
    return {};
}

core::Result<void> check_low_high(const SpelledPitch& low, const SpelledPitch& high) {
    auto l = low.semitone();
    auto h = high.semitone();
    if (!l || !h) {
        return core::fail(detail::overflow("instrument.ranges"));
    }
    if (*h < *l) {
        return bad("instrument.ranges low above high");
    }
    return {};
}

core::Result<void> check(const InstrumentData& d) {
    if (!enum_le(d.family, InstrumentFamily::other) ||
        !enum_le(d.key_signature_policy, KeySignaturePolicy::none)) {
        return bad("instrument.enumeration");
    }
    if (d.ranges) {
        auto a = check_low_high(d.ranges->professional_low, d.ranges->professional_high);
        if (!a) {
            return a;
        }
        auto b = check_low_high(d.ranges->comfortable_low, d.ranges->comfortable_high);
        if (!b) {
            return b;
        }
    }
    return {};
}

core::Result<void> check(const StaffData& d) {
    if (!enum_le(d.type.kind, StaffKind::slash) ||
        !enum_le(d.type.fret_style, FretNumberStyle::letters) ||
        !enum_le(d.type.rhythm_display, TabRhythmDisplay::full) ||
        !enum_le(d.initial_clef.kind, ClefKind::none)) {
        return bad("staff.enumeration");
    }
    if (d.initial_clef.line < 1 || d.initial_clef.line > 5 || d.initial_clef.octave < -2 ||
        d.initial_clef.octave > 2) {
        return bad("staff.initial_clef");
    }
    if (d.size_factor.sign() <= 0) {
        return bad("staff.size_factor");
    }
    return {};
}

core::Result<void> check(const FlowData& d) {
    if (d.number && *d.number < 0) {
        return bad("flow.number");
    }
    for (std::size_t i = 1; i < d.players.size(); ++i) {
        if (!(d.players[i - 1] < d.players[i])) {
            return bad("flow.players not a sorted set");
        }
    }
    return {};
}

core::Result<void> check(const InstrumentChangeData& d) {
    if (d.position.offset.sign() < 0 || d.position.grace_slot > 0) {
        return bad("instrument_change.position");
    }
    return {};
}

core::Result<void> check(const DrumKitData&) {
    return {};
}

core::Result<void> check(const DrumComponentData& d) {
    if (!enum_le(d.category.kind, StemExportCategoryKind::user_defined) ||
        !enum_le(d.stem, StemDirection::down)) {
        return bad("component.enumeration");
    }
    if ((d.category.kind == StemExportCategoryKind::user_defined) == d.category.user_name.empty()) {
        return bad("component.category");
    }
    if (!is_glyph_name(d.notehead)) {
        return bad("component.notehead");
    }
    if (d.default_voice < 1 || d.default_voice > 8) {
        return bad("component.default_voice");
    }
    if (!midi_note_ok(d.midi_note)) {
        return bad("component.midi_note");
    }
    if (d.shortcut &&
        (d.shortcut->size() != 1 || (*d.shortcut)[0] < 'A' || (*d.shortcut)[0] > 'Z')) {
        return bad("component.shortcut");
    }
    return {};
}

core::Result<void> check(const DrumVariantData& d) {
    if (!is_glyph_name(d.notehead) || (d.articulation && !is_glyph_name(*d.articulation))) {
        return bad("variant.glyph");
    }
    if (!midi_note_ok(d.midi_note)) {
        return bad("variant.midi_note");
    }
    return {};
}

core::Result<void> check(const TuningData& d) {
    if (d.strings.empty() || d.strings.size() > 16) {
        return bad("tuning.strings");
    }
    if (d.frets < 1 || d.frets > 36) {
        return bad("tuning.frets");
    }
    if (d.capo && (*d.capo < 1 || *d.capo > d.frets)) {
        return bad("tuning.capo");
    }
    for (const TuningString& s : d.strings) {
        if (s.first_fret < 0 || s.first_fret > d.frets) {
            return bad("tuning.first_fret");
        }
    }
    return {};
}

core::Result<void> check(const ImportRecordData& d) {
    if (!enum_le(d.source, ImportSourceKind::midi_file)) {
        return bad("import.source");
    }
    for (std::size_t i = 0; i < d.options.size(); ++i) {
        if (d.options[i].option_id.empty() ||
            (i > 0 && !(d.options[i - 1].option_id < d.options[i].option_id))) {
            return bad("import.options not sorted and unique");
        }
    }
    if (!is_iso8601_date(d.date)) {
        return bad("import.date");
    }
    return {};
}

// The time and content kinds of T-M01-06c (src/model/time, src/model/events),
// and the attachments and spanners of T-M01-06d (src/model/attachments,
// src/model/spanners).
template <class T>
core::Result<void> check(const T& d) {
    return detail::check_extended_values(d);
}

} // namespace

core::Result<void> check_object_values(const ObjectData& data) noexcept {
    return detail::guarded<core::Result<void>>("check_object_values", [&] {
        return visit_data([](const auto& d) { return check(d); }, data);
    });
}

core::Result<void> check_metadata_values(const ScoreMetadata& metadata,
                                         const ProjectMetadata&) noexcept {
    if (!optional_date_ok(metadata.creation_date) || !optional_date_ok(metadata.last_modified)) {
        return bad("metadata.date");
    }
    return {};
}

} // namespace jubelle::model
