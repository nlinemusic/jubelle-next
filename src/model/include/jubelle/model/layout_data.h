// jubelle_model (T-M01-06f): the stored data of layouts (SPEC-001 section
// 5.13): the layout object with its page setup and layout-held settings,
// bar-anchored layout marks (breaks, system locks, keep-together ranges,
// bars-per-system ranges, width factors, staff spacers, staff visibility
// ranges, system visibility overrides, multi-bar-rest breaks), staff
// overrides, element overrides (by element ID or derived key), frames with
// their items, and page templates.
//
// Only what section 9 says is stored is held here: layout results (system
// and page breaks other than stored breaks, positions, multi-bar rests other
// than stored multi-bar-rest breaks, hidden empty staves) are derived by the
// layout engine and have no field (SPEC-001-R-187, INV-046).
//
// Lengths on the page are integers in micrometres (SPEC-035-R-10); distances
// and offsets in the music are exact rationals in staff spaces. Included by
// organisation.h; names are our own (section 5: "names are illustrative").
#pragma once

#ifndef JUBELLE_MODEL_ORGANISATION_TYPES
#error "include jubelle/model/organisation.h instead"
#endif

#include <cstdint>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace jubelle::model {

// ---------------------------------------------------------------------------
// The layout object (SPEC-001-R-112)
// ---------------------------------------------------------------------------

// full score (exactly one), part (one per player; shows that one player) or
// custom (any number).
// [confirm] SPEC-001-R-112: a combined part ("Trumpets 1-2", two players
// with condensing on) is a custom layout, since a part layout belongs to
// exactly one player (SPEC-001-INV-042 "exactly one part layout per
// player").
enum class LayoutKind : std::uint8_t { full_score, part, custom };

// The named page classes of SPEC-035-R-10, or a custom size.
enum class PageClass : std::uint8_t { letter, nine_by_twelve, tabloid, a4, a3, b4, custom };
enum class Orientation : std::uint8_t { portrait, landscape };

// Top, bottom, inner and outer margins of one page side (SPEC-035-R-11), in
// micrometres, each 0 to 60 000 (the range of `page.margins`, SPEC-030
// section 5.9; default 12 700 there).
struct PageMargins {
    std::int64_t top = 12'700;
    std::int64_t bottom = 12'700;
    std::int64_t inner = 12'700;
    std::int64_t outer = 12'700;
    friend bool operator==(const PageMargins&, const PageMargins&) = default;
};

// The page setup of a layout (SPEC-001-R-112): page size in micrometres as
// laid out (landscape already swapped, SPEC-035-R-10) and its named class,
// orientation, margins of odd and even pages, staff size and the two-sided
// flag.
// - A named class fixes the size: width x height equals the class's portrait
//   size (SPEC-035-R-10), swapped for landscape; a custom size has each
//   dimension from 50 000 to 1 189 000.
// - staff_height: `staff.height`, the height of a five-line staff at size
//   factor 1, in micrometres, 2 000 to 12 000 (SPEC-030 section 5.9,
//   SPEC-035-R-12).
// [confirm] SPEC-001-R-112: the defaults (A4 portrait, 12.7 mm margins,
// 7 mm staff, one-sided) are the SPEC-030/SPEC-035 registry defaults; new
// layouts take theirs from the score's layout defaults (SPEC-030-R-85),
// which the style task stores.
// [confirm] SPEC-035-R-11: refusing a page setup whose music area is under
// 40 mm is the Page Setup command's (SPEC-094); the model checks only the
// ranges above.
struct PageSetup {
    PageClass page_class = PageClass::a4;
    Orientation orientation = Orientation::portrait;
    std::int64_t width = 210'000;
    std::int64_t height = 297'000;
    PageMargins odd;
    PageMargins even;
    std::int64_t staff_height = 7'000;
    bool two_sided = false;
    friend bool operator==(const PageSetup&, const PageSetup&) = default;
};

// The portrait size of a named page class in micrometres (SPEC-035-R-10);
// {0, 0} for custom.
// [confirm] SPEC-035-R-10: B4 is ISO B4 (250 x 353 mm), not JIS B4.
struct PageSize {
    std::int64_t width = 0;
    std::int64_t height = 0;
};
PageSize page_class_size(PageClass page_class) noexcept;

