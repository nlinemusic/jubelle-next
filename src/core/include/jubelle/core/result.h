// jubelle_core: error descriptions and result values (SPEC-002 section 5.8.2,
// SPEC-001-R-179).
//
// Every engine function that can fail in an expected way returns a Result<T>,
// which holds either its value or an Error (SPEC-002-R-76). Result's interface
// follows C++23 std::expected (has_value, value, error, value_or, and_then,
// transform, or_else, transform_error; Unexpected in place of std::unexpected),
// so that a later switch is mechanical. Ignoring a Result is a compiler warning
// ([[nodiscard]]), and warnings are errors in CI.
//
// Nothing here throws or allocates: an Error keeps its parameters and context
// frames in fixed inline storage, so creating one is cheap (SPEC-002-R-77).
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>

namespace jubelle::core {

// Severity of an error for the user (SPEC-002-R-77).
enum class Severity : std::uint8_t { information, warning, error };

// The stable error codes known to jubelle_core. Each has one entry in the
// registry (error_registry()), which gives its namespaced identifier.
// Codes are never reused with another meaning (SPEC-002-R-77); new codes are
// appended, existing ones are never renumbered.
enum class ErrorCode : std::uint16_t {
    model_precondition = 1, // model.E-PRECONDITION (SPEC-001-R-179)
    model_invariant = 2,    // model.E-INVARIANT
    model_overflow = 3,     // model.E-OVERFLOW (SPEC-001-R-002)
    model_referenced = 4,   // model.E-REFERENCED
    model_stale = 5,        // model.E-STALE
    model_unsupported = 6,  // model.E-UNSUPPORTED
    internal_contract = 7,  // internal.E-CONTRACT (SPEC-002-R-182)
    memory_nomem = 8,       // memory.E-NOMEM (SPEC-002-R-182)
};

// One registry entry (SPEC-002-R-88): module, meaning, user message key, and
// which parameters may appear in logs.
// [confirm] SPEC-002-R-77/R-88: the registry is "generated at build time" and
// checked against the English string table. Until that generator and the
// string table exist, the registry is a constant table in result.cpp whose
// identifiers are checked for duplicates at compile time.
struct ErrorCodeInfo {
    ErrorCode code;
    std::string_view id;          // stable namespaced identifier, e.g. "model.E-OVERFLOW"
    std::string_view module;      // owning module
    std::string_view meaning;     // for developers and the registry, never shown on screen
    std::string_view message_key; // key of the plain-language user message
    Severity severity;            // default severity for the user
    std::string_view log_params;  // which parameters may be logged
};

// The whole registry, ordered by code.
std::span<const ErrorCodeInfo> error_registry() noexcept;

// The registry entry of a code. A value outside the enumeration is a contract
// violation (terminates, see detail::contract_failure).
const ErrorCodeInfo& describe(ErrorCode code) noexcept;

// Text that is guaranteed to be a compile-time string literal, so that an Error
// never holds a pointer into temporary storage, and never holds user data
// (user strings need the sensitive types of SPEC-002-R-103, not yet defined).
class StaticText {
public:
    template <std::size_t N>
    consteval StaticText(const char (&text)[N]) noexcept : text_(text, N - 1) {}
    constexpr std::string_view view() const noexcept { return text_; }
    friend constexpr bool operator==(StaticText a, StaticText b) noexcept {
        return a.text_ == b.text_;
    }

private:
    std::string_view text_;
};

// Parameter value kinds for messages. A rational is carried as its two
// components so that this header does not depend on rational.h.
struct RationalParam {
    std::int64_t num = 0;
    std::int64_t den = 1;
    friend constexpr bool operator==(RationalParam, RationalParam) noexcept = default;
};
struct ObjectIdParam {
    std::uint64_t value = 0;
    friend constexpr bool operator==(ObjectIdParam, ObjectIdParam) noexcept = default;
};
using ParamValue =
    std::variant<std::int64_t, std::uint64_t, bool, RationalParam, ObjectIdParam, StaticText>;

// A named, typed message parameter (SPEC-002-R-77).
struct ErrorParam {
    StaticText name = "";
    ParamValue value = std::int64_t{0};
};

// What the engine was doing when the error arose (SPEC-002-R-77 "context").
enum class ContextKind : std::uint8_t {
    operation, // an engine operation, e.g. "rational.add"
    command,   // an editing command ID
    job_kind,  // a background job kind
    document,  // a document ID
    object,    // an object ID (SPEC-001-R-155): the error's location (SPEC-001-R-179)
    file_token // a file token (SPEC-002-R-104)
};
struct ContextFrame {
    ContextKind kind = ContextKind::operation;
    std::variant<StaticText, std::uint64_t> value = StaticText("");
};

// The underlying cause from outside the engine, if any (SPEC-002-R-77).
enum class CauseDomain : std::uint8_t { none, posix_errno, windows_error, third_party };
struct Cause {
    CauseDomain domain = CauseDomain::none;
    std::int64_t value = 0;
};

// An error description (SPEC-002-R-77). Fixed capacity: parameters and context
// frames beyond the capacity are counted, never silently lost (SPEC-002-R-80).
class Error {
public:
    static constexpr std::size_t max_params = 4;
    static constexpr std::size_t max_context = 8;

