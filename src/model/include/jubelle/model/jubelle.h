// jubelle_model (T-M01-06g): queries and planners for the Jubelle-specific
// records (SPEC-001 section 5.15). The stored data is jubelle_data.h
// (included by organisation.h); its reference fields and policies are in
// references.h, its invariants are checked by the full validator
// (validate_all, validate.h).
//
// Every function here is a pure function of a snapshot (no transaction); the
// planners return primitive sequences for one transaction (SPEC-001-R-173)
// and change nothing themselves. Failures are result values.
#pragma once

#include "jubelle/core/result.h"
#include "jubelle/model/layouts.h"
#include "jubelle/model/primitive.h"
#include "jubelle/model/score.h"

#include <optional>
#include <string_view>
#include <vector>

namespace jubelle::model {

// --- Linked passages (SPEC-001-R-131 to R-133; SPEC-141-R-16, R-17) ---------------------------

// The categories a follower syncs (SPEC-141-R-05): its explicit set, or the
// group's set when it inherits.
CategorySet effective_categories(const LinkGroupData& group, const LinkFollowerData& follower) noexcept;

// The duration of a passage (end minus start in flow time).
// model.E-PRECONDITION if id is not a live passage with valid anchors.
[[nodiscard]] core::Result<Rational> passage_duration(const Score& score, Id passage) noexcept;

// Whether a group's passages do not all have the same duration ("rhythm
// paused", derived, SPEC-141-R-16).
[[nodiscard]] core::Result<bool> rhythm_paused(const Score& score, Id group) noexcept;

// The passages of `flow` on `staff` that include one of `voices` and
// intersect the flow-time range [start, end), in (start time, ID) order
// (SPEC-141-R-17). A linear scan of the flow's groups [confirm] (the
// interval index of SPEC-141-R-16 is a later, performance task's).
[[nodiscard]] core::Result<std::vector<Id>>
passages_intersecting(const Score& score, Id flow, Id staff, const std::vector<std::int64_t>& voices,
                      Rational start, Rational end) noexcept;

// The link role of an element (SPEC-141-R-17): leader of a group, follower
// of a group (with the follower record), or none; whether it is own-marked
// (with its categories) and whether it is pitch-guessed. An event's role
// comes from the passage containing its onset in its voice; a note's,
// attachment's or spanner's from its host event (a spanner: its start
// event or note; a staff-position attachment: its staff, voice and
// position). model.E-PRECONDITION if the element does not exist.
enum class LinkRoleKind : std::uint8_t { none, leader, follower };
struct LinkRole {
    LinkRoleKind kind = LinkRoleKind::none;
    Id group;
    Id follower;
    std::optional<CategorySet> own;
    bool guessed = false;
    friend bool operator==(const LinkRole&, const LinkRole&) = default;
};
[[nodiscard]] core::Result<LinkRole> link_role(const Score& score, Id element) noexcept;

// --- Articulation playback (SPEC-001-R-134 to R-139) ------------------------------------------

// The source level of a resolved playback value, highest first
// (SPEC-001-R-134, R-137).
enum class PlaybackLevel : std::uint8_t { element, passage, instrument, score, built_in };
struct ResolvedPlayback {
    std::optional<Rational> value; // none at the built-in level (the playback engine's)
    PlaybackLevel level = PlaybackLevel::built_in;
    Id source; // the attachment, spanner, passage or record; none for built-in
    friend bool operator==(const ResolvedPlayback&, const ResolvedPlayback&) = default;
};

// Resolves parameter `parameter` of articulation kind `articulation` for
// the attachment or spanner `element` (SPEC-001-R-137): its own playback
// override block; else the playback passages of its instrument covering its
// flow time (the later-starting passage wins, R-136 [confirm]); else the
// instrument level; else the score level; else built-in.
// [confirm] SPEC-001-R-135: the articulation kind identifiers are the
// playback specification's, so the caller names the element's kind.
// model.E-PRECONDITION if the element is not a live attachment or spanner
// whose instrument and time can be derived.
[[nodiscard]] core::Result<ResolvedPlayback>
resolve_articulation_playback(const Score& score, Id element, std::string_view articulation,
                              std::string_view parameter) noexcept;

// The level of a dynamic for an instrument (SPEC-001-R-139): the score
// table's dB for the instrument's family plus the instrument's trim (0 when
// absent); none if the table has no row. model.E-PRECONDITION if the
// instrument does not exist.
[[nodiscard]] core::Result<std::optional<Rational>>
dynamic_level(const Score& score, Id instrument, std::string_view dynamic) noexcept;

// --- Repeat playback switches (SPEC-001-R-140) ------------------------------------------------

// One entry of the derived "Repeats" overview: an end repeat (its bar), a
// volta (its spanner) or a jump, in the flow's bar order, with its playback
// switch.
struct RepeatSwitch {
    Id object;
    ObjectKind kind = ObjectKind::bar;
    bool play = true;
    friend bool operator==(const RepeatSwitch&, const RepeatSwitch&) = default;
};
[[nodiscard]] core::Result<std::vector<RepeatSwitch>> repeat_switches(const Score& score,
                                                                      Id flow) noexcept;
// "Play all" / "Play none": the Set primitives that give every switch of
// the flow the value `play` (one transaction).
[[nodiscard]] core::Result<std::vector<Primitive>> plan_set_repeat_switches(const Score& score,
                                                                            Id flow,
                                                                            bool play) noexcept;

// --- Proofread dismissals (SPEC-001-R-142) ----------------------------------------------------

// Whether a dismissal is stale: its fingerprint differs from the current
// one, or the check's version changed [confirm] (Q-08).
bool dismissal_is_stale(const DismissalData& dismissal, std::string_view fingerprint,
                        std::int64_t check_version) noexcept;

// --- Style, engraving rules and applied styles (SPEC-001-R-143 to R-146) ----------------------

// The value of setting `id` in a dictionary, or nullptr.
const StyleValue* find_setting(const StyleSettings& settings, std::string_view id) noexcept;

// The score style object, or none; a layout's style-override object, or none.
Id score_style(const Score& score) noexcept;
Id layout_style(const Score& score, Id layout) noexcept;

// Whether a layout lies within a layout scope (SPEC-001-R-064, R-145): all;
// score-only (the full score); parts-only (part layouts); or the explicit
// set's layouts.
bool layout_in_scope(const LayoutScope& scope, Id layout, LayoutKind kind) noexcept;

// The engraving rule that applies to (layout, instrument, target kind,
// setting) (SPEC-001-R-145): enabled, within its layout scope, its scope
// matching the instrument (instrument = none matches only whole-score
// rules); the narrowest scope wins, and at equal scope the later rule in the
// list. None if no rule applies. model.E-PRECONDITION if the layout does
// not exist.
[[nodiscard]] core::Result<std::optional<Id>>
winning_engraving_rule(const Score& score, Id layout, Id instrument, std::string_view target,
                       std::string_view setting) noexcept;

// Levels 3 to 5 of SPEC-001-R-115 for a style setting: the layout's style
// override, the winning engraving rule and the score style, each with its
// record (none where the level holds no value), and the newest
// applied-style record (SPEC-001-R-146: the provenance named for a score
// style value). Combine with resolve_presentation (layouts.h).
struct StyleLevels {
    PresentationLevels<StyleValue> levels;
    Id layout_style;    // the layout's style object, when level 3 holds a value
    Id engraving_rule;  // the winning rule, when level 4 holds a value
    Id score_style;     // the score style object, when level 5 holds a value
    Id applied_style;   // the newest applied-style record, or none
};
[[nodiscard]] core::Result<StyleLevels> style_levels(const Score& score, Id layout, Id instrument,
                                                     std::string_view target,
                                                     std::string_view setting) noexcept;

// The newest applied-style record (the last of the list), or none
// (SPEC-001-R-146).
Id newest_applied_style(const Score& score) noexcept;

// --- Last-resolved font records (SPEC-001-R-219, SPEC-031-R-116) ------------------------------

// The order of records: by reference (family, weight, italic, width,
// instance).
bool font_record_less(const FontRecord& a, const FontRecord& b) noexcept;

// The records after a save: exactly one per reference in `now` (the
// references the document uses at this save), sorted; a reference missing
// at this save (face none) keeps its record from `old` unchanged when it
// has one. model.E-PRECONDITION if `now` names a reference twice or holds an
// invalid record.
[[nodiscard]] core::Result<std::vector<FontRecord>>
refresh_font_records(const std::vector<FontRecord>& old, const std::vector<FontRecord>& now) noexcept;

// --- Page-turn breaks and Apply Part Layout (SPEC-001-R-147, R-148) ---------------------------

// The primitives that remove every break with origin page-turn-tool from
// `layout` (none = from every layout), leaving user breaks untouched
// (SPEC-001-R-147). model.E-PRECONDITION if layout is given and is not a
// live layout.
[[nodiscard]] core::Result<std::vector<Primitive>>
plan_remove_page_turn_breaks(const Score& score, Id layout) noexcept;

// Apply Part Layout (SPEC-001-R-148): for each destination layout, replaces
// its breaks, system locks, keep-together ranges, bars-per-system ranges,
// width factors, staff spacers (only where the destination shows as many
// staves as the source, the source's i-th staff mapping to the
// destination's i-th in player, instrument and staff order [confirm]), page
// setup and the page and spacing style values (layout style overrides
// whose setting ID starts with "page." or "spacing." [confirm]) with the
// source's. Copied breaks record origin apply-part-layout. Music, element
// overrides, section starts and every other layout record are untouched.
// model.E-PRECONDITION if a layout does not exist or a destination is the
// source.
[[nodiscard]] core::Result<std::vector<Primitive>>
plan_apply_part_layout(const Score& score, Id source, const std::vector<Id>& destinations) noexcept;

} // namespace jubelle::model
