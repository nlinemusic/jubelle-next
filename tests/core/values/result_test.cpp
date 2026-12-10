// Unit tests of result values and error descriptions (SPEC-002-R-76, R-77,
// R-78, R-80, R-88; SPEC-001-R-179).
#include "jubelle/core/id.h"
#include "jubelle/core/rational.h"
#include "jubelle/core/result.h"

#include <catch2/catch_test_macros.hpp>
#include <set>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>

using jubelle::core::Cause;
using jubelle::core::CauseDomain;
using jubelle::core::ContextKind;
using jubelle::core::describe;
using jubelle::core::Error;
using jubelle::core::error_registry;
using jubelle::core::ErrorCode;
using jubelle::core::fail;
using jubelle::core::Id;
using jubelle::core::ObjectIdParam;
using jubelle::core::Result;
using jubelle::core::Severity;
using jubelle::core::StaticText;
using jubelle::core::Unexpected;

namespace {

Result<int> parse_digit(char c) noexcept {
    if (c < '0' || c > '9') {
        Error e(ErrorCode::model_precondition);
        e.add_param("reason", StaticText("not a digit"));
        return fail(std::move(e));
    }
    return c - '0';
}

// A value with non-trivial copy and destruction, to check that Result
// constructs and destroys exactly one live value or error.
struct Tracked {
    static inline int live = 0;
    int value = 0;
    explicit Tracked(int v) noexcept : value(v) { ++live; }
    Tracked(const Tracked& other) noexcept : value(other.value) { ++live; }
    Tracked(Tracked&& other) noexcept : value(other.value) { ++live; }
    Tracked& operator=(const Tracked&) = delete;
    Tracked& operator=(Tracked&&) = delete;
    ~Tracked() { --live; }
};

} // namespace

TEST_CASE("SPEC-002-R-76 a result holds either its value or an error", "[core][result]") {
    const auto ok = parse_digit('7');
    REQUIRE(ok.has_value());
    CHECK(static_cast<bool>(ok));
    CHECK(ok.value() == 7);
    CHECK(*ok == 7);
    CHECK(ok.value_or(-1) == 7);

    const auto bad = parse_digit('x');
    REQUIRE_FALSE(bad.has_value());
    CHECK(bad.error().code() == ErrorCode::model_precondition);
    CHECK(bad.value_or(-1) == -1);

    {
        Result<Tracked> tracked = Tracked(5);
        Result<Tracked> copy = tracked;
        Result<Tracked> moved = std::move(tracked);
        CHECK(copy->value == 5);
        CHECK(moved->value == 5);
        CHECK(Tracked::live == 3);
        copy = fail(ErrorCode::model_stale);
        CHECK_FALSE(copy);
        CHECK(Tracked::live == 2);
        copy = moved;
        CHECK(copy->value == 5);
        CHECK(Tracked::live == 3);
    }
    CHECK(Tracked::live == 0);

    Result<void> done;
    CHECK(done.has_value());
    Result<void> failed = fail(ErrorCode::model_unsupported);
    REQUIRE_FALSE(failed);
    CHECK(failed.error().code() == ErrorCode::model_unsupported);
    Result<void> failed_copy = failed;
    CHECK(failed_copy.error().code() == ErrorCode::model_unsupported);
}

TEST_CASE("SPEC-002-R-76 the result interface follows std::expected (monadic operations)",
          "[core][result]") {
    using R = Result<int>;
    STATIC_REQUIRE(std::is_same_v<R::value_type, int>);
    STATIC_REQUIRE(std::is_same_v<R::error_type, Error>);
    const auto doubled = parse_digit('4').transform([](int v) noexcept { return v * 2; });
    CHECK(doubled.value() == 8);
    const auto chained = parse_digit('4').and_then([](int v) noexcept {
        return v > 3 ? R(Unexpected(Error(ErrorCode::model_invariant))) : R(v);
    });
    CHECK(chained.error().code() == ErrorCode::model_invariant);
    const auto recovered = parse_digit('x').or_else([](Error&&) noexcept { return R(0); });
    CHECK(recovered.value() == 0);
    const auto relabelled = parse_digit('x').transform_error(
        [](Error&& e) noexcept { return static_cast<int>(e.code()); });
    CHECK(relabelled.error() == static_cast<int>(ErrorCode::model_precondition));
    const auto passed_on =
        parse_digit('x').transform([](int v) noexcept { return std::to_string(v); });
    CHECK(passed_on.error().code() == ErrorCode::model_precondition);
    Result<void> nothing;
    const auto after = std::move(nothing).transform([]() noexcept { return 5; });
    CHECK(after.value() == 5);
}

