// jubelle_core: object IDs and the per-document ID allocator (SPEC-001
// section 6.1).
#pragma once

#include "jubelle/core/result.h"

#include <compare>
#include <cstdint>
#include <limits>

namespace jubelle::core {

// A 64-bit unsigned object ID, unique within a document, never 0
// (SPEC-001-R-155). The default value (0) means "no object" and is never
// allocated. IDs are internal and never shown to the user (SPEC-001-R-158).
// IDs are ordered by value, which gives a fixed tie-break order
// (SPEC-002-R-119) independent of memory addresses (SPEC-002-R-116).
class Id {
public:
    constexpr Id() noexcept = default;
    // Wraps a stored value, e.g. read from a file or a journal record
    // (SPEC-001-R-157, R-216). 0 gives the "no object" value.
    static constexpr Id from_value(std::uint64_t value) noexcept { return Id(value); }

    constexpr std::uint64_t value() const noexcept { return value_; }
    constexpr bool is_valid() const noexcept { return value_ != 0; }

    friend constexpr bool operator==(Id, Id) noexcept = default;
    friend constexpr std::strong_ordering operator<=>(Id, Id) noexcept = default;

private:
    constexpr explicit Id(std::uint64_t value) noexcept : value_(value) {}
    std::uint64_t value_ = 0;
};

constexpr ObjectIdParam to_param(Id id) noexcept {
    return ObjectIdParam{id.value()};
}

// The per-document monotonic ID counter (SPEC-001-R-156). It is a plain value
// stored in the document: copying the document copies the counter, so a
// failed transaction that works on a copy leaves the original counter
// untouched (SPEC-001-R-179). There is deliberately no operation that lowers
// the counter: undo never rolls it back, and redo recreates objects with the
// IDs its primitives recorded (SPEC-001-R-156, SPEC-020-R-08).
//
// The counter holds the next value to allocate; the largest ID ever handed
// out is max_id. The counter is saved and loaded verbatim (SPEC-001-R-216).
// [confirm] SPEC-001-R-156/SPEC-010-R-20: whether score.json stores "next
// value" or "last allocated value" is the file format's choice; this type
// stores the next value.
//
// Only the editor context allocates; the type is not synchronised.
class IdAllocator {
public:
    static constexpr std::uint64_t first_id = 1;
    static constexpr std::uint64_t max_id = std::numeric_limits<std::uint64_t>::max() - 1;

    // A new document's counter: the first ID allocated is 1.
    constexpr IdAllocator() noexcept = default;

    // The counter read from a file or journal: next must be in
    // [first_id, max_id + 1], else model.E-PRECONDITION.
    [[nodiscard]] static Result<IdAllocator> restore(std::uint64_t next) noexcept;

    // The stored value (to save verbatim).
    constexpr std::uint64_t next_value() const noexcept { return next_; }

    // A fresh ID. model.E-OVERFLOW when all IDs up to max_id are used; the
    // counter is then unchanged.
    [[nodiscard]] Result<Id> allocate() noexcept;

    // count consecutive fresh IDs; returns the first. count = 0 is
    // model.E-PRECONDITION; too few remaining IDs is model.E-OVERFLOW (and
    // the counter is unchanged).
    [[nodiscard]] Result<Id> allocate_block(std::uint64_t count) noexcept;

    // Makes sure that id will never be allocated (it is already in use, e.g.
    // an unknown object kept opaque on load, as
    // SPEC-010-R-38 requires). Never lowers the counter.
    // An invalid id is model.E-PRECONDITION; id = max_id + 1 cannot exist.
    [[nodiscard]] Result<void> reserve_through(Id id) noexcept;

    friend constexpr bool operator==(IdAllocator, IdAllocator) noexcept = default;

private:
    std::uint64_t next_ = first_id;
};

} // namespace jubelle::core
