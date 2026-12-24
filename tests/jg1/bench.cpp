// Optional, provisional model/runtime benchmark on the actual JG1 documents.
// SPEC-001-R-190 R-191 R-194; SPEC-002-R-159 R-160; SPEC-900-R-28 R-31
// R-44 R-51 R-52 R-56. Results are diagnostic, not reference-machine verdicts.
#include "model_adapter.h"
#include "jubelle/core/hash.h"
#include "jubelle/core/persistent_common.h"
#include "jubelle/model/dump.h"
#include "jubelle/model/transaction.h"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <limits>
#include <optional>
#include <string_view>
#include <thread>
#include <vector>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <psapi.h>
#elif defined(__APPLE__)
#include <mach/mach.h>
#elif defined(__linux__)
#include <unistd.h>
#endif

namespace {
namespace j = jubelle::jg1;
namespace m = jubelle::model;
namespace s = jubelle::snapshots;
namespace c = jubelle::core;
using Clock = std::chrono::steady_clock;
using Ns = std::int64_t;
using Samples = std::vector<Ns>;

#define CHECK(x) do { if (!(x)) { std::cerr << "JG1 benchmark verification failed at " << __LINE__ << ": " << #x << '\n'; std::abort(); } } while (false)

template<class T>
T take(c::Result<T> result) {
    if (!result) {
        std::cerr << "JG1 benchmark: " << result.error().id() << '\n';
        std::abort();
    }
    return std::move(result).value();
}

Ns elapsed(Clock::time_point start) {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start).count();
}

struct Services final : s::Services {
    s::Word milliseconds() noexcept override {
        return static_cast<s::Word>(std::chrono::duration_cast<std::chrono::milliseconds>(
            Clock::now().time_since_epoch()).count());
    }
    void schedule(bool) noexcept override {} // the harness pumps reclamation outside timing
    void cancelJobs() noexcept override {}
    void dropHistory() noexcept override {}
    void infoLongHold(s::Word) noexcept override {}
    void chargeHistory(s::Word, s::Word) noexcept override {}
};

struct Options {
    j::Score document = j::Score::orchestra;
    unsigned micro = 10000;
    unsigned edits = 64;
    unsigned idle = 10;
    unsigned run = 1;
    std::string_view source;
};

unsigned number(std::string_view text, unsigned minimum, unsigned maximum) {
    unsigned value{};
    const auto result = std::from_chars(text.data(), text.data() + text.size(), value);
    if (result.ec != std::errc{} || result.ptr != text.data() + text.size() ||
        value < minimum || value > maximum) {
        std::cerr << "Invalid numeric option\n";
        std::exit(2);
    }
    return value;
}
Options options(int argc, char** argv) {
    if (argc < 2 || (std::string_view(argv[1]) != "orch" && std::string_view(argv[1]) != "bb")) {
        std::cerr << "usage: jubelle_jg1_bench {orch|bb} [--micro N] [--edits N] "
                     "[--idle-seconds N] [--run N] [--source-commit SHA]\n";
        std::exit(2);
    }
    Options out;
    out.document = std::string_view(argv[1]) == "bb" ? j::Score::band : j::Score::orchestra;
    for (int i = 2; i < argc; ++i) {
        const std::string_view key(argv[i]);
        if (++i == argc) {
            std::cerr << "Missing option value\n";
            std::exit(2);
        }
        const std::string_view value(argv[i]);
        if (key == "--micro") out.micro = number(value, 1, 1000000);
        else if (key == "--edits") out.edits = number(value, 1, 1000000);
        else if (key == "--idle-seconds") out.idle = number(value, 0, 120);
        else if (key == "--run") out.run = number(value, 1, 1000000);
        else if (key == "--source-commit" && value.size() == 40 &&
                 value.find_first_not_of("0123456789abcdef") == std::string_view::npos)
            out.source = value;
        else {
            std::cerr << "Invalid option\n";
            std::exit(2);
        }
    }
    return out;
}

