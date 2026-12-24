// The M01 exit measurements (ROADMAP M01; SPEC-900 v0.6; T-M01-11):
//  - generation of ORCH-40x300 in memory, single-threaded (SPEC-900-R-28);
//  - snapshot publication after a single-note edit on ORCH-40x300 (median
//    and p99), with the model's whole-document validation off and on;
//  - snapshot acquisition (SPEC-001-R-194);
//  - model memory of ORCH-40x300 against ARCHITECTURE section 8.7 as
//    SPEC-900 PB-113 restates it (model + 1 000-step history + derived
//    indexes <= 120 MB), PB-119 bytes per event, and the cost of holding one
//    superseded snapshot (SPEC-001-R-194, <= 64 KB).
//
// Engine-only (SPEC-900-R-13): no window, no rendering. Memory is
// "accounted": this executable replaces the global allocation functions and
// counts the live bytes requested from them (allocator overhead excluded);
// the resident set is printed beside it where the OS reports it. In the
// sanitizer builds the sanitizers own the allocation functions, so nothing
// is counted there (JUBELLE_BENCH_COUNTING = 0) and the memory lines read 0.
//
// Usage: jubelle_m01_bench [quick] [--validated-samples N] [--samples N]
// `quick` runs every measurement on the first 16 bars of BB-18x200 with few
// samples, for CI (results not judged: CI runners are gate machines,
// SPEC-900-R-04).
#include "document.h"

#include "jubelle/model/primitive.h"
#include "jubelle/model/transaction.h"
#include "jubelle/model/validate.h"
#include "snapshots.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <memory>
#include <new>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#if defined(__linux__)
#include <sys/utsname.h>
#endif

// --- Accounted memory: counting global allocation functions ---------------------------------

namespace {
std::atomic<std::uint64_t> g_allocated{0}, g_freed{0}, g_allocations{0};
std::uint64_t live_bytes() {
    return g_allocated.load(std::memory_order_relaxed) - g_freed.load(std::memory_order_relaxed);
}
#if JUBELLE_BENCH_COUNTING
constexpr std::size_t header = 16; // keeps the default new alignment

void* counted(std::size_t n) {
    void* raw = std::malloc(n + header);
    if (raw == nullptr) return nullptr;
    std::memcpy(raw, &n, sizeof n);
    g_allocated.fetch_add(n, std::memory_order_relaxed);
    g_allocations.fetch_add(1, std::memory_order_relaxed);
    return static_cast<char*>(raw) + header;
}
void uncounted(void* p) noexcept {
    if (p == nullptr) return;
    char* raw = static_cast<char*>(p) - header;
    std::size_t n;
    std::memcpy(&n, raw, sizeof n);
    g_freed.fetch_add(n, std::memory_order_relaxed);
    std::free(raw);
}
void* counted_aligned(std::size_t n, std::align_val_t al) {
    const auto alignment = std::max<std::size_t>(static_cast<std::size_t>(al), header);
    void* raw = std::malloc(n + alignment + header);
    if (raw == nullptr) return nullptr;
    auto address = reinterpret_cast<std::uintptr_t>(raw) + header;
    address = (address + alignment - 1) & ~(static_cast<std::uintptr_t>(alignment) - 1);
    char* p = reinterpret_cast<char*>(address);
    std::memcpy(p - 16, &raw, sizeof raw);
    std::memcpy(p - 8, &n, sizeof n);
    g_allocated.fetch_add(n, std::memory_order_relaxed);
    g_allocations.fetch_add(1, std::memory_order_relaxed);
    return p;
}
void uncounted_aligned(void* p) noexcept {
    if (p == nullptr) return;
    char* c = static_cast<char*>(p);
    void* raw;
    std::size_t n;
    std::memcpy(&raw, c - 16, sizeof raw);
    std::memcpy(&n, c - 8, sizeof n);
    g_freed.fetch_add(n, std::memory_order_relaxed);
    std::free(raw);
}
#endif
} // namespace
#if JUBELLE_BENCH_COUNTING

