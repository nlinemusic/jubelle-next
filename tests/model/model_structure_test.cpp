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
    Meter meter;
    MeterGroup group;
    group.numerators = group.numerators.push_back(4).value();
    meter.groups = meter.groups.push_back(group).value();
    for (int beat_index = 0; beat_index < 4; ++beat_index)
        meter.beat_grouping = meter.beat_grouping.push_back(Rational::make(1, 4).value()).value();
    MeterChange change; change.bar_id = bar.id; change.meter = meter;
    flow.meter_map = flow.meter_map.push_back(change).value();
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
    flow.participating_players = flow.participating_players.push_back(player.id).value();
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

TEST_CASE("SPEC-001-INV-007 mirror staff source must be a non-mirror staff of the same instrument", "[model][invariants]") {
    auto score = valid_minimal_score();
    Player player;
    Instrument instrument;
    Staff source;
    auto source_id = score.id_allocator.allocate();
    REQUIRE(source_id);
    source.id = source_id.value();
    Staff mirror;
    auto mirror_id = score.id_allocator.allocate();
    REQUIRE(mirror_id);
    mirror.id = mirror_id.value();
    mirror.mirror = true;
    mirror.mirror_source_staff = source.id;
    auto staves = instrument.staves.push_back(source);
    REQUIRE(staves);
    staves = staves->push_back(mirror);
    REQUIRE(staves);
    instrument.staves = std::move(staves).value();
    auto instrument_id = score.id_allocator.allocate();
    REQUIRE(instrument_id);
    instrument.id = instrument_id.value();
    player.instruments = player.instruments.push_back(instrument).value();
    auto player_id = score.id_allocator.allocate();
    REQUIRE(player_id);
    player.id = player_id.value();
    score.players = score.players.push_back(player).value();
    CHECK(validate_score_structure(score));

    auto other_instrument = Instrument{};
    auto other_staff_id = score.id_allocator.allocate();
    REQUIRE(other_staff_id);
    Staff other_staff;
    other_staff.id = other_staff_id.value();
    other_instrument.staves = other_instrument.staves.push_back(other_staff).value();
    other_instrument.id = score.id_allocator.allocate().value();
    auto altered_player = score.players[0];
    altered_player.instruments = altered_player.instruments.push_back(other_instrument).value();
    score.players = score.players.set(0, altered_player).value();
    auto altered_instrument = score.players[0].instruments[0];
    auto altered_staves = altered_instrument.staves;
    auto bad_mirror = altered_staves[1];
    bad_mirror.mirror_source_staff = other_staff_id.value();
    altered_staves = altered_staves.set(1, bad_mirror).value();
    altered_instrument.staves = altered_staves;
    altered_player.instruments = altered_player.instruments.set(0, altered_instrument).value();
    score.players = score.players.set(0, altered_player).value();
    CHECK_FALSE(validate_score_structure(score));
}

TEST_CASE("SPEC-001-INV-022 duplicate voice numbers in one cell are rejected", "[model][invariants]") {
    auto score = valid_minimal_score();
    Player player;
    Instrument instrument;
    Staff staff;
    staff.id = score.id_allocator.allocate().value();
    instrument.id = score.id_allocator.allocate().value();
    instrument.staves = instrument.staves.push_back(staff).value();
    player.id = score.id_allocator.allocate().value();
    player.instruments = player.instruments.push_back(instrument).value();
    score.players = score.players.push_back(player).value();

    auto flow = score.flows[0];
    flow.participating_players = flow.participating_players.push_back(player.id).value();
    auto bar = flow.bars[0];
    Event rest;
    rest.id = score.id_allocator.allocate().value();
    rest.kind = EventKind::rest;
    rest.is_bar_rest = true;
    auto items = core::PersistentVector<Event>{}.push_back(rest).value();
    Voice first; first.number = 1; first.items = items;
    Voice duplicate; duplicate.number = 1; duplicate.items = items;
    auto voices = core::PersistentVector<Voice>{}.push_back(first).value();
    voices = voices.push_back(duplicate).value();
    Cell cell; cell.staff_id = staff.id; cell.bar_id = bar.id;
    cell.voices = voices;
    flow.cells = flow.cells.push_back(cell).value();
    score.flows = score.flows.set(0, flow).value();
    CHECK_FALSE(validate_score_structure(score));
}


