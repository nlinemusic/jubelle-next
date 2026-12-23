// Shared test support for the editing engine tests (T-M02-01): a small
// valid score, a document with an editor, a manual clock, and helpers that
// build the edits the tests commit.
#pragma once

#include "jubelle/editing/editor.h"
#include "jubelle/model/dump.h"
#include "jubelle/model/edit.h"
#include "jubelle/model/layouts.h"
#include "jubelle/model/validate.h"

#include <cstdint>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace edtest {

using namespace jubelle::model;
using namespace jubelle::editing;
using jubelle::core::ErrorCode;

struct NullServices final : jubelle::snapshots::Services {
    jubelle::snapshots::Word milliseconds() noexcept override { return 0; }
    void schedule(bool) noexcept override {}
    void cancelJobs() noexcept override {}
    void dropHistory() noexcept override {}
    void infoLongHold(jubelle::snapshots::Word) noexcept override {}
    void chargeHistory(jubelle::snapshots::Word, jubelle::snapshots::Word) noexcept override {}
};

struct ManualClock final : Clock {
    std::int64_t mono = 1'000;
    std::int64_t wall = 1'700'000'000'000;
    std::int64_t monotonic_ms() noexcept override { return mono; }
    std::int64_t wall_ms() noexcept override { return wall; }
    void advance(std::int64_t ms) {
        mono += ms;
        wall += ms;
    }
};

inline void require(bool ok, const char* what) {
    if (!ok) throw std::runtime_error(what);
}

// IDs of the objects in the fixture that the tests edit.
struct FixtureIds {
    Id player, instrument, staff, flow, bar1, bar2, voice, event, note;
};

// A score with one player (one instrument, one staff), one flow of two
// bars, one whole note in bar 1, a full-score layout and a part layout.
inline Score fixture(FixtureIds* ids_out = nullptr) {
    Score score = Score::create(DocumentId::from_random_bytes({})).value();
    auto apply = [&](const Primitive& p) {
        auto next = apply_primitive(score, p);
        require(static_cast<bool>(next), "fixture primitive");
        score = std::move(next).value();
    };
    auto allocate = [&](std::uint64_t n) {
        const Id first = Id::from_value(score.allocator().next_value());
        apply(AllocateIdsPrimitive{n});
        return first;
    };
    auto append = [&](Id parent, Slot slot, ObjectData data) {
        const Id id = allocate(1);
        apply(CreatePrimitive{parent, slot, score.children(parent, slot).size(), {{id, parent, slot, std::move(data)}}});
        return id;
    };
    FixtureIds ids;
    ids.player = allocate(3);
    ids.instrument = Id::from_value(ids.player.value() + 1);
    ids.staff = Id::from_value(ids.player.value() + 2);
    PlayerData player;
    player.name_full = "Oboe";
    player.name_short = "Ob.";
    player.instruments = {ids.instrument};
    InstrumentData instrument;
    instrument.type_id = "test.oboe";
    instrument.name_full = "Oboe";
    instrument.name_short = "Ob.";
    instrument.staves = {ids.staff};
    apply(CreatePrimitive{Id(), Slot::score_players, 0,
                          {{ids.player, Id(), Slot::score_players, player},
                           {ids.instrument, ids.player, Slot::player_instruments, instrument},
                           {ids.staff, ids.instrument, Slot::instrument_staves, StaffData{}}}});
    FlowData flow;
    flow.title = "Movement";
    flow.players = {ids.player};
    ids.flow = append(Id(), Slot::score_flows, flow);
    BarData bar;
    bar.actual_duration = Rational::make(1, 1).value();
    ids.bar1 = append(ids.flow, Slot::flow_bars, bar);
    ids.bar2 = append(ids.flow, Slot::flow_bars, bar);
    const Anchor start{ids.bar1, Rational(), 0};
    Meter common;
    common.groups = {MeterGroup{{4}, 4}};
    append(ids.flow, Slot::flow_meter_changes, MeterChangeData{start, common});
    InstrumentChangeData holding;
    holding.player = ids.player;
    holding.instrument = ids.instrument;
    holding.position = start;
    append(ids.flow, Slot::flow_instrument_changes, holding);
    KeyChangeData key;
    key.position = start;
    append(ids.flow, Slot::flow_key_changes, key);
    TempoMarkData tempo;
    tempo.position = start;
    tempo.bpm = Rational::make(96, 1).value();
    append(ids.flow, Slot::flow_tempo_marks, tempo);
    StaffTimelineData timeline;
    timeline.staff = ids.staff;
    const Id line = append(ids.flow, Slot::flow_staff_timelines, timeline);
    CellData cell;
    cell.bar = ids.bar1;
    const Id cell_id = append(line, Slot::timeline_cells, cell);
    ids.voice = append(cell_id, Slot::cell_voices, VoiceData{});
    ids.event = allocate(2);
    ids.note = Id::from_value(ids.event.value() + 1);
    EventData event;
    event.variant = EventVariant::chord;
    event.value = NoteValue{jubelle::core::BaseValue::whole, 0};
    event.notes = {ids.note};
    NoteData note;
    note.pitch = SpelledPitch::make(Letter::E, Rational(), 4).value();
    apply(CreatePrimitive{ids.voice, Slot::voice_items, 0,
                          {{ids.event, ids.voice, Slot::voice_items, event},
                           {ids.note, ids.event, Slot::event_notes, note}}});
    for (auto kind : {LayoutKind::full_score, LayoutKind::part}) {
        auto plan = plan_create_layout(score, kind, kind == LayoutKind::part ? "Oboe" : "Full score", {ids.player});
        require(static_cast<bool>(plan), "fixture layout");
        for (const auto& p : plan->primitives) apply(p);
    }
    require(static_cast<bool>(validate_document(score)), "fixture valid");
    if (ids_out) *ids_out = ids;
    return score;
}