void* operator new(std::size_t n) {
    if (void* p = counted(n)) return p;
    throw std::bad_alloc();
}
void* operator new[](std::size_t n) {
    if (void* p = counted(n)) return p;
    throw std::bad_alloc();
}
void* operator new(std::size_t n, const std::nothrow_t&) noexcept { return counted(n); }
void* operator new[](std::size_t n, const std::nothrow_t&) noexcept { return counted(n); }
void operator delete(void* p) noexcept { uncounted(p); }
void operator delete[](void* p) noexcept { uncounted(p); }
void operator delete(void* p, std::size_t) noexcept { uncounted(p); }
void operator delete[](void* p, std::size_t) noexcept { uncounted(p); }
void operator delete(void* p, const std::nothrow_t&) noexcept { uncounted(p); }
void operator delete[](void* p, const std::nothrow_t&) noexcept { uncounted(p); }
void* operator new(std::size_t n, std::align_val_t a) {
    if (void* p = counted_aligned(n, a)) return p;
    throw std::bad_alloc();
}
void* operator new[](std::size_t n, std::align_val_t a) {
    if (void* p = counted_aligned(n, a)) return p;
    throw std::bad_alloc();
}
void* operator new(std::size_t n, std::align_val_t a, const std::nothrow_t&) noexcept {
    return counted_aligned(n, a);
}
void* operator new[](std::size_t n, std::align_val_t a, const std::nothrow_t&) noexcept {
    return counted_aligned(n, a);
}
void operator delete(void* p, std::align_val_t) noexcept { uncounted_aligned(p); }
void operator delete[](void* p, std::align_val_t) noexcept { uncounted_aligned(p); }
void operator delete(void* p, std::size_t, std::align_val_t) noexcept { uncounted_aligned(p); }
void operator delete[](void* p, std::size_t, std::align_val_t) noexcept { uncounted_aligned(p); }
void operator delete(void* p, std::align_val_t, const std::nothrow_t&) noexcept { uncounted_aligned(p); }
void operator delete[](void* p, std::align_val_t, const std::nothrow_t&) noexcept { uncounted_aligned(p); }
#endif

// --- Helpers ----------------------------------------------------------------------------------

using namespace jubelle;
namespace m = jubelle::model;
using Clock = std::chrono::steady_clock;
#define CHECK(test) do { if (!(test)) { std::fprintf(stderr, "Failure at %d: %s\n", __LINE__, #test); std::abort(); } } while (false)