TEST_CASE("SPEC-001-R-015 adding an instrument assigns fresh IDs and preserves the prior snapshot", "[model][instruments]") {
    auto score = make_score({21, 22});
    REQUIRE(score);
    Player player;
    Instrument first;
    Staff staff;
    first.staves = first.staves.push_back(staff).value();
    player.instruments = player.instruments.push_back(first).value();
    auto with_player = add_player(score.value(), player);
    REQUIRE(with_player);
    Instrument second;
    Staff second_staff;
    second.staves = second.staves.push_back(second_staff).value();
    const auto updated = add_instrument(with_player.value(), with_player->players[0].id, second);
    REQUIRE(updated);
    CHECK(with_player->players[0].instruments.size() == 1);
    REQUIRE(updated->players[0].instruments.size() == 2);
    CHECK(updated->players[0].instruments[1].id.is_valid());
    CHECK(updated->players[0].instruments[1].staves[0].id.is_valid());
    CHECK(validate_score_structure(updated.value()));
}

TEST_CASE("SPEC-001-INV-001 and INV-014 adding a cell allocates event IDs and checks bar duration", "[model][cells]") {
    auto score = make_score({23, 24});
    REQUIRE(score);
    Player player;
    Instrument instrument;
    Staff staff;
    instrument.staves = instrument.staves.push_back(staff).value();
    player.instruments = player.instruments.push_back(instrument).value();
    auto with_player = add_player(score.value(), player);
    REQUIRE(with_player);
    auto working = with_player.value();
    auto flow = working.flows[0];
    flow.participating_players = flow.participating_players.push_back(working.players[0].id).value();
    working.flows = working.flows.set(0, flow).value();
    Cell cell;
    cell.staff_id = working.players[0].instruments[0].staves[0].id;
    cell.bar_id = flow.bars[0].id;
    Event rest; rest.kind = EventKind::rest; rest.is_bar_rest = true;
    Voice voice; voice.number = 1;
    voice.items = voice.items.push_back(rest).value();
    cell.voices = cell.voices.push_back(voice).value();
    const auto updated = add_cell(working, flow.id, cell);
    REQUIRE(updated);
    CHECK(working.flows[0].cells.empty());
    REQUIRE(updated->flows[0].cells.size() == 1);
    CHECK(updated->flows[0].cells[0].voices[0].items[0].id.is_valid());
    CHECK(validate_score_structure(updated.value()));
}

TEST_CASE("SPEC-001-INV-014 ReplaceItems rejects a voice whose duration no longer fills its bar", "[model][cells]") {
    auto score = make_score({25, 26});
    REQUIRE(score);
    Player player;
    Instrument instrument;
    Staff staff;
    instrument.staves = instrument.staves.push_back(staff).value();
    player.instruments = player.instruments.push_back(instrument).value();
    auto with_player = add_player(score.value(), player);
    REQUIRE(with_player);
    auto working = with_player.value();
    auto flow = working.flows[0];
    flow.participating_players = flow.participating_players.push_back(working.players[0].id).value();
    working.flows = working.flows.set(0, flow).value();
    Cell cell;
    cell.staff_id = working.players[0].instruments[0].staves[0].id;
    cell.bar_id = flow.bars[0].id;
    Event rest; rest.kind = EventKind::rest; rest.is_bar_rest = true;
    Voice voice; voice.number = 1;
    voice.items = voice.items.push_back(rest).value();
    cell.voices = cell.voices.push_back(voice).value();
    working = add_cell(working, flow.id, cell).value();
    auto altered = working.flows[0].cells[0].voices[0].items[0];
    altered.is_bar_rest = false;
    altered.notated_value = core::NotatedValue::make(core::BaseValue::half, 0).value();
    auto replacement = core::PersistentVector<Event>{}.push_back(altered).value();
    const auto failed = replace_voice_items(working, flow.id, cell.staff_id, cell.bar_id, 1, replacement);
    CHECK_FALSE(failed);
    CHECK(working.flows[0].cells[0].voices[0].items[0].is_bar_rest);
}

