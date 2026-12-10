// Micro-benchmark of the persistent containers (T-M01-02; SPEC-900 B-MODEL
// container share; SPEC-001-R-183, R-194; the ROADMAP M01 exit figure of
// <= 50 us for a single-note edit on ORCH-40x300, as quoted in the task).
//
// Reports, for 10^3 to 10^6 elements, the cost of one update of a
// PersistentVector and a PersistentMap (median and 99th percentile in
// nanoseconds, nodes and bytes allocated per update), and a simulated
// single-note edit on a model-sized map of ORCH-40x300 (SPEC-900-R-16:
// about 150 000 events, 175 000 notes, 95 000 attachments and 15 000
// spanners, i.e. 435 000 objects keyed by ID).
//
// The simulated edit changes one note record and the record of its event
// (two map updates), takes the new snapshot (an O(1) copy) and drops the
// superseded one, which frees the copied path. It measures the container
// share of an edit only: no model, validation, change summary or journal
// exists yet.
//
// Usage: jubelle_core_persistent_bench [--quick | --full] [--check]
//   --quick  sizes 10^3 to 10^5 and fewer repetitions (Debug and sanitizer
//            builds, where timings mean nothing);
//   --full   sizes 10^3 to 10^6 (default);
//   --check  exit non-zero when a gate fails: the memory of one superseded
//            snapshot after a single-note edit must be <= 64 KB
//            (SPEC-001-R-194) in every build; the median single-note edit
//            must be <= 50 us in Release builds only.
//
// Timings use the steady clock and are D3 (not deterministic, SPEC-002-R-115);
// the allocation counts are deterministic.
#include "jubelle/core/hash.h"
#include "jubelle/core/id.h"
#include "jubelle/core/persistent_map.h"
#include "jubelle/core/persistent_vector.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string_view>
#include <vector>

using namespace jubelle::core;

