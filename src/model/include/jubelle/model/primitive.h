// jubelle_model: the primitive mutations (SPEC-001 section 8.1) for the
// organisation objects.
//
// Every change to a score is a sequence of primitives; each records enough
// data to apply its exact inverse (SPEC-001-R-168). apply_primitive() returns a new
// Score and never changes its argument; a primitive whose preconditions do
// not hold (target exists, old value matches, index in range, IDs
// allocated) fails with model.E-PRECONDITION (SPEC-001-R-169). Failures are
// result values, never exceptions (SPEC-002-R-76, R-78).
//
// Primitives check preconditions only; the document invariants (SPEC-001
// section 7) are the validator's (jubelle/model/validate.h), which the
// transaction runs (SPEC-001-R-170, a later task).
//
// ReplaceItems (voice item sequences) was added by T-M01-06c.
#pragma once

#include "jubelle/core/result.h"
#include "jubelle/model/property.h"
#include "jubelle/model/score.h"

#include <cstdint>
#include <optional>
#include <variant>
#include <vector>

namespace jubelle::model {

// An object subtree in pre-order: the root object first, every other object
// after its owner. Each owner's child lists name exactly the subtree objects
// it owns.
using Subtree = std::vector<Object>;

// Create(parent, slot, index, subtree): inserts a subtree whose IDs are
// already allocated into a child list (SPEC-001-R-168). parent = Id() for
// the Score's slots. Inverse: Delete of that subtree.
struct CreatePrimitive {
    Id parent;
    Slot slot = Slot::score_players;
    std::size_t index = 0;
    Subtree subtree;
    friend bool operator==(const CreatePrimitive&, const CreatePrimitive&) = default;
};

// Delete(id): removes an object subtree, recording the removed subtree and
// its position, which must equal the current ones (the "old value"
// precondition). Build one with make_delete(). Inverse: Create.
struct DeletePrimitive {
    Id id;
    Id parent;
    Slot slot = Slot::score_players;
    std::size_t index = 0;
    Subtree subtree;
    friend bool operator==(const DeletePrimitive&, const DeletePrimitive&) = default;
};

// Set(id, property, old, new) (id = Id() for the Score root). Inverse: Set
// with old and new exchanged.
struct SetPrimitive {
    Id id;
    Property property = Property::score_title;
    PropertyValue old_value;
    PropertyValue new_value;
    friend bool operator==(const SetPrimitive&, const SetPrimitive&) = default;
};

// Move(id, oldParent, oldSlot, oldIndex, newParent, newSlot, newIndex):
// changes owner or order, keeping the ID (SPEC-001-R-157). new_index is the
// index in the new list after the object left its old list. Inverse: the
// reverse Move.
struct MovePrimitive {
    Id id;
    Id old_parent;
    Slot old_slot = Slot::score_players;
    std::size_t old_index = 0;
    Id new_parent;
    Slot new_slot = Slot::score_players;
    std::size_t new_index = 0;
    friend bool operator==(const MovePrimitive&, const MovePrimitive&) = default;
};

// AllocateIds(count): advances the ID counter by count >= 1. It has no
// inverse: the counter is never rolled back (SPEC-001-R-156).
struct AllocateIdsPrimitive {
    std::uint64_t count = 1;
    friend bool operator==(AllocateIdsPrimitive, AllocateIdsPrimitive) = default;
};

// ReplaceItems(voiceRef, oldItems, newItems): replaces a voice's whole item
// sequence (SPEC-001-R-168). old_items must equal the voice's current item
// subtrees (the "old value" precondition); new_items are the new item
// subtrees, each rooted in the voice's voice_items slot. Identity follows
// SPEC-001-R-209: an ID in both is the same object (modified in place,
// keeping its ID and kind); an ID only in old_items is deleted; an ID only in
// new_items is created and must be allocated and not live elsewhere; no
// object moves into or out of the voice (model.E-PRECONDITION). The
// on-delete policies of references to deleted objects are the caller's
// (plan_replace_items, jubelle/model/events.h, adds them). Inverse:
// ReplaceItems with old and new exchanged. T-M01-06c.
struct ReplaceItemsPrimitive {
    Id voice;
    std::vector<Subtree> old_items;
    std::vector<Subtree> new_items;
    friend bool operator==(const ReplaceItemsPrimitive&, const ReplaceItemsPrimitive&) = default;
};

using Primitive = std::variant<CreatePrimitive, DeletePrimitive, SetPrimitive, MovePrimitive,
                               AllocateIdsPrimitive, ReplaceItemsPrimitive>;

// Applies one primitive. On failure the error says which precondition failed
// (model.E-PRECONDITION; model.E-OVERFLOW when the ID counter is exhausted;
// memory.E-NOMEM) and `score` is, as always, unchanged.
[[nodiscard]] core::Result<Score> apply_primitive(const Score& score,
                                                  const Primitive& primitive) noexcept;

// Applies primitives in order; stops at the first failure.
[[nodiscard]] core::Result<Score> apply_all(const Score& score,
                                            const std::vector<Primitive>& primitives) noexcept;

// The exact inverse (SPEC-001-R-168), or nullopt for AllocateIds.
[[nodiscard]] core::Result<std::optional<Primitive>> inverse(const Primitive& primitive) noexcept;

// A Delete primitive for the current state of id (records its subtree and
// position). model.E-PRECONDITION if id is not a live object.
[[nodiscard]] core::Result<DeletePrimitive> make_delete(const Score& score, Id id) noexcept;

// A Set primitive with the current value as old value.
[[nodiscard]] core::Result<SetPrimitive> make_set(const Score& score, Id id, Property property,
                                                  PropertyValue new_value) noexcept;

// A Move primitive from the object's current place.
[[nodiscard]] core::Result<MovePrimitive> make_move(const Score& score, Id id, Id new_parent,
                                                    Slot new_slot, std::size_t new_index) noexcept;

// A ReplaceItems primitive for the voice's current items (as old_items).
// model.E-PRECONDITION if voice is not a live voice. T-M01-06c.
[[nodiscard]] core::Result<ReplaceItemsPrimitive>
make_replace_items(const Score& score, Id voice, std::vector<Subtree> new_items) noexcept;

// The subtree rooted at id, in pre-order.
[[nodiscard]] core::Result<Subtree> subtree_of(const Score& score, Id id) noexcept;

// Convenience: applies AllocateIds(count) and returns the new score with the
// first allocated ID (the others follow consecutively).
struct Allocated {
    Score score;
    Id first;
};
[[nodiscard]] core::Result<Allocated> allocate_ids(const Score& score,
                                                   std::uint64_t count) noexcept;

} // namespace jubelle::model