TEST_CASE("SPEC-001-R-156 removing a player removes owned cells and participation without changing old snapshots", "[model][players]") {
    auto score = make_score({27, 28});
    REQUIRE(score);
    Player player;
    Instrument instrument;
    Staff staff;
    instrument.staves = instrument.staves.push_back(staff).value();
    player.instruments = player.instruments.push_back(instrument).value();
    auto with_player = add_player(score.value(), player);
    REQUIRE(with_player);
    auto working = with_player.value();
    auto flow = working.flows[0];
    flow.participating_players = flow.participating_players.push_back(working.players[0].id).value();
    working.flows = working.flows.set(0, flow).value();
    Cell cell; cell.staff_id = working.players[0].instruments[0].staves[0].id;
    cell.bar_id = flow.bars[0].id;
    Event rest; rest.kind = EventKind::rest; rest.is_bar_rest = true;
    Voice voice; voice.items = voice.items.push_back(rest).value();
    cell.voices = cell.voices.push_back(voice).value();
    working = add_cell(working, flow.id, cell).value();
    const auto removed = remove_player(working, working.players[0].id);
    REQUIRE(removed);
    CHECK(removed->players.empty());
    CHECK(removed->flows[0].cells.empty());
    CHECK(removed->flows[0].participating_players.empty());
    CHECK(working.players.size() == 1);
    CHECK(working.flows[0].cells.size() == 1);
}


TEST_CASE("SPEC-001-R-032 meter duration is exact and beat grouping is checked", "[model][time]") {
    Meter meter;
    MeterGroup group;
    group.numerators = group.numerators.push_back(6).value();
    group.denominator = 8;
    meter.groups = meter.groups.push_back(group).value();
    meter.beat_grouping = meter.beat_grouping.push_back(Rational::make(3, 8).value()).value();
    meter.beat_grouping = meter.beat_grouping.push_back(Rational::make(3, 8).value()).value();
    const auto duration = meter_bar_duration(meter);
    REQUIRE(duration);
    CHECK(duration.value() == Rational::make(3, 4).value());
    meter.beat_grouping = meter.beat_grouping.push_back(Rational::make(1, 8).value()).value();
    CHECK_FALSE(meter_bar_duration(meter));
}

TEST_CASE("SPEC-001-R-038 positions enforce bar bounds and grace-slot direction", "[model][time]") {
    auto score = make_score({31, 32});
    REQUIRE(score);
    const auto& flow = score->flows[0];
    const auto bar = flow.bars[0];
    const auto start = Position::make(bar.id, Rational{}, 0, bar.actual_duration,
                                      core::EndOfBar::not_allowed);
    REQUIRE(start);
    CHECK(validate_position(flow, start.value()));
    const auto end = Position::make(bar.id, bar.actual_duration, 0, bar.actual_duration,
                                    core::EndOfBar::allowed);
    REQUIRE(end);
    CHECK(validate_position(flow, end.value(), true));
    CHECK_FALSE(validate_position(flow, end.value()));
    CHECK_FALSE(Position::make(bar.id, Rational::integer(2), 0, bar.actual_duration,
                               core::EndOfBar::not_allowed));
    CHECK_FALSE(Position::make(bar.id, Rational{}, 1, bar.actual_duration,
                               core::EndOfBar::not_allowed));
}


TEST_CASE("SPEC-001-R-010 and R-012 adding a flow creates an independently identified, valid movement", "[model][flows]") {
    auto score = make_score({41, 42});
    REQUIRE(score);
    FlowHeader header;
    header.title = "Second movement";
    header.number = 2;
    const auto updated = add_flow(score.value(), header);
    REQUIRE(updated);
    CHECK(score->flows.size() == 1);
    REQUIRE(updated->flows.size() == 2);
    CHECK(updated->flows[1].header.title == "Second movement");
    CHECK(updated->flows[1].bars.size() == 1);
    CHECK(updated->flows[1].meter_map.size() == 1);
    CHECK(updated->flows[0].id != updated->flows[1].id);
    CHECK(validate_score_structure(updated.value()));
}

TEST_CASE("SPEC-001-R-015 removing an instrument deletes its staff cells but preserves the player", "[model][instruments]") {
    auto score = make_score({43, 44});
    REQUIRE(score);
    Player player;
    Instrument first, second;
    Staff a, b;
    first.staves = first.staves.push_back(a).value();
    second.staves = second.staves.push_back(b).value();
    player.instruments = player.instruments.push_back(first).value();
    player.instruments = player.instruments.push_back(second).value();
    auto with_player = add_player(score.value(), player);
    REQUIRE(with_player);
    const auto& stored = with_player->players[0];
    const auto result = remove_instrument(with_player.value(), stored.id, stored.instruments[0].id);
    REQUIRE(result);
    CHECK(result->players.size() == 1);
    CHECK(result->players[0].instruments.size() == 1);
    CHECK(result->players[0].instruments[0].id == stored.instruments[1].id);
    CHECK(with_player->players[0].instruments.size() == 2);
    CHECK_FALSE(remove_instrument(result.value(), result->players[0].id,
                                  result->players[0].instruments[0].id));
}


