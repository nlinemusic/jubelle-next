// Independent descriptive benchmark, not a reference-machine acceptance test.
#include "../model/transactions/perf_support.h"
#include "../editing/edit_support.h"
#include "jubelle/selection/selection.h"
#include <catch2/catch_test_macros.hpp>
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <iomanip>
#include <vector>

namespace {
using namespace jm_perf;
namespace sel = jubelle::selection;
using Clock = std::chrono::steady_clock;
using Samples = std::vector<double>;
constexpr std::size_t warmups = 3;

template<class F> auto timed(Samples& sample, bool record, F&& f) {
    const auto start = Clock::now();
    auto value = f();
    const auto stop = Clock::now();
    if (record) sample.push_back(std::chrono::duration<double, std::micro>(stop - start).count());
    return value;
}
void report(const char* doc, const char* operation, Samples sample) {
    REQUIRE(!sample.empty());
    std::sort(sample.begin(), sample.end());
    const auto n = sample.size();
    const double median = sample[(n+1)/2 - 1]; // nearest-rank p50
    const auto rank95 = (95 * n + 99) / 100; // nearest rank, 1-based
    std::cout << std::fixed << std::setprecision(2) << doc << ' ' << operation << " n=" << n
              << " median_us=" << median << " p95_us=" << sample[rank95-1]
              << " max_us=" << sample.back() << '\n';
}
bool equal_music(const Score& a, const Score& b) {
    return canonically_equal(a, b, CompareAllocator::no, CompareSaveStamps::no);
}
void exercise(const char* name, Generated g, std::size_t samples, bool band) {
    const Score base = g.score;
    REQUIRE(validate_complete(base));
    const auto bars = base.children(g.flow, Slot::flow_bars);
    std::cout << name << " staves=" << g.staves.size() << " bars=" << bars.size()
              << " objects=" << base.object_count() << " events=" << g.events << " notes=" << g.notes << '\n';
    // All targets are direct non-tied eighth events; the band's staff zero has
    // a direct eighth-note pattern in bar indices divisible by four.
    const std::size_t target_bar = (bars.size()/2/4)*4;
    const Id target_voice = g.voices[0][target_bar];
    const auto events = base.children(target_voice, Slot::voice_items);
    REQUIRE(events.size() > (band ? 2U : 9U));
    const auto event_index = band ? 2U : 9U;
    const Id target = events[event_index];
    const auto old_note = base.children(target, Slot::event_notes).front();
    const auto letter = base.find(old_note)->get<NoteData>().pitch.letter() == Letter::C ? "D" : "C";
    Samples input_start, entry, deletion, undo_entry, redo_entry, undo_delete, redo_delete;
    {
        itest::Session session(base);
        for (std::size_t i = 0; i < samples + warmups; ++i) {
            const bool record = i >= warmups;
            session.input = {};
            session.selection = etest::single(target);
            REQUIRE(timed(input_start, record, [&] {return session.cmd("input.start", {{"mode", "overwrite"}, {"concertView", "on"}}); }));
            REQUIRE(session.key("d8"));
            const auto before = session.run->editor->history().current();
            REQUIRE(timed(entry, record, [&] {return session.key(letter); }));
            const Score edited = session.score();
            REQUIRE(session.run->editor->history().current() != before);
            REQUIRE_FALSE(equal_music(edited, base));
            const auto after_items = edited.children(target_voice, Slot::voice_items);
            REQUIRE(after_items.size() > event_index);
            const auto after_notes = edited.children(after_items[event_index],Slot::event_notes);
            REQUIRE(after_notes.size()==1);
            CHECK(edited.find(after_notes.front())->get<NoteData>().pitch.letter()==
                  (std::string(letter)=="C" ? Letter::C : Letter::D));
            if (i == warmups || i == samples+warmups-1) REQUIRE(validate_complete(edited));
            REQUIRE(timed(undo_entry, record, [&] {return session.run->editor->undo(); }));
            REQUIRE(equal_music(session.score(), base));
            REQUIRE(timed(redo_entry, record, [&] {return session.run->editor->redo(); }));
            REQUIRE(equal_music(session.score(), edited));
            REQUIRE(session.run->editor->undo());
        }
        REQUIRE(equal_music(session.score(), base));
    }
    {
        etest::EditSession session(base);
        for (std::size_t i = 0; i < samples + warmups; ++i) {
            const bool record = i >= warmups;
            session.selection = etest::single(target);
            const auto before = session.run->editor->history().current();
            REQUIRE(timed(deletion, record, [&] {return session.cmd("edit.delete"); }));
            const Score edited = session.score();
            REQUIRE(session.run->editor->history().current() != before);
            REQUIRE_FALSE(equal_music(edited, base));
            CHECK_FALSE(edited.find(old_note));
            if (i == warmups || i == samples+warmups-1) REQUIRE(validate_complete(edited));
            REQUIRE(timed(undo_delete, record, [&] {return session.run->editor->undo(); }));
            REQUIRE(equal_music(session.score(), base));
            REQUIRE(timed(redo_delete, record, [&] {return session.run->editor->redo(); }));
            REQUIRE(equal_music(session.score(), edited));
            REQUIRE(session.run->editor->undo());
        }
        REQUIRE(equal_music(session.score(), base));
    }
    report(name,"input-start",input_start); report(name,"note-entry",entry);
    report(name,"delete",deletion); report(name,"undo-entry",undo_entry); report(name,"redo-entry",redo_entry);
    report(name,"undo-delete",undo_delete); report(name,"redo-delete",redo_delete);

    const Id layout = base.children(Id(), Slot::score_layouts).front();
    sel::View view{1, layout, g.staves, g.staves};
    Samples prepare, single, range, enumeration, find;
    auto index = timed(prepare, true, [&] {return sel::Index::build(base, 1, view);});
    REQUIRE(index);
    const auto count = std::min<std::size_t>(16,bars.size());
    const auto first = (bars.size()-count)/2;
    const auto last = first+count-1;
    // Independent oracle: traverse the note objects under each relevant cell,
    // including tuplets and secondary voices. Compare IDs rather than counts.
    std::vector<Id> wanted;
    auto visit = [&](auto&& self, Id id) -> void {
        const auto o = base.find(id);
        if (o->kind() == ObjectKind::note) wanted.push_back(id);
        for (auto slot : {Slot::cell_voices, Slot::voice_items, Slot::tuplet_items, Slot::event_notes}) {
            for (Id child : base.children(id,slot)) self(self,child);
        }
    };
    for (Id tl : base.children(g.flow, Slot::flow_staff_timelines)) {
        for (Id cell : base.children(tl, Slot::timeline_cells)) {
            auto b = base.find(cell)->get<CellData>().bar;
            if (std::find(bars.begin()+static_cast<std::ptrdiff_t>(first), bars.begin()+static_cast<std::ptrdiff_t>(last+1), b)
                != bars.begin()+static_cast<std::ptrdiff_t>(last+1)) visit(visit,cell);
        }
    }
    std::sort(wanted.begin(),wanted.end());
    REQUIRE(!wanted.empty());
    std::cout << name << " range-notes=" << wanted.size() << '\n';
    for (std::size_t i = 0; i < samples + warmups; ++i) {
        const bool record = i >= warmups;
        const auto s = timed(single,record,[&]{return index->single(old_note);});
        REQUIRE(s); REQUIRE(s->ids().size()==1); REQUIRE(s->ids()[0]==old_note);
        const auto r = timed(range,record,[&]{return index->select_bars(g.flow,bars[first],bars[last],g.staves);});
        REQUIRE(r);
        auto ids = timed(enumeration,record,[&]{return index->enumerate(*r);});
        REQUIRE(ids);
        std::erase_if(*ids,[&](Id x){return base.find(x)->kind()!=ObjectKind::note;});
        std::sort(ids->begin(),ids->end()); REQUIRE(*ids==wanted);
        sel::Query query;
        query.target=sel::Target::notes;
        const auto result = timed(find,record,[&]{return index->evaluate(query,index->clear());});
        REQUIRE(result.valid()); REQUIRE(result.count()==g.notes);
    }
    report(name,"index-build-once",prepare); report(name,"single-select",single);
    report(name,"range-create",range); report(name,"range-enumerate",enumeration); report(name,"find-all-notes",find);
    CHECK(validate_complete(base));
}
} // namespace

TEST_CASE("SPEC-021-R-205 R-214 SPEC-020-R-08 R-87 SPEC-023-R-151 R-153 large editing timing and correctness", "[benchmark][editing]") {
    const bool full = std::getenv("JUBELLE_DOT_EDIT_FULL") != nullptr;
    const std::size_t samples = full ? 30 : 5;
    if (const char* only = std::getenv("JUBELLE_DOT_EDIT_ONLY"); !only || std::string(only)=="band")
        exercise("BB-like",bb_like(full ? 200 : 24),samples,true);
    if (const char* only = std::getenv("JUBELLE_DOT_EDIT_ONLY"); !only || std::string(only)=="orch")
        exercise("ORCH-like",orch_like(full ? 40 : 8,full ? 37 : 8,full ? 300 : 24),samples,false);
}
