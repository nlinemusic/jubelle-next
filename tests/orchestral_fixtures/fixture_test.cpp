#include "fixture.h"
#include "jubelle/core/hash.h"
#include <chrono>
#include <cstdlib>
#include <iostream>

using namespace dot_orch;

TEST_CASE("SPEC-900-R-22 R-23 R-24 SPEC-001-R-208 supplemental deterministic orchestra scale fixture", "[fixture][performance]") {
    const unsigned periods = std::getenv("JUBELLE_DOT_ORCH_FULL") ? 10U : 1U;
    const auto start = std::chrono::steady_clock::now();
    auto fixture = generate(periods);
    const auto elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    const auto& score = fixture.score;
    CHECK(score.children(Id(), Slot::score_players).size() == 48);
    CHECK(score.children(fixture.flow, Slot::flow_bars).size() == 24 * periods);
    CHECK(score.children(fixture.flow, Slot::flow_staff_timelines).size() == 48);
    CHECK(score.children(fixture.flow, Slot::flow_meter_changes).size() == 3 * periods);
    CHECK(score.children(fixture.flow, Slot::flow_key_changes).size() == 3 * periods);
    CHECK(score.children(fixture.flow, Slot::flow_tempo_marks).size() == 3 * periods);
    const auto map = BarMap::build(score, fixture.flow).value();
    CHECK(map.length() == rat(20 * periods));
    std::size_t events = 0, rests = 0, notes = 0, voices = 0, cells = 0;
    score.for_each_object([&](const auto& o) {
        if (o.template holds<EventData>()) {
            ++events;
            if (o.template get<EventData>().variant == EventVariant::rest) ++rests;
        } else if (o.template holds<NoteData>()) ++notes;
        else if (o.template holds<VoiceData>()) ++voices;
        else if (o.template holds<CellData>()) ++cells;
    });
    // Independently derived per 24-bar cycle: 8 bars of each meter;
    // 160 eighth events/staff, 128 attacks/staff, 16 octave-doubled staves,
    // 12 second voices each with 80 quarter attacks.
    CHECK(events == 8640 * periods);
    CHECK(rests == 1536 * periods);
    CHECK(notes == 9152 * periods);
    CHECK(voices == 1440 * periods);
    CHECK(cells == 1152 * periods);
    REQUIRE(validate_complete(score).has_value());
    const auto first_dump = dump(score);
    auto repeated = generate(periods);
    CHECK(dump(repeated.score) == first_dump);
    // Short and long documents deliberately allocate different IDs. Compare
    // musical values by the stable staff/bar/voice/event coordinate instead.
    const auto prefix = periods == 1 ? generate(2) : generate(1);
    const auto lhs = score.children(fixture.flow, Slot::flow_staff_timelines);
    const auto rhs = prefix.score.children(prefix.flow, Slot::flow_staff_timelines);
    for (std::size_t s = 0; s < lhs.size(); ++s) {
        const auto lc = score.children(lhs[s], Slot::timeline_cells);
        const auto rc = prefix.score.children(rhs[s], Slot::timeline_cells);
        for (std::size_t b = 0; b < period; ++b) {
            const auto lv = score.children(lc[b], Slot::cell_voices);
            const auto rv = prefix.score.children(rc[b], Slot::cell_voices);
            REQUIRE(lv.size() == rv.size());
            for (std::size_t v = 0; v < lv.size(); ++v) {
                const auto le = score.children(lv[v], Slot::voice_items);
                const auto re = prefix.score.children(rv[v], Slot::voice_items);
                REQUIRE(le.size() == re.size());
                for (std::size_t e = 0; e < le.size(); ++e) {
                    const auto a = score.find(le[e])->get<EventData>();
                    const auto z = prefix.score.find(re[e])->get<EventData>();
                    CHECK(a.variant == z.variant);
                    CHECK(a.value == z.value);
                    REQUIRE(a.notes.size() == z.notes.size());
                    for (std::size_t n = 0; n < a.notes.size(); ++n) {
                        CHECK(score.find(a.notes[n])->get<NoteData>().pitch ==
                              prefix.score.find(z.notes[n])->get<NoteData>().pitch);
                    }
                }
            }
        }
    }
    std::cout << "DOT-ORCH-SCALE-v1: " << 24 * periods << " bars, " << events << " events, " << notes
              << " notes, " << elapsed << " s generation, " << first_dump.size() << " canonical bytes, FNV-1a "
              << std::hex << jubelle::core::fnv1a64(first_dump) << std::dec << '\n';
}