TEST_CASE("SPEC-001-INV-008 flow participation rejects duplicate, unknown and cell-orphaning players", "[model][flows]") {
    auto score = make_score({51, 52});
    REQUIRE(score);
    Player player;
    Instrument instrument;
    Staff staff;
    instrument.staves = instrument.staves.push_back(staff).value();
    player.instruments = player.instruments.push_back(instrument).value();
    auto with_player = add_player(score.value(), player);
    REQUIRE(with_player);
    const auto flow_id = with_player->flows[0].id;
    const auto player_id = with_player->players[0].id;
    auto participants = core::PersistentVector<Id>{}.push_back(player_id).value();
    participants = participants.push_back(player_id).value();
    CHECK_FALSE(set_flow_participation(with_player.value(), flow_id, participants));
    auto valid_participants = core::PersistentVector<Id>{}.push_back(player_id).value();
    const auto included = set_flow_participation(with_player.value(), flow_id, valid_participants);
    REQUIRE(included);
    CHECK(included->flows[0].participating_players.size() == 1);
    const auto all_tacet = set_flow_participation(included.value(), flow_id, {});
    REQUIRE(all_tacet);
    CHECK(all_tacet->flows[0].participating_players.empty());
}

TEST_CASE("SPEC-001-INV-008 a cell cannot belong to a tacet player's staff", "[model][flows]") {
    auto score = make_score({53, 54});
    REQUIRE(score);
    Player player;
    Instrument instrument;
    Staff staff;
    instrument.staves = instrument.staves.push_back(staff).value();
    player.instruments = player.instruments.push_back(instrument).value();
    auto with_player = add_player(score.value(), player);
    REQUIRE(with_player);
    Cell cell;
    cell.staff_id = with_player->players[0].instruments[0].staves[0].id;
    cell.bar_id = with_player->flows[0].bars[0].id;
    Voice voice;
    Event rest; rest.kind = EventKind::rest; rest.is_bar_rest = true;
    voice.items = voice.items.push_back(rest).value();
    cell.voices = cell.voices.push_back(voice).value();
    CHECK_FALSE(add_cell(with_player.value(), with_player->flows[0].id, cell));
}


TEST_CASE("SPEC-001-INV-021 event staff shifts must target a staff of the same instrument", "[model][invariants]") {
    auto score = make_score({61, 62});
    REQUIRE(score);
    Player player;
    Instrument instrument;
    Staff upper, lower;
    instrument.staves = instrument.staves.push_back(upper).value();
    instrument.staves = instrument.staves.push_back(lower).value();
    player.instruments = player.instruments.push_back(instrument).value();
    auto with_player = add_player(score.value(), player);
    REQUIRE(with_player);
    auto working = with_player.value();
    auto flow = working.flows[0];
    flow.participating_players = flow.participating_players.push_back(working.players[0].id).value();
    working.flows = working.flows.set(0, flow).value();
    Cell cell;
    cell.staff_id = working.players[0].instruments[0].staves[0].id;
    cell.bar_id = flow.bars[0].id;
    Event rest; rest.kind = EventKind::rest; rest.is_bar_rest = true; rest.staff_shift = 1;
    Voice voice; voice.items = voice.items.push_back(rest).value();
    cell.voices = cell.voices.push_back(voice).value();
    const auto valid = add_cell(working, flow.id, cell);
    REQUIRE(valid);
    auto invalid_event = valid->flows[0].cells[0].voices[0].items[0];
    invalid_event.staff_shift = 2;
    auto invalid_items = core::PersistentVector<Event>{}.push_back(invalid_event).value();
    CHECK_FALSE(replace_voice_items(valid.value(), flow.id, cell.staff_id, cell.bar_id, 1, invalid_items));
}

