// jubelle_editing: copy, cut and paste (SPEC-021 section 10), T-M02-06.
//
// Copy turns a selection into a fragment (10.1): a self-contained copy of
// part of the score with its shape (duration and staves), the music of the
// copied voices as item subtrees placed in fragment time, staff- and
// system-position attachments, spanners, notes whose tie left the fragment,
// the values of the library objects its `keep` references name (SPEC-001
// R-217) and its provenance. Copy changes nothing, so it is a function, not
// a command. Cut is Copy and then Delete of the same selection as one
// command (R-098). Paste writes a fragment at a destination (10.2 to 10.4)
// as one command whose core is a pure function of the snapshot, the
// selection, the parameters and the fragment (R-002): the fragment is
// either the `fragment` parameter (its serialised form) or the fragment
// held by the Clipboard the commands were registered with.
// Fragments serialise to a deterministic, versioned package (10.7) that
// deserialises to an equal fragment, so a paste between documents or between
// running copies of the application behaves as a paste of the value (R-105).
//
// Out of scope here (later tasks): linked passages (10.6, R-106: no link
// payload is recorded), the operating system's clipboard, MusicXML on the
// clipboard (R-105 SHOULD/MAY) and the user interface.
//
// Command IDs and parameters ([confirm] the names are this task's; the
// command registry's naming list is a later interface task's):
//   edit.cut             (any selection with music)                     R-098
//   edit.paste           appendBars = on|off; fragment = <serialised>   R-099 to R-101, R-104
//   edit.pasteSpecial    categories = "notes,articulations,...",        R-102
//                        voiceMap = "1:2,2:1", mode = overwrite|mergeChords|insert,
//                        pitch = sounding|written, times = n, appendBars
//   edit.repeatSelection appendBars                                      R-103
// Copy and paste honour the selection filter (R-020, R-021), given as the
// parameters `filterVoices` = "1,2" and `filterCategories` = names as for
// `categories` (default: R-020's default set).
#pragma once

