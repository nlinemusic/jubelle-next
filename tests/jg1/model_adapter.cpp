#include "model_adapter.h"
#include "events.h"
#include "jubelle/model/primitive.h"
#include "jubelle/model/layouts.h"
#include "jubelle/model/validate.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>

namespace jubelle::jg1 {
namespace {
namespace m = jubelle::model;
using m::Id;
using m::Rational;
using m::Slot;
using core::BaseValue;

[[noreturn]] void failed(const core::Error& error, const char* operation) {
    std::fprintf(stderr, "JG1 %s: %.*s", operation, static_cast<int>(error.id().size()), error.id().data());
    for (const auto& param : error.params()) {
        if (const auto* value = std::get_if<core::StaticText>(&param.value))
            std::fprintf(stderr, " %.*s", static_cast<int>(value->view().size()), value->view().data());
    }
    for (const auto& context : error.context()) {
        if (const auto* id = std::get_if<std::uint64_t>(&context.value))
            std::fprintf(stderr, " object=%llu", static_cast<unsigned long long>(*id));
    }
    std::fputc('\n', stderr);
    std::abort();
}
template<class T>
T take(core::Result<T> result, const char* operation) {
    if (!result) failed(result.error(), operation);
    return std::move(result).value();
}
Rational fraction(unsigned n, unsigned d = 192) {
    return take(Rational::make(n, d), "rational");
}
m::Anchor at(Id bar, unsigned ticks = 0) { return {bar, fraction(ticks), 0}; }

// A temporary description of ONE CreatePrimitive. It contains only the
// documented public object data, not the model's backing tables. IDs are
// consecutive within the subtree and allocated by an actual public primitive
// before Create. Parent-first order and child lists are retained explicitly.
class Tree {
    std::uint64_t first_;
public:
    m::Subtree objects;
    explicit Tree(const m::Score& score) : first_(score.allocator().next_value()) {}
    m::Object& get(Id id) { return objects.at(static_cast<std::size_t>(id.value() - first_)); }
    template<class D>
    Id add(Id parent, Slot slot, D data) {
        const auto id = Id::from_value(first_ + objects.size());
        if (!objects.empty() && parent.value() >= first_)
            m::children_of(get(parent).data, slot)->push_back(id);
        objects.push_back({id, parent, slot, std::move(data)});
        return id;
    }
    void apply(m::Score& score) {
        const auto count = objects.size();
        const auto parent = objects.front().parent;
        const auto slot = objects.front().slot;
        const auto index = score.children(parent, slot).size();
        auto allocated = take(m::allocate_ids(score, count), "allocate subtree");
        if (allocated.first.value() != first_) std::abort();
        score = take(m::apply_primitive(allocated.score,
                  m::CreatePrimitive{parent, slot, index, std::move(objects)}), "create subtree");
    }
};

template<class D>
Id append(m::Score& score, Id parent, Slot slot, D data) {
    Tree tree(score);
    const auto id = tree.add(parent, slot, std::move(data));
    tree.apply(score);
    return id;
}

using Family = m::InstrumentFamily;
struct Player {
    const char* name;
    const char* type;
    Family family;
    unsigned staves = 1;
    int steps = 0, semitones = 0;
    bool section = false;
};
constexpr Player orchestra[]{
    {"Piccolo","piccolo",Family::woodwind,1,7,12},
    {"Flute 1","flute",Family::woodwind},{"Flute 2","flute",Family::woodwind},
    {"Oboe 1","oboe",Family::woodwind},{"Oboe 2","oboe",Family::woodwind},
    {"Cor anglais","cor-anglais",Family::woodwind,1,-4,-7},
    {"Clarinet 1","clarinet-bflat",Family::woodwind,1,-1,-2},
    {"Clarinet 2","clarinet-bflat",Family::woodwind,1,-1,-2},
    {"Bass clarinet","bass-clarinet",Family::woodwind,1,-8,-14},
    {"Bassoon 1","bassoon",Family::woodwind},{"Bassoon 2","bassoon",Family::woodwind},
    {"Contrabassoon","contrabassoon",Family::woodwind,1,-7,-12},
    {"Horn 1","horn-f",Family::brass,1,-4,-7},{"Horn 2","horn-f",Family::brass,1,-4,-7},
    {"Horn 3","horn-f",Family::brass,1,-4,-7},{"Horn 4","horn-f",Family::brass,1,-4,-7},
    {"Trumpet 1","trumpet-bflat",Family::brass,1,-1,-2},{"Trumpet 2","trumpet-bflat",Family::brass,1,-1,-2},
    {"Trumpet 3","trumpet-bflat",Family::brass,1,-1,-2},
    {"Trombone 1","trombone",Family::brass},{"Trombone 2","trombone",Family::brass},
    {"Bass trombone","bass-trombone",Family::brass},{"Tuba","tuba",Family::brass},
    {"Timpani","timpani",Family::percussion},{"Percussion 1","percussion-1",Family::percussion},
    {"Percussion 2","percussion-2",Family::percussion},
    {"Glockenspiel","glockenspiel",Family::percussion,1,14,24},
    {"Harp","harp",Family::plucked,2},{"Piano","piano",Family::keyboards,2},
    {"Celesta","celesta",Family::keyboards,2,7,12},
    {"Sopranos and Altos","choir-sa",Family::voices,1,0,0,true},
    {"Tenors and Basses","choir-tb",Family::voices,1,0,0,true},
    {"Violins I","violin",Family::strings,1,0,0,true},{"Violins II","violin",Family::strings,1,0,0,true},
    {"Violas","viola",Family::strings,1,0,0,true},{"Cellos","cello",Family::strings,1,0,0,true},
    {"Double basses","double-bass",Family::strings,1,-7,-12,true}
};
constexpr Player band[]{
    {"Alto Sax 1","alto-sax",Family::woodwind,1,-5,-9},{"Alto Sax 2","alto-sax",Family::woodwind,1,-5,-9},
    {"Tenor Sax 1","tenor-sax",Family::woodwind,1,-8,-14},{"Tenor Sax 2","tenor-sax",Family::woodwind,1,-8,-14},
    {"Baritone Sax","baritone-sax",Family::woodwind,1,-12,-21},
    {"Trumpet 1","trumpet-bflat",Family::brass,1,-1,-2},{"Trumpet 2","trumpet-bflat",Family::brass,1,-1,-2},
    {"Trumpet 3","trumpet-bflat",Family::brass,1,-1,-2},{"Trumpet 4","trumpet-bflat",Family::brass,1,-1,-2},
    {"Trombone 1","trombone",Family::brass},{"Trombone 2","trombone",Family::brass},
    {"Trombone 3","trombone",Family::brass},{"Bass trombone","bass-trombone",Family::brass},
    {"Piano","piano",Family::keyboards,2},{"Guitar","guitar",Family::plucked,1,-7,-12},
    {"Bass","bass",Family::strings,1,-7,-12},{"Drums","drum-set",Family::percussion}
};

struct Drum {
    Hit hit;
    const char* name;
    int key, position, voice;
    bool cross_head = false;
};
constexpr Drum drumset[]{
    {Hit::kick,"Kick",36,-3,2},{Hit::snare,"Snare",38,0,2},
    {Hit::hat,"Closed hi-hat",42,5,1,true},{Hit::none,"Open hi-hat",46,5,1,true},
    {Hit::none,"Hi-hat pedal",44,-5,2,true},{Hit::ride,"Ride",51,4,1,true},
    {Hit::crash,"Crash",49,6,1,true},{Hit::highTom,"High tom",50,3,2},
    {Hit::midTom,"Mid tom",47,1,2},{Hit::floorTom,"Floor tom",43,-2,2}
};
constexpr Drum battery[]{
    {Hit::snare,"Snare drum",38,0,1},{Hit::bassDrum,"Bass drum",35,-3,1}
};
constexpr Drum metals[]{
    {Hit::cymbal,"Cymbals",49,4,1,true},{Hit::triangle,"Triangle",81,1,1,true},
    {Hit::tamTam,"Tam-tam",52,-2,1,true}
};
struct Kit {
    Id id;
    std::array<Id, static_cast<unsigned>(Hit::tamTam)+1> components{};
};
Kit makeKit(m::Score& score, std::span<const Drum> drums) {
    Tree tree(score);
    Kit kit;
    kit.id = tree.add({}, Slot::score_drum_kits, m::DrumKitData{});
    for (const auto& drum : drums) {
        m::DrumComponentData data;
        data.name = drum.name;
        data.short_name = drum.name;
        data.midi_note = drum.key;
        data.staff_position = drum.position;
        data.default_voice = drum.voice;
        data.stem = drum.voice == 1 ? m::StemDirection::up : m::StemDirection::down;
        if (drum.cross_head) data.notehead = "noteheadXBlack";
        const auto id = tree.add(kit.id, Slot::kit_components, std::move(data));
        if (drum.hit != Hit::none) kit.components[static_cast<unsigned>(drum.hit)] = id;
    }
    tree.apply(score);
    return kit;
}

// Derive diatonic spelling from the current major key and its planned
// alteration, including flats. Tie continuations reuse the previous spelling.
m::SpelledPitch spell(int midi, int fifths, int alteration = 0) {
    constexpr int natural[]{0,2,4,5,7,9,11};
    constexpr unsigned sharpOrder[]{3,0,4,1,5,2,6};
    constexpr unsigned flatOrder[]{6,2,5,1,4,0,3};
    int keyAcc[7]{};
    for (int i = 0; i < std::abs(fifths); ++i)
        keyAcc[fifths > 0 ? sharpOrder[i] : flatOrder[i]] = fifths > 0 ? 1 : -1;
    const auto original = midi - alteration;
    for (int octave = -1; octave <= 9; ++octave)
        for (unsigned letter = 0; letter < 7; ++letter)
            if (12*(octave+1)+natural[letter]+keyAcc[letter] == original)
                return take(m::SpelledPitch::make(static_cast<m::Letter>(letter),
                            Rational::integer(keyAcc[letter]+alteration), octave), "spell pitch");
    // For range bounds (rather than music) a natural or sharp is sufficient.
    for (int octave = -1; octave <= 9; ++octave)
        for (unsigned letter = 0; letter < 7; ++letter)
            if (const int a = midi - 12*(octave+1) - natural[letter]; a == 0 || a == 1)
                return take(m::SpelledPitch::make(static_cast<m::Letter>(letter),
                            Rational::integer(a), octave), "spell range");
    std::abort();
}

m::StaffData staffData(Score kind, unsigned staff, bool percussion) {
    m::StaffData data;
    if (percussion) {
        data.type.kind = m::StaffKind::percussion;
        data.initial_clef = {m::ClefKind::percussion,3,0};
    } else if (kind == Score::orchestra && staff == 37) {
        data.initial_clef = {m::ClefKind::c,3,0};
    } else {
        const bool bass = kind == Score::band ? (staff >= 9 && staff < 13) || staff == 14 || staff == 16 :
            staff == 9 || staff == 10 || staff == 11 || (staff >= 19 && staff <= 23) ||
            staff == 28 || staff == 30 || staff == 32 || staff == 34 || staff >= 38;
        if (bass) data.initial_clef = {m::ClefKind::f,4,0};
    }
    return data;
}
struct Ensemble {
    std::vector<Id> players, instruments, staves;
    std::vector<Kit> kits;
};
Ensemble makeEnsemble(m::Score& score, Score kind) {
    Ensemble out;
    auto players = kind == Score::orchestra ? std::span<const Player>(orchestra) : std::span<const Player>(band);
    unsigned staff = 0;
    for (const auto& p : players) {
        const bool isBand = kind == Score::band;
        Kit kit;
        if (isBand && staff == 17) kit = makeKit(score, drumset);
        if (!isBand && staff == 24) kit = makeKit(score, battery);
        if (!isBand && staff == 25) kit = makeKit(score, metals);
        Tree tree(score);
        m::PlayerData player;
        player.name_full = p.name;
        player.name_short = p.name;
        player.family_hint = p.family;
        player.kind = kit.id.is_valid() ? m::PlayerKind::percussion_multi :
            p.section ? m::PlayerKind::section : m::PlayerKind::individual;
        const auto id = tree.add({}, Slot::score_players, player);
        out.players.push_back(id);
        m::InstrumentData inst;
        inst.type_id = std::string("jg1.") + p.type;
        inst.name_full = p.name;
        inst.name_short = p.name;
        inst.family = p.family;
        inst.transposition = m::SpelledInterval::make(p.steps, Rational::integer(p.semitones));
        inst.drum_kit = kit.id;
        if (kit.id.is_valid()) inst.key_signature_policy = m::KeySignaturePolicy::none;
        else {
            auto bounds = range(kind, staff, 0);
            for (unsigned s = 0; s < p.staves; ++s) {
                auto r = range(kind, staff+s, 0);
                bounds.low = std::min(bounds.low, r.low);
                bounds.high = std::max(bounds.high, r.high);
            }
            if (!isBand && (staff == 33 || staff == 34)) {
                auto r = range(kind, staff, 1);
                bounds.low = std::min(bounds.low, r.low);
                bounds.high = std::max(bounds.high, r.high);
            }
            auto low = spell(bounds.low,0), high = spell(bounds.high,0);
            inst.ranges = m::InstrumentRanges{low, high, low, high};
        }
        const auto instrument = tree.add(id, Slot::player_instruments, inst);
        out.instruments.push_back(instrument);
        for (unsigned s = 0; s < p.staves; ++s, ++staff) {
            out.staves.push_back(tree.add(instrument, Slot::instrument_staves,
                                         staffData(kind,staff,kit.id.is_valid())));
            out.kits.push_back(kit);
        }
        tree.apply(score);
    }
    return out;
}

m::AttachmentData attachment(m::AttachmentContent content, m::Anchor position = {}) {
    m::AttachmentData data;
    data.content = std::move(content);
    data.position = position;
    return data;
}
m::AttachmentContent articulation(Mark mark) {
    using A = m::ArticulationKind;
    switch(mark) {
    case Mark::staccato: return m::Articulation{A::staccato};
    case Mark::accent: return m::Articulation{A::accent};
    case Mark::tenuto: return m::Articulation{A::tenuto};
    case Mark::marcato: return m::Articulation{A::marcato};
    case Mark::staccatissimo: return m::Articulation{A::staccatissimo_wedge};
    case Mark::none: std::abort();
    default: break;
    }
    m::JazzArticulation data;
    switch(mark) {
    case Mark::fall: data.kind = m::JazzKind::fall; data.length = m::JazzLength::long_length; break;
    case Mark::shortFall: data.kind = m::JazzKind::fall; break;
    case Mark::doit: data.kind = m::JazzKind::doit; break;
    case Mark::scoop: data.kind = m::JazzKind::scoop; break;
    case Mark::plop: data.kind = m::JazzKind::plop; break;
    default: std::abort();
    }
    return data;
}
m::NoteValue noteValue(const Event& event) {
    if (event.pattern == Pattern::triplet) return {BaseValue::eighth,0};
    if (event.pattern == Pattern::sextuplet) return {BaseValue::n16th,0};
    switch (event.duration) {
    case 96: return {BaseValue::half,0};
    case 72: return {BaseValue::quarter,1};
    case 48: return {BaseValue::quarter,0};
    case 24: return {BaseValue::eighth,0};
    case 12: return {BaseValue::n16th,0};
    default: std::abort();
    }
}
m::SpannerData timeSpan(m::SpannerContent content, m::Anchor start, m::Anchor end, Id staff = {}) {
    m::SpannerData data;
    data.content = std::move(content);
    data.ends.start.position = start;
    data.ends.end.position = end;
    data.scope = staff.is_valid() ? m::SpannerScope::staff : m::SpannerScope::system;
    data.staff = staff;
    return data;
}
m::SpannerData elementSpan(m::SpannerContent content, Id start, Id end, m::AnchorKind kind) {
    m::SpannerData data;
    data.content = std::move(content);
    data.scope = m::SpannerScope::instrument;
    data.ends.kind = kind;
    data.ends.start.element = start;
    data.ends.end.element = end;
    return data;
}

m::TextRun run(const char* text) {
    m::TextRun data;
    data.value = text;
    return data;
}
constexpr const char* syllables[]{
    "la","na","ma","da","ta","pa","ba","ra","sa","fa","va","ka","ga","ha","ya","wa",
    "le","ne","me","de","te","pe","be","re","se","fe","ve","ke","ge","he","ye","we",
    "li","ni","mi","di","ti","pi","bi","ri","si","fi","vi","ki","gi","hi","yi","wi",
    "lo","no","mo","do","to","po","bo","ro","so","fo","vo","ko","go","ho","yo","wo"
};

void musicTree(Tree& tree, Id flow, Id timeline, Id staff, const Kit& kit,
               Score kind, unsigned staffIndex, const std::vector<Id>& bars) {
    const bool isBand = kind == Score::band;
    const bool choir = !isBand && (staffIndex == 33 || staffIndex == 34);
    const bool piano = isBand ? staffIndex == 13 || staffIndex == 14 : staffIndex == 29 || staffIndex == 30;
    const bool keyboard = isBand ? piano : staffIndex >= 27 && staffIndex <= 32;
    const bool strings = !isBand && staffIndex >= 35;
    const bool wind = isBand ? staffIndex < 13 : staffIndex < 23;
    const auto musicPlan = music(kind,staffIndex);
    std::array<std::vector<Id>,2> previousNotes;
    std::array<unsigned,2> lyricLeft{}, lyricRemaining{};
    if (choir)
        for (const auto& cell : musicPlan)
            for (unsigned v = 0; v < 2; ++v)
                for (const auto& event : cell[v])
                    if (!event.notes.empty()) ++lyricRemaining[v];
    unsigned phraseBar = 0;
    unsigned lastActive = 0;
    for (unsigned b = 0; b < bars.size(); ++b) {
        const auto& voices = musicPlan[b];
        if (voices[0].empty()) {
            for (auto& notes : previousNotes) notes.clear();
            lyricLeft = {};
            phraseBar = 0;
            continue;
        }
        const auto plan = barPlan(kind,b+1);
        const auto totalTicks = 192*plan.numerator/plan.denominator;
        auto addSpan = [&](m::SpannerData span) {
            tree.add(flow, Slot::flow_spanners, std::move(span));
        };
        const auto cell = tree.add(timeline,Slot::timeline_cells,m::CellData{bars[b],{}});
        std::vector<Id> events, pitched;
        auto lyricStream = stream(kind,static_cast<Purpose>(12),staffIndex,b);
        for (unsigned v = 0; v < 2; ++v) {
            if (voices[v].empty()) { previousNotes[v].clear(); continue; }
            m::VoiceData voiceData;
            voiceData.number = v+1;
            if (!voices[1].empty()) voiceData.stem = v ? m::StemChoice::down : m::StemChoice::up;
            const auto voice = tree.add(cell,Slot::cell_voices,voiceData);
            Id tuplet;
            for (const auto& e : voices[v]) {
                const bool tuple = e.pattern == Pattern::triplet || e.pattern == Pattern::sextuplet;
                if (tuple && e.member == 0) {
                    m::TupletData data;
                    if (e.pattern == Pattern::sextuplet) {
                        data.actual = 6; data.normal = 4; data.unit = {BaseValue::n16th,0};
                    }
                    tuplet = tree.add(voice, Slot::voice_items, data);
                }
                m::EventData data;
                data.variant = !e.notes.empty() || e.hit != Hit::none || e.slash ?
                    m::EventVariant::chord : m::EventVariant::rest;
                data.value = noteValue(e);
                const auto event = tree.add(tuple ? tuplet : voice,
                    tuple ? Slot::tuplet_items : Slot::voice_items, data);
                if (!v && data.variant == m::EventVariant::chord) events.push_back(event);
                std::vector<Id> current;
                for (std::size_t n = 0; n < e.notes.size(); ++n) {
                    m::NoteData note;
                    if (e.tiedFromPrevious) {
                        auto& prior = std::get<m::NoteData>(tree.get(previousNotes[v].at(n)).data);
                        note.pitch = prior.pitch;
                    } else note.pitch = spell(e.notes[n].midi,plan.fifths,e.notes[n].alteration);
                    const auto id = tree.add(event,Slot::event_notes,note);
                    if (e.tiedFromPrevious)
                        std::get<m::NoteData>(tree.get(previousNotes[v].at(n)).data).tie_target = id;
                    current.push_back(id);
                }
                if (!v && !current.empty()) pitched.push_back(current.front());
                previousNotes[v] = std::move(current);
                if (e.slash) {
                    m::NoteData note;
                    note.kind = m::PitchKind::slash;
                    tree.add(event,Slot::event_notes,note);
                }
                if (e.hit != Hit::none) {
                    auto drum = [&](Hit hit) {
                        m::NoteData note;
                        note.kind = m::PitchKind::unpitched;
                        note.component = kit.components[static_cast<unsigned>(hit)];
                        tree.add(event,Slot::event_notes,note);
                    };
                    if (e.hit == Hit::kickSnare) { drum(Hit::kick); drum(Hit::snare); }
                    else drum(e.hit);
                }
                for (Mark mark : {e.first,e.second})
                    if (mark != Mark::none)
                        tree.add(event,Slot::event_attachments,attachment(articulation(mark)));
                if (plan.fermata && &e == &voices[v].back() && !v)
                    tree.add(event,Slot::event_attachments,attachment(m::Articulation{m::ArticulationKind::fermata}));
                if (choir && data.variant == m::EventVariant::chord) {
                    m::LyricSyllable lyric;
                    lyric.text.push_back(run(syllables[lyricStream.uniform(0,63)]));
                    if (lyricLeft[v]) {
                        lyric.syllabic = lyricLeft[v] == 1 ? m::Syllabic::end : m::Syllabic::middle;
                        --lyricLeft[v];
                    } else if (lyricRemaining[v] > 1 && chance(lyricStream,40)) {
                        lyric.syllabic = m::Syllabic::begin;
                        lyricLeft[v] = std::min(lyricRemaining[v]-1,lyricStream.uniform(1,2));
                    }
                    tree.add(event,Slot::event_attachments,attachment(lyric));
                    --lyricRemaining[v];
                }
            }
        }
        const auto first = at(bars[b]);
        const auto last = at(bars[b],totalTicks);
        auto dyn = stream(kind,static_cast<Purpose>(8),staffIndex,b);
        if (!phraseBar || (phraseBar % (isBand ? 2U : 4U) == 0 && (isBand || chance(dyn,50)))) {
            m::Dynamic dynamic;
            dynamic.kind = static_cast<m::DynamicKind>(dyn.uniform(static_cast<unsigned>(m::DynamicKind::p),
                                                                static_cast<unsigned>(m::DynamicKind::ff)));
            tree.add(timeline,Slot::timeline_attachments,attachment(dynamic,first));
        }
        auto hairpin = stream(kind,static_cast<Purpose>(9),staffIndex,b);
        if (chance(hairpin,45)) {
            m::Hairpin value;
            value.kind = chance(hairpin,50) ? m::HairpinKind::crescendo : m::HairpinKind::diminuendo;
            const auto beat = plan.denominator == 8 ? 72U : 48U;
            const auto span = std::min(totalTicks,beat*hairpin.uniform(1,4));
            addSpan(timeSpan(value,first,at(bars[b],span),staff));
        }
        auto slur = stream(kind,static_cast<Purpose>(10),staffIndex,b);
        if ((wind || strings || choir || keyboard) && events.size() >= 2 && chance(slur,keyboard ? 50 : 60)) {
            const auto count = std::min(static_cast<unsigned>(events.size()),slur.uniform(2,8));
            if (!pitched.empty())
                addSpan(elementSpan(m::Slur{},events.front(),events[count-1],m::AnchorKind::event));
        }
        auto text = stream(kind,static_cast<Purpose>(11),staffIndex,b);
        const bool fill = isBand && staffIndex == 17 && b%8 == 7;
        if (fill || chance(text,5)) {
            constexpr const char* choices[]{"espr.","dolce","sub. p","solo","tutti"};
            m::Text value;
            value.kind = m::TextKind::expression;
            value.runs.push_back(run(fill ? "fill" : choices[text.uniform(0,4)]));
            tree.add(timeline,Slot::timeline_attachments,attachment(value,first));
        }
        if (isBand && (staffIndex == 13 || staffIndex == 15)) {
            constexpr int roots[]{0,9,2,7,4,9,2,7,5,5,4,9,2,7,0,0};
            using Q = m::ChordQuality;
            using E = m::ChordExtension;
            constexpr Q qualities[]{Q::major,Q::minor,Q::minor,Q::dominant,Q::minor,Q::dominant,Q::minor,Q::dominant,
                Q::major,Q::minor,Q::minor,Q::dominant,Q::minor,Q::suspended_4,Q::major,Q::major};
            constexpr E extensions[]{E::major_seventh,E::seventh,E::seventh,E::seventh,E::seventh,E::seventh,E::seventh,E::seventh,
                E::major_seventh,E::sixth,E::seventh,E::seventh,E::seventh,E::seventh,E::sixth,E::sixth};
            for (unsigned ticks = 0; ticks < totalTicks; ticks += 96) {
                const auto index = (b*2+ticks/96)%16;
                const int midi = 60+(7*plan.fifths+36)%12+roots[index];
                const auto pitch = spell(midi,plan.fifths);
                m::ChordSymbol symbol;
                symbol.harmony.root = m::ChordStep{pitch.letter(),pitch.alteration()};
                symbol.harmony.quality = qualities[index];
                symbol.harmony.extension = extensions[index];
                if (index == 11) symbol.harmony.alterations.push_back({9,Rational::integer(-1)});
                tree.add(timeline,Slot::timeline_attachments,attachment(symbol,at(bars[b],ticks)));
            }
        }
        auto lines = stream(kind,static_cast<Purpose>(14),staffIndex,b);
        // A pedal covers one active bar per pair; one model line per piano.
        if (piano && staffIndex == (isBand ? 14U : 30U) && lastActive++%2 == 0)
            addSpan(timeSpan(m::Pedal{},first,last,staff));
        if ((keyboard || strings) && chance(lines,2)) addSpan(timeSpan(m::OctaveLine{},first,last,staff));
        if (!isBand && (staffIndex < 12 || strings) && chance(lines,1)) {
            auto span = timeSpan(m::TrillLine{true},first,last,staff);
            span.scope = m::SpannerScope::voice;
            span.voice = 1;
            addSpan(std::move(span));
        }
        if (!isBand && (strings || (staffIndex >= 12 && staffIndex < 23) ||
                        staffIndex == 27 || staffIndex == 28) && pitched.size() >= 2 && chance(lines,1) &&
            chance(lines,50))
            addSpan(elementSpan(m::Glissando{},pitched.front(),pitched.back(),m::AnchorKind::note));
        ++phraseBar;
    }
}


void makeLayouts(m::Score& score, Score kind, const Ensemble& ensemble) {
    auto make = [&](std::string name, m::LayoutKind layoutKind, std::vector<Id> players) {
        m::LayoutData layout;
        layout.name = std::move(name);
        layout.kind = layoutKind;
        layout.players = std::move(players);
        const bool full = layoutKind == m::LayoutKind::full_score;
        layout.concert_pitch = full;
        layout.multibar_rests = !full;
        layout.page_setup.page_class = full ? m::PageClass::tabloid : m::PageClass::letter;
        layout.page_setup.orientation = full && kind == Score::band ?
            m::Orientation::landscape : m::Orientation::portrait;
        auto size = m::page_class_size(layout.page_setup.page_class);
        if (layout.page_setup.orientation == m::Orientation::landscape)
            std::swap(size.width,size.height);
        layout.page_setup.width = size.width;
        layout.page_setup.height = size.height;
        layout.page_setup.staff_height = full ? (kind == Score::band ? 5500 : 5000) : 7000;
        Tree tree(score);
        const auto id = tree.add({},Slot::score_layouts,layout);
        tree.add(id,Slot::layout_condensing_settings,m::CondensingSettingsData{});
        if (full) for (Id staff : ensemble.staves) {
            m::StaffOverrideData override;
            override.staff = staff;
            override.values.visibility = m::StaffVisibilitySetting::always_shown;
            tree.add(id,Slot::layout_staff_overrides,override);
        }
        tree.apply(score);
    };
    make("Full score",m::LayoutKind::full_score,ensemble.players);
    for (Id player : ensemble.players)
        make(std::get<m::PlayerData>(score.find(player)->data).name_full,
             m::LayoutKind::part,{player});
}

} // namespace

model::Score generate(Score kind) {
    const bool isBand = kind == Score::band;
    const unsigned count = isBand ? 200U : 300U;
    // Fixed version-4 UUID bits for each synthetic parameter set, using no OS
    // entropy. IDs descend solely from the model's allocation sequence.
    Stream rng = stream(kind,Purpose::other,0,0);
    std::array<std::uint8_t,16> bytes{};
    for (unsigned half = 0; half < 2; ++half) {
        const auto value = rng.next();
        for (unsigned i = 0; i < 8; ++i)
            bytes[half*8+i] = static_cast<std::uint8_t>(value >> (i*8));
    }
    auto score = take(m::Score::create(m::DocumentId::from_random_bytes(bytes)),"create score");
    const std::string title = isBand ? "BB-18x200" : "ORCH-40x300";
    auto titleSet = take(m::make_set(score,{},m::Property::score_title,
        std::optional<std::string>(title)),"set title");
    score = take(m::apply_primitive(score,titleSet),"apply title");
    auto ensemble = makeEnsemble(score,kind);
    makeLayouts(score,kind,ensemble);
    if (isBand) {
        m::PlaybackSettingsData playback;
        playback.default_feel.builtin = m::BuiltInFeel::medium;
        playback.auto_marking.enabled = true;
        append(score,{},Slot::score_playback_settings,playback);
    }
    Tree tree(score);
    m::FlowData flowData;
    flowData.title = title;
    flowData.players = ensemble.players;
    const auto flow = tree.add({},Slot::score_flows,flowData);
    std::vector<Id> bars;
    for (unsigned b = 0; b < count; ++b) {
        const auto plan = barPlan(kind,b+1);
        m::BarData data;
        data.actual_duration = fraction(plan.numerator,plan.denominator);
        data.start_repeat = plan.repeatStart;
        if (plan.firstEnding) data.end_repeat = m::EndRepeat{};
        if (b+1 == count) data.end_barline = m::BarlineKind::final_bar;
        bars.push_back(tree.add(flow,Slot::flow_bars,data));
    }
    for (std::size_t i = 0; i < ensemble.players.size(); ++i)
        tree.add(flow,Slot::flow_instrument_changes,m::InstrumentChangeData{
            ensemble.players[i],at(bars.front()),ensemble.instruments[i]});

    Bar previous{};
    Id segno, toCoda, coda;
    for (unsigned b = 0; b < count; ++b) {
        const auto plan = barPlan(kind,b+1);
        const auto first = at(bars[b]);
        const auto last = at(bars[b],192*plan.numerator/plan.denominator);
        if (b == 0 || plan.numerator != previous.numerator || plan.denominator != previous.denominator) {
            m::MeterChangeData change;
            change.position = first;
            change.meter.groups = {{ {static_cast<std::int64_t>(plan.numerator)}, plan.denominator }};
            tree.add(flow,Slot::flow_meter_changes,change);
        }
        if (b == 0 || plan.fifths != previous.fifths) {
            m::KeyChangeData change;
            change.position = first;
            change.key.fifths = plan.fifths;
            change.key.mode = m::KeyMode::major;
            tree.add(flow,Slot::flow_key_changes,change);
        }
        if (b == 0 || plan.bpm != previous.bpm || plan.dottedBeat != previous.dottedBeat) {
            m::TempoMarkData change;
            change.position = first;
            change.bpm = Rational::integer(static_cast<std::int32_t>(plan.bpm));
            change.beat_unit = {BaseValue::quarter,plan.dottedBeat ? 1 : 0};
            change.display = m::TempoDisplay::metronome_only;
            tree.add(flow,Slot::flow_tempo_marks,change);
        }
        if (plan.rehearsal) {
            m::RehearsalMark mark;
            tree.add(flow,Slot::flow_attachments,attachment(mark,first));
        }
        if (plan.firstEnding || plan.secondEnding) {
            m::Volta volta;
            volta.endings = {plan.firstEnding ? 1 : 2};
            tree.add(flow,Slot::flow_spanners,timeSpan(volta,first,last));
        }
        auto marker = [&](m::MarkerKind markerKind, const char* label, m::Anchor anchor) {
            m::MarkerData data;
            data.kind = markerKind;
            data.position = anchor;
            data.label = label;
            return tree.add(flow,Slot::flow_markers,data);
        };
        if (plan.segno) segno = marker(m::MarkerKind::segno,"segno",first);
        if (plan.toCoda) toCoda = marker(m::MarkerKind::to_coda,"to-coda",last);
        if (plan.coda) coda = marker(m::MarkerKind::coda,"coda",first);
        previous = plan;
    }
    const unsigned jumpBar = isBand ? 183 : 287;
    m::JumpData jump;
    const auto jumpPlan = barPlan(kind,jumpBar+1);
    jump.position = at(bars[jumpBar],192*jumpPlan.numerator/jumpPlan.denominator);
    jump.kind = m::JumpKind::dal_segno;
    jump.ending = m::JumpEnding::al_coda;
    jump.target = segno;
    jump.play_until = toCoda;
    jump.continue_at = coda;
    tree.add(flow,Slot::flow_jumps,jump);
    if (!isBand) {
        for (const unsigned first : {235U,295U}) {
            const unsigned end = first == 235 ? 239 : 298;
            const auto bar = barPlan(kind,end+1);
            m::TempoChange rit;
            // The final ritardando has no following tempo mark; use a
            // documented provisional target of 75% of its start tempo.
            rit.target.kind = first == 235 ? m::TempoTargetKind::next_mark : m::TempoTargetKind::percentage;
            if (first == 295) rit.target.value = Rational::integer(75);
            tree.add(flow,Slot::flow_spanners,timeSpan(rit,at(bars[first]),
                at(bars[end],192*bar.numerator/bar.denominator)));
        }
    }
    for (unsigned i = 0; i < ensemble.staves.size(); ++i) {
        m::StaffTimelineData data;
        data.staff = ensemble.staves[i];
        const auto timeline = tree.add(flow,Slot::flow_staff_timelines,data);
        musicTree(tree,flow,timeline,data.staff,ensemble.kits[i],kind,i,bars);
    }
    tree.apply(score);
    if (auto validated = m::validate_document(score); !validated)
        failed(validated.error(),"validate_document");
    return score;
}

} // namespace jubelle::jg1