struct Memory {
    c::PersistentStats nodes;
    std::optional<std::uint64_t> resident;
    std::optional<std::uint64_t> private_commit;
    std::optional<std::uint64_t> physical_footprint;
};
Memory memory() {
    Memory result{};
    result.nodes = c::persistent_stats();
#if defined(_WIN32)
    PROCESS_MEMORY_COUNTERS_EX counters{};
    counters.cb = static_cast<DWORD>(sizeof(counters));
    if (GetProcessMemoryInfo(GetCurrentProcess(),
            reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&counters), counters.cb)) {
        result.resident = static_cast<std::uint64_t>(counters.WorkingSetSize);
        result.private_commit = static_cast<std::uint64_t>(counters.PrivateUsage);
    }
#elif defined(__APPLE__)
    task_vm_info_data_t info{};
    mach_msg_type_number_t count = TASK_VM_INFO_COUNT;
    if (task_info(mach_task_self(), TASK_VM_INFO, reinterpret_cast<task_info_t>(&info), &count) == KERN_SUCCESS) {
        result.resident = static_cast<std::uint64_t>(info.resident_size);
        if (count >= TASK_VM_INFO_REV1_COUNT)
            result.physical_footprint = static_cast<std::uint64_t>(info.phys_footprint);
    }
#elif defined(__linux__)
    std::ifstream stat("/proc/self/statm");
    std::uint64_t size{}, resident{};
    const auto page_size = sysconf(_SC_PAGESIZE);
    if (page_size > 0 && stat >> size >> resident)
        result.resident = resident * static_cast<std::uint64_t>(page_size);
#endif
    return result;
}

void print_optional(const std::optional<std::uint64_t>& n) {
    if (n) std::cout << *n;
    else std::cout << "null";
}
void print_memory(std::string_view name, const Memory& value) {
    std::cout << '"' << name << "\":{\"persistent_live_nodes\":" << value.nodes.live_nodes
              << ",\"persistent_live_bytes\":" << value.nodes.live_bytes
              << ",\"process_resident_bytes\":";
    print_optional(value.resident);
    std::cout << ",\"process_private_commit_bytes\":";
    print_optional(value.private_commit);
    std::cout << ",\"process_physical_footprint_bytes\":";
    print_optional(value.physical_footprint);
    std::cout << '}';
}

struct Metric {
    Samples ns;
    // Persistent nodes only, not a count of every heap allocation.
    std::int64_t allocations{}, allocated_bytes{};
    void reserve(unsigned n) { ns.reserve(n); }
    void allocation_delta(c::PersistentStats before) {
        const auto after = c::persistent_stats();
        allocations += after.allocated_nodes_total - before.allocated_nodes_total;
        allocated_bytes += after.allocated_bytes_total - before.allocated_bytes_total;
    }
};

// SPEC-900-R-52: ceil(q*n), one-based, so a 100-sample p99 is index 98.
Ns percentile(const Samples& sorted, std::size_t q) {
    CHECK(!sorted.empty() && q > 0 && q <= 100);
    return sorted[(q * sorted.size() + 99) / 100 - 1];
}
void print_metric(std::string_view name, const Metric& metric) {
    auto sorted = metric.ns;
    std::sort(sorted.begin(), sorted.end());
    std::cout << '"' << name << "\":{\"n\":" << sorted.size()
              << ",\"p50_ns\":" << percentile(sorted, 50)
              << ",\"p95_ns\":" << percentile(sorted, 95)
              << ",\"p99_ns\":" << percentile(sorted, 99)
              << ",\"max_ns\":" << sorted.back()
              << ",\"persistent_allocations_total\":" << metric.allocations
              << ",\"persistent_allocated_bytes_total\":" << metric.allocated_bytes
              << ",\"raw_ns\":[";
    for (std::size_t i = 0; i < metric.ns.size(); ++i) {
        if (i) std::cout << ',';
        std::cout << metric.ns[i];
    }
    std::cout << "]}";
}

const m::NoteData& note(const m::Score& score, m::Id id) {
    const auto* object = score.find(id);
    CHECK(object && std::holds_alternative<m::NoteData>(object->data));
    return std::get<m::NoteData>(object->data);
}

