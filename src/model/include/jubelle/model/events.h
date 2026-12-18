// jubelle_model: musical content (SPEC-001 section 5.7, tuplets of 5.6.5):
// logical durations, the derived index of every event's place in time, and
// the planner that adds the on-delete policies to a ReplaceItems
// (SPEC-001-R-209). T-M01-06c.
//
// The stored objects (cells, voices, events, tuplets, two-note tremolos,
// grace groups, notes) are listed in jubelle/model/organisation.h
// (event_data.h).
#pragma once

#include "jubelle/core/result.h"
#include "jubelle/core/time.h"
#include "jubelle/model/primitive.h"
#include "jubelle/model/score.h"

#include <map>
#include <memory>
#include <optional>
#include <vector>

namespace jubelle::model {

// The plain duration of a stored notated value: base x (2 - 2^-dots)
// (SPEC-001-R-035). model.E-PRECONDITION if the value is out of range.
[[nodiscard]] core::Result<Rational> plain_duration(NoteValue value) noexcept;

// Where an event sits in time (all derived, SPEC-001-R-187).
struct EventPlace {
    Id event;
    Id flow;
    Id staff;    // the staff of the timeline holding the event
    Id cell;
    Id bar;
    std::size_t bar_index = 0;
    Id voice;
    std::int64_t voice_number = 1;
    Rational offset;     // start offset in the bar
    Rational duration;   // logical duration (SPEC-001-R-036); 0 for grace events
    Rational flow_start; // flow time of the start (SPEC-001-R-039)
    std::int32_t grace_slot = 0; // 0 for principal events; < 0 for grace events
    Id principal;                // the principal event of a grace event, else none
    friend bool operator==(const EventPlace&, const EventPlace&) = default;
};

// The places of every event in the document's cells, and the event of each
// note: an index built per snapshot in O(n log n). Grace events of a group
// placed before their principal event sit at its start; those of a group
// placed after it sit at its end; at one time, the grace slots count
// backwards from the principal time across the after-group of the event
// ending there and the before-group of the event starting there
// (SPEC-001-R-038). Events whose place cannot be derived (a cell of a missing
// bar, a damaged item tree, an overflow) are left out; the validator reports
// why.
class ContentIndex {
public:
    [[nodiscard]] static core::Result<ContentIndex> build(const Score& score) noexcept;

    const EventPlace* find(Id event) const noexcept;
    // The event a note belongs to, or none.
    Id event_of_note(Id note) const noexcept;
    // Every place, ordered by (flow, staff, flow time, grace slot, voice,
    // event ID).
    const std::vector<EventPlace>& places() const noexcept { return places_; }
    // The number of grace positions at (staff, flow, flow time): the largest
    // over the staff's voices (SPEC-001-INV-013).
    std::int32_t grace_positions(Id flow, Id staff, Rational flow_time) const noexcept;

private:
    friend struct ContentIndexBuilder;
    std::vector<EventPlace> places_;
    // MSVC can allocate a sentinel when moving std::map. Publish the
    // completed lookups as immutable storage so Result moves stay noexcept.
    struct Lookups {
        std::map<Id, std::size_t> by_event_;
        std::map<Id, Id> note_event_;
        std::map<std::pair<std::pair<Id, Id>, Rational>, std::int32_t> graces_;
    };
    std::shared_ptr<const Lookups> lookups_;
};

// The primitives that replace a voice's items (SPEC-001-R-209): the
// ReplaceItems itself, preceded by the on-delete policies of the references
// to the objects it deletes (SPEC-001-R-161): ties from notes outside the
// replaced items to deleted notes are removed (nullify). A deleted note's
// own tie goes with it. model.E-REFERENCED if a deleted object is the target
// of a `forbid` reference (none of this task's fields).
[[nodiscard]] core::Result<std::vector<Primitive>>
plan_replace_items(const Score& score, Id voice, std::vector<Subtree> new_items) noexcept;

} // namespace jubelle::model
