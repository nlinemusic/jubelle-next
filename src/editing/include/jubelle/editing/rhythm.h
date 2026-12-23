// jubelle_editing: the rhythm notation engine (SPEC-021 section 8), T-M02-02.
//
// Commands think in sounding durations; this engine decides the notation:
// - voice streams (section 8.1): a voice flattened into segments (sounds =
//   tie chains, rest runs, space runs, atomic blocks);
// - the metrical hierarchy of a bar or of a tuplet's content (section 8.2);
// - `notate`: writing a segment as notated values (section 8.3, R-069 to
//   R-072) under the options of section 8.4;
// - the rhythm tidy of implicit rests (section 8.5) as a pipeline stage;
// - identity of the written events (section 8.6, R-007);
// - Regroup rhythms (section 8.7) as a registered command.
// Writes become primitives with the decomposition of SPEC-021-R-201:
// ReplaceItems per touched cell, Create of an absent cell or voice, Delete of
// a cell that returns to "voice 1 bar rest only", one AllocateIds first
// (R-200).
#pragma once

#include "jubelle/core/result.h"
#include "jubelle/core/time.h"
#include "jubelle/editing/command.h"
#include "jubelle/model/events.h"
#include "jubelle/model/organisation.h"
#include "jubelle/model/primitive.h"
#include "jubelle/model/score.h"
#include "jubelle/model/time.h"

#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace jubelle::editing::rhythm {

using core::Id;
using core::NotatedValue;
using core::Rational;

// --- Options (SPEC-021-R-073) ---------------------------------------------------

// [confirm] SPEC-021-R-073 names these "style settings of the score"; the
// model has no style fields for them yet, so they are read from the command's
// preferences (keys below) until it has. The same options serve every
// command (E4).
struct Options {
    int max_dots = 1;                                 // "rhythm.maxDots"
    std::optional<bool> central_syncopation;          // "rhythm.allowCentralSyncopation"; default by meter
    bool split_at_half_bar = true;                    // "rhythm.splitAtHalfBar"
    bool prefer_dotted_over_tie = true;               // "rhythm.preferDottedOverTie"
    // DN-30 / Q-21-09: dotted notes across the middle of a 4/4 bar. The
    // provisional default is off (tied so that the half-bar shows).
    // [confirm] DN-30 is not among this repository's approved specifications;
    // the default is SPEC-021-R-073's proposed answer.
    bool dotted_across_half_bar = false;              // "rhythm.allowDottedAcrossHalfBar"
    bool secondary_fill_spaces = false;               // "secondaryVoiceFill" = "spaces" (R-029 step 6, R-075 item 4)

    // Unknown keys are ignored; malformed values keep the default.
    static Options from_preferences(const std::map<std::string, std::string>& preferences);
};

// --- The metrical hierarchy (SPEC-021-R-068) --------------------------------------

// The strength of an offset that lies on no level down to the shortest
// notated value.
inline constexpr int no_point = 1000;

enum class BarShape : std::uint8_t { regular, pickup, irregular };

// Nested strong and weak points of one bar or one tuplet's content. Offsets
// are local: 0 is the bar's (or the tuplet's) start. Strength 0 is the bar
// start, 1 the beat groups, 2 the beats, 3 and above the subdivisions.
class Hierarchy {
public:
    // The hierarchy of a bar of `length` under `meter`. A pickup uses the
    // end of a full bar's hierarchy (R-068, Gould).
    [[nodiscard]] static core::Result<Hierarchy> for_bar(const model::Meter& meter, Rational length,
                                                         BarShape shape) noexcept;
    // The hierarchy of a tuplet's content (R-069 item 3), in plain
    // durations: `actual` units of `unit`, grouped conventionally.
    [[nodiscard]] static core::Result<Hierarchy> for_tuplet(std::int64_t actual, std::int64_t normal,
                                                            model::NoteValue unit) noexcept;

    Rational length() const noexcept { return length_; }
    // The strength of a point (R-068: the smallest level whose boundaries
    // include it); no_point if it lies on none.
    int strength(Rational offset) const;
    // The strongest point strictly inside (from, to), the earliest of equals.
    std::optional<Rational> strongest_inside(Rational from, Rational to) const;

    bool quadruple() const noexcept { return quadruple_; }
    bool compound() const noexcept { return compound_; }
    bool simple_triple() const noexcept { return simple_triple_; }
    bool in_tuplet() const noexcept { return in_tuplet_; }
    // The local half-bar point of a quadruple meter.
    std::optional<Rational> half_bar() const;
    // The beat containing a local offset: (start, length), local.
    std::pair<Rational, Rational> beat_at(Rational offset) const;
    // Local spans [start, start + length) made of two equal beats or beat
    // groups (for central syncopation, R-070 (c)).
    const std::vector<std::pair<Rational, Rational>>& two_part_groups() const noexcept { return pairs_; }
    // The local start of the second beat of a simple triple bar.
    std::optional<std::pair<Rational, Rational>> second_beat() const;