    explicit Error(ErrorCode code) noexcept;

    ErrorCode code() const noexcept { return code_; }
    std::string_view id() const noexcept;          // the namespaced identifier
    std::string_view message_key() const noexcept; // from the registry
    Severity severity() const noexcept { return severity_; }
    Error& set_severity(Severity severity) noexcept;

    Error& add_param(StaticText name, ParamValue value) noexcept;
    std::span<const ErrorParam> params() const noexcept { return {params_.data(), param_count_}; }
    std::size_t dropped_params() const noexcept { return dropped_params_; }

    // Context is added as the error propagates: innermost first, outermost last.
    Error& add_context(ContextKind kind, StaticText what) noexcept;
    Error& add_context(ContextKind kind, std::uint64_t id) noexcept;
    std::span<const ContextFrame> context() const noexcept {
        return {context_.data(), context_count_};
    }
    std::size_t dropped_context() const noexcept { return dropped_context_; }

    Error& set_cause(Cause cause) noexcept;
    Cause cause() const noexcept { return cause_; }

private:
    ErrorCode code_;
    Severity severity_;
    std::uint8_t param_count_ = 0;
    std::uint8_t context_count_ = 0;
    std::uint16_t dropped_params_ = 0;
    std::uint16_t dropped_context_ = 0;
    std::array<ErrorParam, max_params> params_{};
    std::array<ContextFrame, max_context> context_{};
    Cause cause_{};
};

namespace detail {
// Called when a program accesses the value of a failed Result or the error of
// a successful one, or passes a code outside the registry: a contract violation
// (SPEC-002 section 5.8.3).
// [confirm] SPEC-002-R-81: the contract-failure handler is not implemented yet;
// until it is, this stops the process in every build flavour (the Debug and
// Test behaviour).
[[noreturn]] void contract_failure(const char* what) noexcept;
} // namespace detail

// Holds an error for constructing a failed Result (C++23 std::unexpected).
template <class E>
class Unexpected {
public:
    static_assert(std::is_nothrow_move_constructible_v<E>);
    constexpr explicit Unexpected(E error) noexcept : error_(std::move(error)) {}
    constexpr const E& error() const& noexcept { return error_; }
    constexpr E& error() & noexcept { return error_; }
    constexpr E&& error() && noexcept { return std::move(error_); }

private:
    E error_;
};
template <class E>
Unexpected(E) -> Unexpected<E>;

// Shorthand: a failed result carrying a fresh Error with the given code.
inline Unexpected<Error> fail(ErrorCode code) noexcept {
    return Unexpected<Error>(Error(code));
}
inline Unexpected<Error> fail(Error error) noexcept {
    return Unexpected<Error>(std::move(error));
}

template <class T, class E = Error>
class Result;

namespace detail {
template <class R>
struct is_result : std::false_type {};
template <class T, class E>
struct is_result<Result<T, E>> : std::true_type {};
} // namespace detail

// A value or an error (SPEC-002-R-76). T and E must be nothrow-movable, so
// that no operation of Result can throw.
template <class T, class E>
class [[nodiscard]] Result {
    static_assert(!std::is_reference_v<T> && !std::is_reference_v<E>);
    static_assert(std::is_nothrow_move_constructible_v<T> && std::is_nothrow_destructible_v<T>);
    static_assert(std::is_nothrow_move_constructible_v<E> && std::is_nothrow_destructible_v<E>);

public:
    using value_type = T;
    using error_type = E;

    template <class U = T>
        requires std::is_constructible_v<T, U&&> && std::is_nothrow_constructible_v<T, U&&> &&
                     (!std::is_same_v<std::remove_cvref_t<U>, Result>)
    constexpr Result(U&& value) noexcept : value_(std::forward<U>(value)), has_value_(true) {}