// `barNumbers.show` (layout-held, SPEC-030 section 5.9, SPEC-035-R-36).
enum class BarNumberShow : std::uint8_t { every_system, every_bar, every_n, none };

// `instrumentNames.first` and `.later` (layout-held, SPEC-030 section 5.9,
// SPEC-035-R-31): long names on the first system, short names later by
// default.
enum class InstrumentNameKind : std::uint8_t { long_name, short_name, none };
struct InstrumentNameSettings {
    InstrumentNameKind first = InstrumentNameKind::long_name;
    InstrumentNameKind later = InstrumentNameKind::short_name;
    friend bool operator==(const InstrumentNameSettings&, const InstrumentNameSettings&) = default;
};

// One page template (SPEC-001-R-125): header and footer, each as left,
// centre and right rich text with field tokens (SPEC-001-R-073); an empty
// list shows nothing there.
// [confirm] SPEC-001-R-125: the division of a header and footer into left,
// centre and right parts is not specified; three parts are stored.
struct PageTemplate {
    std::vector<TextRun> header_left;
    std::vector<TextRun> header_centre;
    std::vector<TextRun> header_right;
    std::vector<TextRun> footer_left;
    std::vector<TextRun> footer_centre;
    std::vector<TextRun> footer_right;
    friend bool operator==(const PageTemplate&, const PageTemplate&) = default;
};

// The page templates of a layout (SPEC-001-R-125): first page, odd pages,
// even pages.
struct PageTemplates {
    PageTemplate first;
    PageTemplate odd;
    PageTemplate even;
    friend bool operator==(const PageTemplates&, const PageTemplates&) = default;
};

// (object) A layout (SPEC-001-R-112), owned by the Score (root slot
// score_layouts).
// - players: the players shown, in their order (a part layout: exactly its
//   one player; the full score: all players, order overridable).
// - concert_pitch: default false (parts); per layout for the score.
// - hidden_flows: the flows not shown (empty = all shown, the default);
//   new_page_flows: the flows that start on a new page. Both sorted by ID,
//   without duplicates.
//   [confirm] SPEC-001-R-112 "flows shown (default all)": stored as the set
//   of hidden flows, so that a new flow is shown by default.
// - page_setup, multibar_rests (on/off), bar_numbers, instrument_names: the
//   layout-held settings (SPEC-001-R-112, SPEC-030-R-47). The multi-bar-rest
//   style and the other bar-number settings are style settings (section
//   5.15.6, a later task).
//   [confirm] SPEC-001-R-112: multi-bar rests default to off here; the
//   layout defaults of SPEC-030-R-85 set new layouts' values.
// - system_item_players: the players above whose staves system attachments
//   are shown (empty = the top of the score, the default); sorted by ID,
//   without duplicates, each one of the layout's players [confirm].
// - page_templates (SPEC-001-R-125).
// Children: layout marks, staff overrides, element overrides, frames, the
// condensing settings (exactly one), condensing groups and changes.
// The style overrides of R-112 (section 5.15.6): T-M01-06g, the child
// style object (slot layout_style).
// [confirm] SPEC-001-R-078: the per-layout chord-symbol convention is a
// style setting (T-M01-06e's decision), stored with the style overrides
// (setting chord_convention_setting, jubelle_data.h).
struct LayoutData {
    std::string name = "Layout"; // not empty
    LayoutKind kind = LayoutKind::custom;
    std::vector<Id> players; // references to players, ordered
    bool concert_pitch = false;
    std::vector<Id> hidden_flows;   // references to flows, sorted
    std::vector<Id> new_page_flows; // references to flows, sorted
    PageSetup page_setup;
    bool multibar_rests = false;
    BarNumberShow bar_numbers = BarNumberShow::every_system;
    InstrumentNameSettings instrument_names;
    std::vector<Id> system_item_players; // references to players, sorted
    PageTemplates page_templates;
    std::vector<Id> marks;               // children: layout marks, any order
    std::vector<Id> staff_overrides;     // children, any order
    std::vector<Id> element_overrides;   // children, any order
    std::vector<Id> frames;              // children, in order
    std::vector<Id> condensing_settings; // child: exactly one
    std::vector<Id> condensing_groups;   // children, in order
    std::vector<Id> condensing_changes;  // children, any order
    // T-M01-06g: the layout's style overrides (SPEC-001-R-112, section
    // 5.15.6): a style object, at most one (jubelle_data.h).
    std::vector<Id> style;               // child: at most one style
    friend bool operator==(const LayoutData&, const LayoutData&) = default;
};