TEST_CASE("SPEC-001-INV-025 note tuning offsets stay within the specified cents range", "[model][invariants]") {
    auto score = make_score({63, 64});
    REQUIRE(score);
    Player player;
    Instrument instrument;
    Staff staff;
    instrument.staves = instrument.staves.push_back(staff).value();
    player.instruments = player.instruments.push_back(instrument).value();
    auto with_player = add_player(score.value(), player);
    REQUIRE(with_player);
    auto working = with_player.value();
    auto flow = working.flows[0];
    flow.participating_players = flow.participating_players.push_back(working.players[0].id).value();
    working.flows = working.flows.set(0, flow).value();
    Cell cell;
    cell.staff_id = working.players[0].instruments[0].staves[0].id;
    cell.bar_id = flow.bars[0].id;
    Event chord; chord.kind = EventKind::chord;
    Note note;
    note.concert_pitch = SpelledPitch::make(PitchLetter::C, Rational{}, 4).value();
    note.tuning_offset_cents = Rational::integer(101);
    chord.notes = chord.notes.push_back(note).value();
    chord.notated_value = core::NotatedValue::make(core::BaseValue::whole, 0).value();
    Voice voice; voice.items = voice.items.push_back(chord).value();
    cell.voices = cell.voices.push_back(voice).value();
    CHECK_FALSE(add_cell(working, flow.id, cell));
}


TEST_CASE("SPEC-001-INV-002 a staff/bar pair has at most one cell in a flow", "[model][invariants]") {
    auto score = make_score({71, 72});
    REQUIRE(score);
    Player player;
    Instrument instrument;
    Staff staff;
    instrument.staves = instrument.staves.push_back(staff).value();
    player.instruments = player.instruments.push_back(instrument).value();
    auto with_player = add_player(score.value(), player);
    REQUIRE(with_player);
    auto working = with_player.value();
    auto flow = working.flows[0];
    flow.participating_players = flow.participating_players.push_back(working.players[0].id).value();
    Cell cell;
    cell.staff_id = working.players[0].instruments[0].staves[0].id;
    cell.bar_id = flow.bars[0].id;
    Event rest; rest.kind = EventKind::rest; rest.is_bar_rest = true;
    Voice voice; voice.items = voice.items.push_back(rest).value();
    cell.voices = cell.voices.push_back(voice).value();
    flow.cells = flow.cells.push_back(cell).value();
    flow.cells = flow.cells.push_back(cell).value();
    working.flows = working.flows.set(0, flow).value();
    CHECK_FALSE(validate_score_structure(working));
}


TEST_CASE("SPEC-001-INV-007 adding an instrument tree remaps mirror source IDs", "[model][instruments]") {
    auto score = make_score({81, 82});
    REQUIRE(score);
    Player player;
    Instrument instrument;
    Staff source, mirror;
    source.id = score->id_allocator.allocate().value();
    mirror.id = score->id_allocator.allocate().value();
    mirror.mirror = true;
    mirror.mirror_source_staff = source.id;
    instrument.staves = instrument.staves.push_back(source).value();
    instrument.staves = instrument.staves.push_back(mirror).value();
    player.instruments = player.instruments.push_back(instrument).value();
    const auto updated = add_player(score.value(), player);
    REQUIRE(updated);
    const auto& stored = updated->players[0].instruments[0].staves;
    CHECK(stored[0].id != source.id);
    CHECK(stored[1].mirror_source_staff == stored[0].id);
    CHECK(validate_score_structure(updated.value()));
}


TEST_CASE("SPEC-001-R-168 AllocateIds advances only the immutable allocator state", "[model][ids]") {
    auto score = make_score({91, 92});
    REQUIRE(score);
    const auto old_next = score->id_allocator.next_value();
    const auto reservation = allocate_ids(score.value(), 3);
    REQUIRE(reservation);
    CHECK(score->id_allocator.next_value() == old_next);
    CHECK(reservation->score.id_allocator.next_value() == old_next + 3);
    REQUIRE(reservation->ids.size() == 3);
    CHECK(reservation->ids[0].value() == old_next);
    CHECK(reservation->ids[1].value() == old_next + 1);
    CHECK(reservation->ids[2].value() == old_next + 2);
    CHECK(validate_score_structure(reservation->score));
}


