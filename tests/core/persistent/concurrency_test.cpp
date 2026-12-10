// Concurrency test of the persistent containers (T-M01-02; SPEC-001-R-182,
// R-185, R-203 at container level; SPEC-002-R-25, R-179 item 3; the
// container part of SPEC-002 R-T01 and R-T03).
//
// A writer derives a new version (a map and a vector) per revision, records
// that revision's checksum computed on its own thread, and hands the version
// to readers. Readers continuously take the latest version, traverse it and
// compare its checksum with the writer's; each reader also holds some
// versions across many later revisions and checks them again at the end. The
// last reference to a version is dropped on whichever thread holds it last,
// so nodes are freed concurrently with other threads copying and reading
// shared nodes. Run under ThreadSanitizer (linux-clang-tsan) this must report
// nothing.
//
// The hand-over slot here is a mutex-protected test fixture, not the
// runtime's publication cell (SPEC-002-R-13 to R-17, a later task); what is
// tested is that the containers themselves are safe to share read-only
// across threads.
#include "jubelle/core/persistent_map.h"
#include "jubelle/core/persistent_vector.h"

#include "property.h"
#include "support.h"

#include <catch2/catch_test_macros.hpp>

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

#if !JUBELLE_SINGLE_THREAD
#include <thread>
#endif

using namespace jubelle::core;
using jubelle::test::live_nodes;
using jubelle::test::SplitMix64;

namespace {

struct Version {
    std::uint64_t revision = 0;
    PersistentMap<Id, std::uint64_t> map;
    PersistentVector<std::uint64_t> vec;
};

HashValue checksum(const Version& v) {
    HashValue h = hash_u64(v.revision);
    for (const auto& [id, value] : v.map) {
        h = hash_combine(h, hash_combine(id.value(), value));
    }
    for (const std::uint64_t x : v.vec) {
        h = hash_combine(h, x);
    }
    return hash_combine(h, hash_combine(v.map.size(), v.vec.size()));
}

class Slot {
public:
    void publish(const Version& v) {
        std::lock_guard<std::mutex> lock(mutex_);
        latest_ = v;
    }
    Version acquire() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return latest_;
    }

private:
    mutable std::mutex mutex_;
    Version latest_;
};

Version next_version(const Version& v, SplitMix64& rng) {
    Version n = v;
    n.revision = v.revision + 1;
    const std::uint64_t edits = 1 + rng.below(4);
    for (std::uint64_t e = 0; e < edits; ++e) {
        const Id id = Id::from_value(1 + rng.below(30000));
        if (rng.below(4) == 0) {
            n.map = n.map.erase(id).value();
        } else {
            n.map = n.map.set(id, rng.next()).value();
        }
        if (rng.below(3) == 0) {
            n.vec = n.vec.push_back(rng.next()).value();
        } else if (!n.vec.empty()) {
            n.vec = n.vec.set(static_cast<std::size_t>(rng.below(n.vec.size())), rng.next()).value();
        }
    }
    return n;
}

struct Held {
    Version version;
    HashValue expected = 0;
};

} // namespace

TEST_CASE("SPEC-001-R-203 SPEC-001-R-182 readers on other threads see each version unchanged while the writer commits",
          "[persistent][concurrency]") {
    constexpr std::uint64_t revisions = 1500;
    constexpr std::size_t reader_count = 4;
    const std::int64_t baseline = live_nodes();
    std::atomic<std::uint64_t> mismatches{0};
    std::atomic<std::uint64_t> checks{0};
    {
        // expected[r] is written by the writer before revision r is published
        // through the slot's mutex, so readers that acquired r may read it.
        std::vector<HashValue> expected(revisions + 1, 0);
        SplitMix64 rng(0xC0C0A0B0u);
        Version v;
        for (std::uint64_t k = 1; k <= 20000; ++k) {
            v.map = v.map.set(Id::from_value(k), k).value();
        }
        for (std::uint64_t k = 0; k < 3000; ++k) {
            v.vec = v.vec.push_back(k).value();
        }
        expected[0] = checksum(v);
        Slot slot;
        slot.publish(v);
        // One read step: take the latest version, verify it, sometimes keep it.
        auto read_once = [&](SplitMix64& local, std::vector<Held>& held) {
            Version mine = slot.acquire();
            const HashValue want = expected[mine.revision];
            if (checksum(mine) != want) {
                mismatches.fetch_add(1, std::memory_order_relaxed);
            }
            checks.fetch_add(1, std::memory_order_relaxed);
            if (local.below(4) == 0) {
                if (held.size() < 8) {
                    held.push_back({std::move(mine), want});
                } else {
                    // Replacing drops an old version on this thread.
                    held[static_cast<std::size_t>(local.below(held.size()))] = Held{std::move(mine), want};
                }
            }
        };
        auto verify_held = [&](const std::vector<Held>& held) {
            for (const Held& h : held) {
                if (checksum(h.version) != h.expected) {
                    mismatches.fetch_add(1, std::memory_order_relaxed);
                }
                checks.fetch_add(1, std::memory_order_relaxed);
            }
        };

#if JUBELLE_SINGLE_THREAD
        // Single-threaded mode (SPEC-002 section 5.14): no threads; readers
        // run interleaved with the writer on this thread.
        std::vector<std::vector<Held>> held(reader_count);
        std::vector<SplitMix64> locals;
        for (std::size_t r = 0; r < reader_count; ++r) {
            locals.emplace_back(1000 + r);
        }
        for (std::uint64_t rev = 1; rev <= revisions; ++rev) {
            v = next_version(v, rng);
            expected[rev] = checksum(v);
            slot.publish(v);
            if (rev % 5 == 0) {
                for (std::size_t r = 0; r < reader_count; ++r) {
                    read_once(locals[r], held[r]);
                }
            }
        }
        for (const auto& h : held) {
            verify_held(h);
        }
#else
        std::atomic<bool> done{false};
        std::vector<std::thread> readers;
        for (std::size_t r = 0; r < reader_count; ++r) {
            readers.emplace_back([&, r] {
                SplitMix64 local(1000 + r);
                std::vector<Held> held;
                while (!done.load(std::memory_order_acquire)) {
                    read_once(local, held);
                }
                read_once(local, held);
                verify_held(held);
                // held is destroyed here: the last references to old
                // versions may be dropped on this thread.
            });
        }
        for (std::uint64_t rev = 1; rev <= revisions; ++rev) {
            v = next_version(v, rng);
            expected[rev] = checksum(v);
            slot.publish(v);
        }
        done.store(true, std::memory_order_release);
        for (auto& t : readers) {
            t.join();
        }
#endif
        // The writer's own last version is still exact.
        CHECK(checksum(v) == expected[revisions]);
    }
    INFO("checks " << checks.load());
    CHECK(mismatches.load() == 0);
    CHECK(checks.load() >= reader_count);
    // SPEC-001-R-185: once every holder has dropped its versions, all nodes
    // are reclaimed.
    CHECK(live_nodes() == baseline);
}
