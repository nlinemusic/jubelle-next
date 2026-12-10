// jubelle_core: the per-document ID allocator (SPEC-001-R-155, R-156).
#include "jubelle/core/id.h"

namespace jubelle::core {

namespace {

Unexpected<Error> exhausted(StaticText operation, std::uint64_t next,
                            std::uint64_t requested) noexcept {
    Error e(ErrorCode::model_overflow);
    e.add_param("next", next).add_param("requested", requested);
    e.add_context(ContextKind::operation, operation);
    return fail(std::move(e));
}

Unexpected<Error> precondition(StaticText operation, StaticText reason) noexcept {
    Error e(ErrorCode::model_precondition);
    e.add_param("reason", reason);
    e.add_context(ContextKind::operation, operation);
    return fail(std::move(e));
}

} // namespace

Result<IdAllocator> IdAllocator::restore(std::uint64_t next) noexcept {
    if (next < first_id || next > max_id + 1) {
        return precondition("id.restore", "stored ID counter out of range");
    }
    IdAllocator a;
    a.next_ = next;
    return a;
}

Result<Id> IdAllocator::allocate() noexcept {
    return allocate_block(1);
}

Result<Id> IdAllocator::allocate_block(std::uint64_t count) noexcept {
    if (count == 0) {
        return precondition("id.allocate", "empty block");
    }
    // Remaining IDs: next_ .. max_id inclusive.
    const std::uint64_t remaining = max_id + 1 - next_;
    if (count > remaining) {
        return exhausted("id.allocate", next_, count);
    }
    const Id first = Id::from_value(next_);
    next_ += count;
    return first;
}

Result<void> IdAllocator::reserve_through(Id id) noexcept {
    if (!id.is_valid() || id.value() > max_id) {
        return precondition("id.reserve", "invalid ID");
    }
    if (id.value() >= next_) {
        next_ = id.value() + 1;
    }
    return {};
}

} // namespace jubelle::core
