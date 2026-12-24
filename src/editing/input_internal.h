// jubelle_editing: note-input internals shared by the entry planners and
// the command cores (T-M02-03).
#pragma once

#include "jubelle/editing/note_input.h"
#include "jubelle/model/events.h"
#include "jubelle/model/time.h"

#include "rhythm_internal.h"
#include "rhythm_model.h"

#include <optional>
#include <vector>

namespace jubelle::editing::input::detail {

using model::Primitive;
using model::Score;
using rhythm::detail::add;
using rhythm::detail::div;
using rhythm::detail::failure;
using rhythm::detail::mul;
using rhythm::detail::rat;
using rhythm::detail::sub;
using rhythm::detail::times;

// One item of a voice in time: an event (principal, not grace), or a
// two-note tremolo taken as one step. start and length are flow time.
struct Ev {
    Id id;
    Rational start;
    Rational length;
    std::vector<Id> tuplets; // enclosing tuplets, outermost first
    bool tremolo = false;
};
// A tuplet in flow time; scale = flow time per unit of its content time.
struct TupletSpan {
    Id id;
    Rational start;
    Rational length;
    Rational scale;
    std::vector<Id> outer; // enclosing tuplets, outermost first
};
struct VoiceItems {
    std::vector<Ev> events;
    std::vector<TupletSpan> tuplets;
    bool present = false; // the voice exists in the cell
};

// The events of a voice in one bar (voice 1 of an absent cell is one bar
// rest without an ID).
VoiceItems voice_items(const Score& s, const model::BarMap& bars, Id timeline, std::size_t bar, std::int64_t voice);

// The bar index of a flow time; `end` maps a bar end to the bar before.
std::size_t bar_index(const model::BarMap& bars, Rational t, bool end = false);

// The voice ID and the cell for (timeline, bar index, voice), or none.
Id voice_id(const Score& s, const model::BarMap& bars, Id timeline, std::size_t bar, std::int64_t voice);

// The event of a voice starting exactly at t (principal), if any.
std::optional<Ev> event_at(const Score& s, const model::BarMap& bars, Id timeline, std::int64_t voice, Rational t);
// The event of a voice that contains t (start <= t < end), if any.
std::optional<Ev> event_containing(const Score& s, const model::BarMap& bars, Id timeline, std::int64_t voice, Rational t);
// The span of a live tuplet, if it lies in this voice of this staff.
std::optional<TupletSpan> tuplet_span(const Score& s, const model::BarMap& bars, Id timeline, std::int64_t voice, Id tuplet);

// The voice that holds an item (walking up through containers), and the
// root item (the ancestor that is a direct child of the voice).
Id voice_of(const Score& s, Id item, Id* root = nullptr);

// The subtree of `root` with the subtree of `inner` (a descendant or root
// itself) replaced by `replacement` (rooted like `inner`).
model::Subtree replace_inner(const Score& s, Id root, Id inner, model::Subtree replacement);

// ReplaceItems of `voice` with its item `root` replaced by `subtree`.
core::Result<std::vector<Primitive>> replace_root(const Score& s, Id voice, Id root, model::Subtree subtree) noexcept;

// --- Entry planners --------------------------------------------------------------

// Overwrite inside a tuplet's content (SPEC-021-R-029 item 1, R-051):
// [onset, onset + length) in the tuplet's content time.
core::Result<std::vector<Primitive>, CommandFailure>
plan_tuplet_write(const Score& s, Id tuplet, Rational onset, Rational length, rhythm::SegmentKind kind,
                  const std::vector<model::NoteData>& notes, std::optional<core::NotatedValue> typed,
                  const rhythm::Options& o);

// Insert-mode entry (SPEC-021-R-032): the content of the given voices of
// the request's staff from the onset to the end of the flow moves later by
// the request's length; bars are appended for sounding content pushed past
// the end. `voices` are the voice numbers shifted besides the request's.
core::Result<std::vector<Primitive>, CommandFailure>
plan_insert(const Score& s, const rhythm::WriteRequest& request, const rhythm::Options& o,
            const std::vector<std::int64_t>& other_voices);

// Applies primitives to a copy; throws on failure (inside guarded bodies).
Score applied(const Score& s, const std::vector<Primitive>& ps);

} // namespace jubelle::editing::input::detail
