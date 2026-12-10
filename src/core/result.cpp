// jubelle_core: the error-code registry and error descriptions (SPEC-002
// section 5.8.2, SPEC-001-R-179).
#include "jubelle/core/result.h"

#include <cstdio>
#include <cstdlib>

namespace jubelle::core {

namespace {

// The registry (SPEC-002-R-88), ordered by code value. Message keys name the
// plain-language messages of the application's string table (SPEC-002-R-85);
// the messages themselves are not part of the engine.
constexpr std::array<ErrorCodeInfo, 8> registry{{
    {ErrorCode::model_precondition, "model.E-PRECONDITION", "model",
     "an operation was called with arguments that break its precondition",
     "error.model.precondition", Severity::error, "all parameters (no user data)"},
    {ErrorCode::model_invariant, "model.E-INVARIANT", "model",
     "a document invariant would be broken (INV-id and location as parameters)",
     "error.model.invariant", Severity::error, "all parameters (no user data)"},
    {ErrorCode::model_overflow, "model.E-OVERFLOW", "model",
     "an exact value (rational time, ID counter) would leave its representable range",
     "error.model.overflow", Severity::error, "all parameters (no user data)"},
    {ErrorCode::model_referenced, "model.E-REFERENCED", "model",
     "the object is referenced and its deletion is forbidden", "error.model.referenced",
     Severity::error, "all parameters (no user data)"},
    {ErrorCode::model_stale, "model.E-STALE", "model",
     "the operation was prepared against a revision that is no longer current", "error.model.stale",
     Severity::warning, "all parameters (no user data)"},
    {ErrorCode::model_unsupported, "model.E-UNSUPPORTED", "model",
     "the data uses a reserved or unsupported feature", "error.model.unsupported", Severity::error,
     "all parameters (no user data)"},
    {ErrorCode::internal_contract, "internal.E-CONTRACT", "core",
     "a contained contract violation (internal error)", "error.internal.contract", Severity::error,
     "all parameters (no user data)"},
    {ErrorCode::memory_nomem, "memory.E-NOMEM", "core", "an allocation failed (out of memory)",
     "error.memory.nomem", Severity::error, "all parameters (no user data)"},
}};

// Build-time checks of the registry (SPEC-002-R-88): ordered by code, no
// duplicate identifiers or message keys.
constexpr bool registry_is_well_formed() {
    for (std::size_t i = 0; i < registry.size(); ++i) {
        if (static_cast<std::size_t>(registry[i].code) != i + 1) {
            return false;
        }
        if (registry[i].id.empty() || registry[i].message_key.empty()) {
            return false;
        }
        for (std::size_t j = i + 1; j < registry.size(); ++j) {
            if (registry[i].id == registry[j].id ||
                registry[i].message_key == registry[j].message_key) {
                return false;
            }
        }
    }
    return true;
}
static_assert(registry_is_well_formed(), "error registry: duplicate, empty or out-of-order entry");

} // namespace

std::span<const ErrorCodeInfo> error_registry() noexcept {
    return {registry.data(), registry.size()};
}

const ErrorCodeInfo& describe(ErrorCode code) noexcept {
    const auto index = static_cast<std::size_t>(code);
    if (index < 1 || index > registry.size()) {
        detail::contract_failure("error code outside the registry");
    }
    return registry[index - 1];
}

Error::Error(ErrorCode code) noexcept : code_(code), severity_(describe(code).severity) {}

std::string_view Error::id() const noexcept {
    return describe(code_).id;
}

std::string_view Error::message_key() const noexcept {
    return describe(code_).message_key;
}

Error& Error::set_severity(Severity severity) noexcept {
    severity_ = severity;
    return *this;
}

Error& Error::add_param(StaticText name, ParamValue value) noexcept {
    if (param_count_ < max_params) {
        params_[param_count_] = ErrorParam{name, value};
        ++param_count_;
    } else if (dropped_params_ < UINT16_MAX) {
        ++dropped_params_;
    }
    return *this;
}

Error& Error::add_context(ContextKind kind, StaticText what) noexcept {
    if (context_count_ < max_context) {
        context_[context_count_] = ContextFrame{kind, what};
        ++context_count_;
    } else if (dropped_context_ < UINT16_MAX) {
        ++dropped_context_;
    }
    return *this;
}

Error& Error::add_context(ContextKind kind, std::uint64_t id) noexcept {
    if (context_count_ < max_context) {
        context_[context_count_] = ContextFrame{kind, id};
        ++context_count_;
    } else if (dropped_context_ < UINT16_MAX) {
        ++dropped_context_;
    }
    return *this;
}

Error& Error::set_cause(Cause cause) noexcept {
    cause_ = cause;
    return *this;
}

namespace detail {

void contract_failure(const char* what) noexcept {
    // [confirm] SPEC-002-R-81: replaced by the contract-failure handler when
    // the logger exists. Writes the internal description (no user content) to
    // standard error and stops.
    std::fputs("jubelle: contract violation: ", stderr);
    std::fputs(what, stderr);
    std::fputc('\n', stderr);
    std::fflush(stderr);
    std::abort();
}

} // namespace detail

} // namespace jubelle::core