struct Edit {
    m::Id id;
    m::SpelledPitch original, changed;
};

// Choose the lowest ID of a monophonic, untied pitched note in bar 150.
// Untied in both directions; a single semitone shift cannot collide with
// another chord note. Keep the same spelling letter and octave.
Edit choose_edit(const m::Score& score) {
    const auto flow = score.children({}, m::Slot::score_flows).front();
    const auto bars = score.children(flow, m::Slot::flow_bars);
    CHECK(bars.size() >= 150);
    const auto bar = bars[149];
    m::Id selected;
    score.for_each_object([&](const m::Object& object) {
        const auto* n = std::get_if<m::NoteData>(&object.data);
        if (!n || n->kind != m::PitchKind::pitched || n->tie_target.is_valid() ||
            n->tie_from_elsewhere || n->written_override || n->string_index || n->laissez_vibrer ||
            (selected.is_valid() && object.id.value() >= selected.value())) return;
        const auto* event = score.find(object.parent);
        const auto* e = event ? std::get_if<m::EventData>(&event->data) : nullptr;
        if (!e || e->notes.size() != 1 || event->slot != m::Slot::voice_items) return;
        const auto* voice = score.find(event->parent);
        const auto* cell = voice ? score.find(voice->parent) : nullptr;
        const auto* cell_data = cell ? std::get_if<m::CellData>(&cell->data) : nullptr;
        if (!cell_data || cell_data->bar != bar) return;
        bool incoming_tie = false;
        score.for_each_referrer(object.id, [&](m::Id ref, std::uint32_t) {
            const auto* referrer = score.find(ref);
            const auto* other = referrer ? std::get_if<m::NoteData>(&referrer->data) : nullptr;
            if (other && other->tie_target == object.id) incoming_tie = true;
        });
        const auto midi = take(n->pitch.semitone());
        if (!incoming_tie && midi > m::Rational::integer(1) && midi < m::Rational::integer(126))
            selected = object.id;
    });
    CHECK(selected.is_valid());
    const auto original = note(score, selected).pitch;
    const auto delta = original.alteration() < m::Rational::integer(2) ? 1 : -1;
    const auto altered = take(original.alteration().add(m::Rational::integer(delta)));
    return {selected, original, take(m::SpelledPitch::make(original.letter(), altered, original.octave()))};
}

void drain(m::ModelDocument& doc) {
    while (doc.backlog()) doc.collect();
}
void drain(s::Document& doc) {
    while (doc.backlog()) doc.batch();
}

// Isolated runtime cell: preparation/allocations and reclamation are outside
// timing. The payload is a real immutable generated Score, not a scalar stand-in.
void publication(const m::Score& score, unsigned count, Metric& metric) {
    Services host;
    s::Document doc(host);
    const auto payload = std::make_shared<const m::Score>(score);
    doc.publish(doc.prepare({0, sizeof(m::Score), payload, 0}));
    for (unsigned i = 0; i <= count; ++i) {
        auto draft = doc.prepare({i + 1U, sizeof(m::Score), payload, 0});
        const auto before = c::persistent_stats();
        const auto t = Clock::now();
        doc.publish(std::move(draft));
        const auto ns = elapsed(t);
        if (i) {
            metric.ns.push_back(ns);
            metric.allocation_delta(before);
        }
        const auto h = doc.acquire({0, 1});
        CHECK(h && h.revision() == i + 1U && h.model() == payload.get());
        drain(doc);
    }
    doc.close();
    drain(doc);
}

struct Report {
    Memory baseline, generated, open, pinned, released, steady, closed;
    Metric clock, acquire, handle_copy, score_copy, publish, edit;
    Ns generation_ns{};
    std::size_t objects{}, notes{};
    std::uint64_t input_hash{}, output_hash{};
};

std::uint64_t fingerprint(const m::Score& score) {
    const auto dump = take(m::canonical_dump(score));
    return c::hash_bytes(dump);
}

