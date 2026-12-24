// SPEC-900-R-21, R-22, R-24, R-28: the JG1 documents ORCH-40x300 and
// BB-18x200 are generated deterministically through the model primitives,
// pass the full validator and have the expected sizes. T-M01-11.
//
// Arguments: `full` (Release: both documents, two generations each) or
// `quick` (other builds: the first 64 bars of BB-18x200 and 12 of ORCH-40x300),
// optionally followed by a directory to write the canonical dumps into.
#include "document.h"

#include "jubelle/core/hash.h"
#include "jubelle/model/dump.h"
#include "jubelle/model/validate.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>

using namespace jubelle;
#define CHECK(test) do { if (!(test)) { std::fprintf(stderr, "Failure at %d: %s\n", __LINE__, #test); std::abort(); } } while (false)

namespace {

const char* name(jg1::Score s) { return s == jg1::Score::band ? "BB-18x200" : "ORCH-40x300"; }

void report_violations(const model::Score& score) {
    auto v = model::find_document_violations(score);
    CHECK(v.has_value());
    std::size_t shown = 0;
    for (const auto& x : *v) {
        if (shown++ == 20) break;
        std::fprintf(stderr, "  %.*s at #%llu: %.*s\n", static_cast<int>(x.invariant.view().size()),
                     x.invariant.view().data(), static_cast<unsigned long long>(x.object.value()),
                     static_cast<int>(x.what.view().size()), x.what.view().data());
    }
    if (!v->empty()) std::fprintf(stderr, "  %zu violations\n", v->size());
    CHECK(v->empty());
}

void print(const char* label, const jg1::Counts& c) {
    std::printf("%s: players %llu, staves %llu, bars %llu, staff-bars %llu, active %llu, events %llu "
                "(rests %llu), notes %llu, ties %llu, tuplets %llu, attachments %llu (lyrics %llu, "
                "chord symbols %llu), spanners %llu, objects %llu, primitives %llu\n",
                label, (unsigned long long)c.players, (unsigned long long)c.staves,
                (unsigned long long)c.bars, (unsigned long long)c.staff_bars,
                (unsigned long long)c.active_staff_bars, (unsigned long long)c.events,
                (unsigned long long)c.rests, (unsigned long long)c.notes, (unsigned long long)c.ties,
                (unsigned long long)c.tuplets, (unsigned long long)c.attachments,
                (unsigned long long)c.lyrics, (unsigned long long)c.chord_symbols,
                (unsigned long long)c.spanners, (unsigned long long)c.objects,
                (unsigned long long)c.primitives);
}

double seconds_since(std::chrono::steady_clock::time_point start) {
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
}

// Generates twice, validates, compares the canonical dumps; returns the dump.
std::string check_document(const jg1::Options& options, const char* label) {
    const auto start = std::chrono::steady_clock::now();
    auto first = jg1::generate(options);
    const double generation = seconds_since(start);
    if (!first) std::fprintf(stderr, "generation failed: %s\n", std::string(first.error().id()).c_str());
    CHECK(first.has_value());
    print(label, first->counts);
    std::size_t kinds[32]{};
    first->score.for_each_object([&](const model::Object& o) {
        if (const auto* sp = std::get_if<model::SpannerData>(&o.data)) ++kinds[sp->content.index()];
    });
    std::printf("%s spanners by kind: slur %zu, hairpin %zu, octave %zu, pedal %zu, trill %zu, glissando %zu, "
                "slash region %zu, volta %zu, tempo change %zu\n", label, kinds[0], kinds[1], kinds[2], kinds[3],
                kinds[4], kinds[5], kinds[13], kinds[14], kinds[15]);
    const auto validation_start = std::chrono::steady_clock::now();
    report_violations(first->score);
    CHECK(model::validate_document(first->score).has_value());
    const double validation = seconds_since(validation_start);
    auto dump = model::canonical_dump(first->score);
    CHECK(dump.has_value());
    auto second = jg1::generate(options);
    CHECK(second.has_value());
    CHECK(second->score == first->score);
    auto again = model::canonical_dump(second->score);
    CHECK(again.has_value() && *again == *dump);
    std::printf("%s: generation %.3f s, full validation %.3f s, dump %zu bytes, FNV-1a %016llx\n", label,
                generation, validation, dump->size(),
                static_cast<unsigned long long>(core::fnv1a64(*dump)));
    return std::move(dump).value();
}

// R-21: a count further than 15% from Appendix A.5 is reported (the manifest
// then records the confirmed count as a correction; it is not a failure).
void compare(const char* what, std::uint64_t actual, double expected) {
    const double ratio = static_cast<double>(actual) / expected;
    std::printf("  %-12s %8llu vs A.5 %8.0f: %+.1f%%%s\n", what, static_cast<unsigned long long>(actual),
                expected, 100.0 * (ratio - 1.0), ratio < 0.85 || ratio > 1.15 ? "  (outside 15%)" : "");
}

} // namespace

int main(int argc, char** argv) {
    const bool full = argc > 1 && std::string(argv[1]) == "full";
    const std::string out = argc > 2 ? argv[2] : "";
    for (auto score : {jg1::Score::band, jg1::Score::orchestra}) {
        jg1::Options options;
        options.score = score;
        if (!full) options.bars = score == jg1::Score::orchestra ? 12 : 64;
        const std::string dump = check_document(options, name(score));
        if (options.bars == 0) {
            auto g = jg1::generate(options).value();
            const bool band = score == jg1::Score::band;
            compare("events", g.counts.events, band ? 23000 : 150000);
            compare("notes", g.counts.notes, band ? 26000 : 175000);
            compare("attachments", g.counts.attachments, band ? 16000 : 95000);
            compare("spanners", g.counts.spanners, band ? 3500 : 15000);
            CHECK(g.counts.staves == (band ? 18U : 40U));
            CHECK(g.counts.players == (band ? 17U : 37U));
            CHECK(g.counts.bars == (band ? 200U : 300U));
            if (!out.empty()) {
                std::ofstream file(out + "/" + name(score) + ".dump", std::ios::binary);
                file << dump;
            }
        }
    }
    // R-23: a shorter document is the prefix of the same plans.
    jg1::Options prefix;
    prefix.score = jg1::Score::band;
    prefix.bars = 8;
    auto short_doc = jg1::generate(prefix);
    CHECK(short_doc.has_value());
    report_violations(short_doc->score);
    std::printf("generator checks passed\n");
    return 0;
}