    // The same in integer ticks (ticks_per_whole() ticks to a whole note),
    // which write_values uses; -1 for an offset that is not on the grid.
    std::int64_t ticks_per_whole() const noexcept { return d_; }
    std::int64_t ticks(Rational offset) const noexcept;
    int strength_ticks(std::int64_t offset) const noexcept;
    std::int64_t strongest_inside_ticks(std::int64_t from, std::int64_t to) const noexcept; // -1 if none
    std::int64_t length_ticks() const noexcept { return length_t_; }
    std::int64_t half_bar_ticks() const noexcept;                                             // -1 if none
    std::pair<std::int64_t, std::int64_t> beat_at_ticks(std::int64_t offset) const noexcept;  // local
    const std::vector<std::pair<std::int64_t, std::int64_t>>& pairs_ticks() const noexcept { return pairs_t_; }
    std::pair<std::int64_t, std::int64_t> second_beat_ticks() const noexcept;                 // (-1, 0) if none

private:
    struct Beat {
        Rational start;  // full-bar coordinates
        Rational length;
        Rational unit3;  // the level-3 subdivision
    };
    struct BeatTicks {
        std::int64_t start, length, unit3;
    };
    core::Result<void> make_ticks() noexcept;
    Rational length_;    // local length
    Rational full_;      // reference length (a full bar for a pickup)
    Rational shift_;     // local + shift = full-bar coordinate
    std::vector<Rational> level1_; // interior points of level 1 (full coordinates)
    std::vector<Beat> beats_;
    std::vector<std::pair<Rational, Rational>> pairs_;
    bool quadruple_ = false, compound_ = false, simple_triple_ = false, in_tuplet_ = false;
    bool regular_ = true;
    // Ticks (full-bar coordinates except where noted).
    std::int64_t d_ = 1, length_t_ = 0, full_t_ = 0, shift_t_ = 0, min_t_ = 1;
    std::vector<std::int64_t> level1_t_;
    std::vector<BeatTicks> beats_t_;
    std::vector<std::pair<std::int64_t, std::int64_t>> pairs_t_; // local
};

// --- Writing one segment (SPEC-021-R-069 to R-072) --------------------------------

enum class SegmentKind : std::uint8_t { sound, rest, space, atomic };

struct WrittenValue {
    Rational offset; // local
    NotatedValue value;
    bool bar_rest = false; // a whole-bar rest of voice 1 (R-071, R-065)
    friend bool operator==(const WrittenValue&, const WrittenValue&) = default;
};

// Writes [offset, offset + length) of one bar (or tuplet content) as notated
// values by the recursive procedure of R-069. `voice1_bar` asks for the
// bar-rest rule of R-071 (a rest filling a whole voice-1 bar). Fails with
// X-NOT-NOTATABLE.
[[nodiscard]] core::Result<std::vector<WrittenValue>, CommandFailure>
write_values(SegmentKind kind, Rational offset, Rational length, const Hierarchy& hierarchy,
             const Options& options, bool voice1_bar = false);

// Whether one value at `offset` is permitted for a sound (R-070) or a rest
// or space (R-071, R-072).
bool permitted(SegmentKind kind, Rational offset, NotatedValue value, const Hierarchy& hierarchy,
               const Options& options);

// The value of `length` with at most max_dots dots, if one exists.
std::optional<NotatedValue> single_value(Rational length, int max_dots);

// --- Voice streams (SPEC-021-R-067) -----------------------------------------------

struct VoiceRef {
    Id flow;
    Id staff;
    std::int64_t voice = 1;
    friend bool operator==(const VoiceRef&, const VoiceRef&) = default;
};

struct Segment {
    SegmentKind kind = SegmentKind::rest;
    Rational onset;   // flow time (or content time inside a tuplet)
    Rational length;
    std::vector<Id> events; // sources: a tie chain, a rest or space run, or {atomic item}
    bool explicit_rest = false;
    bool keep = false;      // written back as its source items, unchanged
    bool absent = false;    // the bar has no cell (voice 1) or no such voice
    std::optional<NotatedValue> typed;   // R-074: a value the user asked for
    std::vector<model::NoteData> notes;  // a new sound's notes (no sources)
    bool cut_tie = false;   // the sound's outgoing ties are removed (it was shortened)
};

struct VoiceStream {
    VoiceRef voice;
    std::size_t first_bar = 0, last_bar = 0; // bar indices, inclusive
    std::vector<Segment> segments;
};

