// jubelle_model (organisation): helpers that build the model's error
// descriptions (SPEC-001-R-179, SPEC-002-R-77) and checked integer steps.
// Internal header, not installed.
#pragma once

#include "jubelle/core/id.h"
#include "jubelle/core/result.h"

#include <cstdint>
#include <limits>
#include <new>

namespace jubelle::model::detail {

inline core::Error precondition(core::StaticText operation) noexcept {
    core::Error e(core::ErrorCode::model_precondition);
    e.add_context(core::ContextKind::operation, operation);
    return e;
}

inline core::Error precondition_at(core::StaticText operation, core::Id at) noexcept {
    core::Error e = precondition(operation);
    e.add_context(core::ContextKind::object, at.value());
    return e;
}

inline core::Error overflow(core::StaticText operation) noexcept {
    core::Error e(core::ErrorCode::model_overflow);
    e.add_context(core::ContextKind::operation, operation);
    return e;
}

inline core::Error referenced(core::StaticText operation, core::Id target,
                              core::Id referrer) noexcept {
    core::Error e(core::ErrorCode::model_referenced);
    e.add_param("referrer", core::to_param(referrer));
    e.add_context(core::ContextKind::object, target.value());
    e.add_context(core::ContextKind::operation, operation);
    return e;
}

inline core::Error unsupported(core::StaticText operation) noexcept {
    core::Error e(core::ErrorCode::model_unsupported);
    e.add_context(core::ContextKind::operation, operation);
    return e;
}

// E-INVARIANT(INV-id, location) (SPEC-001-R-179).
inline core::Error invariant(core::StaticText invariant_id, core::Id at) noexcept {
    core::Error e(core::ErrorCode::model_invariant);
    e.add_param("invariant", invariant_id);
    e.add_context(core::ContextKind::object, at.value());
    return e;
}

inline core::Error nomem(core::StaticText operation) noexcept {
    core::Error e(core::ErrorCode::memory_nomem);
    e.add_context(core::ContextKind::operation, operation);
    return e;
}

// Runs f (which may allocate through the standard library) and converts an
// allocation failure into memory.E-NOMEM, so that no exception leaves a
// public function of the module (SPEC-002-R-78, R-182).
template <class R, class F>
R guarded(core::StaticText operation, F&& f) noexcept {
    try {
        return f();
    } catch (const std::bad_alloc&) {
        return core::fail(nomem(operation));
    } catch (...) {
        core::detail::contract_failure("unexpected exception in jubelle_model");
    }
}

// a + b without overflow, or false.
inline bool checked_add(std::int64_t a, std::int64_t b, std::int64_t& out) noexcept {
    if ((b > 0 && a > std::numeric_limits<std::int64_t>::max() - b) ||
        (b < 0 && a < std::numeric_limits<std::int64_t>::min() - b)) {
        return false;
    }
    out = a + b;
    return true;
}

} // namespace jubelle::model::detail