TEST_CASE("SPEC-001-R-033 meter changes are ordered and preserve exact bar duration", "[model][time]") {
    auto score = make_score({101, 102});
    REQUIRE(score);
    auto with_bar = append_bar(score.value(), score->flows[0].id, Rational::integer(1));
    REQUIRE(with_bar);
    Meter two_two;
    MeterGroup group;
    group.numerators = group.numerators.push_back(2).value();
    group.denominator = 2;
    two_two.groups = two_two.groups.push_back(group).value();
    two_two.beat_grouping = two_two.beat_grouping.push_back(Rational::make(1, 2).value()).value();
    two_two.beat_grouping = two_two.beat_grouping.push_back(Rational::make(1, 2).value()).value();
    const auto updated = set_meter_at_bar(with_bar.value(), with_bar->flows[0].id,
                                          with_bar->flows[0].bars[1].id, two_two);
    REQUIRE(updated);
    REQUIRE(updated->flows[0].meter_map.size() == 2);
    CHECK(updated->flows[0].meter_map[1].bar_id == updated->flows[0].bars[1].id);
    CHECK(validate_score_structure(updated.value()));
    Meter three_four;
    MeterGroup three;
    three.numerators = three.numerators.push_back(3).value();
    three.denominator = 4;
    three_four.groups = three_four.groups.push_back(three).value();
    three_four.beat_grouping = three_four.beat_grouping.push_back(Rational::make(1, 4).value()).value();
    three_four.beat_grouping = three_four.beat_grouping.push_back(Rational::make(1, 4).value()).value();
    three_four.beat_grouping = three_four.beat_grouping.push_back(Rational::make(1, 4).value()).value();
    CHECK_FALSE(set_meter_at_bar(updated.value(), updated->flows[0].id,
                                 updated->flows[0].bars[1].id, three_four));
}


TEST_CASE("SPEC-001-R-025 and R-026 drum-kit components and variants resolve for unpitched notes", "[model][percussion]") {
    auto score = make_score({111, 112});
    REQUIRE(score);
    auto working = score.value();
    DrumKit kit;
    kit.id = working.id_allocator.allocate().value();
    kit.name = "Test kit";
    DrumKitComponent kick;
    kick.id = working.id_allocator.allocate().value();
    kick.name = "Bass drum";
    kick.stem_export_category = "kick";
    kick.midi_note_number = 36;
    DrumKitComponentVariant variant;
    variant.name = "soft";
    variant.midi_note_number = 35;
    kick.variants = kick.variants.push_back(variant).value();
    kit.components = kit.components.push_back(kick).value();
    working.drum_kits = working.drum_kits.push_back(kit).value();
    Player player;
    Instrument instrument;
    instrument.drum_kit_id = kit.id;
    Staff staff; staff.kind = StaffKind::percussion; staff.line_count = 1;
    instrument.staves = instrument.staves.push_back(staff).value();
    player.instruments = player.instruments.push_back(instrument).value();
    auto with_player = add_player(working, player);
    REQUIRE(with_player);
    auto score_with_player = with_player.value();
    auto flow = score_with_player.flows[0];
    flow.participating_players = flow.participating_players.push_back(score_with_player.players[0].id).value();
    score_with_player.flows = score_with_player.flows.set(0, flow).value();
    Cell cell;
    cell.staff_id = score_with_player.players[0].instruments[0].staves[0].id;
    cell.bar_id = flow.bars[0].id;
    Event chord; chord.kind = EventKind::chord;
    chord.notated_value = core::NotatedValue::make(core::BaseValue::whole, 0).value();
    Note note; note.pitch_kind = PitchKind::unpitched;
    note.percussion_component = kick.id;
    note.percussion_variant = "soft";
    chord.notes = chord.notes.push_back(note).value();
    Voice voice; voice.items = voice.items.push_back(chord).value();
    cell.voices = cell.voices.push_back(voice).value();
    const auto result = add_cell(score_with_player, flow.id, cell);
    REQUIRE(result);
    CHECK(validate_score_structure(result.value()));
}

TEST_CASE("SPEC-001-R-027 tablature staves must match the referenced tuning's string count", "[model][tablature]") {
    auto score = make_score({113, 114});
    REQUIRE(score);
    auto working = score.value();
    TablatureTuning tuning;
    tuning.id = working.id_allocator.allocate().value();
    tuning.name = "Six string";
    for (int i = 0; i < 6; ++i)
        tuning.strings = tuning.strings.push_back(TablatureString{}).value();
    working.tablature_tunings = working.tablature_tunings.push_back(tuning).value();
    Player player;
    Instrument instrument;
    instrument.tablature_tuning_id = tuning.id;
    Staff staff; staff.kind = StaffKind::tablature; staff.line_count = 5;
    instrument.staves = instrument.staves.push_back(staff).value();
    player.instruments = player.instruments.push_back(instrument).value();
    CHECK_FALSE(add_player(working, player));
    staff.line_count = 6;
    instrument.staves = core::PersistentVector<Staff>{}.push_back(staff).value();
    player.instruments = core::PersistentVector<Instrument>{}.push_back(instrument).value();
    const auto valid = add_player(working, player);
    REQUIRE(valid);
    CHECK(validate_score_structure(valid.value()));
}