// ---------------------------------------------------------------------------
// Layout marks: breaks, locks, ranges, factors, spacers, staff visibility
// (SPEC-001-R-116 to R-120, R-123)
// ---------------------------------------------------------------------------

enum class BreakKind : std::uint8_t { system_break, page_break, frame_break, no_break };
// Who placed a break (SPEC-001-R-116).
enum class BreakOrigin : std::uint8_t { user, page_turn_tool, apply_part_layout, import };

// A break after `bar` (SPEC-001-R-116). At most one break of each kind per
// (layout, bar) (SPEC-001-INV-043).
struct LayoutBreak {
    Id bar;
    BreakKind kind = BreakKind::system_break;
    BreakOrigin origin = BreakOrigin::user;
    friend bool operator==(const LayoutBreak&, const LayoutBreak&) = default;
};

// A system lock: bars start..end (inclusive) kept on one system
// (SPEC-001-R-117).
struct SystemLock {
    Id start;
    Id end;
    friend bool operator==(const SystemLock&, const SystemLock&) = default;
};

// A keep-together range: no system break inside bars start..end
// (SPEC-001-R-117).
struct KeepTogether {
    Id start;
    Id end;
    friend bool operator==(const KeepTogether&, const KeepTogether&) = default;
};

// A bars-per-system range (SPEC-001-R-117): min and max 0 to 64, 0 = no
// limit on that side, min <= max when both are > 0; ranges of one layout do
// not overlap (SPEC-001-INV-052).
struct BarsPerSystem {
    Id start;
    Id end;
    std::int64_t min = 0;
    std::int64_t max = 0;
    friend bool operator==(const BarsPerSystem&, const BarsPerSystem&) = default;
};

// A width factor ("Stretch") of one bar, in thousandths, 100 to 10 000,
// never exactly 1000 (absence means 1000); at most one per (layout, bar)
// (SPEC-001-R-117, INV-052).
struct WidthFactor {
    Id bar;
    std::int64_t thousandths = 1000;
    friend bool operator==(const WidthFactor&, const WidthFactor&) = default;
};

enum class SpacerKind : std::uint8_t { above, below, fixed };

// A staff spacer (SPEC-001-R-118): at `bar` on `staff`, its kind and its
// distance in staff spaces (>= 0).
// [confirm] SPEC-001-R-118/R-161: a spacer is deleted with its bar or staff
// (cascade), like a width factor; several spacers of one kind at one
// (staff, bar) are not refused (no rule names a limit).
struct StaffSpacer {
    Id bar;
    Id staff;
    SpacerKind kind = SpacerKind::above;
    Rational distance;
    friend bool operator==(const StaffSpacer&, const StaffSpacer&) = default;
};

// A staff visibility range: `staff` is hidden in bars start..end
// (SPEC-001-R-120, P-04).
struct StaffVisibilityRange {
    Id staff;
    Id start;
    Id end;
    friend bool operator==(const StaffVisibilityRange&, const StaffVisibilityRange&) = default;
};

// A system visibility override: show or hide `staff` in the system that
// contains `bar`; at most one per (layout, staff, bar) (SPEC-001-R-120,
// S-11, INV-052).
enum class SystemVisibility : std::uint8_t { shown, hidden };
struct SystemVisibilityOverride {
    Id staff;
    Id bar;
    SystemVisibility value = SystemVisibility::shown;
    friend bool operator==(const SystemVisibilityOverride&, const SystemVisibilityOverride&) = default;
};

// A multi-bar-rest break: a multi-bar rest must break at `bar`
// (SPEC-001-R-123).
// [confirm] SPEC-001-R-123: "break at bar B" is read as "B starts a new
// multi-bar rest"; at most one per (layout, bar).
struct MultiBarRestBreak {
    Id bar;
    friend bool operator==(const MultiBarRestBreak&, const MultiBarRestBreak&) = default;
};

using LayoutMarkContent = std::variant<LayoutBreak, SystemLock, KeepTogether, BarsPerSystem,
                                       WidthFactor, StaffSpacer, StaffVisibilityRange,
                                       SystemVisibilityOverride, MultiBarRestBreak>;
