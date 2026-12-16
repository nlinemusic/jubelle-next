// jubelle_model: spanners (SPEC-001 section 5.9): the anchor kinds and
// scopes each kind takes (R-083, R-085), the derived octave shift of octave
// lines (R-086), and the flow-time extent of a spanner (R-084). T-M01-06d.
//
// The stored objects are listed in jubelle/model/organisation.h
// (spanner_data.h).
#pragma once

#include "jubelle/core/result.h"
#include "jubelle/core/time.h"
#include "jubelle/model/events.h"
#include "jubelle/model/score.h"
#include "jubelle/model/time.h"

#include <cstdint>

namespace jubelle::model {

// What a spanner kind takes (SPEC-001-R-083, R-085, R-221):
// - anchors: which anchor kinds (bit 1 << AnchorKind);
// - scopes: which scopes (bit 1 << SpannerScope);
// - voice: whether a voice is required (voice scope), allowed (hairpins,
//   R-065) or not used;
// - bar_aligned: both ends at bar boundaries (ossia);
// - strict: the start strictly before the end (SPEC-001-INV-030: slurs,
//   glissandos, hammer-ons, pull-offs; time ranges always);
// - pitched: both ends pitched notes (hammer-ons, pull-offs, INV-030).
enum class VoiceUse : std::uint8_t { none, optional, required };
struct SpannerRules {
    std::uint8_t anchors = 0;
    std::uint8_t scopes = 0;
    VoiceUse voice = VoiceUse::none;
    bool bar_aligned = false;
    bool strict = false;
    bool pitched = false;
};
SpannerRules spanner_rules(SpannerKind kind) noexcept;
inline bool rules_allow(const SpannerRules& r, AnchorKind a) noexcept {
    return (r.anchors & (1u << static_cast<unsigned>(a))) != 0;
}
inline bool rules_allow(const SpannerRules& r, SpannerScope s) noexcept {
    return (r.scopes & (1u << static_cast<unsigned>(s))) != 0;
}

// The octave shift of the written display under an octave line, in octaves
// (8va +1, 8vb -1, 15ma +2, 15mb -2, 22ma +3, 22mb -3). Stored pitches never
// change (SPEC-001-R-086).
std::int32_t octave_shift(OctaveKind kind) noexcept;

// The extent of a spanner in its flow (SPEC-001-R-084): the ordering keys
// (flow time, grace slot) of its start and end. For time anchors this is
// the half-open interval [start, end); for note and event anchors both
// anchored items are included: `end` is the start of the end item, and
// end_time is where that item ends. model.E-PRECONDITION if an anchor does
// not resolve (a bar not in the flow, an element not placed in `index`).
struct SpannerExtent {
    core::FlowInstant start;
    core::FlowInstant end;
    Rational end_time; // the flow time the spanner covers up to
};
[[nodiscard]] core::Result<SpannerExtent> spanner_extent(const Score& score, Id spanner,
                                                         const BarMap& map,
                                                         const ContentIndex& index) noexcept;

} // namespace jubelle::model