namespace {

// SplitMix64 (Steele, Lea and Flood 2014) for reproducible inputs.
struct Rng {
    std::uint64_t state;
    std::uint64_t next() noexcept {
        std::uint64_t z = (state += 0x9E3779B97F4A7C15u);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9u;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBu;
        return z ^ (z >> 31);
    }
    std::uint64_t below(std::uint64_t bound) noexcept { return next() % bound; }
};

struct Stats {
    std::int64_t median_ns = 0;
    std::int64_t p99_ns = 0;
    std::int64_t nodes_per_op = 0; // rounded up
    std::int64_t bytes_per_op = 0; // rounded up
};

std::int64_t now_ns() noexcept {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

// Times `ops` calls of op(i), one sample per call.
template <class Op>
Stats measure(std::size_t ops, Op&& op) {
    std::vector<std::int64_t> samples(ops);
    const PersistentStats before = persistent_stats();
    for (std::size_t i = 0; i < ops; ++i) {
        const std::int64_t t0 = now_ns();
        op(i);
        samples[i] = now_ns() - t0;
    }
    const PersistentStats after = persistent_stats();
    std::sort(samples.begin(), samples.end());
    Stats s;
    s.median_ns = samples[ops / 2];
    s.p99_ns = samples[std::min(ops - 1, ops * 99 / 100)];
    const auto n = static_cast<std::int64_t>(ops);
    s.nodes_per_op = (after.allocated_nodes_total - before.allocated_nodes_total + n - 1) / n;
    s.bytes_per_op = (after.allocated_bytes_total - before.allocated_bytes_total + n - 1) / n;
    return s;
}

void print_row(const char* container, const char* op, std::size_t n, const Stats& s) {
    std::printf("%-8s %-22s %9zu %10lld %10lld %8lld %10lld\n", container, op, n, static_cast<long long>(s.median_ns),
                static_cast<long long>(s.p99_ns), static_cast<long long>(s.nodes_per_op),
                static_cast<long long>(s.bytes_per_op));
}

// Fails the process on an unexpected container error (benchmark inputs are
// always valid).
template <class R>
auto must(R&& r) {
    if (!r.has_value()) {
        std::fprintf(stderr, "benchmark: unexpected container error %.*s\n", static_cast<int>(r.error().id().size()),
                     r.error().id().data());
        std::exit(2);
    }
    return std::move(r).value();
}

void bench_sizes(const std::vector<std::size_t>& sizes, std::size_t ops) {
    std::printf("%-8s %-22s %9s %10s %10s %8s %10s\n", "", "operation", "elements", "median ns", "p99 ns",
                "nodes/op", "bytes/op");
    for (const std::size_t n : sizes) {
        Rng rng{0xB0B0u + n};
        std::vector<std::uint64_t> values(n);
        for (std::size_t i = 0; i < n; ++i) {
            values[i] = i;
        }
        const auto vec = must(PersistentVector<std::uint64_t>::from(std::span<const std::uint64_t>(values)));
        PersistentVector<std::uint64_t> keep;
        print_row("vector", "set (random index)", n, measure(ops, [&](std::size_t) {
                      keep = must(vec.set(static_cast<std::size_t>(rng.below(n)), rng.next()));
                  }));
        print_row("vector", "push_back", n, measure(ops, [&](std::size_t) { keep = must(vec.push_back(1)); }));
        print_row("vector", "pop_back", n, measure(ops, [&](std::size_t) { keep = must(vec.pop_back()); }));

        PersistentMap<Id, std::uint64_t> map;
        for (std::size_t i = 1; i <= n; ++i) {
            map = must(map.set(Id::from_value(i), i));
        }
        PersistentMap<Id, std::uint64_t> keep_map;
        print_row("map", "set (existing key)", n, measure(ops, [&](std::size_t) {
                      keep_map = must(map.set(Id::from_value(1 + rng.below(n)), rng.next()));
                  }));
        print_row("map", "set (new key)", n, measure(ops, [&](std::size_t i) {
                      keep_map = must(map.set(Id::from_value(n + 1 + i), 1));
                  }));
        print_row("map", "erase", n, measure(ops, [&](std::size_t) {
                      keep_map = must(map.erase(Id::from_value(1 + rng.below(n))));
                  }));
        print_row("map", "find", n, measure(ops, [&](std::size_t) {
                      const std::uint64_t* v = map.find(Id::from_value(1 + rng.below(n)));
                      if (v == nullptr) {
                          std::exit(2);
                      }
                  }));
        print_row("map", "snapshot (copy)", n, measure(ops, [&](std::size_t) { keep_map = map; }));
    }
}

// A model object of moderate size (the real records come with SPEC-001's
// model tasks).
struct Record {
    std::uint64_t kind = 0;
    std::uint64_t parent = 0;
    std::int64_t pos_num = 0;
    std::int64_t pos_den = 1;
    std::uint64_t data = 0;
};

struct EditResult {
    Stats stats;
    std::int64_t superseded_bytes = 0; // memory held only by the superseded snapshot
};

EditResult bench_orch(std::size_t edits) {
    constexpr std::uint64_t events = 150000;
    constexpr std::uint64_t notes = 175000;
    constexpr std::uint64_t attachments = 95000;
    constexpr std::uint64_t spanners = 15000;
    constexpr std::uint64_t objects = events + notes + attachments + spanners;
    PersistentMap<Id, Record> model;
    for (std::uint64_t id = 1; id <= objects; ++id) {
        Record r;
        r.kind = id <= events ? 1 : id <= events + notes ? 2 : id <= events + notes + attachments ? 3 : 4;
        r.parent = r.kind == 2 ? 1 + (id % events) : 0;
        r.data = id;
        model = must(model.set(Id::from_value(id), r));
    }
    PersistentMap<Id, Record> published = model; // the snapshot readers see
    Rng rng{0x0C40u};

    // Memory of one superseded snapshot: hold the old version, apply one edit,
    // and count the bytes reachable only from the old one (the bytes freed
    // when it is dropped).
    std::int64_t superseded = 0;
    {
        PersistentMap<Id, Record> old = published;
        const Id note = Id::from_value(events + 1 + rng.below(notes));
        Record r = *model.find(note);
        r.data += 1;
        PersistentMap<Id, Record> next = must(model.set(note, r));
        Record e = *next.find(Id::from_value(r.parent));
        e.data += 1;
        next = must(next.set(Id::from_value(r.parent), e));
        model = next;
        published = next;
        const std::int64_t before = persistent_stats().live_bytes;
        old = PersistentMap<Id, Record>();
        superseded = before - persistent_stats().live_bytes;
    }

    EditResult out;
    out.superseded_bytes = superseded;
    out.stats = measure(edits, [&](std::size_t) {
        const Id note = Id::from_value(events + 1 + rng.below(notes));
        Record r = *model.find(note);
        r.data += 1;
        PersistentMap<Id, Record> next = must(model.set(note, r));
        const Id event = Id::from_value(r.parent);
        Record e = *next.find(event);
        e.data += 1;
        next = must(next.set(event, e));
        model = next;
        published = std::move(next); // publish the new snapshot; drops the old one
    });
    std::printf("\nORCH-40x300 simulated single-note edit (%llu objects): median %lld ns, p99 %lld ns, "
                "%lld nodes and %lld bytes allocated per edit; superseded snapshot holds %lld bytes\n",
                static_cast<unsigned long long>(objects), static_cast<long long>(out.stats.median_ns),
                static_cast<long long>(out.stats.p99_ns), static_cast<long long>(out.stats.nodes_per_op),
                static_cast<long long>(out.stats.bytes_per_op), static_cast<long long>(out.superseded_bytes));
    return out;
}

} // namespace

int main(int argc, char** argv) {
    bool quick = false;
    bool check = false;
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg(argv[i]);
        if (arg == "--quick") {
            quick = true;
        } else if (arg == "--full") {
            quick = false;
        } else if (arg == "--check") {
            check = true;
        } else {
            std::fprintf(stderr, "usage: %s [--quick | --full] [--check]\n", argv[0]);
            return 2;
        }
    }
    const std::string_view flavour = JUBELLE_BUILD_FLAVOUR;
    std::printf("Persistent-container benchmark, build flavour %s, %s run\n\n", JUBELLE_BUILD_FLAVOUR,
                quick ? "quick" : "full");
    if (quick) {
        bench_sizes({1000, 10000, 100000}, 2000);
    } else {
        bench_sizes({1000, 10000, 100000, 1000000}, 10000);
    }
    const EditResult edit = bench_orch(quick ? 2000 : 10000);

    int status = 0;
    constexpr std::int64_t superseded_limit = 64 * 1024;
    constexpr std::int64_t edit_limit_ns = 50000;
    std::printf("\nSPEC-001-R-194 superseded snapshot after a single-note edit: %lld bytes (limit %lld): %s\n",
                static_cast<long long>(edit.superseded_bytes), static_cast<long long>(superseded_limit),
                edit.superseded_bytes <= superseded_limit ? "met" : "MISSED");
    if (edit.superseded_bytes > superseded_limit || edit.superseded_bytes <= 0) {
        status = 1;
    }
    const bool timed_gate = flavour == "Release";
    std::printf("M01 exit single-note edit (container share) median %lld ns (limit %lld ns): %s%s\n",
                static_cast<long long>(edit.stats.median_ns), static_cast<long long>(edit_limit_ns),
                edit.stats.median_ns <= edit_limit_ns ? "met" : "MISSED",
                timed_gate ? "" : " (not gated in this flavour)");
    if (timed_gate && edit.stats.median_ns > edit_limit_ns) {
        status = 1;
    }
    return check ? status : 0;
}