enum class LayoutMarkKind : std::uint8_t {
    layout_break,
    system_lock,
    keep_together,
    bars_per_system,
    width_factor,
    staff_spacer,
    staff_visibility_range,
    system_visibility_override,
    multibar_rest_break,
};
inline LayoutMarkKind kind_of(const LayoutMarkContent& c) noexcept {
    return static_cast<LayoutMarkKind>(c.index());
}

// (object) A bar-anchored layout record (SPEC-001-R-116 to R-120, R-123),
// owned by its layout (slot layout_marks). Every bar field refers to a bar
// (anchored to bar IDs, SPEC-001-R-119); a range's bars are in one flow,
// start not after end (INV-052).
struct LayoutMarkData {
    LayoutMarkContent content;
    friend bool operator==(const LayoutMarkData&, const LayoutMarkData&) = default;
};

// ---------------------------------------------------------------------------
// Staff overrides (SPEC-001-R-120)
// ---------------------------------------------------------------------------

enum class StaffVisibilitySetting : std::uint8_t { hidden_always, hide_when_empty, always_shown };

// The per-staff values a layout may override; absent = not overridden.
// - size_factor: exact positive ratio (as StaffData::size_factor).
// - line_count: the line count displayed, 1 to 5 [confirm] (the range of
//   standard staves, organisation.h).
// - name: the name text shown for the staff, not empty.
// - bracket: bracket or brace membership [confirm] (the values of
//   BracketHint).
// - distance_to_next: distance to the next staff in staff spaces, >= 0.
// At least one value is set (an override with nothing set is not stored,
// SPEC-001-R-122) [confirm].
struct StaffOverrideValues {
    std::optional<StaffVisibilitySetting> visibility;
    std::optional<Rational> size_factor;
    std::optional<std::int64_t> line_count;
    std::optional<std::string> name;
    std::optional<BracketHint> bracket;
    std::optional<Rational> distance_to_next;
    friend bool operator==(const StaffOverrideValues&, const StaffOverrideValues&) = default;
};

// (object) A layout's overrides for one staff (SPEC-001-R-120); at most one
// per (layout, staff) [confirm]. Deleted with its staff (cascade).
struct StaffOverrideData {
    Id staff; // reference to a staff
    StaffOverrideValues values;
    friend bool operator==(const StaffOverrideData&, const StaffOverrideData&) = default;
};

// ---------------------------------------------------------------------------
// Element overrides (SPEC-001-R-121, R-122, R-213)
// ---------------------------------------------------------------------------

// What an element override targets: a stored element (role empty) or a
// derived item by its derived key (source ID, role, ordinal)
// (SPEC-001-R-213). The source is a reference to any stored object.
// [confirm] SPEC-001-R-213/SPEC-030-R-17: the roles are SPEC-030's part-role
// registry (Appendix A), extended by SPEC-033 to SPEC-041; a role is stored
// as its registry name (ASCII lower camel case, e.g. "barNumber", "beam",
// "multiBarRest", "condensingLabel") and not checked against the registry
// here. The condensing label's key names a Position (SPEC-030 Appendix A)
// that R-213's (ID, role, ordinal) cannot hold; that key is the editing and
// layout specifications' to settle.
struct OverrideTarget {
    Id element;           // the element, or the derived item's source
    std::string role;     // empty = the element itself
    std::int64_t ordinal = 0; // >= 0; 0 when role is empty
    friend bool operator==(const OverrideTarget&, const OverrideTarget&) = default;
};

enum class TextAlignment : std::uint8_t { left, centre, right };
enum class OverridePlacement : std::uint8_t { above, below };

// An offset in staff spaces, relative to the computed position.
struct SpaceOffset {
    Rational x;
    Rational y;
    friend bool operator==(const SpaceOffset&, const SpaceOffset&) = default;
};