namespace {

double mib(std::uint64_t bytes) { return static_cast<double>(bytes) / (1024.0 * 1024.0); }
double since_us(Clock::time_point t) {
    return std::chrono::duration<double, std::micro>(Clock::now() - t).count();
}

struct Summary { double median, p99, max; std::size_t n; };
Summary summarise(std::vector<double> v) {
    std::sort(v.begin(), v.end());
    const auto at = [&](double q) {
        const auto i = static_cast<std::size_t>(q * static_cast<double>(v.size() - 1) + 0.5);
        return v[std::min(i, v.size() - 1)];
    };
    return {at(0.5), at(0.99), v.back(), v.size()};
}
void print(const char* what, const Summary& s, const char* unit = "us") {
    std::printf("%-58s median %10.3f %s, p99 %10.3f %s, max %10.3f %s (n = %zu)\n", what, s.median, unit,
                s.p99, unit, s.max, unit, s.n);
}

std::uint64_t resident_kib() {
#if defined(__linux__)
    std::ifstream status("/proc/self/status");
    std::string line;
    while (std::getline(status, line))
        if (line.rfind("VmRSS:", 0) == 0) return std::strtoull(line.c_str() + 6, nullptr, 10);
#endif
    return 0;
}

void machine() {
#if defined(__linux__)
    std::string cpu = "unknown";
    std::uint64_t memory_kib = 0;
    std::ifstream info("/proc/cpuinfo");
    std::string line;
    while (std::getline(info, line))
        if (line.rfind("model name", 0) == 0) {
            cpu = line.substr(line.find(':') + 2);
            break;
        }
    std::ifstream mem("/proc/meminfo");
    while (std::getline(mem, line))
        if (line.rfind("MemTotal:", 0) == 0) memory_kib = std::strtoull(line.c_str() + 9, nullptr, 10);
    utsname u{};
    uname(&u);
    std::printf("machine: %s; %u hardware threads; %.1f GiB; %s %s\n", cpu.c_str(),
                std::thread::hardware_concurrency(), static_cast<double>(memory_kib) / 1048576.0,
                u.sysname, u.release);
#else
    std::printf("machine: %u hardware threads\n", std::thread::hardware_concurrency());
#endif
    std::printf("build: %s, check level %d\n", JUBELLE_BUILD_FLAVOUR, JUBELLE_CHECK_LEVEL);
}

struct Services final : snapshots::Services {
    snapshots::Word milliseconds() noexcept override { return 0; }
    void schedule(bool) noexcept override {}
    void cancelJobs() noexcept override {}
    void dropHistory() noexcept override {}
    void infoLongHold(snapshots::Word) noexcept override {}
    void chargeHistory(snapshots::Word, snapshots::Word) noexcept override {}
};

// Notes that a single-note pitch edit cannot make invalid: pitched, not
// tied and not the target of any reference (no tie or glissando ends at
// them). Every `stride`-th such note, in object-table order.
std::vector<m::Id> edit_targets(const m::Score& score, std::size_t wanted) {
    std::vector<m::Id> all;
    score.for_each_object([&](const m::Object& o) {
        const auto* n = std::get_if<m::NoteData>(&o.data);
        if (n && n->kind == m::PitchKind::pitched && !n->tie_target.is_valid() &&
            score.referrer_count(o.id) == 0 && n->pitch.alteration().is_zero())
            all.push_back(o.id);
    });
    std::vector<m::Id> out;
    const std::size_t stride = std::max<std::size_t>(1, all.size() / std::max<std::size_t>(1, wanted));
    for (std::size_t i = 0; i < all.size() && out.size() < wanted; i += stride) out.push_back(all[i]);
    return out;
}
// The single-note edit: raise the note by a chromatic semitone, or lower
// it back if it was raised.
m::SetPrimitive edit(const m::Score& score, m::Id note) {
    const auto pitch = std::get<m::NoteData>(score.find(note)->data).pitch;
    const auto alteration = pitch.alteration().is_zero() ? m::Rational::integer(1) : m::Rational();
    const auto next = m::SpelledPitch::make(pitch.letter(), alteration, pitch.octave()).value();
    return m::make_set(score, note, m::Property::note_pitch, next).value();
}

core::Result<jg1::Generated> document(bool quick) {
    jg1::Options o;
    o.score = quick ? jg1::Score::band : jg1::Score::orchestra;
    if (quick) o.bars = 16;
    return jg1::generate(o);
}

void generation(bool quick, int runs) {
    std::vector<double> times;
    for (int i = 0; i < runs; ++i) {
        const auto t = Clock::now();
        auto g = document(quick);
        times.push_back(since_us(t) / 1e6);
        CHECK(g.has_value());
    }
    print("SPEC-900-R-28 generation in memory, single-threaded", summarise(times), "s");
}

void snapshot_cost(bool quick, std::size_t samples, std::size_t validated) {
    auto g = document(quick);
    CHECK(g.has_value());
    const auto targets = edit_targets(g->score, samples);
    CHECK(!targets.empty());
    std::printf("edit targets: %zu notes (of %llu notes, %llu events)\n", targets.size(),
                static_cast<unsigned long long>(g->counts.notes), static_cast<unsigned long long>(g->counts.events));

    // (a) Validation off: the primitive, the change record and the snapshot
    // publication of the runtime's snapshot domain (the same calls
    // ModelDocument makes, without its whole-document validation and
    // without its change summary).
    {
        Services services;
        snapshots::Document publication(services);
        m::Score score = g->score;
        auto initial = std::make_shared<const m::Revision>(m::Revision{0, score, {}});
        publication.publish(publication.prepare({0, sizeof(m::Revision), initial, 0}));
        initial.reset();
        std::vector<double> total, apply_only, publish_only;
        m::RevisionNumber revision = 0;
        for (std::size_t round = 0; round < 2; ++round) { // round 0 warms up (HOT, SPEC-900-R-11)
            for (m::Id note : targets) {
                const auto t0 = Clock::now();
                m::SetPrimitive set = edit(score, note);
                auto next = m::apply_primitive(score, set);
                CHECK(next.has_value());
                const auto t1 = Clock::now();
                m::ChangeSet change;
                change.document = score.document_id();
                change.before = revision;
                change.after = revision + 1;
                change.label = "Edit pitch";
                change.primitives.push_back(std::move(set));
                change.undoable = true;
                auto record = std::make_shared<const m::ChangeSet>(std::move(change));
                auto payload = std::make_shared<const m::Revision>(m::Revision{record->after, *next, record});
                auto draft = publication.prepare({record->after, sizeof(m::Revision) + sizeof(m::ChangeSet),
                                                  std::move(payload), 1, &record->summary});
                score = std::move(next).value();
                ++revision;
                publication.publish(std::move(draft));
                const auto t2 = Clock::now();
                if (round == 1) {
                    total.push_back(std::chrono::duration<double, std::micro>(t2 - t0).count());
                    apply_only.push_back(std::chrono::duration<double, std::micro>(t1 - t0).count());
                    publish_only.push_back(std::chrono::duration<double, std::micro>(t2 - t1).count());
                }
                publication.batch(); // reclamation, outside the timed interval
            }
        }
        print("single-note edit + publish, validation OFF (total)", summarise(total));
        print("  of which: make_set + apply_primitive", summarise(apply_only));
        print("  of which: change record + prepare + publish", summarise(publish_only));
        std::vector<double> acquire;
        acquire.reserve(20000);
        const std::uint64_t allocations = g_allocations.load();
        for (int i = 0; i < 20000; ++i) {
            const auto t = Clock::now();
            auto handle = publication.acquire({0, 1});
            acquire.push_back(since_us(t) * 1000.0);
            CHECK(static_cast<bool>(handle));
        }
        print("SPEC-001-R-194 snapshot acquisition (and release)", summarise(acquire), "ns");
        std::printf("  allocations during 20000 acquisitions: %llu\n",
                    static_cast<unsigned long long>(g_allocations.load() - allocations));
        publication.close();
        while (publication.backlog()) publication.batch();
    }

    // (b) Validation on: ModelDocument::submit, the model's transaction path
    // (validate_document on the whole document, change summary, publication).
    {
        Services services;
        const auto t = Clock::now();
        auto doc = m::ModelDocument::create(g->score, services);
        std::printf("ModelDocument::create (validates the whole document once): %.3f s\n", since_us(t) / 1e6);
        CHECK(doc.has_value());
        std::vector<double> total;
        for (std::size_t i = 0; i <= validated && i < targets.size(); ++i) {
            auto current = (*doc)->acquire({0, 1});
            m::TransactionRequest request;
            request.base = current->number;
            request.label = "Edit pitch";
            request.primitives.push_back(edit(current->score, targets[i]));
            current = {};
            const auto t0 = Clock::now();
            auto change = (*doc)->submit(std::move(request));
            const double us = since_us(t0);
            CHECK(change.has_value());
            if (i > 0) total.push_back(us); // the first is a warm-up
            (*doc)->collect();
        }
        print("single-note edit + publish, validation ON (ModelDocument::submit)", summarise(total));
        std::vector<double> validation;
        auto current = (*doc)->acquire({0, 1});
        for (int i = 0; i < 3; ++i) {
            const auto t0 = Clock::now();
            CHECK(m::validate_document(current->score).has_value());
            validation.push_back(since_us(t0));
        }
        print("  validate_document alone on the same document", summarise(validation));
        current = {};
        (*doc)->close();
    }
}

void memory(bool quick) {
    const std::uint64_t before = live_bytes();
    const std::uint64_t rss_before = resident_kib();
    std::optional<m::Score> held;
    jg1::Counts counts;
    {
        auto g = document(quick); // generation temporaries are freed at the end of this block
        CHECK(g.has_value());
        held = std::move(g->score);
        counts = g->counts;
    }
    m::Score score = std::move(*held);
    held.reset();
    const std::uint64_t model = live_bytes() - before;
    std::printf("model: %.2f MiB accounted (%llu objects; %.0f B per object, %.0f B per event, %.0f B per note); "
                "resident set +%.2f MiB\n",
                mib(model), static_cast<unsigned long long>(counts.objects),
                static_cast<double>(model) / static_cast<double>(counts.objects),
                static_cast<double>(model) / static_cast<double>(counts.events),
                static_cast<double>(model) / static_cast<double>(counts.notes),
                static_cast<double>(resident_kib() - rss_before) / 1024.0);
    std::printf("sizeof(Object) %zu B, sizeof(ObjectData) %zu B\n", sizeof(m::Object), sizeof(m::ObjectData));
    const auto targets = edit_targets(score, 1000);
    // SPEC-001-R-194: one superseded snapshot held after a single-note edit.
    {
        auto next = m::apply_primitive(score, edit(score, targets.front()));
        CHECK(next.has_value());
        std::optional<m::Score> old = std::move(score); // the superseded revision, held
        score = std::move(next).value();
        const std::uint64_t both = live_bytes();
        old.reset(); // released
        const std::uint64_t one = live_bytes();
        std::printf("SPEC-001-R-194 superseded snapshot after a single-note edit: %.1f KiB extra\n",
                    static_cast<double>(both - one) / 1024.0);
    }
    // PB-113: model + 1 000 single-note history steps (the steps' primitive
    // records, which is what an operation history holds, SPEC-002-R-33
    // note in src/snapshots/README.md) + derived indexes (the reverse
    // index lives in the Score and is counted with it).
    std::vector<std::vector<m::Primitive>> history;
    std::vector<m::Score> revisions;
    const std::uint64_t base = live_bytes();
    for (std::size_t i = 0; i < 1000; ++i) {
        const m::Id note = targets[i % targets.size()];
        m::SetPrimitive set = edit(score, note);
        auto next = m::apply_primitive(score, set);
        CHECK(next.has_value());
        history.push_back({std::move(set)});
        revisions.push_back(score);
        score = std::move(next).value();
    }
    const std::uint64_t with_revisions = live_bytes();
    revisions.clear();
    revisions.shrink_to_fit();
    const std::uint64_t with_history = live_bytes();
    std::printf("history of 1000 single-note steps: %.2f MiB (records only); all 1000 superseded revisions "
                "retained as well: +%.2f MiB\n",
                mib(with_history - base), mib(with_revisions - with_history));
    std::printf("PB-113 model + 1000-step history + derived indexes: %.2f MiB accounted (MUST <= 120 MB, "
                "SHOULD <= 80 MB); resident set %.2f MiB\n",
                mib(with_history - before), static_cast<double>(resident_kib()) / 1024.0);
}

} // namespace

int main(int argc, char** argv) {
    bool quick = false;
    std::size_t samples = 2000, validated = 20;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "quick") quick = true;
        else if (a == "--samples" && i + 1 < argc) samples = std::strtoull(argv[++i], nullptr, 10);
        else if (a == "--validated-samples" && i + 1 < argc) validated = std::strtoull(argv[++i], nullptr, 10);
    }
    if (quick) {
        samples = std::min<std::size_t>(samples, 200);
        validated = std::min<std::size_t>(validated, 5);
    }
    machine();
    std::printf("document: %s\n", quick ? "BB-18x200, first 16 bars (quick)" : "ORCH-40x300");
    memory(quick);
    generation(quick, quick ? 1 : 5);
    snapshot_cost(quick, samples, validated);
    return 0;
}