Report run(const Options& opt) {
    Report out;
    for (auto* metric : {&out.clock, &out.acquire, &out.handle_copy, &out.score_copy, &out.publish})
        metric->reserve(opt.micro);
    out.edit.reserve(opt.edits);
    out.baseline = memory();
    const auto generated_at = Clock::now();
    auto score = j::generate(opt.document);
    out.generation_ns = elapsed(generated_at);
    out.generated = memory();
    out.objects = score.object_count();
    score.for_each_object([&](const m::Object& obj) {
        if (std::holds_alternative<m::NoteData>(obj.data)) ++out.notes;
    });
    out.input_hash = fingerprint(score);
    CHECK(out.input_hash == (opt.document == j::Score::band
         ? 0xfeec552faa54c242ULL : 0x7debecb44efb01dfULL));
    const auto change = choose_edit(score);
    publication(score, opt.micro, out.publish);
    Services services;
    auto doc = take(m::ModelDocument::create(std::move(score), services));
    auto queue = take(doc->subscribe());
    out.open = memory();
    {
        const auto held = doc->acquire({0,1});
        CHECK(held && held->number == 0);
        for (unsigned i = 0; i <= opt.micro; ++i) {
            auto t = Clock::now();
            const auto baseline = elapsed(t);
            auto before = c::persistent_stats();
            t = Clock::now();
            const auto acquired = doc->acquire({1,1});
            auto ns = elapsed(t);
            if (i) {
                out.clock.ns.push_back(baseline);
                out.acquire.ns.push_back(ns);
                out.acquire.allocation_delta(before);
            }
            CHECK(acquired && &acquired.get() == &held.get());
            before = c::persistent_stats();
            t = Clock::now();
            const auto copied = acquired;
            ns = elapsed(t);
            if (i) {
                out.handle_copy.ns.push_back(ns);
                out.handle_copy.allocation_delta(before);
            }
            CHECK(copied && &copied.get() == &held.get());
            before = c::persistent_stats();
            t = Clock::now();
            const auto value = copied->score;
            ns = elapsed(t);
            if (i) {
                out.score_copy.ns.push_back(ns);
                out.score_copy.allocation_delta(before);
            }
            CHECK(value.find(change.id) == held->score.find(change.id));
        }
    }
    // Two untimed warm-ups (edit away and back). Each sampled edit is an actual
    // ModelDocument transaction, not a metadata Set, bare container or primitive.
    // Request construction is outside timing; submit includes apply, validator,
    // summary, commit, publication and queue notification.
    auto edit = [&](bool restore, bool sample, bool measure_pin) {
        auto old = doc->acquire({0,1});
        CHECK(old);
        const auto& expected_old = restore ? change.changed : change.original;
        const auto& expected_new = restore ? change.original : change.changed;
        CHECK(note(old->score, change.id).pitch == expected_old);
        auto set = take(m::make_set(old->score, change.id, m::Property::note_pitch, expected_new));
        m::TransactionRequest request{old->number, false, false, 0, "JG1 single-note edit", {std::move(set)}};
        const auto before = c::persistent_stats();
        const auto t = Clock::now();
        const auto committed = doc->submit(std::move(request));
        const auto ns = elapsed(t);
        if (sample) {
            out.edit.ns.push_back(ns);
            out.edit.allocation_delta(before);
        }
        CHECK(committed && (*committed)->undoable && (*committed)->before == old->number &&
              (*committed)->after == old->number + 1);
        const auto& summary = (*committed)->summary;
        CHECK(summary.objects.size() == 1 && summary.objects.front().id == change.id &&
              summary.objects.front().kind == m::ChangeKind::modified &&
              std::find(summary.objects.front().properties.begin(),
                        summary.objects.front().properties.end(),
                        m::Property::note_pitch) != summary.objects.front().properties.end());
        {
            const auto latest = doc->acquire({1,1});
            const auto notice = queue->take();
            CHECK(latest && notice && latest->number == (*committed)->after &&
                  &latest.get() == &notice.get() && !queue->take());
            CHECK(latest->score.object_count() == out.objects &&
                  note(latest->score, change.id).pitch == expected_new &&
                  note(old->score, change.id).pitch == expected_old);
        }
        drain(*doc);
        if (measure_pin) out.pinned = memory();
        old = {};
        drain(*doc);
        if (measure_pin) out.released = memory();
    };
    edit(false, false, false);
    edit(true, false, false);
    for (unsigned i = 0; i < opt.edits; ++i) {
        edit(i % 2U != 0, true, i == 0);
    }
    if (opt.edits % 2U != 0) edit(true, false, false);
    std::this_thread::sleep_for(std::chrono::seconds(opt.idle));
    out.steady = memory();
    {
        const auto final = doc->acquire({0,1});
        CHECK(final && note(final->score, change.id).pitch == change.original);
        out.output_hash = fingerprint(final->score);
        CHECK(out.output_hash == out.input_hash);
    }
    queue.reset();
    doc->close();
    drain(*doc);
    doc.reset(); // ModelDocument still owns the current Score until destruction.
    std::this_thread::sleep_for(std::chrono::seconds(opt.idle));
    out.closed = memory();
    CHECK(out.closed.nodes.live_nodes == out.baseline.nodes.live_nodes &&
          out.closed.nodes.live_bytes == out.baseline.nodes.live_bytes);
    return out;
}

