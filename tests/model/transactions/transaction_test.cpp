#include "jubelle/model/transaction.h"
#include "jubelle/model/layouts.h"
#include "jubelle/model/validate.h"
#include "jubelle/model/dump.h"

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <thread>

using namespace jubelle::model;
using jubelle::core::ErrorCode;
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "Check failed at %d: %s\n", __LINE__, #x); std::abort(); } } while (false)

struct Services final : jubelle::snapshots::Services {
    jubelle::snapshots::Word milliseconds() noexcept override { return 0; }
    void schedule(bool) noexcept override {}
    void cancelJobs() noexcept override {}
    void dropHistory() noexcept override {}
    void infoLongHold(jubelle::snapshots::Word) noexcept override {}
    void chargeHistory(jubelle::snapshots::Word, jubelle::snapshots::Word) noexcept override {}
};

Score fixture() {
    auto score = Score::create(DocumentId::from_random_bytes({})).value();
    auto plan = plan_create_layout(score, LayoutKind::full_score, "Full score", {});
    CHECK(plan);
    auto valid = apply_all(score, plan->primitives);
    CHECK(valid);
    auto issues = find_document_violations(*valid);
    CHECK(issues);
    for (const auto& i : *issues)
        std::fprintf(stderr, "Invariant: %.*s\n", static_cast<int>(i.invariant.view().size()), i.invariant.view().data());
    CHECK(issues->empty());
    return std::move(valid).value();
}
SetPrimitive title(const Score& score, const char* text) {
    return make_set(score, Id(), Property::score_title, std::optional<std::string>(text)).value();
}
SetPrimitive subtitle(const Score& score, const char* text) {
    return make_set(score, Id(), Property::score_subtitle, std::optional<std::string>(text)).value();
}
void test_transaction() {
    Services services;
    Score start = fixture();
    auto result = ModelDocument::create(start, services);
    CHECK(result);
    auto doc = std::move(result).value();
    auto queue1 = doc->subscribe().value();
    auto queue2 = doc->subscribe().value();
    auto original = doc->acquire({0, 1});
    CHECK(original && original->number == 0);
    // R-170, R-179, R-173: failure late in a composite leaves allocator,
    // revision, canonical dump and notifications unchanged.
    auto invalid = title(start, "bad");
    invalid.old_value = std::optional<std::string>("wrong");
    auto rejected = doc->submit({0, false, false, 0, "invalid",
                                {AllocateIdsPrimitive{3}, title(start, "partial"), invalid}});
    CHECK(!rejected && rejected.error().code() == ErrorCode::model_precondition);
    CHECK(doc->acquire({1, 1})->score == start);
    CHECK(!queue1->take() && !queue2->take());
    CHECK(doc->acquire({1, 1})->number == 0);

    // R-171, R-172, R-176, R-177, R-182: composite, summary, immutable
    // snapshots, FIFO independently for two subscribers, undo and redo.
    auto committed = doc->submit({0, false, false, 0, "Edit metadata",
                                 {title(start, "One"), subtitle(start, "Two")}});
    CHECK(committed && (*committed)->before == 0 && (*committed)->after == 1);
    CHECK((*committed)->undoable && (*committed)->label == "Edit metadata");
    CHECK((*committed)->summary.metadata && (*committed)->summary.all_layouts);
    CHECK((*committed)->summary.objects.size() == 1);
    CHECK((*committed)->summary.objects[0].properties.size() == 2);
    auto edited = doc->acquire({0, 1});
    CHECK(edited->number == 1 && edited->score.metadata().title == "One");
    CHECK(original->score == start);
    CHECK(doc->undo(**committed));
    CHECK(canonically_equal(doc->acquire({1, 1})->score, start, CompareAllocator::no, CompareSaveStamps::no));
    CHECK(doc->redo(**committed));
    CHECK(doc->acquire({1, 1})->score == edited->score);
    for (std::uint64_t r = 1; r <= 3; ++r) {
        auto n1 = queue1->take();
        auto n2 = queue2->take();
        CHECK(n1 && n2 && n1->number == r && n2->number == r);
        CHECK(n1->change == n2->change && n1->change->after == r);
    }
    CHECK(!queue1->take() && !queue2->take());

    // R-175: stale rejection, successful non-conflicting rebase,
    // conflicting rebase rejected without a publication.
    auto stale = doc->submit({0, false, true, 0, "stale", {title(start, "No")}});
    CHECK(!stale && stale.error().code() == ErrorCode::model_stale);
    auto old = doc->acquire({0, 1});
    CHECK(doc->submit({old->number, false, false, 0, "new title", {title(old->score, "Three")}}));
    auto rebase = doc->submit({old->number, true, true, 0, "new subtitle", {subtitle(old->score, "Four")}});
    CHECK(rebase && (*rebase)->before == 4 && (*rebase)->after == 5);
    auto conflict = doc->submit({old->number, true, true, 0, "conflict", {title(old->score, "No")}});
    CHECK(!conflict && conflict.error().code() == ErrorCode::model_stale);
    CHECK(doc->acquire({1, 1})->number == 5);

    // R-175: provisional IDs map in owner and child lists, and Set targets.
    auto before = doc->acquire({0, 1});
    Id local = provisional_id(0), child = provisional_id(1);
    LayoutData layout;
    layout.name = "Custom";
    layout.kind = LayoutKind::custom;
    layout.condensing_settings = {child};
    CreatePrimitive create{Id(), Slot::score_layouts, before->score.children(Id(), Slot::score_layouts).size(),
        {{local, Id(), Slot::score_layouts, layout},
         {child, local, Slot::layout_condensing_settings, CondensingSettingsData{}}}};
    SetPrimitive rename{local, Property::layout_name, std::string("Custom"), std::string("Custom 2")};
    auto made = doc->submit({before->number, true, true, 2, "new layout", {create, rename}});
    CHECK(made);
    auto after = doc->acquire({1, 1});
    const auto actual = Id::from_value(before->score.allocator().next_value());
    CHECK(after->score.find(actual) && !after->score.find(local));
    CHECK(std::get<LayoutData>(after->score.find(actual)->data).name == "Custom 2");
    CHECK((*made)->summary.objects.size() >= 2);
    CHECK(doc->undo(**made));
    auto undone = doc->acquire({1, 1});
    CHECK(undone->score.allocator().next_value() == after->score.allocator().next_value());
    CHECK(canonically_equal(undone->score, before->score, CompareAllocator::no, CompareSaveStamps::no));
    // Ordinary creation may not resurrect a formerly used identity.
    const auto& original_create = (*made)->primitives[1];
    auto reuse = doc->submit({undone->number, false, false, 0, "reuse", {original_create}});
    CHECK(!reuse && reuse.error().code() == ErrorCode::model_precondition);
    CHECK(doc->redo(**made));
    CHECK(canonically_equal(doc->acquire({1, 1})->score, after->score, CompareAllocator::yes, CompareSaveStamps::no));

    // R-170, R-181: primitives can individually succeed while the full
    // document would become invalid. Delete the required full-score layout.
    auto full = doc->acquire({1, 1});
    auto full_id = full->score.children(Id(), Slot::score_layouts).front();
    auto deletion = make_delete(full->score, full_id).value();
    auto missing = doc->submit({full->number, false, false, 0, "remove full", {deletion}});
    CHECK(!missing && missing.error().code() == ErrorCode::model_invariant);
    CHECK(doc->acquire({1, 1})->score == full->score);

    // R-156 / R-171: allocation alone is not an undo step. Save stamps
    // publish a revision but are not undoable.
    auto allocation = doc->submit({full->number, false, false, 0, "allocate", {AllocateIdsPrimitive{2}}});
    CHECK(allocation && !(*allocation)->undoable);
    SaveStamps stamps;
    stamps.saved_by = "0.0.1";
    auto save = doc->save(stamps);
    CHECK(save && !(*save)->undoable && (*save)->summary.metadata);

    // R-174: non-writer commits refused. R-182/R-184: read an immutable
    // old root from a worker while writer publishes successive roots.
#if !JUBELLE_SINGLE_THREAD
    std::atomic<bool> ready{}, done{};
    std::thread reader([&] {
        auto held = doc->acquire({4, 1});
        const auto retained = held->score;
        auto wrong = doc->submit({held->number, false, false, 0, "not writer", {}});
        CHECK(!wrong && wrong.error().code() == ErrorCode::model_precondition);
        ready.store(true);
        while (!done.load()) {
            CHECK(held->score == retained);
            const auto later = doc->acquire({4, 1});
            CHECK(later && later->number >= held->number);
        }
    });
    while (!ready.load()) std::this_thread::yield();
    for (int i = 0; i < 20; ++i) {
        auto view = doc->acquire({0, 1});
        CHECK(doc->submit({view->number, false, false, 0, "writer edit",
                           {title(view->score, i%2 ? "A" : "B")}}));
        doc->collect();
    }
    done.store(true);
    reader.join();
#endif
    // Handle and queue lifetime precedes domain shutdown.
    original = {}; edited = {}; old = {}; before = {}; after = {}; undone = {}; full = {};
    queue1.reset(); queue2.reset();
    doc->close();
    while (doc->backlog()) doc->collect();
}