// The stream of one voice over whole bars [first_bar, last_bar] of its flow.
// Chains that cannot be rewritten without moving attachments (attachments,
// grace groups or note attachments on a non-first event; irregular
// durations) and rests that carry attachments or are referred to are marked
// keep. [confirm] SPEC-021-R-007 moves non-attack attachments of merged
// events; this task leaves such chains as they are instead.
[[nodiscard]] core::Result<VoiceStream, CommandFailure>
read_stream(const model::Score& score, const model::BarMap& bars, const VoiceRef& voice,
            std::size_t first_bar, std::size_t last_bar);

// SPEC-021-R-067's sounding form of a voice over bars [first_bar, last_bar]:
// (onset, length, kind, pitches) with tie chains joined, tuplets flattened
// into flow time and adjacent rests (and spaces) merged. Built from the
// model's content index, independently of read_stream.
struct SoundingItem {
    Rational onset, length;
    SegmentKind kind = SegmentKind::rest; // sound, rest or space
    std::vector<std::pair<std::int64_t, std::int64_t>> pitches; // (semitone x 1000 cents, spelling key)
    friend bool operator==(const SoundingItem&, const SoundingItem&) = default;
};
[[nodiscard]] core::Result<std::vector<SoundingItem>>
sounding_form(const model::Score& score, const VoiceRef& voice, std::size_t first_bar,
              std::size_t last_bar) noexcept;

// --- Writing into the model -----------------------------------------------------

// Writes a sound or rest of `length` at flow time `onset` into a voice with
// overwrite semantics (SPEC-021-R-029 items 2 to 4 and 6; section 8.3):
// what lay in the span is removed, an event that started before it is
// shortened, the remainder of a sound whose attack was overwritten (its
// whole tie chain) becomes implicit rests, an absent voice is created with
// implicit fill, and every changed segment is written by `notate`.
// [confirm] R-029 item 5 (the end of the flow) and tuplet contexts (§7.9)
// belong to the note-input task; a span past the end of the flow fails here
// with model.E-PRECONDITION, and onsets inside tuplets with X-SPLITS-ATOMIC.
struct WriteRequest {
    VoiceRef voice;
    Rational onset;   // flow time
    Rational length;
    SegmentKind kind = SegmentKind::sound; // sound or rest
    std::vector<model::NoteData> notes;     // a sound's notes (tie fields ignored)
    std::optional<NotatedValue> typed;      // R-074
};
[[nodiscard]] core::Result<std::vector<model::Primitive>, CommandFailure>
plan_write(const model::Score& score, const WriteRequest& request, const Options& options);

// Regroup rhythms (SPEC-021-R-077) over whole bars [first_bar, last_bar] of
// a flow, for every voice of the given staves. Returns no primitives when
// nothing changes (R-003).
[[nodiscard]] core::Result<std::vector<model::Primitive>, CommandFailure>
plan_regroup(const model::Score& score, Id flow, std::size_t first_bar, std::size_t last_bar,
             const std::vector<Id>& staves, const Options& options);

// --- Rhythm tidy (SPEC-021-R-075, R-065) ------------------------------------------

// Tidies the voices and bars touched by `primitives` (applied to `before`):
// implicit rest runs re-written by notate, empty secondary voices removed,
// silent voice-1 bars written as bar rests, and cells that return to "voice
// 1 bar rest only" deleted. A rest is implicit when it is new or its onset
// or length changed, and it is not in `explicit_rests`. The primitives are
// rewritten so that the transaction stays minimal (R-202).
// [confirm] SPEC-021-R-075: "implicit" is a property the command knows; this
// stage infers it as described and takes the command's explicit rests.
// With `all_explicit`, every rest and space counts as explicit (a command
// that rewrites the user's rests, such as Regroup rhythms, R-077).
[[nodiscard]] core::Result<void, CommandFailure>
tidy(const model::Score& before, std::vector<model::Primitive>& primitives, const Options& options,
     const std::set<Id>& explicit_rests, bool all_explicit = false);

// The pipeline stage (SPEC-021-R-005 step 2). `explicit_rests` gives the
// command's explicit rests from the stage context; it may be empty. A
// command whose parameters hold rests_explicit_parameter = "all" (a default
// it registers) has every rest explicit.
using ExplicitRests = std::function<std::set<Id>(const StageContext&)>;
Stage tidy_stage(ExplicitRests explicit_rests = {});
inline constexpr const char* rests_explicit_parameter = "rhythm.restsExplicit";

// The rests and spaces of a voice that lie inside [onset, onset + length)
// in `score`: the explicit rests of a write of a rest there.
std::set<Id> rests_in_span(const model::Score& score, const VoiceRef& voice, Rational onset,
                           Rational length);

// --- Commands ----------------------------------------------------------------------

// "Regroup rhythms" (NOT-062): command ID "rhythm.regroup", undo label key
// "regroup-rhythms", on a range selection.
// [confirm] The command ID and label key are this task's; the command
// registry's naming list is a later interface task's.
CommandInfo regroup_command();

} // namespace jubelle::editing::rhythm