TEST_CASE("SPEC-001-R-007 custom metadata fields preserve ordered name/value pairs", "[model][metadata]") {
    ScoreMetadata metadata;
    CustomField first; first.name = "Project"; first.value = "Big Band Suite";
    CustomField second; second.name = "Revision"; second.value = "A";
    metadata.custom_fields = metadata.custom_fields.push_back(first).value();
    metadata.custom_fields = metadata.custom_fields.push_back(second).value();
    REQUIRE(metadata.custom_fields.size() == 2);
    CHECK(metadata.custom_fields[0].name == "Project");
    CHECK(metadata.custom_fields[0].value == "Big Band Suite");
    CHECK(metadata.custom_fields[1].name == "Revision");
    CHECK(metadata.custom_fields[1].value == "A");
}

TEST_CASE("SPEC-001-R-019 adding a staff assigns a fresh ID without changing the old score", "[model][staves]") {
    auto score = make_score({121, 122});
    REQUIRE(score);
    Player player;
    Instrument instrument;
    Staff first;
    instrument.staves = instrument.staves.push_back(first).value();
    player.instruments = player.instruments.push_back(instrument).value();
    auto with_player = add_player(score.value(), player);
    REQUIRE(with_player);
    const auto player_id = with_player->players[0].id;
    const auto instrument_id = with_player->players[0].instruments[0].id;
    Staff second;
    second.kind = StaffKind::standard;
    const auto updated = add_staff(with_player.value(), player_id, instrument_id, second);
    REQUIRE(updated);
    CHECK(with_player->players[0].instruments[0].staves.size() == 1);
    REQUIRE(updated->players[0].instruments[0].staves.size() == 2);
    CHECK(updated->players[0].instruments[0].staves[1].id.is_valid());
    CHECK(updated->players[0].instruments[0].staves[0].id !=
          updated->players[0].instruments[0].staves[1].id);
    CHECK(validate_score_structure(updated.value()));
}


TEST_CASE("SPEC-001-R-025 score library insertion allocates unique drum-kit IDs", "[model][percussion]") {
    auto score = make_score({131, 132});
    REQUIRE(score);
    DrumKit kit;
    DrumKitComponent component;
    component.name = "Snare";
    kit.components = kit.components.push_back(component).value();
    const auto updated = add_drum_kit(score.value(), kit);
    REQUIRE(updated);
    CHECK(score->drum_kits.empty());
    REQUIRE(updated->drum_kits.size() == 1);
    CHECK(updated->drum_kits[0].id.is_valid());
    CHECK(updated->drum_kits[0].components[0].id.is_valid());
    CHECK(updated->drum_kits[0].id != updated->drum_kits[0].components[0].id);
    CHECK(validate_score_structure(updated.value()));
}

TEST_CASE("SPEC-001-R-027 tablature tuning lifecycle preserves snapshots and prevents deleting live references", "[model][tablature]") {
    auto score = make_score({133, 134});
    REQUIRE(score);
    TablatureTuning tuning;
    tuning.name = "Drop D";
    for (int i = 0; i < 6; ++i)
        tuning.strings = tuning.strings.push_back(TablatureString{}).value();
    auto with_tuning = add_tablature_tuning(score.value(), tuning);
    REQUIRE(with_tuning);
    const auto tuning_id = with_tuning->tablature_tunings[0].id;
    CHECK(score->tablature_tunings.empty());
    Player player;
    Instrument instrument;
    instrument.tablature_tuning_id = tuning_id;
    Staff staff; staff.kind = StaffKind::tablature; staff.line_count = 6;
    instrument.staves = instrument.staves.push_back(staff).value();
    player.instruments = player.instruments.push_back(instrument).value();
    auto with_player = add_player(with_tuning.value(), player);
    REQUIRE(with_player);
    CHECK_FALSE(remove_tablature_tuning(with_player.value(), tuning_id));
    const auto without_player = remove_player(with_player.value(), with_player->players[0].id);
    REQUIRE(without_player);
    const auto removed = remove_tablature_tuning(without_player.value(), tuning_id);
    REQUIRE(removed);
    CHECK(removed->tablature_tunings.empty());
}
