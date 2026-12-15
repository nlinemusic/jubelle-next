#include "jubelle/platform/thread.h"

#include <catch2/catch_test_macros.hpp>

#include <atomic>

using namespace jubelle::platform;

#if !(defined(JUBELLE_SINGLE_THREAD) && JUBELLE_SINGLE_THREAD)

TEST_CASE("SPEC-002-R-10 a runtime thread carries its name and context tag", "[platform][thread]") {
    std::string name;
    Context ctx = Context::none;
    auto t = Thread::start({"jn-W3", Context::W, ThreadPriority::normal}, [&] {
        name = current_thread_name();
        ctx = current_context();
    });
    REQUIRE(t);
    t.value().join();
    CHECK(name == "jn-W3");
    CHECK(ctx == Context::W);
    CHECK(current_context() == Context::none); // the starting thread is unaffected
}

TEST_CASE("SPEC-002-R-10 long names are truncated by the OS, not rejected", "[platform][thread]") {
    std::string name;
    auto t = Thread::start({"jn-IO-journal-lane-extra", Context::IO, ThreadPriority::normal},
                           [&] { name = current_thread_name(); });
    REQUIRE(t);
    t.value().join();
    CHECK(name.rfind("jn-IO-journal", 0) == 0);
}

TEST_CASE("SPEC-002-R-11 named priorities are applied through the platform layer", "[platform][thread]") {
    for (auto p : {ThreadPriority::interactive, ThreadPriority::normal, ThreadPriority::below_normal,
                   ThreadPriority::utility}) {
        auto t = Thread::start({"jn-prio", Context::W, p}, [] {});
        REQUIRE(t);
        t.value().join();
        CHECK(t.value().priority_outcome() == PriorityOutcome::applied);
    }
}

TEST_CASE("SPEC-002-R-11 an unprivileged audio priority request is reported, not fatal", "[platform][thread]") {
    auto t = Thread::start({"jn-RT", Context::RT, ThreadPriority::audio_realtime}, [] {});
    REQUIRE(t);
    t.value().join();
    const auto o = t.value().priority_outcome();
    CHECK((o == PriorityOutcome::applied || o == PriorityOutcome::not_permitted));
}

TEST_CASE("SPEC-002-R-10 threads run their body once and can be joined from a thread-safe state", "[platform][thread]") {
    std::atomic<int> n{0};
    auto t = Thread::start({"jn-W0", Context::W, ThreadPriority::normal}, [&] { ++n; });
    REQUIRE(t);
    t.value().join();
    CHECK(n.load() == 1);
}

#else

TEST_CASE("SPEC-002-R-149 the single-threaded build creates no threads", "[platform][thread]") {
    CHECK_FALSE(threads_available());
    auto t = Thread::start({"jn-W0", Context::W, ThreadPriority::normal}, [] {});
    REQUIRE_FALSE(t);
    CHECK(t.error().code == IoErrc::not_supported);
}

#endif

TEST_CASE("SPEC-002-R-10 the context tag is per thread", "[platform][thread]") {
    set_current_context(Context::E);
    CHECK(current_context() == Context::E);
    set_current_context(Context::none);
}