// One document with its editor.
struct Harness {
    NullServices services;
    ManualClock clock;
    FixtureIds ids;
    Score initial = fixture(&ids);
    std::unique_ptr<ModelDocument> document;
    std::unique_ptr<ModelDocumentPort> port;
    std::unique_ptr<Editor> editor;

    explicit Harness(EditorOptions options = test_options()) {
        document = ModelDocument::create(initial, services).value();
        port = std::make_unique<ModelDocumentPort>(*document);
        editor = std::make_unique<Editor>(*port, clock, options);
    }
    ~Harness() {
        editor.reset();
        port.reset();
        document->close();
        while (document->backlog()) document->collect();
    }
    Harness(const Harness&) = delete;
    Harness& operator=(const Harness&) = delete;

    static EditorOptions test_options() {
        EditorOptions o;
        o.assert_on_move_failure = false;
        o.min_budget = 0;
        return o;
    }

    Score score() { return document->acquire({1, 0})->score; }
    std::string dump() { return dump_of(score()); }
    static std::string dump_of(const Score& s) {
        return canonical_dump(s, CompareAllocator::no, CompareSaveStamps::no).value();
    }

    // Edits -------------------------------------------------------------
    SetPrimitive set_title(const std::string& text) {
        return make_set(score(), Id(), Property::score_title, std::optional<std::string>(text)).value();
    }
    SetPrimitive set_subtitle(const std::string& text) {
        return make_set(score(), Id(), Property::score_subtitle, std::optional<std::string>(text)).value();
    }
    std::vector<Primitive> pitch(Letter letter, int octave) {
        const Score s = score();
        auto items = subtree_of(s, ids.event).value();
        std::get<NoteData>(items.back().data).pitch = SpelledPitch::make(letter, Rational(), octave).value();
        return {make_replace_items(s, ids.voice, {items}).value()};
    }
    std::vector<Primitive> new_layout(const std::string& name) {
        return plan_create_layout(score(), LayoutKind::custom, name, {ids.player}).value().primitives;
    }
    std::vector<Id> layouts() {
        const auto list = score().children(Id(), Slot::score_layouts);
        return {list.begin(), list.end()};
    }

    static CommitRequest request(std::vector<Primitive> primitives, std::string key = "edit") {
        CommitRequest r;
        r.transaction.primitives = std::move(primitives);
        r.name = StepName{std::move(key), {}};
        return r;
    }
    CommitResult commit(std::vector<Primitive> primitives, std::string key = "edit",
                        std::optional<MergeKey> merge = std::nullopt) {
        auto r = request(std::move(primitives), std::move(key));
        r.merge = std::move(merge);
        auto result = editor->commit(std::move(r));
        require(static_cast<bool>(result), "commit");
        return std::move(result).value();
    }
};

} // namespace edtest
