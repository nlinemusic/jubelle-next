// Read back the actual model, not merely the planning fixtures.
#include "model_adapter.h"
#include "events.h"
#include "jubelle/core/hash.h"
#include "jubelle/model/dump.h"
#include "jubelle/model/events.h"
#include "jubelle/model/keys.h"
#include "jubelle/model/structure.h"
#include "jubelle/model/time.h"
#include "jubelle/model/validate.h"

#include <cstdio>
#include <cstdlib>
#include <map>

namespace {
namespace j = jubelle::jg1;
namespace m = jubelle::model;
using m::Id;
using m::Slot;
#define CHECK(test) do { if (!(test)) { std::fprintf(stderr,"JG1 model failure at %d: %s\n",__LINE__,#test); std::abort(); } } while(false)
template<class T> const T& data(const m::Score& score, Id id) {
    const auto* obj = score.find(id);
    CHECK(obj);
    const auto* value = std::get_if<T>(&obj->data);
    CHECK(value);
    return *value;
}
template<class T> T take(jubelle::core::Result<T> result) {
    CHECK(result);
    return std::move(result).value();
}
m::Rational time(unsigned ticks) { return take(m::Rational::make(ticks,192)); }

struct Counts {
    unsigned active{}, events{}, notes{}, rests{}, pitched{}, unpitched{}, slash{}, ties{}, crossTies{}, tuplets{}, chords{};
    unsigned attachments{}, lyrics{}, symbols{}, spanners{}, articulation{}, jazz{}, hairpins{}, slurs{};
};
void verify(const m::Score& score, j::Score kind) {
    const bool band = kind == j::Score::band;
    CHECK(m::validate_document(score));
    CHECK(score.document_id().is_valid());
    CHECK(score.metadata().title == (band ? "BB-18x200" : "ORCH-40x300"));
    const auto players = score.children({},Slot::score_players);
    CHECK(players.size() == (band ? 17U : 37U));
    std::vector<Id> staves;
    for (Id player : players) {
        const auto& pd = data<m::PlayerData>(score,player);
        CHECK(pd.instruments.size() == 1);
        const auto& instrument = data<m::InstrumentData>(score,pd.instruments.front());
        CHECK(!instrument.name_full.empty());
        staves.insert(staves.end(),instrument.staves.begin(),instrument.staves.end());
    }
    CHECK(staves.size() == (band ? 18U : 40U));
    const auto layouts = score.children({},Slot::score_layouts);
    CHECK(layouts.size() == players.size()+1);
    for (std::size_t i=0; i<layouts.size(); ++i) {
        auto& layout = data<m::LayoutData>(score,layouts[i]);
        CHECK(layout.kind == (i == 0 ? m::LayoutKind::full_score : m::LayoutKind::part));
        CHECK(layout.multibar_rests == (i != 0));
        CHECK(layout.page_setup.page_class == (i == 0 ? m::PageClass::tabloid : m::PageClass::letter));
        CHECK(layout.page_setup.staff_height == (i == 0 ? (band ? 5500 : 5000) : 7000));
        CHECK(layout.page_setup.orientation == (i == 0 && band ? m::Orientation::landscape : m::Orientation::portrait));
        CHECK(layout.page_setup.odd.top == 12700 && layout.page_setup.even.outer == 12700);
        CHECK(layout.condensing_settings.size() == 1);
        CHECK(!data<m::CondensingSettingsData>(score,layout.condensing_settings.front()).enabled);
        if (i == 0) {
            CHECK(std::equal(players.begin(),players.end(),layout.players.begin(),layout.players.end()));
            CHECK(layout.staff_overrides.size() == staves.size());
            for (Id id : layout.staff_overrides)
                CHECK(data<m::StaffOverrideData>(score,id).values.visibility == m::StaffVisibilitySetting::always_shown);
        } else CHECK(layout.players == std::vector<Id>{players[i-1]});
    }
    auto flows = score.children({},Slot::score_flows);
    CHECK(flows.size() == 1);
    const Id flow = flows.front();
    const auto& fd = data<m::FlowData>(score,flow);
    const auto map = take(m::BarMap::build(score,flow));
    const unsigned bars = band ? 200U : 300U;
    CHECK(map.size() == bars && fd.bars.size() == bars);
    CHECK(fd.instrument_changes.size() == players.size());
    CHECK(fd.staff_timelines.size() == staves.size());
    CHECK(fd.key_changes.size() == (band ? 2U : 6U));
    CHECK(fd.tempo_marks.size() == (band ? 1U : 5U));
    CHECK(fd.meter_changes.size() == (band ? 3U : 7U));
    CHECK(fd.markers.size() == 3 && fd.jumps.size() == 1);
    CHECK(fd.system_attachments.size() == 24);
    CHECK(data<m::JumpData>(score,fd.jumps.front()).ending == m::JumpEnding::al_coda);
    if (band) {
        auto playback = score.children({},Slot::score_playback_settings);
        CHECK(playback.size() == 1);
        CHECK(data<m::PlaybackSettingsData>(score,playback.front()).default_feel.builtin == m::BuiltInFeel::medium);
    }
    const auto index = take(m::ContentIndex::build(score));
    Counts counts;
    unsigned lastTempo = 0;
    bool dotted = false;
    std::size_t tempoIndex = 0;
    for (unsigned b=0; b<bars; ++b) {
        const auto plan = j::barPlan(kind,b+1);
        const auto actual = map.duration_of(b);
        CHECK(actual == take(m::Rational::make(plan.numerator,plan.denominator)));
        const auto* meter = map.meter_at(b);
        CHECK(meter && meter->groups.front().numerators.front() == plan.numerator);
        CHECK(meter->groups.front().denominator == plan.denominator);
        const auto key = take(m::key_at(score,flow,staves.front(),{fd.bars[b],{},0}));
        CHECK(key.key.fifths == plan.fifths && key.key.mode == m::KeyMode::major);
        const auto& modelBar = data<m::BarData>(score,fd.bars[b]);
        CHECK(modelBar.start_repeat == plan.repeatStart);
        CHECK(modelBar.end_repeat.has_value() == plan.firstEnding);
        if (lastTempo != plan.bpm || dotted != plan.dottedBeat) {
            const auto& tempo = data<m::TempoMarkData>(score,fd.tempo_marks.at(tempoIndex++));
            CHECK(tempo.position.bar == fd.bars[b] && tempo.position.offset.is_zero());
            CHECK(tempo.bpm == m::Rational::integer(static_cast<int>(plan.bpm)));
            CHECK(tempo.beat_unit.base == jubelle::core::BaseValue::quarter);
            CHECK(tempo.beat_unit.dots == (plan.dottedBeat ? 1 : 0));
            lastTempo = plan.bpm;
            dotted = plan.dottedBeat;
        }
    }
    for (unsigned s=0; s<staves.size(); ++s) {
        const auto planned = j::music(kind,s);
        const auto& tl = data<m::StaffTimelineData>(score,fd.staff_timelines[s]);
        CHECK(tl.staff == staves[s]);
        const auto& inst = data<m::InstrumentData>(score,score.find(tl.staff)->parent);
        std::map<Id,Id> cells;
        for (auto id : tl.cells)
            CHECK(cells.emplace(data<m::CellData>(score,id).bar,id).second);
        std::array<std::vector<Id>,2> prev{};
        for (unsigned b=0; b<bars; ++b) {
            auto found = cells.find(fd.bars[b]);
            CHECK((found == cells.end()) == planned[b][0].empty());
            if (found == cells.end()) {
                for (auto& notes : prev) notes.clear();
                continue;
            }
            ++counts.active;
            const auto& cell = data<m::CellData>(score,found->second);
            CHECK(cell.voices.size() == (planned[b][1].empty() ? 1U : 2U));
            for (unsigned v=0; v<cell.voices.size(); ++v) {
                const auto& voice = data<m::VoiceData>(score,cell.voices[v]);
                CHECK(voice.number == v+1);
                std::vector<Id> events;
                for (Id item : voice.items) {
                    const auto* obj = score.find(item);
                    CHECK(obj);
                    if (auto* tuplet = std::get_if<m::TupletData>(&obj->data)) {
                        ++counts.tuplets;
                        CHECK((tuplet->actual == 3 && tuplet->normal == 2) ||
                              (tuplet->actual == 6 && tuplet->normal == 4));
                        CHECK(tuplet->items.size() == static_cast<std::size_t>(tuplet->actual));
                        events.insert(events.end(),tuplet->items.begin(),tuplet->items.end());
                    } else {
                        CHECK(std::holds_alternative<m::EventData>(obj->data));
                        events.push_back(item);
                    }
                }
                const auto& plan = planned[b][v];
                CHECK(events.size() == plan.size());
                if (!plan.empty()) CHECK(time(plan.back().offset+plan.back().duration) == map.duration_of(b));
                for (std::size_t i=0; i<events.size(); ++i) {
                    ++counts.events;
                    const auto& e = plan[i];
                    const auto& event = data<m::EventData>(score,events[i]);
                    const auto* place = index.find(events[i]);
                    CHECK(place && place->staff == staves[s] && place->bar == fd.bars[b]);
                    CHECK(place->voice_number == v+1 && place->offset == time(e.offset) && place->duration == time(e.duration));
                    const bool rest = e.notes.empty() && e.hit == j::Hit::none && !e.slash;
                    CHECK(event.variant == (rest ? m::EventVariant::rest : m::EventVariant::chord));
                    const auto expectedNotes = rest ? 0U : e.slash ? 1U : e.hit == j::Hit::kickSnare ? 2U :
                        e.hit != j::Hit::none ? 1U : e.notes.size();
                    CHECK(event.notes.size() == expectedNotes);
                    counts.notes += static_cast<unsigned>(event.notes.size());
                    if (rest) ++counts.rests;
                    if (event.notes.size() > 1) ++counts.chords;
                    std::vector<Id> current;
                    for (std::size_t n=0; n<expectedNotes; ++n) {
                        const auto id = event.notes[n];
                        const auto& note = data<m::NoteData>(score,id);
                        if (!e.notes.empty()) {
                            CHECK(note.kind == m::PitchKind::pitched);
                            CHECK(take(note.pitch.semitone()) == m::Rational::integer(e.notes[n].midi));
                            CHECK(e.notes[n].midi >= j::range(kind,s,v).low && e.notes[n].midi <= j::range(kind,s,v).high);
                            ++counts.pitched;
                            if (e.tiedFromPrevious) {
                                CHECK(prev[v].size() == event.notes.size());
                                const auto& source = data<m::NoteData>(score,prev[v][n]);
                                CHECK(source.tie_target == id && source.pitch == note.pitch);
                                ++counts.ties;
                                if (!e.offset) ++counts.crossTies;
                            }
                            current.push_back(id);
                        } else if (e.slash) {
                            CHECK(note.kind == m::PitchKind::slash);
                            ++counts.slash;
                        } else {
                            CHECK(note.kind == m::PitchKind::unpitched);
                            CHECK(score.find(note.component)->parent == inst.drum_kit);
                            const auto& component = data<m::DrumComponentData>(score,note.component);
                            const auto hit = e.hit == j::Hit::kickSnare ? (n ? j::Hit::snare : j::Hit::kick) : e.hit;
                            constexpr int drumKeys[]{0,36,38,0,51,42,49,50,47,43,35,49,81,52};
                            CHECK(component.midi_note == drumKeys[static_cast<unsigned>(hit)]);
                            ++counts.unpitched;
                        }
                    }
                    if (!e.tiedFromPrevious)
                        for (auto prior : prev[v]) CHECK(!data<m::NoteData>(score,prior).tie_target.is_valid());
                    prev[v] = std::move(current);
                    unsigned articulations = 0;
                    for (Id id : event.attachments) {
                        const auto& attachment = data<m::AttachmentData>(score,id);
                        if (auto* art = std::get_if<m::Articulation>(&attachment.content);
                            art && art->kind != m::ArticulationKind::fermata) ++articulations;
                        if (std::holds_alternative<m::JazzArticulation>(attachment.content)) ++articulations;
                    }
                    CHECK(articulations == static_cast<unsigned>(e.first != j::Mark::none) +
                                           static_cast<unsigned>(e.second != j::Mark::none));
                }
            }
        }
    }
    CHECK(counts.active == (band ? 2789U : 12000U));
    CHECK(counts.events == index.places().size());
    // Complete counts from the model: no planned events silently dropped.
    unsigned modelEvents=0, modelNotes=0, modelTies=0;
    score.for_each_object([&](const m::Object& obj) {
        if (std::holds_alternative<m::EventData>(obj.data)) ++modelEvents;
        if (const auto* n=std::get_if<m::NoteData>(&obj.data)) {
            ++modelNotes;
            if (n->tie_target.is_valid()) ++modelTies;
        }
        if (const auto* a=std::get_if<m::AttachmentData>(&obj.data)) {
            ++counts.attachments;
            if (std::holds_alternative<m::LyricSyllable>(a->content)) ++counts.lyrics;
            if (std::holds_alternative<m::ChordSymbol>(a->content)) ++counts.symbols;
            if (std::holds_alternative<m::Articulation>(a->content)) ++counts.articulation;
            if (std::holds_alternative<m::JazzArticulation>(a->content)) ++counts.jazz;
        }
        if (const auto* p=std::get_if<m::SpannerData>(&obj.data)) {
            ++counts.spanners;
            if (std::holds_alternative<m::Hairpin>(p->content)) ++counts.hairpins;
            if (std::holds_alternative<m::Slur>(p->content)) ++counts.slurs;
        }
    });
    CHECK(modelEvents == counts.events && modelNotes == counts.notes && modelTies == counts.ties);
    CHECK(counts.ties && counts.crossTies && counts.unpitched && counts.tuplets && counts.chords &&
          counts.hairpins && counts.slurs && counts.articulation);
    CHECK((counts.slash && counts.jazz && counts.symbols) == band);
    CHECK((counts.lyrics != 0) == !band);
    // Local model regression counts (not R-21 corpus manifest acceptance).
    CHECK(counts.events == (band ? 24320U : 149179U));
    CHECK(counts.notes == (band ? 27771U : 167492U));
    CHECK(counts.ties == (band ? 1191U : 7990U));
    CHECK(counts.tuplets == (band ? 871U : 2068U));
    CHECK(counts.attachments == (band ? 17691U : 95782U));
    CHECK(counts.spanners == (band ? 2650U : 11933U));
    CHECK(counts.lyrics == (band ? 0U : 13541U));
    CHECK(counts.symbols == (band ? 720U : 0U));
    std::printf("%s: %u active staff-bars, %u events, %u notes (%u pitched, %u unpitched, %u slash), "
                "%u rests, %u ties (%u across bars), %u tuplets, %u attachments (%u lyrics, %u chord symbols), "
                "%u spanners (%u hairpins, %u slurs), %zu objects\n",
        band?"BB-18x200":"ORCH-40x300",counts.active,counts.events,counts.notes,counts.pitched,counts.unpitched,
        counts.slash,counts.rests,counts.ties,counts.crossTies,counts.tuplets,counts.attachments,
        counts.lyrics,counts.symbols,counts.spanners,counts.hairpins,counts.slurs,score.object_count());
}

void checkDocument(j::Score kind) {
    // Release the first document before rebuilding the second, keeping its
    // canonical dump. SPEC-001-R-208 exact equality includes IDs, ownership,
    // references and values; this avoids two large persistent trees in RAM.
    const auto dump = [&] {
        const auto first = j::generate(kind);
        verify(first,kind);
        return take(m::canonical_dump(first));
    }();
    const auto second = j::generate(kind);
    CHECK(dump == take(m::canonical_dump(second)));
    const auto hash = jubelle::core::hash_bytes(dump);
    CHECK(hash == (kind == j::Score::band ? 0xfeec552faa54c242ULL : 0x7debecb44efb01dfULL));
    std::printf("canonical dump: %zu bytes, regression fingerprint %016llx\n",dump.size(),
                static_cast<unsigned long long>(hash));
}
} // namespace

int main() {
    checkDocument(j::Score::band);
    checkDocument(j::Score::orchestra);
}