    template <class G>
        requires std::is_nothrow_constructible_v<E, G&&>
    constexpr Result(Unexpected<G>&& error) noexcept
        : error_(std::move(error).error()), has_value_(false) {}
    template <class G>
        requires std::is_nothrow_constructible_v<E, const G&>
    constexpr Result(const Unexpected<G>& error) noexcept
        : error_(error.error()), has_value_(false) {}

    Result(const Result& other) noexcept
        requires(std::is_nothrow_copy_constructible_v<T> && std::is_nothrow_copy_constructible_v<E>)
        : has_value_(other.has_value_) {
        if (has_value_) {
            ::new (static_cast<void*>(&value_)) T(other.value_);
        } else {
            ::new (static_cast<void*>(&error_)) E(other.error_);
        }
    }
    Result(Result&& other) noexcept : has_value_(other.has_value_) {
        if (has_value_) {
            ::new (static_cast<void*>(&value_)) T(std::move(other.value_));
        } else {
            ::new (static_cast<void*>(&error_)) E(std::move(other.error_));
        }
    }
    Result& operator=(const Result& other) noexcept
        requires(std::is_nothrow_copy_constructible_v<T> && std::is_nothrow_copy_constructible_v<E>)
    {
        if (this != &other) {
            destroy();
            ::new (static_cast<void*>(this)) Result(other);
        }
        return *this;
    }
    Result& operator=(Result&& other) noexcept {
        if (this != &other) {
            destroy();
            ::new (static_cast<void*>(this)) Result(std::move(other));
        }
        return *this;
    }
    ~Result() { destroy(); }

    constexpr bool has_value() const noexcept { return has_value_; }
    constexpr explicit operator bool() const noexcept { return has_value_; }

    // Accessing the value of a failed result is a contract violation. Unlike
    // std::expected, operator* and operator-> are checked too.
    const T& value() const& noexcept {
        check_value();
        return value_;
    }
    T& value() & noexcept {
        check_value();
        return value_;
    }
    T&& value() && noexcept {
        check_value();
        return std::move(value_);
    }
    const T& operator*() const& noexcept { return value(); }
    T& operator*() & noexcept { return value(); }
    T&& operator*() && noexcept { return std::move(*this).value(); }
    const T* operator->() const noexcept { return &value(); }
    T* operator->() noexcept { return &value(); }

    const E& error() const& noexcept {
        check_error();
        return error_;
    }
    E& error() & noexcept {
        check_error();
        return error_;
    }
    E&& error() && noexcept {
        check_error();
        return std::move(error_);
    }

    template <class U>
    T value_or(U&& fallback) const& noexcept {
        return has_value_ ? value_ : static_cast<T>(std::forward<U>(fallback));
    }
    template <class U>
    T value_or(U&& fallback) && noexcept {
        return has_value_ ? std::move(value_) : static_cast<T>(std::forward<U>(fallback));
    }

    // Monadic operations (as std::expected). F must not throw.
    template <class F>
    auto and_then(F&& f) const& noexcept {
        using R = std::remove_cvref_t<std::invoke_result_t<F, const T&>>;
        static_assert(detail::is_result<R>::value, "and_then needs a function returning a Result");
        if (has_value_) {
            return std::forward<F>(f)(value_);
        }
        return R(Unexpected<E>(error_));
    }
    template <class F>
    auto and_then(F&& f) && noexcept {
        using R = std::remove_cvref_t<std::invoke_result_t<F, T&&>>;
        static_assert(detail::is_result<R>::value, "and_then needs a function returning a Result");
        if (has_value_) {
            return std::forward<F>(f)(std::move(value_));
        }
        return R(Unexpected<E>(std::move(error_)));
    }
    template <class F>
    auto transform(F&& f) const& noexcept {
        using U = std::remove_cv_t<std::invoke_result_t<F, const T&>>;
        if (!has_value_) {
            return Result<U, E>(Unexpected<E>(error_));
        }
        if constexpr (std::is_void_v<U>) {
            std::forward<F>(f)(value_);
            return Result<void, E>();
        } else {
            return Result<U, E>(std::forward<F>(f)(value_));
        }
    }
    template <class F>
    auto transform(F&& f) && noexcept {
        using U = std::remove_cv_t<std::invoke_result_t<F, T&&>>;
        if (!has_value_) {
            return Result<U, E>(Unexpected<E>(std::move(error_)));
        }
        if constexpr (std::is_void_v<U>) {
            std::forward<F>(f)(std::move(value_));
            return Result<void, E>();
        } else {
            return Result<U, E>(std::forward<F>(f)(std::move(value_)));
        }
    }
    template <class F>
    Result or_else(F&& f) && noexcept {
        if (has_value_) {
            return Result(std::move(value_));
        }
        return std::forward<F>(f)(std::move(error_));
    }
    template <class F>
    auto transform_error(F&& f) && noexcept {
        using G = std::remove_cv_t<std::invoke_result_t<F, E&&>>;
        if (has_value_) {
            return Result<T, G>(std::move(value_));
        }
        return Result<T, G>(Unexpected<G>(std::forward<F>(f)(std::move(error_))));
    }

private:
    void check_value() const noexcept {
        if (!has_value_) {
            detail::contract_failure("value of a failed Result");
        }
    }
    void check_error() const noexcept {
        if (has_value_) {
            detail::contract_failure("error of a successful Result");
        }
    }
    void destroy() noexcept {
        if (has_value_) {
            value_.~T();
        } else {
            error_.~E();
        }
    }

