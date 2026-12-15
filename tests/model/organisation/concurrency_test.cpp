// Snapshot concurrency for the organisation model (SPEC-001-R-182, R-203 for
// this task's objects; SPEC-002 R-T03 under ThreadSanitizer).
//
// A writer applies random valid primitives, records each revision's
// canonical dump computed on its own thread and hands the new Score value to
// readers through a mutex-protected slot (a test fixture, not the runtime's
// publication cell, which is a later task). Readers take the latest value,
// dump it without any lock and compare with the writer's record; each reader
// also keeps some old values and checks them again at the end, so that
// values are released on whichever thread holds them last.
#include "fixture.h"

#include <atomic>
#include <catch2/catch_test_macros.hpp>
#include <map>
#include <mutex>

#if !JUBELLE_SINGLE_THREAD
#include <thread>
#endif

using namespace jm_test;

namespace {

struct Revision {
    std::uint64_t number;
    Score score;
};

// A list of valid edits to cycle through: rename, add and remove players.
std::vector<std::vector<Primitive>> edits(const Score& start, int count) {
    std::vector<std::vector<Primitive>> out;
    Score s = start;
    for (int k = 0; k < count; ++k) {
        Builder b(s);
        if (k % 3 == 0) {
            b.add_player("Player " + std::to_string(k));
        } else if (k % 3 == 1) {
            const Id p = s.children(Id(), Slot::score_players).back();
            b.set(p, Property::player_name_full, std::string("Renamed ") + std::to_string(k));
        } else {
            const Id p = s.children(Id(), Slot::score_players).back();
            auto plan = plan_delete(s, p);
            REQUIRE(plan.has_value());
            for (const Primitive& x : *plan) {
                b.apply(x);
            }
        }
        out.push_back(b.log);
        s = b.score;
    }
    return out;
}

} // namespace

TEST_CASE("SPEC-001-R-182 SPEC-001-R-203 snapshots are read on other threads while the writer "
          "commits",
          "[model][concurrency]") {
    const Fixture fx;
    const int revisions = 300;
    const auto plan = edits(fx.b.score, revisions);

    std::mutex slot_mutex;
    Revision slot{0, fx.b.score};
    std::map<std::uint64_t, std::string> expected; // written before publishing
    std::mutex expected_mutex;
    {
        std::lock_guard<std::mutex> lock(expected_mutex);
        expected[0] = dump(fx.b.score);
    }
    std::atomic<bool> done{false};
    std::atomic<std::uint64_t> checks{0};
    std::atomic<std::uint64_t> mismatches{0};

    auto reader = [&] {
        std::vector<Revision> kept;
        std::uint64_t last = ~std::uint64_t{0};
        while (!done.load()) {
            Revision r{0, fx.b.score};
            {
                std::lock_guard<std::mutex> lock(slot_mutex);
                r = slot;
            }
            if (r.number == last) {
                continue;
            }
            last = r.number;
            const std::string d = canonical_dump(r.score).value(); // no lock held
            std::string want;
            {
                std::lock_guard<std::mutex> lock(expected_mutex);
                want = expected.at(r.number);
            }
            if (d != want) {
                mismatches.fetch_add(1);
            }
            checks.fetch_add(1);
            if (r.number % 17 == 0) {
                kept.push_back(r);
            }
        }
        for (const Revision& r : kept) {
            std::string want;
            {
                std::lock_guard<std::mutex> lock(expected_mutex);
                want = expected.at(r.number);
            }
            if (canonical_dump(r.score).value() != want) {
                mismatches.fetch_add(1);
            }
        }
    };

    auto writer = [&] {
        Score cur = fx.b.score;
        for (std::uint64_t n = 1; n <= plan.size(); ++n) {
            cur = apply_all(cur, plan[n - 1]).value();
            const std::string d = canonical_dump(cur).value();
            {
                std::lock_guard<std::mutex> lock(expected_mutex);
                expected[n] = d;
            }
            std::lock_guard<std::mutex> lock(slot_mutex);
            slot = Revision{n, cur};
        }
    };

#if JUBELLE_SINGLE_THREAD
    // Single-threaded mode (SPEC-002 section 5.14): interleave on one thread.
    writer();
    done = true;
    reader();
    CHECK(mismatches.load() == 0);
#else
    std::vector<std::thread> readers;
    for (int i = 0; i < 3; ++i) {
        readers.emplace_back(reader);
    }
    writer();
    done = true;
    for (std::thread& t : readers) {
        t.join();
    }
    CHECK(mismatches.load() == 0);
    CHECK(checks.load() > 0);
#endif
}