void print(const Options& opt, const Report& report) {
    const bool band = opt.document == j::Score::band;
    std::cout << "{\"schema\":\"jg1-diagnostic-1\",\"run\":" << opt.run
              << ",\"document\":\"" << (band ? "BB-18x200" : "ORCH-40x300")
              << "\",\"generator\":\"JG1-provisional\",\"model_base\":"
                 "\"ef141f2c825c74205ff1d39a266346b7814da3d0\",\"source_commit\":";
    if (opt.source.empty()) std::cout << "null";
    else std::cout << '"' << opt.source << '"';
    std::cout << ",\"build_flavour\":\"" << JUBELLE_BUILD_FLAVOUR
              << "\",\"single_thread_build\":" << (JUBELLE_SINGLE_THREAD ? "true" : "false")
              << ",\"validity\":\"diagnostic-only-unqualified-machine\",\"objects\":" << report.objects
              << ",\"notes\":" << report.notes << ",\"idle_seconds\":" << opt.idle
              << ",\"generation_ns\":" << report.generation_ns
              << ",\"input_fingerprint64\":\"" << std::hex << report.input_hash
              << "\",\"output_fingerprint64\":\"" << report.output_hash << std::dec
              << "\",\"timings\":{";
    print_metric("clock_pair", report.clock);
    std::cout << ',';
    print_metric("model_snapshot_acquire", report.acquire);
    std::cout << ',';
    print_metric("model_snapshot_handle_copy", report.handle_copy);
    std::cout << ',';
    print_metric("immutable_score_copy", report.score_copy);
    std::cout << ',';
    print_metric("runtime_publish_prepared", report.publish);
    std::cout << ',';
    print_metric("single_note_transaction_with_one_subscriber", report.edit);
    std::cout << "},\"memory\":{";
    print_memory("before_generate", report.baseline);
    std::cout << ',';
    print_memory("after_generate", report.generated);
    std::cout << ',';
    print_memory("after_document_create", report.open);
    std::cout << ',';
    print_memory("superseded_snapshot_held_after_collection", report.pinned);
    std::cout << ',';
    print_memory("superseded_snapshot_released_after_collection", report.released);
    std::cout << ',';
    print_memory("after_edit_idle", report.steady);
    std::cout << ',';
    print_memory("after_close_idle", report.closed);
    std::cout << "},\"persistent_model_node_bytes\":"
              << report.generated.nodes.live_bytes - report.baseline.nodes.live_bytes
              << ",\"persistent_superseded_node_bytes\":"
              << report.pinned.nodes.live_bytes - report.released.nodes.live_bytes << "}\n";
}
} // namespace

int main(int argc, char** argv) {
    const auto opt = options(argc, argv);
    print(opt, run(opt));
}
