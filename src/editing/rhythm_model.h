// jubelle_editing: model lookups shared by the rhythm notation engine
// (T-M02-02): timelines, cells and voices of a staff, the meter in force,
// item lengths and the "plain" tests that decide what may be rewritten.
#pragma once

#include "jubelle/editing/rhythm.h"
#include "jubelle/model/events.h"
#include "jubelle/model/time.h"

#include "rhythm_internal.h"

#include <set>
#include <vector>

namespace jubelle::editing::rhythm::detail {

using model::Object;
using model::Score;
using model::Slot;

template <class T>
const T* data_of(const Score& s, Id id) {
    const Object* o = s.find(id);
    return o ? std::get_if<T>(&o->data) : nullptr;
}

Id find_timeline(const Score& s, Id flow, Id staff);
Id find_cell(const Score& s, Id timeline, Id bar);
Id find_voice(const Score& s, Id cell, std::int64_t number);

// The meter in force for one staff at a bar: the latest local meter change
// of the staff's timeline at or before the bar, unless a global change comes
// after it (SPEC-001-R-034). [confirm] SPEC-001-R-034 does not say how long
// a local meter lasts; it lasts until the next local or global change here.
const model::Meter* meter_for(const Score& s, const model::BarMap& bars, Id timeline, std::size_t index);

// The hierarchy of a bar for a staff (R-068).
Hierarchy bar_hierarchy(const Score& s, const model::BarMap& bars, Id timeline, std::size_t index);

// The length of an item in its container's time frame (logical time in a
// voice, content time in a tuplet): an event's plain (or explicit, or
// bar-rest) duration, a tuplet's normal x unit, a two-note tremolo's value.
Rational item_length(const Score& s, Id item, Rational bar_duration);

// A rest or space that may be merged with others and rewritten: default
// display data, no attachments, no grace groups, not referred to.
bool plain_rest(const Score& s, Id event);
bool referred(const Score& s, Id id);

// Throws ArithmeticError{precondition} when a lookup fails unexpectedly.
[[noreturn]] void broken();

// The notes of a tie chain, one column per note of the first event:
// notes[i][j] is the note of event i reached from the first event's note j
// by following ties.
std::vector<std::vector<Id>> chain_notes(const Score& s, const std::vector<Id>& events);

// Whether `next` continues the tie chain that ends with `last` (R-067).
bool continues(const Score& s, Id last, Id next);

// Appends the segments of an item list starting at `start` (bar rests last
// `bar_duration`), joining tie chains and plain rest runs with the segments
// before; mark_fixed marks the chains that cannot be rewritten.
void append_items(const Score& s, const std::vector<Id>& items, Rational start, Rational bar_duration,
                  std::vector<Segment>& segments);
void mark_fixed(const Score& s, std::vector<Segment>& segments);

// --- Writing -------------------------------------------------------------------------

// Fresh IDs in creation order (SPEC-021-R-200); the caller emits one
// AllocateIds(used) first.
struct IdSource {
    std::uint64_t next = 0;
    std::uint64_t used = 0;
    Id take() {
        ++used;
        return Id::from_value(next++);
    }
};

// A time frame that notate writes into: one bar of a voice, or a tuplet's
// content.
struct Frame {
    Rational start;   // in the stream's time
    Rational length;
    Hierarchy hierarchy;
    bool voice1 = false; // the bar-rest rule of R-071 applies
};

// What notate writes into one frame: item subtrees in order (their roots'
// parent is set when they are placed in a voice), or "absent".
struct FrameItems {
    std::vector<model::Subtree> items;
    bool absent = true;
};

// Writes segments (in order, covering the frames exactly) into the frames:
// kept segments as their source items, absent ones as nothing, changed ones
// by write_values with the identity rules of R-076. With `regroup`, kept
// tuplets are rewritten inside (R-077).
std::vector<FrameItems> notate_frames(const Score& s, const std::vector<Segment>& segments,
                                      const std::vector<Frame>& frames, const Options& options,
                                      IdSource& ids, bool regroup);

// The frames of bars [first, last] of a staff.
std::vector<Frame> bar_frames(const Score& s, const model::BarMap& bars, Id timeline, std::size_t first,
                              std::size_t last, std::int64_t voice);

// The content of one cell as a write target.
struct VoiceContent {
    Id id;
    model::VoiceData data;
    std::vector<model::Subtree> items;
};
struct CellContent {
    Id timeline;
    Id bar;
    Id cell;
    bool present = false;
    std::vector<VoiceContent> voices; // ordered as the cell lists them
};
CellContent read_cell(const Score& s, Id timeline, Id bar);

// Puts frame items into a cell's voice `number` (creating the cell with a
// voice-1 bar rest and the voice as needed, with fresh IDs), or removes the
// voice when the items are absent.
void place(CellContent& cell, std::int64_t number, FrameItems items, IdSource& ids);

// Removes ties to notes that the targets delete (from the cells' current
// content in `s`), then emits the primitives that turn the current cells
// into the targets, applying each to `cur`: Create of absent cells and
// voices, ReplaceItems (with the on-delete policies), Delete of removed
// voices and cells.
void emit(Score& cur, std::vector<CellContent>& targets, std::vector<model::Primitive>& out);

// Applies a primitive to `cur` and appends it to `out`.
void push(Score& cur, model::Primitive p, std::vector<model::Primitive>& out);

} // namespace jubelle::editing::rhythm::detail