TEST_CASE("SPEC-002-R-77 an error description has a code, severity, message key, typed "
          "parameters, a context chain and a cause",
          "[core][result]") {
    Error e(ErrorCode::model_referenced);
    CHECK(e.id() == "model.E-REFERENCED");
    CHECK(e.message_key() == "error.model.referenced");
    CHECK(e.severity() == Severity::error);
    e.add_param("object", ObjectIdParam{42}).add_param("count", std::int64_t{3});
    REQUIRE(e.params().size() == 2);
    CHECK(e.params()[0].name.view() == "object");
    CHECK(std::get<ObjectIdParam>(e.params()[0].value).value == 42);
    CHECK(std::get<std::int64_t>(e.params()[1].value) == 3);
    // Context is added as the error propagates: innermost first.
    e.add_context(ContextKind::object, jubelle::core::to_param(Id::from_value(42)).value)
        .add_context(ContextKind::command, StaticText("delete-bars"))
        .add_context(ContextKind::document, std::uint64_t{7});
    REQUIRE(e.context().size() == 3);
    CHECK(e.context()[0].kind == ContextKind::object);
    CHECK(std::get<std::uint64_t>(e.context()[0].value) == 42);
    CHECK(std::get<StaticText>(e.context()[1].value).view() == "delete-bars");
    CHECK(e.context()[2].kind == ContextKind::document);
    e.set_cause(Cause{CauseDomain::posix_errno, 28});
    CHECK(e.cause().domain == CauseDomain::posix_errno);
    CHECK(e.cause().value == 28);
    e.set_severity(Severity::warning);
    CHECK(e.severity() == Severity::warning);
    CHECK(Error(ErrorCode::model_stale).severity() == Severity::warning);
}

TEST_CASE("SPEC-002-R-80 parameters and context beyond capacity are counted, not lost silently",
          "[core][result]") {
    Error e(ErrorCode::model_overflow);
    for (int i = 0; i < 6; ++i) {
        e.add_param("p", std::int64_t{i});
    }
    for (int i = 0; i < 11; ++i) {
        e.add_context(ContextKind::operation, StaticText("step"));
    }
    CHECK(e.params().size() == Error::max_params);
    CHECK(e.dropped_params() == 2);
    CHECK(e.context().size() == Error::max_context);
    CHECK(e.dropped_context() == 3);
}

TEST_CASE("SPEC-001-R-179 the model's stable error codes are registered", "[core][result]") {
    const std::set<std::string_view> required{"model.E-PRECONDITION", "model.E-INVARIANT",
                                              "model.E-OVERFLOW",     "model.E-REFERENCED",
                                              "model.E-STALE",        "model.E-UNSUPPORTED"};
    std::set<std::string_view> present;
    for (const auto& entry : error_registry()) {
        present.insert(entry.id);
    }
    for (const auto& id : required) {
        CAPTURE(id);
        CHECK(present.count(id) == 1);
    }
    CHECK(describe(ErrorCode::model_overflow).id == "model.E-OVERFLOW");
    CHECK(describe(ErrorCode::internal_contract).id == "internal.E-CONTRACT");
    CHECK(describe(ErrorCode::memory_nomem).id == "memory.E-NOMEM");
}

TEST_CASE("SPEC-002-R-88 the registry has one entry per code with module, meaning, message key "
          "and log policy, and no duplicates",
          "[core][result]") {
    std::set<std::string_view> ids;
    std::set<std::string_view> keys;
    std::size_t expected_code = 1;
    for (const auto& entry : error_registry()) {
        CAPTURE(entry.id);
        CHECK(static_cast<std::size_t>(entry.code) == expected_code);
        ++expected_code;
        CHECK(&describe(entry.code) == &entry);
        CHECK(ids.insert(entry.id).second);
        CHECK(keys.insert(entry.message_key).second);
        CHECK_FALSE(entry.module.empty());
        CHECK_FALSE(entry.meaning.empty());
        CHECK_FALSE(entry.log_params.empty());
        // Namespaced identifier: "<module>.E-<NAME>".
        CHECK(entry.id.find(".E-") != std::string_view::npos);
    }
    CHECK(error_registry().size() == 8);
}

TEST_CASE("SPEC-002-R-78 result and error operations are noexcept", "[core][result]") {
    STATIC_REQUIRE(noexcept(Error(ErrorCode::model_stale)));
    STATIC_REQUIRE(noexcept(fail(ErrorCode::model_stale)));
    STATIC_REQUIRE(noexcept(std::declval<Error&>().add_param("x", std::int64_t{1})));
    STATIC_REQUIRE(noexcept(std::declval<Error&>().add_context(ContextKind::operation, "x")));
    STATIC_REQUIRE(noexcept(std::declval<Result<int>&>().value()));
    STATIC_REQUIRE(noexcept(std::declval<Result<int>&>().error()));
    STATIC_REQUIRE(std::is_nothrow_move_constructible_v<Result<int>>);
    STATIC_REQUIRE(std::is_nothrow_copy_constructible_v<Result<int>>);
    STATIC_REQUIRE(std::is_nothrow_move_constructible_v<Result<void>>);
    STATIC_REQUIRE(noexcept(error_registry()));
    STATIC_REQUIRE(noexcept(describe(ErrorCode::model_stale)));
}