// The values an element override sets (SPEC-001-R-121); absent = not set
// (resolution falls through, SPEC-001-R-115). At least one value is set: a
// "reset to default" removes the record (SPEC-001-R-122) [confirm].
// - offset: position offset; keep_position: the "keep my position" lock;
//   auto_place: automatic placement on/off; visible: visibility in this
//   layout; placement: above/below.
// - curve: slur or tie control-point offsets, at most 4 [confirm] (a cubic
//   curve's points).
// - beam_slope: beam-slope override as the offsets of the beam's two ends
//   (y1, y2 in staff spaces, SPEC-033-R-36 item 8).
// - stem_length: stem length in staff spaces, > 0.
// - alignment: text alignment.
struct OverrideValues {
    std::optional<SpaceOffset> offset;
    bool keep_position = false;
    std::optional<bool> auto_place;
    std::optional<bool> visible;
    std::optional<OverridePlacement> placement;
    std::vector<SpaceOffset> curve;
    std::optional<SpaceOffset> beam_slope;
    std::optional<Rational> stem_length;
    std::optional<TextAlignment> alignment;
    friend bool operator==(const OverrideValues&, const OverrideValues&) = default;
};

// (object) An element override of a layout (SPEC-001-R-121, R-213), owned by
// its layout (slot layout_element_overrides); at most one per (layout,
// target). Deleted with its element or source (cascade); an override whose
// derived key does not resolve is kept dormant (resolution is the layout
// engine's).
struct ElementOverrideData {
    OverrideTarget target;
    OverrideValues values;
    friend bool operator==(const ElementOverrideData&, const ElementOverrideData&) = default;
};

// ---------------------------------------------------------------------------
// Frames and frame items (SPEC-001-R-124)
// ---------------------------------------------------------------------------

enum class FrameKind : std::uint8_t { text, title, horizontal_spacer, image };

// Where a frame goes: before a bar, before a flow's start, or after a flow's
// last bar.
// [confirm] SPEC-001-R-124 "after the last bar": after the last bar of the
// flow named.
enum class FramePosition : std::uint8_t { before_bar, flow_start, after_flow_end };
struct FramePlacement {
    FramePosition position = FramePosition::flow_start;
    Id bar;  // before_bar only: reference to a bar
    Id flow; // flow_start, after_flow_end only: reference to a flow
    friend bool operator==(const FramePlacement&, const FramePlacement&) = default;
};

// A frame's size in micrometres: height (none = `auto`, as tall as its
// content, S-12) for text, title and image frames; width for horizontal
// spacer frames (and no height). Each 1 to 1 189 000.
// [confirm] SPEC-001-R-124: the units and the limits (the largest custom
// page dimension, SPEC-035-R-10) are not specified; which dimension each
// kind has is read from the kinds' names.
struct FrameSize {
    std::optional<std::int64_t> height; // none = auto
    std::optional<std::int64_t> width;  // horizontal spacer frames only
    friend bool operator==(const FrameSize&, const FrameSize&) = default;
};

// (object) A frame of a layout (SPEC-001-R-124), owned by its layout (slot
// layout_frames, in order); its items are its children.
struct FrameData {
    FrameKind kind = FrameKind::text;
    FramePlacement placement;
    FrameSize size;
    std::vector<Id> items; // children: frame items, in order
    friend bool operator==(const FrameData&, const FrameData&) = default;
};

// A frame item's content: rich text with field tokens (SPEC-001-R-073), or an
// image.
// [confirm] SPEC-001-R-124 "reference to an image asset embedded in the
// document": the document's image assets are not specified yet (SPEC-010);
// the asset is stored as its key (not empty), resolved by the file format.
struct FrameText {
    std::vector<TextRun> runs; // at least one
    friend bool operator==(const FrameText&, const FrameText&) = default;
};
struct FrameImage {
    std::string asset;
    friend bool operator==(const FrameImage&, const FrameImage&) = default;
};
using FrameItemContent = std::variant<FrameText, FrameImage>;

enum class HorizontalAlign : std::uint8_t { left, centre, right };
enum class VerticalAlign : std::uint8_t { top, middle, bottom };

// A frame item's alignment in its frame and its offsets in micrometres
// [confirm] (the unit is not specified).
struct FrameItemPlacement {
    HorizontalAlign horizontal = HorizontalAlign::centre;
    VerticalAlign vertical = VerticalAlign::top;
    std::int64_t offset_x = 0;
    std::int64_t offset_y = 0;
    friend bool operator==(const FrameItemPlacement&, const FrameItemPlacement&) = default;
};

// (object) An item of a frame (SPEC-001-R-124): layout-only text or an image
// (SPEC-001-R-113).
struct FrameItemData {
    FrameItemContent content;
    FrameItemPlacement placement;
    friend bool operator==(const FrameItemData&, const FrameItemData&) = default;
};

} // namespace jubelle::model