// R-176/R-178: music edits cover the old and new flow ranges, with a
// surviving event/note retaining identity and a complete inverse.
void test_music_region() {
    Services services;
    Score score = Score::create(DocumentId::from_random_bytes({})).value();
    auto emit = [&](Primitive p) {
        auto next = apply_primitive(score, p);
        CHECK(next);
        score = std::move(next).value();
    };
    auto reserve = [&](std::uint64_t n) {
        const auto id = Id::from_value(score.allocator().next_value());
        emit(AllocateIdsPrimitive{n});
        return id;
    };
    auto add = [&](Id parent, Slot slot, ObjectData data) {
        auto id = reserve(1);
        emit(CreatePrimitive{parent, slot, score.children(parent, slot).size(),
                             {{id, parent, slot, std::move(data)}}});
        return id;
    };
    const auto player = reserve(3);
    const auto instrument = Id::from_value(player.value()+1);
    const auto staff = Id::from_value(player.value()+2);
    PlayerData p; p.name_full = "Flute"; p.name_short = "Fl."; p.instruments = {instrument};
    InstrumentData i; i.type_id = "test.flute"; i.name_full = "Flute"; i.name_short = "Fl."; i.staves = {staff};
    emit(CreatePrimitive{Id(), Slot::score_players, 0,
        {{player, Id(), Slot::score_players, p},
         {instrument, player, Slot::player_instruments, i},
         {staff, instrument, Slot::instrument_staves, StaffData{}}}});
    FlowData flow_data; flow_data.players = {player}; flow_data.title = "Flow";
    const auto flow = add(Id(), Slot::score_flows, flow_data);
    BarData bd; bd.actual_duration = Rational::make(1,1).value();
    const auto b1 = add(flow, Slot::flow_bars, bd);
    const auto b2 = add(flow, Slot::flow_bars, bd);
    const Anchor at{b1, Rational(), 0};
    Meter meter; meter.groups = {MeterGroup{{4},4}};
    add(flow, Slot::flow_meter_changes, MeterChangeData{at, meter});
    InstrumentChangeData change; change.player = player; change.instrument = instrument; change.position = at;
    add(flow, Slot::flow_instrument_changes, change);
    KeyChangeData key; key.position = at;
    add(flow, Slot::flow_key_changes, key);
    TempoMarkData tempo; tempo.position = at; tempo.bpm = Rational::make(120,1).value();
    add(flow, Slot::flow_tempo_marks, tempo);
    StaffTimelineData tl; tl.staff = staff;
    const auto timeline = add(flow, Slot::flow_staff_timelines, tl);
    CellData cell_data; cell_data.bar = b1;
    const auto cell = add(timeline, Slot::timeline_cells, cell_data);
    const auto voice = add(cell, Slot::cell_voices, VoiceData{});
    auto event = reserve(2);
    auto note = Id::from_value(event.value()+1);
    EventData e; e.variant = EventVariant::chord; e.value = NoteValue{jubelle::core::BaseValue::whole,0}; e.notes = {note};
    NoteData n; n.pitch = SpelledPitch::make(Letter::C,Rational(),4).value();
    emit(CreatePrimitive{voice, Slot::voice_items, 0,
        {{event, voice, Slot::voice_items, e}, {note, event, Slot::event_notes, n}}});
    for (auto kind : {LayoutKind::full_score, LayoutKind::part}) {
        auto plan = plan_create_layout(score, kind, "Flute layout", {player});
        CHECK(plan);
        for (const auto& step : plan->primitives) emit(step);
    }
    CHECK(validate_document(score));
    // SPEC-001-R-180, R-181: compare isolated Set and fallback cases
    // against full validation. A rejected edit must never reach readers.
    const auto d4 = SpelledPitch::make(Letter::D, Rational(), 4).value();
    auto rejected_pitch = [&](const Score& base, Id target, SpelledPitch pitch) {
        auto edit = make_set(base, target, Property::note_pitch, pitch).value();
        auto candidate = apply_primitive(base, edit);
        CHECK(!candidate || !validate_document(*candidate));
        auto document = ModelDocument::create(base, services).value();
        auto queue = document->subscribe().value();
        CHECK(!document->submit({0, false, false, 0, "Invalid pitch", {edit}}));
        CHECK(!queue->take());
        auto latest = document->acquire({0,1});
        CHECK(latest->number == 0 && latest->score == base);
    };
    rejected_pitch(score, note, SpelledPitch::make(Letter::A, Rational(), 9).value());
    {
        auto document = ModelDocument::create(score, services).value();
        auto set = make_set(score, note, Property::note_pitch, d4).value();
        const auto full = score.children(Id(), Slot::score_layouts).front();
        auto remove = make_delete(score, full).value();
        auto invalid = apply_primitive(score, remove).value();
        CHECK(!validate_document(invalid));
        CHECK(!ModelDocument::create(invalid, services));
        CHECK(!document->submit({0, false, false, 0, "Mixed", {set, remove}}));
        CHECK(document->acquire({1,1})->score == score);
        auto result = document->submit({0, false, false, 0, "Pitch", {set}});
        CHECK(result);
        auto latest = document->acquire({0,1});
        CHECK(validate_document(latest->score));
        CHECK(std::get<NoteData>(latest->score.find(note)->data).pitch == d4);
        CHECK(!document->submit({1, false, false, 0, "Wrong old pitch", {set}}));
        auto stale_pitch = document->submit({0, true, true, 0, "Stale pitch", {set}});
        CHECK(!stale_pitch && stale_pitch.error().code() == ErrorCode::model_stale);
        CHECK(document->undo(**result));
        CHECK(document->acquire({1,1})->score == score);
        CHECK(document->redo(**result));
        CHECK(document->acquire({1,1})->score == latest->score);
    }
    {
        auto written = make_set(score, note, Property::note_written_override,
                                std::optional<SpelledPitch>(n.pitch)).value();
        rejected_pitch(apply_primitive(score, written).value(), note, d4);
    }
    {
        const auto initial = score;
        cell_data.bar = b2;
        const auto second_cell = add(timeline, Slot::timeline_cells, cell_data);
        const auto second_voice = add(second_cell, Slot::cell_voices, VoiceData{});
        const auto second_event = reserve(2);
        const auto second_note = Id::from_value(second_event.value()+1);
        auto continuation = e;
        continuation.notes = {second_note};
        emit(CreatePrimitive{second_voice, Slot::voice_items, 0,
            {{second_event, second_voice, Slot::voice_items, continuation},
             {second_note, second_event, Slot::event_notes, n}}});
        emit(make_set(score, note, Property::note_tie_target, second_note).value());
        rejected_pitch(score, second_note, d4);
        rejected_pitch(score, note, d4);
        score = initial;
    }
    {
        const auto initial = score;
        auto sibling = n;
        sibling.pitch = d4;
        add(event, Slot::event_notes, sibling);
        rejected_pitch(score, note, d4);
        score = initial;
    }
    auto doc = ModelDocument::create(score, services).value();
    auto old = doc->acquire({0,1});
    auto replacement = subtree_of(old->score, event).value();
    auto& new_note = std::get<NoteData>(replacement.back().data);
    new_note.pitch = SpelledPitch::make(Letter::D,Rational(),4).value();
    auto replace = make_replace_items(old->score, voice, {replacement}).value();
    auto committed = doc->submit({0,false,false,0,"Change pitch",{replace}});
    CHECK(committed);
    const auto& summary = (*committed)->summary;
    CHECK(summary.music.size() == 2 && summary.playback && summary.all_layouts);
    for (const auto& region : summary.music) {
        CHECK(region.flow == flow && region.first_bar == b1 && region.last_bar == b2 && region.all_staves);
    }
    CHECK(summary.objects.size() == 1 && summary.objects.front().id == note);
    CHECK(summary.objects.front().kind == ChangeKind::modified);
    CHECK(!summary.objects.front().properties.empty());
    CHECK(doc->undo(**committed));
    CHECK(canonically_equal(doc->acquire({1,1})->score, score, CompareAllocator::no, CompareSaveStamps::no));
    CHECK(doc->redo(**committed));
    CHECK(std::get<NoteData>(doc->acquire({1,1})->score.find(note)->data).pitch == new_note.pitch);
    old = {};
    doc->close();
    while (doc->backlog()) doc->collect();
}

int main() {
    test_transaction();
    test_music_region();
    std::puts("SPEC-001-R-170..183 transaction/snapshot checks passed");
}