    union {
        T value_;
        E error_;
    };
    bool has_value_;
};

// Result<void>: success without a value, or an error.
template <class E>
class [[nodiscard]] Result<void, E> {
    static_assert(std::is_nothrow_move_constructible_v<E> && std::is_nothrow_destructible_v<E>);

public:
    using value_type = void;
    using error_type = E;

    constexpr Result() noexcept : has_value_(true) {}
    template <class G>
        requires std::is_nothrow_constructible_v<E, G&&>
    constexpr Result(Unexpected<G>&& error) noexcept
        : error_(std::move(error).error()), has_value_(false) {}
    template <class G>
        requires std::is_nothrow_constructible_v<E, const G&>
    constexpr Result(const Unexpected<G>& error) noexcept
        : error_(error.error()), has_value_(false) {}

    Result(const Result& other) noexcept
        requires std::is_nothrow_copy_constructible_v<E>
        : has_value_(other.has_value_) {
        if (!has_value_) {
            ::new (static_cast<void*>(&error_)) E(other.error_);
        }
    }
    Result(Result&& other) noexcept : has_value_(other.has_value_) {
        if (!has_value_) {
            ::new (static_cast<void*>(&error_)) E(std::move(other.error_));
        }
    }
    Result& operator=(const Result& other) noexcept
        requires std::is_nothrow_copy_constructible_v<E>
    {
        if (this != &other) {
            destroy();
            ::new (static_cast<void*>(this)) Result(other);
        }
        return *this;
    }
    Result& operator=(Result&& other) noexcept {
        if (this != &other) {
            destroy();
            ::new (static_cast<void*>(this)) Result(std::move(other));
        }
        return *this;
    }
    ~Result() { destroy(); }

    constexpr bool has_value() const noexcept { return has_value_; }
    constexpr explicit operator bool() const noexcept { return has_value_; }
    void value() const noexcept {
        if (!has_value_) {
            detail::contract_failure("value of a failed Result");
        }
    }
    void operator*() const noexcept { value(); }

    const E& error() const& noexcept {
        check_error();
        return error_;
    }
    E& error() & noexcept {
        check_error();
        return error_;
    }
    E&& error() && noexcept {
        check_error();
        return std::move(error_);
    }

    template <class F>
    auto and_then(F&& f) && noexcept {
        using R = std::remove_cvref_t<std::invoke_result_t<F>>;
        static_assert(detail::is_result<R>::value, "and_then needs a function returning a Result");
        if (has_value_) {
            return std::forward<F>(f)();
        }
        return R(Unexpected<E>(std::move(error_)));
    }
    template <class F>
    auto transform(F&& f) && noexcept {
        using U = std::remove_cv_t<std::invoke_result_t<F>>;
        if (!has_value_) {
            return Result<U, E>(Unexpected<E>(std::move(error_)));
        }
        if constexpr (std::is_void_v<U>) {
            std::forward<F>(f)();
            return Result<void, E>();
        } else {
            return Result<U, E>(std::forward<F>(f)());
        }
    }
    template <class F>
    Result or_else(F&& f) && noexcept {
        if (has_value_) {
            return Result();
        }
        return std::forward<F>(f)(std::move(error_));
    }
    template <class F>
    auto transform_error(F&& f) && noexcept {
        using G = std::remove_cv_t<std::invoke_result_t<F, E&&>>;
        if (has_value_) {
            return Result<void, G>();
        }
        return Result<void, G>(Unexpected<G>(std::forward<F>(f)(std::move(error_))));
    }

private:
    void check_error() const noexcept {
        if (has_value_) {
            detail::contract_failure("error of a successful Result");
        }
    }
    void destroy() noexcept {
        if (!has_value_) {
            error_.~E();
        }
    }

    union {
        char none_;
        E error_;
    };
    bool has_value_;
};

} // namespace jubelle::core
