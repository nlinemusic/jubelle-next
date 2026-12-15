#include "jubelle/model/operations.h"

#include <catch2/catch_test_macros.hpp>

using namespace jubelle::model;

namespace {
Score valid_minimal_score() {
    Score score;
    score.document_id = {0x1234, 0x5678};
    auto id = score.id_allocator.allocate();
    REQUIRE(id);
    Bar bar;
    bar.id = id.value();
    auto bars = core::PersistentVector<Bar>{}.push_back(bar);
    REQUIRE(bars);
    Flow flow;
    auto flow_id = score.id_allocator.allocate();
    REQUIRE(flow_id);
    flow.id = flow_id.value();
    flow.bars = std::move(bars).value();
    auto flows = score.flows.push_back(flow);
    REQUIRE(flows);
    score.flows = std::move(flows).value();
    return score;
}
}

TEST_CASE("SPEC-001-INV-001 score object IDs are unique and nonzero", "[model][invariants]") {
    auto score = valid_minimal_score();
    CHECK(validate_score_structure(score));
    auto flow = score.flows[0];
    auto duplicate = flow.bars[0];
    duplicate.id = flow.id;
    auto bars = flow.bars.set(0, duplicate);
    REQUIRE(bars);
    flow.bars = std::move(bars).value();
    auto flows = score.flows.set(0, flow);
    REQUIRE(flows);
    score.flows = std::move(flows).value();
    CHECK_FALSE(validate_score_structure(score));
}

TEST_CASE("SPEC-001-INV-010 every bar has positive actual duration", "[model][invariants]") {
    auto score = valid_minimal_score();
    auto flow = score.flows[0];
    auto bar = flow.bars[0];
    bar.actual_duration = Rational{};
    auto bars = flow.bars.set(0, bar);
    REQUIRE(bars);
    flow.bars = std::move(bars).value();
    auto flows = score.flows.set(0, flow);
    REQUIRE(flows);
    score.flows = std::move(flows).value();
    CHECK_FALSE(validate_score_structure(score));
}

TEST_CASE("SPEC-001-INV-022 voice numbers are in the supported range", "[model][invariants]") {
    auto score = valid_minimal_score();
    Player player;
    auto pid = score.id_allocator.allocate();
    auto iid = score.id_allocator.allocate();
    auto sid = score.id_allocator.allocate();
    auto eid = score.id_allocator.allocate();
    REQUIRE(pid); REQUIRE(iid); REQUIRE(sid); REQUIRE(eid);
    player.id = pid.value();
    Instrument instrument; instrument.id = iid.value();
    Staff staff; staff.id = sid.value();
    auto staves = instrument.staves.push_back(staff); REQUIRE(staves);
    instrument.staves = std::move(staves).value();
    auto instruments = player.instruments.push_back(instrument); REQUIRE(instruments);
    player.instruments = std::move(instruments).value();
    auto players = score.players.push_back(player); REQUIRE(players);
    score.players = std::move(players).value();

    auto flow = score.flows[0];
    auto bar = flow.bars[0];
    bar.actual_duration = Rational::integer(1);
    auto bars = flow.bars.set(0, bar); REQUIRE(bars);
    flow.bars = std::move(bars).value();

    Event rest; rest.id = eid.value(); rest.kind = EventKind::rest;
    rest.is_bar_rest = true;
    auto items = core::PersistentVector<Event>{}.push_back(rest); REQUIRE(items);
    Voice voice; voice.number = 9; voice.items = std::move(items).value();
    auto voices = core::PersistentVector<Voice>{}.push_back(voice); REQUIRE(voices);
    Cell cell; cell.staff_id = sid.value(); cell.bar_id = bar.id; cell.voices = std::move(voices).value();
    auto cells = flow.cells.push_back(cell); REQUIRE(cells);
    flow.cells = std::move(cells).value();
    auto flows = score.flows.set(0, flow); REQUIRE(flows);
    score.flows = std::move(flows).value();
    CHECK_FALSE(validate_score_structure(score));
}

TEST_CASE("SPEC-001-R-006 new score construction requires a document identifier", "[model]") {
    CHECK_FALSE(make_score({}));
    const auto score = make_score({1, 2});
    REQUIRE(score);
    CHECK((score->document_id == DocumentId{1, 2}));
    REQUIRE(score->flows.size() == 1);
    CHECK(score->flows[0].bars.size() == 1);
    CHECK(validate_score_structure(score.value()));
}

TEST_CASE("SPEC-001-R-156 adding a player allocates fresh hierarchical IDs", "[model][ids]") {
    auto score = make_score({9, 10});
    REQUIRE(score);
    Player player;
    player.full_name = "Trumpet 1";
    Instrument instrument;
    instrument.catalogue_type = "brass.trumpet.bflat";
    instrument.full_name = "B-flat Trumpet";
    Staff staff;
    auto staves = instrument.staves.push_back(staff);
    REQUIRE(staves);
    instrument.staves = std::move(staves).value();
    auto instruments = player.instruments.push_back(instrument);
    REQUIRE(instruments);
    player.instruments = std::move(instruments).value();

    const auto updated = add_player(score.value(), player);
    REQUIRE(updated);
    CHECK(score->players.empty());
    REQUIRE(updated->players.size() == 1);
    const auto& stored = updated->players[0];
    CHECK(stored.id.is_valid());
    CHECK(stored.instruments[0].id.is_valid());
    CHECK(stored.instruments[0].staves[0].id.is_valid());
    CHECK(stored.id != stored.instruments[0].id);
    CHECK(stored.instruments[0].id != stored.instruments[0].staves[0].id);
    CHECK(validate_score_structure(updated.value()));
}

TEST_CASE("SPEC-001-R-028 appending a bar preserves prior score snapshots", "[model][bars]") {
    const auto score = make_score({11, 12});
    REQUIRE(score);
    const auto flow_id = score->flows[0].id;
    const auto updated = append_bar(score.value(), flow_id, Rational::make(1, 2).value(), true);
    REQUIRE(updated);
    CHECK(score->flows[0].bars.size() == 1);
    REQUIRE(updated->flows[0].bars.size() == 2);
    CHECK(updated->flows[0].bars[0].id == score->flows[0].bars[0].id);
    CHECK(updated->flows[0].bars[1].id.is_valid());
    CHECK(validate_score_structure(updated.value()));
}