#include "jubelle/core/result.h"
#include "jubelle/editing/command.h"
#include "jubelle/model/score.h"

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace jubelle::editing::clip {

using core::Id;
using core::Rational;

// SPEC-021-R-020: the element categories of the selection filter.
enum class Category : std::uint8_t {
    notes_rests,       // "notes"
    grace_notes,       // "graceNotes"
    articulations,     // "articulations" (articulations and ornaments)
    dynamics,          // "dynamics" (dynamics and hairpins)
    slurs,             // "slurs"
    ties,              // "ties"
    other_lines,       // "lines"
    staff_text,        // "staffText" (staff text and expressions)
    system_items,      // "systemItems" (system text, tempo and rehearsal marks)
    chord_symbols,     // "chordSymbols" (and fretboard diagrams)
    lyrics,            // "lyrics"
    fingering,         // "fingering" (fingering and string numbers)
    breaks,            // "breaks" (opt-in; layout data, never in a fragment here)
    playback_passages, // "playbackPassages" (opt-in; never in a fragment, R-096)
    link_markers,      // "linkMarkers" (opt-in; never in a fragment, R-106)
};
std::string_view category_name(Category c) noexcept;
std::optional<Category> category_of(std::string_view name) noexcept;

// SPEC-021-R-020: a selection filter: voices 1 to 8 and categories.
// [confirm] SPEC-021-R-021: the filter is view state of the selection
// session; the selection value (selection.h) has no filter yet, so copy and
// paste take it as parameters.
struct Filter {
    std::set<std::int64_t> voices{1, 2, 3, 4, 5, 6, 7, 8};
    std::set<Category> categories;
    bool has(Category c) const { return categories.count(c) != 0; }
    // R-020's default: every category except the three opt-in ones.
    static Filter defaults();
    // From `filterVoices` and `filterCategories`; unknown names refused.
    static std::optional<Filter> from_parameters(const std::map<std::string, std::string>& parameters);
};

// --- Fragments (SPEC-021-R-096, R-097) --------------------------------------------------

enum class FragmentKind : std::uint8_t { range, list };

// One copied staff (R-096): its offset in staff order from the first copied
// staff, and what paste needs to rebind it.
struct FragmentStaff {
    std::int64_t offset = 0;
    std::string instrument_type;         // the instrument's type ID
    model::SpelledInterval transposition; // concert = written + transposition
    model::StaffTypeSpec staff_type;
    Id drum_kit;                         // the instrument's kit (by value in `library`)
    std::vector<std::int64_t> voices;    // the voices whose music is in the fragment
    Id source_staff;                     // provenance
    friend bool operator==(const FragmentStaff&, const FragmentStaff&) = default;
};

// What a placed piece is.
enum class PieceRole : std::uint8_t {
    voice_item,  // an event, tuplet or two-note tremolo of a voice stream
    fill,        // a rest (voice 1) or space written by notate on paste
    staff_item,  // a staff-position attachment, clef change or local key change
    system_item, // a system-position attachment or tempo mark
    spanner,     // a spanner
    marking,     // (list fragments of attachments only) an event- or note-level attachment
};

// One piece of a fragment, placed in fragment time (0 = the fragment start).
struct Piece {
    PieceRole role = PieceRole::voice_item;
    std::size_t staff = 0;   // index into Fragment::staves
    std::int64_t voice = 0;  // voice items and fills (and markings: the host's voice)
    Rational onset;          // voice items: flow-time onset; others: their position
    Rational length;         // voice items and fills: flow-time length; time-anchored
                             // spanners: from start to (clipped) end
    std::vector<Rational> times; // a pedal line's change points, in fragment time
    bool space = false;    // a fill that is a space (else a rest)
    bool on_note = false;    // a marking hosted by a note (the host's first note)
    model::Subtree tree;     // the copied objects with their original IDs (empty for fills)
    std::vector<Id> tie_out; // notes of `tree` tied to a note outside the fragment (R-096)
    friend bool operator==(const Piece&, const Piece&) = default;
};

struct FragmentProvenance {
    std::string document;            // the source document's UUID (text form)
    Id flow;
    Id start_bar;
    Rational start_offset;           // the start Position
    Rational start;                  // its flow time
    std::vector<model::Meter> meters; // the meters of the source bars, in order (informative)
    std::vector<model::KeySignature> keys;
    friend bool operator==(const FragmentProvenance&, const FragmentProvenance&) = default;
};

struct Fragment {
    FragmentKind kind = FragmentKind::range;
    Rational duration;                   // D (range fragments; list fragments of music too)
    std::vector<FragmentStaff> staves;
    std::vector<Piece> pieces;           // voice items in time order per (staff, voice), then the rest
    std::vector<model::Subtree> library; // values of `keep` reference targets (SPEC-001-R-217)
    bool markings_only = false;          // a list fragment of attachments and spanners (R-097)
    FragmentProvenance provenance;
    friend bool operator==(const Fragment&, const Fragment&) = default;
};

// SPEC-021-R-096 / R-097: Copy of a selection with a filter. Refused
// (model.E-PRECONDITION, X-NO-TARGET) when nothing can be copied.
core::Result<Fragment, CommandFailure> copy(const model::Score& score, const Selection& selection,
                                            const Filter& filter = Filter::defaults());

// --- Serialisation (SPEC-021-R-107, R-016, SPEC-010-R-31) ----------------------------

// The version of the package written here; a package with a greater major
// version, or one that lists a feature this version does not know, is
// refused (SPEC-010-R-37).
inline constexpr std::int64_t fragment_format_version = 1;

// [confirm] SPEC-010's container (manifest, digests, ZIP) is not implemented
// in this repository; a package is its named members: "fragment/fragment.json"
// (the objects, with their original IDs) and "fragment/provenance.json" (the
// `editing` member with the shape and provenance, the source format version,
// and the library values). No absolute paths or user names are written.
struct Package {
    std::map<std::string, std::string> members;
    friend bool operator==(const Package&, const Package&) = default;
};

core::Result<Package> serialise(const Fragment& fragment) noexcept;
// One text holding the package's members (for the `fragment` parameter and
// for tests): deterministic.
std::string to_text(const Package& package);
std::optional<Package> from_text(const std::string& text);

// Why a package was refused.
enum class Refusal : std::uint8_t { malformed, newer_version };
core::Result<Fragment, Refusal> deserialise(const Package& package) noexcept;
// "This music was copied from a newer Jubelle; update to paste it." (R-107)
std::string refusal_message(Refusal refusal);
// The R-099 item 2 message with the variant "Add bars and paste".
std::string past_end_message(const CommandFailure& failure);

// --- Commands ---------------------------------------------------------------------------

// Holds the fragment the paste commands use when no `fragment` parameter is
// given (the application's clipboard, engine side). Set by the caller after
// Copy, or after a successful Cut (cut() below).
class Clipboard {
public:
    void set(std::shared_ptr<const Fragment> fragment) { fragment_ = std::move(fragment); }
    void clear() { fragment_.reset(); }
    std::shared_ptr<const Fragment> get() const { return fragment_; }

private:
    std::shared_ptr<const Fragment> fragment_;
};

// The section 10 commands. `clipboard` must outlive the registry.
std::vector<CommandInfo> commands(const Clipboard& clipboard);
core::Result<void> register_commands(CommandRegistry& registry, const Clipboard& clipboard);

// R-098: Cut = Copy, then Delete of the same selection with the same filter,
// as one transaction labelled "Cut". On success the fragment is placed on
// the clipboard.
core::Result<RunResult, CommandFailure> cut(Pipeline& pipeline, Clipboard& clipboard, const model::Score& snapshot,
                                            const Selection& selection, const InputState& input,
                                            std::map<std::string, std::string> parameters = {},
                                            const std::map<std::string, std::string>& preferences = {});

// The pipeline stages these commands rely on (those of section 9).
PipelineStages stages();

} // namespace jubelle::editing::clip
