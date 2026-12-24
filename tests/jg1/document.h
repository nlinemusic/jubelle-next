// JG1 reference documents (SPEC-900 section 5.3, Appendix A): turns the
// deterministic plans of plan.h and events.h into model documents, built
// only through the public model primitives (SPEC-900-R-24), for
// ORCH-40x300 and BB-18x200. T-M01-11.
#pragma once

#include "jubelle/core/result.h"
#include "jubelle/model/score.h"
#include "plan.h"

#include <cstdint>

namespace jubelle::jg1 {

struct Options {
    Score score = Score::orchestra;
    // 0 = the document's full length (300 or 200 bars). A shorter length
    // gives the prefix of the same plans (SPEC-900-R-23); structure beyond
    // it (repeats, jumps, markers) is left out.
    unsigned bars = 0;
    // 0 = every player; otherwise only the first `players` players of the
    // ensemble, in score order (for small property-test documents).
    unsigned players = 0;
};

// The counts frozen in the manifest on first generation (SPEC-900-R-21).
struct Counts {
    std::uint64_t players{}, staves{}, bars{}, staff_bars{}, active_staff_bars{};
    std::uint64_t events{}, rests{}, notes{}, attachments{}, spanners{}, tuplets{};
    std::uint64_t lyrics{}, chord_symbols{}, ties{}, objects{}, primitives{};
};

struct Generated {
    model::Score score;
    Counts counts;
};

// Generates the document. Fails only if a model primitive refuses a step
// (which would be a generator defect) or memory runs out.
[[nodiscard]] core::Result<Generated> generate(const Options& options) noexcept;

// The document identifier of a JG1 document: a version-4 UUID derived from
// the document's seed (SPEC-900 A.1), so that IDs and dumps repeat exactly.
model::DocumentId document_id(Score score) noexcept;

} // namespace jubelle::jg1
