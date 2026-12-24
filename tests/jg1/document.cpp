// JG1 reference documents (SPEC-900 section 5.3.2, Appendix A), T-M01-11.
//
// The musical content comes from the plans of plan.h (bars, activity,
// rhythm) and events.h (rests, ties, pitches, chords, percussion,
// articulations), unchanged. This file adds what those plans leave out:
// the ensembles (A.2), the global plans as model objects (A.3: meters, keys,
// tempo, rehearsal marks, repeats and jumps), the markings of A.4 other than
// articulations, and the layouts (R-25 stage 6), and builds the document
// only through the public model primitives (R-24).
//
// Building order (each step one or more Create primitives, IDs allocated
// just before each by AllocateIds, so IDs are a function of the plans only):
// drum kits, players, the flow (bars, meters, keys, tempo marks, markers,
// jumps, instrument changes, rehearsal marks, voltas, gradual tempo
// changes, swing), one subtree per staff timeline (cells, voices, items,
// notes, ties, event and staff attachments), the spanners of each staff,
// then the layouts.
#include "document.h"

#include "events.h"
#include "jubelle/model/layouts.h"
#include "jubelle/model/primitive.h"
#include "jubelle/model/time.h"

#include <algorithm>
#include <array>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace jubelle::jg1 {
namespace {

namespace m = jubelle::model;
using core::Result;
using m::Id;
using m::Object;
using m::Slot;

#define JG1_TRY(expr)                                                                         \
    do {                                                                                     \
        auto jg1_result = (expr);                                                            \
        if (!jg1_result) return core::fail(jg1_result.error());                              \
    } while (false)

m::Rational rational(std::int64_t num, std::int64_t den) {
    return m::Rational::make(num, den).value();
}
// Plan units: 48 per quarter, 192 per whole note.
m::Rational units(unsigned u) { return rational(u, 192); }
template <class E> constexpr std::size_t ix(E e) { return static_cast<std::size_t>(e); }

// --- Ensembles (A.2) ------------------------------------------------------------------------

enum class Kit { none, orchestra1, orchestra2, drum_set };
struct StaffSpec { m::Clef clef; };
struct PlayerSpec {
    const char* name;
    const char* abbreviation;
    const char* type_id;
    m::InstrumentFamily family;
    int steps, semitones; // transposition: concert = written + interval
    unsigned staves;
    Kit kit;
};

constexpr m::Clef treble{m::ClefKind::g, 2, 0};
constexpr m::Clef bass{m::ClefKind::f, 4, 0};
constexpr m::Clef alto{m::ClefKind::c, 3, 0};
constexpr m::Clef percussion{m::ClefKind::percussion, 3, 0};

using F = m::InstrumentFamily;
// ORCH-40 in score order (A.2), staff indexes as in events.h.
constexpr PlayerSpec orchestra_players[]{
    {"Piccolo", "Picc.", "jg1.piccolo", F::woodwind, 7, 12, 1, Kit::none},
    {"Flute 1", "Fl. 1", "jg1.flute", F::woodwind, 0, 0, 1, Kit::none},
    {"Flute 2", "Fl. 2", "jg1.flute", F::woodwind, 0, 0, 1, Kit::none},
    {"Oboe 1", "Ob. 1", "jg1.oboe", F::woodwind, 0, 0, 1, Kit::none},
    {"Oboe 2", "Ob. 2", "jg1.oboe", F::woodwind, 0, 0, 1, Kit::none},
    {"Cor anglais", "C. a.", "jg1.cor-anglais", F::woodwind, -4, -7, 1, Kit::none},
    {"Clarinet in Bb 1", "Cl. 1", "jg1.clarinet-bflat", F::woodwind, -1, -2, 1, Kit::none},
    {"Clarinet in Bb 2", "Cl. 2", "jg1.clarinet-bflat", F::woodwind, -1, -2, 1, Kit::none},
    {"Bass clarinet", "B. cl.", "jg1.bass-clarinet", F::woodwind, -8, -14, 1, Kit::none},
    {"Bassoon 1", "Bsn. 1", "jg1.bassoon", F::woodwind, 0, 0, 1, Kit::none},
    {"Bassoon 2", "Bsn. 2", "jg1.bassoon", F::woodwind, 0, 0, 1, Kit::none},
    {"Contrabassoon", "Cbsn.", "jg1.contrabassoon", F::woodwind, -7, -12, 1, Kit::none},
    {"Horn in F 1", "Hn. 1", "jg1.horn-f", F::brass, -4, -7, 1, Kit::none},
    {"Horn in F 2", "Hn. 2", "jg1.horn-f", F::brass, -4, -7, 1, Kit::none},
    {"Horn in F 3", "Hn. 3", "jg1.horn-f", F::brass, -4, -7, 1, Kit::none},
    {"Horn in F 4", "Hn. 4", "jg1.horn-f", F::brass, -4, -7, 1, Kit::none},
    {"Trumpet in Bb 1", "Tpt. 1", "jg1.trumpet-bflat", F::brass, -1, -2, 1, Kit::none},
    {"Trumpet in Bb 2", "Tpt. 2", "jg1.trumpet-bflat", F::brass, -1, -2, 1, Kit::none},
    {"Trumpet in Bb 3", "Tpt. 3", "jg1.trumpet-bflat", F::brass, -1, -2, 1, Kit::none},
    {"Trombone 1", "Tbn. 1", "jg1.trombone", F::brass, 0, 0, 1, Kit::none},
    {"Trombone 2", "Tbn. 2", "jg1.trombone", F::brass, 0, 0, 1, Kit::none},
    {"Bass trombone", "B. tbn.", "jg1.bass-trombone", F::brass, 0, 0, 1, Kit::none},
    {"Tuba", "Tba.", "jg1.tuba", F::brass, 0, 0, 1, Kit::none},
    {"Timpani", "Timp.", "jg1.timpani", F::percussion, 0, 0, 1, Kit::none},
    {"Percussion 1", "Perc. 1", "jg1.percussion-drums", F::percussion, 0, 0, 1, Kit::orchestra1},
    {"Percussion 2", "Perc. 2", "jg1.percussion-metals", F::percussion, 0, 0, 1, Kit::orchestra2},
    {"Glockenspiel", "Glk.", "jg1.glockenspiel", F::percussion, 14, 24, 1, Kit::none},
    {"Harp", "Hp.", "jg1.harp", F::plucked, 0, 0, 2, Kit::none},
    {"Piano", "Pno.", "jg1.piano", F::keyboards, 0, 0, 2, Kit::none},
    {"Celesta", "Cel.", "jg1.celesta", F::keyboards, 7, 12, 2, Kit::none},
    {"Sopranos and Altos", "S. A.", "jg1.choir-upper", F::voices, 0, 0, 1, Kit::none},
    {"Tenors and Basses", "T. B.", "jg1.choir-lower", F::voices, 0, 0, 1, Kit::none},
    {"Violins I", "Vln. I", "jg1.violin", F::strings, 0, 0, 1, Kit::none},
    {"Violins II", "Vln. II", "jg1.violin", F::strings, 0, 0, 1, Kit::none},
    {"Violas", "Vla.", "jg1.viola", F::strings, 0, 0, 1, Kit::none},
    {"Cellos", "Vc.", "jg1.cello", F::strings, 0, 0, 1, Kit::none},
    {"Double basses", "Cb.", "jg1.double-bass", F::strings, -7, -12, 1, Kit::none},
};
// BB-18 (A.2).
constexpr PlayerSpec band_players[]{
    {"Alto Sax 1", "A. Sx. 1", "jg1.alto-sax", F::woodwind, -5, -9, 1, Kit::none},
    {"Alto Sax 2", "A. Sx. 2", "jg1.alto-sax", F::woodwind, -5, -9, 1, Kit::none},
    {"Tenor Sax 1", "T. Sx. 1", "jg1.tenor-sax", F::woodwind, -8, -14, 1, Kit::none},
    {"Tenor Sax 2", "T. Sx. 2", "jg1.tenor-sax", F::woodwind, -8, -14, 1, Kit::none},
    {"Baritone Sax", "Bar. Sx.", "jg1.baritone-sax", F::woodwind, -12, -21, 1, Kit::none},
    {"Trumpet 1", "Tpt. 1", "jg1.trumpet-bflat", F::brass, -1, -2, 1, Kit::none},
    {"Trumpet 2", "Tpt. 2", "jg1.trumpet-bflat", F::brass, -1, -2, 1, Kit::none},
    {"Trumpet 3", "Tpt. 3", "jg1.trumpet-bflat", F::brass, -1, -2, 1, Kit::none},
    {"Trumpet 4", "Tpt. 4", "jg1.trumpet-bflat", F::brass, -1, -2, 1, Kit::none},
    {"Trombone 1", "Tbn. 1", "jg1.trombone", F::brass, 0, 0, 1, Kit::none},
    {"Trombone 2", "Tbn. 2", "jg1.trombone", F::brass, 0, 0, 1, Kit::none},
    {"Trombone 3", "Tbn. 3", "jg1.trombone", F::brass, 0, 0, 1, Kit::none},
    {"Bass Trombone", "B. Tbn.", "jg1.bass-trombone", F::brass, 0, 0, 1, Kit::none},
    {"Piano", "Pno.", "jg1.piano", F::keyboards, 0, 0, 2, Kit::none},
    {"Guitar", "Gtr.", "jg1.guitar", F::plucked, -7, -12, 1, Kit::none},
    {"Bass", "Bass", "jg1.bass", F::strings, -7, -12, 1, Kit::none},
    {"Drums", "Dr.", "jg1.drum-set", F::percussion, 0, 0, 1, Kit::drum_set},
};

std::span<const PlayerSpec> players_of(Score score) {
    if (score == Score::band) return band_players;
    return orchestra_players;
}

m::Clef clef_for(Score score, unsigned staff, Kit kit) {
    if (kit != Kit::none) return percussion;
    if (score == Score::orchestra && staff == 37) return alto;
    const auto r = range(score, staff, 0);
    return r.low + r.high >= 2 * 58 ? treble : bass;
}

struct Component {
    Hit hit;
    const char* name;
    const char* short_name;
    m::StemExportCategoryKind category;
    int position, midi, voice;
    const char* notehead;
};
using SK = m::StemExportCategoryKind;
constexpr Component orchestra1_kit[]{
    {Hit::snare, "Snare drum", "S. D.", SK::snare, 1, 38, 1, "noteheadBlack"},
    {Hit::bassDrum, "Bass drum", "B. D.", SK::kick, -3, 36, 1, "noteheadBlack"},
};
constexpr Component orchestra2_kit[]{
    {Hit::cymbal, "Cymbals", "Cym.", SK::crash_cymbal, 5, 49, 1, "noteheadXBlack"},
    {Hit::triangle, "Triangle", "Tri.", SK::other_percussion, 3, 81, 1, "noteheadTriangleUpBlack"},
    {Hit::tamTam, "Tam-tam", "T.-t.", SK::other_percussion, -1, 52, 1, "noteheadBlack"},
};
// [confirm] SPEC-900 A.2 lists the drum-set components; open hi-hat and
// hi-hat pedal exist in the kit but the JG1 plans never play them.
constexpr Component drum_set_kit[]{
    {Hit::kick, "Kick", "Kick", SK::kick, -3, 36, 2, "noteheadBlack"},
    {Hit::snare, "Snare", "Sn.", SK::snare, 1, 38, 2, "noteheadBlack"},
    {Hit::hat, "Closed hi-hat", "C. HH", SK::closed_hi_hat, 5, 42, 1, "noteheadXBlack"},
    {Hit::none, "Open hi-hat", "O. HH", SK::open_hi_hat, 6, 46, 1, "noteheadCircleX"},
    {Hit::none, "Hi-hat pedal", "Ped. HH", SK::hi_hat_pedal, -5, 44, 2, "noteheadXBlack"},
    {Hit::ride, "Ride", "Ride", SK::ride_cymbal, 4, 51, 1, "noteheadXBlack"},
    {Hit::crash, "Crash", "Cr.", SK::crash_cymbal, 7, 49, 1, "noteheadXBlack"},
    {Hit::highTom, "High tom", "H. T.", SK::high_tom, 3, 50, 2, "noteheadBlack"},
    {Hit::midTom, "Mid tom", "M. T.", SK::mid_tom, 2, 47, 2, "noteheadBlack"},
    {Hit::floorTom, "Floor tom", "F. T.", SK::floor_tom, -1, 41, 2, "noteheadBlack"},
};
std::span<const Component> components_of(Kit kit) {
    switch (kit) {
    case Kit::orchestra1: return orchestra1_kit;
    case Kit::orchestra2: return orchestra2_kit;
    case Kit::drum_set: return drum_set_kit;
    case Kit::none: break;
    }
    return {};
}

// --- Pitch spelling ----------------------------------------------------------------------------

// The concert pitch of a plan note in a major key of `fifths`: the in-key
// degree's letter, raised or lowered by the note's chromatic alteration
// (A.4 pitch walk; the plan's alteration is the offset from that degree).
m::SpelledPitch spell(int midi, int alteration, int fifths) {
    const int base = midi - alteration;
    const int tonic_semitone = ((7 * fifths) % 12 + 12) % 12;
    const int tonic_letter = ((4 * fifths) % 7 + 7) % 7;
    constexpr int major[]{0, 2, 4, 5, 7, 9, 11};
    const int above = ((base - tonic_semitone) % 12 + 12) % 12;
    int degree = 0;
    for (int d = 0; d < 7; ++d)
        if (major[d] == above) degree = d;
    const auto letter = static_cast<m::Letter>((tonic_letter + degree) % 7);
    const int natural = static_cast<int>(m::letter_semitone(letter));
    for (int octave = base / 12 - 2; octave <= base / 12; ++octave) {
        const int k = base - (12 * (octave + 1) + natural);
        if (k >= -2 && k <= 2)
            return m::SpelledPitch::make(letter, m::Rational::integer(k + alteration), octave).value();
    }
    return {};
}

// --- Tree building ---------------------------------------------------------------------------

// One subtree in pre-order. IDs are assigned consecutively from the
// allocator's next value; commit() allocates exactly that many IDs and
// creates the subtree, so no other allocation may happen in between.
struct Tree {
    std::uint64_t next;
    m::Subtree objects;

    explicit Tree(const m::Score& score) : next(score.allocator().next_value()) {}
    std::size_t root(Id parent, Slot slot, m::ObjectData data) {
        objects.push_back(Object{Id::from_value(next++), parent, slot, std::move(data)});
        return objects.size() - 1;
    }
    std::size_t child(std::size_t owner, Slot slot, m::ObjectData data) {
        const Id id = Id::from_value(next++);
        m::children_of(objects[owner].data, slot)->push_back(id);
        objects.push_back(Object{id, objects[owner].id, slot, std::move(data)});
        return objects.size() - 1;
    }
    Id id(std::size_t index) const { return objects[index].id; }
    template <class T> T& data(std::size_t index) { return std::get<T>(objects[index].data); }
};

struct Builder {
    m::Score score;
    std::uint64_t primitives = 0;

    Result<void> apply(m::Primitive p) {
        auto next = m::apply_primitive(score, p);
        if (!next) return core::fail(next.error());
        score = std::move(next).value();
        ++primitives;
        return {};
    }
    Result<void> commit(Tree& tree, std::size_t index) {
        if (tree.objects.empty()) return {};
        const Object& root = tree.objects.front();
        JG1_TRY(apply(m::AllocateIdsPrimitive{tree.objects.size()}));
        JG1_TRY(apply(m::CreatePrimitive{root.parent, root.slot, index, std::move(tree.objects)}));
        tree.objects.clear();
        return {};
    }
    Result<void> plan(Result<std::vector<m::Primitive>> steps) {
        if (!steps) return core::fail(steps.error());
        for (auto& p : *steps) JG1_TRY(apply(std::move(p)));
        return {};
    }
};

// --- Global plans (A.3) -----------------------------------------------------------------

struct Global {
    Score score;
    unsigned bars;       // bars generated
    unsigned full;       // the document's length
    std::vector<Bar> plan;
    std::vector<Id> bar_ids;
    Id flow;
    bool has(unsigned printed) const { return printed >= 1 && printed <= bars; }
    m::Rational duration(unsigned b) const { return rational(plan[b].numerator, plan[b].denominator); }
    m::Anchor at(unsigned b, unsigned offset = 0) const { return {bar_ids[b], units(offset), 0}; }
    // The end of bar b as an anchor: the start of the next bar, or the end
    // of the last bar.
    m::Anchor end_of(unsigned b) const {
        if (b + 1 < bars) return {bar_ids[b + 1], m::Rational(), 0};
        return {bar_ids[b], duration(b), 0};
    }
    unsigned bar_units(unsigned b) const { return 192 * plan[b].numerator / plan[b].denominator; }
    unsigned beat_units(unsigned b) const { return plan[b].dottedBeat ? 72U : 48U; }
};

m::Meter meter_of(const Bar& bar) {
    m::Meter meter;
    meter.groups = {m::MeterGroup{{static_cast<std::int64_t>(bar.numerator)},
                                  static_cast<std::int64_t>(bar.denominator)}};
    return meter;
}

m::KeySignature key_of(int fifths) {
    m::KeySignature key;
    key.fifths = fifths;
    key.mode = m::KeyMode::major;
    return key;
}

m::AttachmentData attachment(m::AttachmentContent content, m::Anchor position = {}) {
    m::AttachmentData a;
    a.content = std::move(content);
    a.position = position;
    return a;
}

m::SpannerData time_spanner(m::SpannerContent content, m::SpannerScope scope, Id staff,
                            m::Anchor start, m::Anchor end) {
    m::SpannerData s;
    s.content = std::move(content);
    s.ends.kind = m::AnchorKind::time;
    s.ends.start.position = start;
    s.ends.end.position = end;
    s.scope = scope;
    s.staff = staff;
    return s;
}

std::vector<m::TextRun> runs(std::string text) {
    m::TextRun run;
    run.value = std::move(text);
    return {run};
}

// --- Markings (A.4) -----------------------------------------------------------------------

m::AttachmentContent mark_content(Mark mark) {
    using enum Mark;
    using AK = m::ArticulationKind;
    auto jazz = [](m::JazzKind kind, m::JazzLength length = m::JazzLength::short_length) {
        m::JazzArticulation j;
        j.kind = kind;
        j.length = length;
        return m::AttachmentContent{j};
    };
    switch (mark) {
    case staccato: return m::Articulation{AK::staccato};
    case accent: return m::Articulation{AK::accent};
    case tenuto: return m::Articulation{AK::tenuto};
    case marcato: return m::Articulation{AK::marcato};
    case staccatissimo: return m::Articulation{AK::staccatissimo_wedge};
    // [confirm] A.4 lists "fall" and "short fall" for HN: a long and a short
    // fall.
    case fall: return jazz(m::JazzKind::fall, m::JazzLength::long_length);
    case shortFall: return jazz(m::JazzKind::fall);
    case doit: return jazz(m::JazzKind::doit);
    case scoop: return jazz(m::JazzKind::scoop);
    case plop: return jazz(m::JazzKind::plop);
    case none: break;
    }
    return m::Articulation{AK::staccato};
}

// 64 neutral syllables (A.4 lyrics).
std::string syllable(unsigned index) {
    constexpr const char* consonants[]{"l", "d", "n", "m", "t", "s", "v", "r"};
    constexpr const char* vowels[]{"a", "e", "i", "o", "u", "ah", "oh", "ee"};
    return std::string(consonants[index / 8 % 8]) + vowels[index % 8];
}

// The chord-symbol cycle of A.4, in C: root degree (0 = C ... 6 = B),
// quality, extension, and A7b9's flat ninth.
struct CycleChord { int degree; m::ChordQuality quality; m::ChordExtension extension; bool flat9; };
constexpr CycleChord cycle[]{
    {0, m::ChordQuality::major, m::ChordExtension::major_seventh, false},
    {5, m::ChordQuality::minor, m::ChordExtension::seventh, false},
    {1, m::ChordQuality::minor, m::ChordExtension::seventh, false},
    {4, m::ChordQuality::dominant, m::ChordExtension::seventh, false},
    {2, m::ChordQuality::minor, m::ChordExtension::seventh, false},
    {5, m::ChordQuality::dominant, m::ChordExtension::seventh, false},
    {1, m::ChordQuality::minor, m::ChordExtension::seventh, false},
    {4, m::ChordQuality::dominant, m::ChordExtension::seventh, false},
    {3, m::ChordQuality::major, m::ChordExtension::major_seventh, false},
    {3, m::ChordQuality::minor, m::ChordExtension::sixth, false},
    {2, m::ChordQuality::minor, m::ChordExtension::seventh, false},
    {5, m::ChordQuality::dominant, m::ChordExtension::seventh, true},
    {1, m::ChordQuality::minor, m::ChordExtension::seventh, false},
    {4, m::ChordQuality::suspended_4, m::ChordExtension::seventh, false},
    {0, m::ChordQuality::major, m::ChordExtension::sixth, false},
    {0, m::ChordQuality::major, m::ChordExtension::sixth, false},
};

m::ChordSymbol chord_symbol(unsigned slot, int fifths) {
    constexpr int major[]{0, 2, 4, 5, 7, 9, 11};
    const auto& c = cycle[slot % 16];
    // The root transposed to the key: the scale degree's spelled pitch.
    const auto root = spell(60 + ((7 * fifths) % 12 + 12) % 12 + major[c.degree], 0, fifths);
    m::ChordSymbol symbol;
    symbol.harmony.root = m::ChordStep{root.letter(), root.alteration()};
    symbol.harmony.quality = c.quality;
    symbol.harmony.extension = c.extension;
    if (c.flat9) symbol.harmony.alterations.push_back(m::ChordDegree{9, m::Rational::integer(-1)});
    return symbol;
}

constexpr m::DynamicKind dynamic_choices[]{m::DynamicKind::pp, m::DynamicKind::p,
                                           m::DynamicKind::mp, m::DynamicKind::mf,
                                           m::DynamicKind::f, m::DynamicKind::ff};
constexpr const char* text_choices[]{"espr.", "dolce", "sub. p", "solo", "tutti"};

// Families of A.4 for the markings this file adds.
struct Family {
    unsigned slur_percent = 0; // per active staff-bar
    bool octave = false, trill = false, glissando = false, lyrics = false;
    bool pedal = false, chords = false, phrase_dynamics = false;
};
Family family_of(Score score, unsigned s) {
    Family f;
    if (score == Score::band) {
        f.slur_percent = s < 13 ? 60 : s < 15 ? 50 : 0;
        f.pedal = s == 14;
        f.chords = s == 13 || s == 15;
        return f;
    }
    const bool ww = s < 12, br = s >= 12 && s < 23, pc = s >= 23 && s < 27;
    const bool kb = s >= 27 && s < 33, ch = s == 33 || s == 34, st = s >= 35;
    f.slur_percent = ww || br || ch || st ? 60 : kb ? 50 : 0;
    f.octave = kb || st;
    f.trill = ww || st;
    f.glissando = st || br || s == 27 || s == 28;
    f.lyrics = ch;
    f.pedal = s == 30; // the piano's lower staff
    f.phrase_dynamics = true;
    (void)pc;
    return f;
}

// The draws of purpose 14 for one staff-bar, in this order: octave line,
// trill line, glissando (pedal lines are not random).
struct Lines { bool octave, trill, glissando; };
Lines lines_of(Score score, const Family& fam, unsigned s, unsigned b) {
    auto lines = stream(score, Purpose::pedal, s, b);
    Lines l{};
    l.octave = fam.octave && chance(lines, 2);
    l.trill = fam.trill && chance(lines, 1);
    l.glissando = fam.glissando && Stream::below(lines.next(), 5, 1000);
    return l;
}

// What the spanner pass needs to know about one event of voice 1.
struct Placed {
    unsigned bar, offset;
    Id event, top_note; // top_note: none for rests, unpitched and slashes
    bool sounding;      // not a rest
    bool slash;
};

class Generator {
public:
    Generator(const Options& options, Builder& builder)
        : o_(options), b_(builder) {}

    Result<void> run() {
        const bool band = o_.score == Score::band;
        g_.score = o_.score;
        g_.full = band ? 200U : 300U;
        g_.bars = o_.bars == 0 ? g_.full : std::min(o_.bars, g_.full);
        for (unsigned n = 1; n <= g_.bars; ++n) g_.plan.push_back(barPlan(o_.score, n));
        auto all = players_of(o_.score);
        players_ = all.subspan(0, o_.players == 0 ? all.size() : std::min<std::size_t>(o_.players, all.size()));
        JG1_TRY(kits());
        JG1_TRY(organisation());
        JG1_TRY(flow());
        for (unsigned s = 0; s < staves_.size(); ++s) JG1_TRY(staff(s));
        JG1_TRY(layouts());
        return {};
    }

private:
    struct StaffInfo { Id staff, instrument, player; Kit kit; unsigned index; };

    Result<void> kits() {
        for (const auto& p : players_) {
            if (p.kit == Kit::none || kit_ids_[ix(p.kit)].is_valid()) continue;
            Tree t(b_.score);
            const auto k = t.root(Id(), Slot::score_drum_kits, m::DrumKitData{});
            for (const auto& c : components_of(p.kit)) {
                m::DrumComponentData d;
                d.name = c.name;
                d.short_name = c.short_name;
                d.category = m::StemExportCategory{c.category, ""};
                d.staff_position = c.position;
                d.notehead = c.notehead;
                d.stem = c.voice == 1 ? m::StemDirection::up : m::StemDirection::down;
                d.default_voice = c.voice;
                d.midi_note = c.midi;
                const auto i = t.child(k, Slot::kit_components, d);
                if (c.hit != Hit::none) components_[ix(p.kit)][ix(c.hit)] = t.id(i);
            }
            kit_ids_[ix(p.kit)] = t.id(k);
            JG1_TRY(b_.commit(t, b_.score.children(Id(), Slot::score_drum_kits).size()));
        }
        return {};
    }

    Result<void> organisation() {
        unsigned staff_index = 0;
        for (std::size_t i = 0; i < players_.size(); ++i) {
            const auto& p = players_[i];
            Tree t(b_.score);
            m::PlayerData pd;
            pd.name_full = p.name;
            pd.name_short = p.abbreviation;
            pd.family_hint = p.family;
            const auto player = t.root(Id(), Slot::score_players, pd);
            m::InstrumentData id;
            id.type_id = p.type_id;
            id.family = p.family;
            id.name_full = p.name;
            id.name_short = p.abbreviation;
            id.transposition = m::SpelledInterval::make(p.steps, m::Rational::integer(p.semitones));
            if (p.kit != Kit::none) id.drum_kit = kit_ids_[ix(p.kit)];
            const auto instrument = t.child(player, Slot::player_instruments, id);
            std::vector<std::size_t> staves;
            for (unsigned k = 0; k < p.staves; ++k) {
                m::StaffData sd;
                if (p.kit != Kit::none) sd.type.kind = m::StaffKind::percussion;
                sd.initial_clef = clef_for(o_.score, staff_index + k, p.kit);
                staves.push_back(t.child(instrument, Slot::instrument_staves, sd));
            }
            for (auto st : staves)
                staves_.push_back({t.id(st), t.id(instrument), t.id(player), p.kit, staff_index++});
            player_ids_.push_back(t.id(player));
            instrument_ids_.push_back(t.id(instrument));
            JG1_TRY(b_.commit(t, i));
        }
        return {};
    }

    Result<void> flow() {
        const bool band = o_.score == Score::band;
        Tree t(b_.score);
        m::FlowData fd;
        fd.title = band ? "BB-18x200" : "ORCH-40x300";
        fd.players = player_ids_;
        std::sort(fd.players.begin(), fd.players.end());
        const auto flow = t.root(Id(), Slot::score_flows, fd);
        g_.flow = t.id(flow);
        // Structure of A.3, by printed bar number.
        const unsigned repeat_start = band ? 9 : 25, first_ending = band ? 40 : 36;
        const unsigned segno = band ? 121 : 201, to_coda = band ? 168 : 240;
        const unsigned dal_segno = band ? 184 : 288, coda = band ? 185 : 289;
        const bool repeats = g_.has(first_ending + 1);
        const bool jumps = g_.has(coda);
        for (unsigned b = 0; b < g_.bars; ++b) {
            m::BarData bd;
            bd.actual_duration = g_.duration(b);
            if (repeats && b + 1 == repeat_start) bd.start_repeat = true;
            if (repeats && b + 1 == first_ending) bd.end_repeat = m::EndRepeat{};
            if (b + 1 == g_.full) bd.end_barline = m::BarlineKind::final_bar;
            g_.bar_ids.push_back(t.id(t.child(flow, Slot::flow_bars, bd)));
        }
        for (unsigned b = 0; b < g_.bars; ++b) {
            const auto& bar = g_.plan[b];
            if (b == 0 || bar.numerator != g_.plan[b - 1].numerator ||
                bar.denominator != g_.plan[b - 1].denominator)
                t.child(flow, Slot::flow_meter_changes, m::MeterChangeData{g_.at(b), meter_of(bar)});
            if (b == 0 || bar.fifths != g_.plan[b - 1].fifths)
                t.child(flow, Slot::flow_key_changes, m::KeyChangeData{g_.at(b), key_of(bar.fifths), {}, {}});
            if (b == 0 || bar.bpm != g_.plan[b - 1].bpm || bar.dottedBeat != g_.plan[b - 1].dottedBeat) {
                m::TempoMarkData tm;
                tm.position = g_.at(b);
                tm.bpm = m::Rational::integer(static_cast<std::int32_t>(bar.bpm));
                tm.beat_unit = bar.dottedBeat ? m::NoteValue{core::BaseValue::quarter, 1}
                                              : m::NoteValue{core::BaseValue::quarter, 0};
                t.child(flow, Slot::flow_tempo_marks, tm);
            }
        }
        if (jumps) {
            auto marker = [&](m::MarkerKind kind, const char* label, m::Anchor at) {
                m::MarkerData md;
                md.kind = kind;
                md.label = label;
                md.position = at;
                return t.id(t.child(flow, Slot::flow_markers, md));
            };
            const Id s = marker(m::MarkerKind::segno, "segno", g_.at(segno - 1));
            const Id tc = marker(m::MarkerKind::to_coda, "to coda",
                                 {g_.bar_ids[to_coda - 1], g_.duration(to_coda - 1), 0});
            const Id c = marker(m::MarkerKind::coda, "coda", g_.at(coda - 1));
            m::JumpData jd;
            jd.position = {g_.bar_ids[dal_segno - 1], g_.duration(dal_segno - 1), 0};
            jd.kind = m::JumpKind::dal_segno;
            jd.ending = m::JumpEnding::al_coda;
            jd.target = s;
            jd.play_until = tc;
            jd.continue_at = c;
            t.child(flow, Slot::flow_jumps, jd);
        }
        for (std::size_t i = 0; i < player_ids_.size(); ++i) {
            m::InstrumentChangeData cd;
            cd.player = player_ids_[i];
            cd.instrument = instrument_ids_[i];
            cd.position = g_.at(0);
            t.child(flow, Slot::flow_instrument_changes, cd);
        }
        for (unsigned b = 0; b < g_.bars; ++b)
            if (g_.plan[b].rehearsal != 0)
                t.child(flow, Slot::flow_attachments, attachment(m::RehearsalMark{}, g_.at(b)));
        if (repeats) {
            for (unsigned ending = 1; ending <= 2; ++ending) {
                m::Volta v;
                v.endings = {ending};
                if (ending == 2) v.hook = m::VoltaHook::open;
                const unsigned b = first_ending - 2 + ending;
                t.child(flow, Slot::flow_spanners,
                        time_spanner(v, m::SpannerScope::system, Id(), g_.at(b), g_.end_of(b)));
            }
        }
        // Ritardandos (A.3; RD-1's tempo plan, which ORCH-40x300 shares).
        for (unsigned b = 0; b < g_.bars; ++b) {
            if (!g_.plan[b].ritardando || (b > 0 && g_.plan[b - 1].ritardando)) continue;
            unsigned last = b;
            while (last + 1 < g_.bars && g_.plan[last + 1].ritardando) ++last;
            m::TempoChange rit;
            rit.text = "rit.";
            // [confirm] A.3 gives no target: the next tempo mark where there
            // is one, otherwise 80% of the tempo.
            const bool next_mark = last + 1 < g_.bars && g_.plan[last + 1].bpm != g_.plan[b].bpm;
            if (!next_mark) rit.target = m::TempoTarget{m::TempoTargetKind::percentage, m::Rational::integer(80)};
            t.child(flow, Slot::flow_spanners,
                    time_spanner(rit, m::SpannerScope::system, Id(), g_.at(b), g_.end_of(last)));
        }
        if (band) {
            m::SwingChangeData swing;
            swing.position = g_.at(0);
            swing.feel.builtin = m::BuiltInFeel::medium;
            t.child(flow, Slot::flow_swing_changes, swing);
        }
        return b_.commit(t, 0);
    }

    // One staff: its timeline with all content, then its spanners.
    Result<void> staff(unsigned s) {
        const bool band = o_.score == Score::band;
        const auto& info = staves_[s];
        const auto fam = family_of(o_.score, s);
        const auto plan = music(o_.score, s);
        const bool kit = info.kit != Kit::none;
        Tree t(b_.score);
        m::StaffTimelineData td;
        td.staff = info.staff;
        const auto timeline = t.root(g_.flow, Slot::flow_staff_timelines, td);
        std::vector<bool> active(g_.bars);
        for (unsigned b = 0; b < g_.bars; ++b) active[b] = !plan[b][0].empty();
        // The start of the phrase (run of active bars) each bar belongs to.
        std::vector<unsigned> phrase(g_.bars);
        for (unsigned b = 0; b < g_.bars; ++b)
            phrase[b] = b > 0 && active[b - 1] && active[b] ? phrase[b - 1] : b;
        std::array<std::vector<std::size_t>, 2> last_notes; // tie sources per voice
        std::array<unsigned, 2> word_left{};                // syllables left in the word
        std::array<unsigned, 2> word_length{};
        std::vector<Placed> placed; // voice 1, in order
        unsigned chord_slot = 0;
        for (unsigned b = 0; b < g_.bars; ++b) {
            const auto& bar = g_.plan[b];
            if (b > 0) chord_slot += g_.bar_units(b - 1) / 96;
            if (!active[b] && plan[b][1].empty()) {
                last_notes = {};
                continue;
            }
            const auto cell = t.child(timeline, Slot::timeline_cells, m::CellData{g_.bar_ids[b], {}});
            auto lyric = stream(o_.score, Purpose::lyric, s, b);
            bool trill = active[b] && lines_of(o_.score, fam, s, b).trill;
            for (unsigned v = 0; v < 2; ++v) {
                const auto& events = plan[b][v];
                if (events.empty()) {
                    last_notes[v].clear();
                    continue;
                }
                m::VoiceData vd;
                vd.number = v + 1;
                const auto voice = t.child(cell, Slot::cell_voices, vd);
                std::optional<std::size_t> tuplet;
                for (std::size_t k = 0; k < events.size(); ++k) {
                    const auto& e = events[k];
                    std::size_t owner = voice;
                    Slot slot = Slot::voice_items;
                    m::NoteValue value{core::BaseValue::quarter, 0};
                    switch (e.duration) {
                    case 96: value = {core::BaseValue::half, 0}; break;
                    case 72: value = {core::BaseValue::quarter, 1}; break;
                    case 48: value = {core::BaseValue::quarter, 0}; break;
                    case 24: value = {core::BaseValue::eighth, 0}; break;
                    case 16: value = {core::BaseValue::eighth, 0}; break;
                    case 12: value = {core::BaseValue::n16th, 0}; break;
                    case 8: value = {core::BaseValue::n16th, 0}; break;
                    default: break;
                    }
                    if (e.pattern == Pattern::triplet || e.pattern == Pattern::sextuplet) {
                        if (e.member == 0) {
                            m::TupletData td2;
                            const bool three = e.pattern == Pattern::triplet;
                            td2.actual = three ? 3 : 6;
                            td2.normal = three ? 2 : 4;
                            td2.unit = three ? m::NoteValue{core::BaseValue::eighth, 0}
                                             : m::NoteValue{core::BaseValue::n16th, 0};
                            tuplet = t.child(voice, Slot::voice_items, td2);
                        }
                        owner = *tuplet;
                        slot = Slot::tuplet_items;
                    }
                    m::EventData ed;
                    ed.value = value;
                    const bool sounding = !e.notes.empty() || e.hit != Hit::none || e.slash;
                    ed.variant = sounding ? m::EventVariant::chord : m::EventVariant::rest;
                    const auto event = t.child(owner, slot, ed);
                    std::vector<std::size_t> notes;
                    if (!e.notes.empty()) {
                        for (std::size_t n = 0; n < e.notes.size(); ++n) {
                            m::NoteData nd;
                            if (e.tiedFromPrevious && n < last_notes[v].size())
                                nd.pitch = t.data<m::NoteData>(last_notes[v][n]).pitch;
                            else
                                nd.pitch = spell(e.notes[n].midi, e.notes[n].alteration, bar.fifths);
                            notes.push_back(t.child(event, Slot::event_notes, nd));
                        }
                        if (e.tiedFromPrevious)
                            for (std::size_t n = 0; n < notes.size() && n < last_notes[v].size(); ++n)
                                t.data<m::NoteData>(last_notes[v][n]).tie_target = t.id(notes[n]);
                    } else if (e.hit != Hit::none) {
                        const auto add = [&](Hit hit) {
                            m::NoteData nd;
                            nd.kind = m::PitchKind::unpitched;
                            nd.component = components_[ix(info.kit)][ix(hit)];
                            t.child(event, Slot::event_notes, nd);
                        };
                        if (e.hit == Hit::kickSnare) {
                            add(Hit::kick);
                            add(Hit::snare);
                        } else {
                            add(e.hit);
                        }
                    } else if (e.slash) {
                        m::NoteData nd;
                        nd.kind = m::PitchKind::slash;
                        nd.pitch = m::SpelledPitch::make(m::Letter::B, m::Rational(), 4).value();
                        t.child(event, Slot::event_notes, nd);
                    }
                    last_notes[v] = notes;
                    if (e.first != Mark::none)
                        t.child(event, Slot::event_attachments, attachment(mark_content(e.first)));
                    if (e.second != Mark::none)
                        t.child(event, Slot::event_attachments, attachment(mark_content(e.second)));
                    if (bar.fermata && b + 1 == g_.full && k + 1 == events.size())
                        t.child(event, Slot::event_attachments,
                                attachment(m::Articulation{m::ArticulationKind::fermata}));
                    if (fam.lyrics && sounding) {
                        // [confirm] A.4: one syllable per non-rest event,
                        // tied continuations included; words of 2 or 3.
                        if (word_left[v] == 0) {
                            word_length[v] = chance(lyric, 60) ? 1 : lyric.uniform(2, 3);
                            word_left[v] = word_length[v];
                        }
                        m::LyricSyllable ls;
                        ls.text = runs(syllable(lyric.uniform(0, 63)));
                        const bool first = word_left[v] == word_length[v];
                        ls.syllabic = word_length[v] == 1 ? m::Syllabic::single
                                      : first             ? m::Syllabic::begin
                                      : word_left[v] == 1 ? m::Syllabic::end
                                                          : m::Syllabic::middle;
                        --word_left[v];
                        t.child(event, Slot::event_attachments, attachment(ls));
                    }
                    // R-087: a trill line starts at an event with a trill
                    // ornament: the bar's first pitched event of voice 1.
                    if (v == 0 && trill && !notes.empty()) {
                        trill = false;
                        t.child(event, Slot::event_attachments, attachment(m::Ornament{}));
                    }
                    if (v == 0) {
                        placed.push_back({b, e.offset, t.id(event),
                                          notes.empty() ? Id() : t.id(notes.front()), sounding, e.slash});
                    }
                }
            }
            // Staff-position attachments: dynamics, text, chord symbols.
            if (active[b]) {
                auto dyn = stream(o_.score, Purpose::dynamic, s, b);
                const unsigned within = b - phrase[b];
                const bool dynamic = within == 0 ||
                    (band ? within % 2 == 0 : within % 4 == 0 && chance(dyn, 50));
                if (dynamic) {
                    m::Dynamic d;
                    d.kind = dynamic_choices[dyn.uniform(0, 5)];
                    t.child(timeline, Slot::timeline_attachments, attachment(d, g_.at(b)));
                }
                auto text = stream(o_.score, Purpose::text, s, b);
                if (chance(text, 5)) {
                    m::Text x;
                    x.kind = m::TextKind::expression;
                    x.runs = runs(text_choices[text.uniform(0, 4)]);
                    t.child(timeline, Slot::timeline_attachments, attachment(x, g_.at(b)));
                }
                if (kit && band && b % 8 == 7) {
                    m::Text x;
                    x.runs = runs("fill");
                    t.child(timeline, Slot::timeline_attachments, attachment(x, g_.at(b)));
                }
                if (fam.chords) {
                    for (unsigned offset = 0; offset < g_.bar_units(b); offset += 96)
                        t.child(timeline, Slot::timeline_attachments,
                                attachment(chord_symbol(chord_slot + offset / 96, bar.fifths), g_.at(b, offset)));
                }
            }
        }
        JG1_TRY(b_.commit(t, s));
        return spanners(s, fam, active, phrase, placed);
    }

    Result<void> spanner(m::SpannerData data) {
        Tree t(b_.score);
        t.root(g_.flow, Slot::flow_spanners, std::move(data));
        return b_.commit(t, b_.score.children(g_.flow, Slot::flow_spanners).size());
    }

    Result<void> spanners(unsigned s, const Family& fam, const std::vector<bool>& active,
                          const std::vector<unsigned>& phrase, const std::vector<Placed>& placed) {
        const auto& info = staves_[s];
        // The last bar of each bar's phrase.
        std::vector<unsigned> phrase_end(g_.bars);
        for (unsigned b = g_.bars; b-- > 0;)
            phrase_end[b] = b + 1 < g_.bars && active[b + 1] && active[b] ? phrase_end[b + 1] : b;
        // Index of the first voice-1 event of each bar in `placed`.
        std::vector<std::size_t> first(g_.bars + 1, placed.size());
        for (std::size_t i = placed.size(); i-- > 0;) first[placed[i].bar] = i;
        for (unsigned b = g_.bars; b-- > 0;) first[b] = std::min(first[b], first[b + 1]);
        std::size_t slur_end = 0; // no slur may start before this event index
        bool slur_open = false;
        unsigned pedal_from = 0;
        for (unsigned b = 0; b < g_.bars; ++b) {
            if (!active[b]) continue;
            const unsigned beats = g_.bar_units(b) / g_.beat_units(b);
            // Hairpins (purpose 9): 1-4 beats, not crossing a phrase end.
            auto hp = stream(o_.score, Purpose::hairpin, s, b);
            if (chance(hp, 45)) {
                m::Hairpin h;
                h.kind = chance(hp, 50) ? m::HairpinKind::crescendo : m::HairpinKind::diminuendo;
                const unsigned length = hp.uniform(1, 4);
                const unsigned start = hp.uniform(0, beats - 1);
                unsigned bar = b, beat = start + length;
                while (beat >= beats && bar < phrase_end[b]) {
                    beat -= g_.bar_units(bar) / g_.beat_units(bar);
                    ++bar;
                }
                const m::Anchor end = beat >= g_.bar_units(bar) / g_.beat_units(bar)
                                          ? g_.end_of(bar)
                                          : g_.at(bar, beat * g_.beat_units(bar));
                JG1_TRY(spanner(time_spanner(h, m::SpannerScope::staff, info.staff,
                                             g_.at(b, start * g_.beat_units(b)), end)));
            }
            // Slurs (purpose 10): 2-8 events, crossing at most one barline.
            auto sl = stream(o_.score, Purpose::slur, s, b);
            if (fam.slur_percent && chance(sl, fam.slur_percent)) {
                const std::size_t lo = first[b], hi = first[b + 1];
                const unsigned length = sl.uniform(2, 8);
                if (hi > lo) {
                    const std::size_t start = lo + sl.uniform(0, static_cast<unsigned>(hi - lo - 1));
                    const std::size_t limit = phrase_end[b] > b ? first[b + 2 <= g_.bars ? b + 2 : g_.bars]
                                                                : hi;
                    std::size_t end = std::min(start + length - 1, limit - 1);
                    while (end > start && !(placed[end].sounding && !placed[end].slash)) --end;
                    const bool ok = (!slur_open || start >= slur_end) && end > start &&
                                    placed[start].sounding && !placed[start].slash;
                    if (ok) {
                        m::SpannerData d;
                        d.content = m::Slur{};
                        d.ends.kind = m::AnchorKind::event;
                        d.ends.start.element = placed[start].event;
                        d.ends.end.element = placed[end].event;
                        d.scope = m::SpannerScope::instrument;
                        JG1_TRY(spanner(std::move(d)));
                        slur_end = end + 1;
                        slur_open = true;
                    }
                }
            }
            // Pedal lines: one per 2 active bars (piano).
            if (fam.pedal) {
                if (b == phrase[b]) pedal_from = b;
                if ((b - pedal_from) % 2 == 0) {
                    const unsigned last = std::min(b + 1, phrase_end[b]);
                    JG1_TRY(spanner(time_spanner(m::Pedal{}, m::SpannerScope::staff, info.staff,
                                                 g_.at(b), g_.end_of(last))));
                }
            }
            // Octave, trill and glissando lines (purpose 14).
            const auto lines = lines_of(o_.score, fam, s, b);
            if (lines.octave) {
                m::OctaveLine ol;
                const auto r = range(o_.score, s, 0);
                ol.kind = r.low + r.high >= 2 * 58 ? m::OctaveKind::ottava_alta : m::OctaveKind::ottava_bassa;
                JG1_TRY(spanner(time_spanner(ol, m::SpannerScope::staff, info.staff, g_.at(b), g_.end_of(b))));
            }
            if (lines.trill) {
                for (std::size_t i = first[b]; i < first[b + 1]; ++i) {
                    if (!placed[i].top_note.is_valid()) continue;
                    auto d = time_spanner(m::TrillLine{}, m::SpannerScope::voice, info.staff,
                                          g_.at(b, placed[i].offset), g_.end_of(b));
                    d.voice = 1;
                    JG1_TRY(spanner(std::move(d)));
                    break;
                }
            }
            if (lines.glissando) {
                for (std::size_t i = first[b]; i + 1 < first[b + 1]; ++i) {
                    if (!placed[i].top_note.is_valid() || !placed[i + 1].top_note.is_valid()) continue;
                    m::SpannerData d;
                    d.content = m::Glissando{};
                    d.ends.kind = m::AnchorKind::note;
                    d.ends.start.element = placed[i].top_note;
                    d.ends.end.element = placed[i + 1].top_note;
                    d.scope = m::SpannerScope::instrument;
                    JG1_TRY(spanner(std::move(d)));
                    break;
                }
            }
        }
        // Slash regions (guitar): per 4-bar group with slashes.
        if (o_.score == Score::band && s == 15) {
            for (unsigned g = 0; g < g_.bars; g += 4) {
                std::optional<unsigned> from, to;
                for (std::size_t i = first[g]; i < first[std::min(g + 4, g_.bars)]; ++i) {
                    if (!placed[i].slash) continue;
                    if (!from) from = placed[i].bar;
                    to = placed[i].bar;
                }
                if (from)
                    JG1_TRY(spanner(time_spanner(m::SlashRegion{}, m::SpannerScope::staff, info.staff,
                                                 g_.at(*from), g_.end_of(*to))));
            }
        }
        return {};
    }

    Result<void> layouts() {
        JG1_TRY(apply_layout(m::LayoutKind::full_score, "Full score", player_ids_));
        for (std::size_t i = 0; i < players_.size(); ++i)
            JG1_TRY(apply_layout(m::LayoutKind::part, players_[i].name, {player_ids_[i]}));
        return {};
    }
    Result<void> apply_layout(m::LayoutKind kind, std::string name, std::vector<Id> players) {
        auto plan = m::plan_create_layout(b_.score, kind, std::move(name), std::move(players));
        if (!plan) return core::fail(plan.error());
        for (auto& p : plan->primitives) JG1_TRY(b_.apply(std::move(p)));
        return {};
    }

    const Options& o_;
    Builder& b_;
    Global g_;
    std::span<const PlayerSpec> players_;
    std::vector<StaffInfo> staves_;
    std::vector<Id> player_ids_, instrument_ids_;
    std::array<Id, 4> kit_ids_{};
    std::array<std::array<Id, 14>, 4> components_{};
};

Counts count(const m::Score& score, const Options& o, std::uint64_t primitives) {
    Counts c;
    c.primitives = primitives;
    c.objects = score.object_count();
    score.for_each_object([&](const Object& x) {
        switch (x.kind()) {
        case m::ObjectKind::player: ++c.players; break;
        case m::ObjectKind::staff: ++c.staves; break;
        case m::ObjectKind::bar: ++c.bars; break;
        case m::ObjectKind::cell: ++c.active_staff_bars; break;
        case m::ObjectKind::event:
            ++c.events;
            if (std::get<m::EventData>(x.data).variant == m::EventVariant::rest) ++c.rests;
            break;
        case m::ObjectKind::note:
            ++c.notes;
            if (std::get<m::NoteData>(x.data).tie_target.is_valid()) ++c.ties;
            break;
        case m::ObjectKind::tuplet: ++c.tuplets; break;
        case m::ObjectKind::attachment: {
            ++c.attachments;
            const auto& content = std::get<m::AttachmentData>(x.data).content;
            if (std::holds_alternative<m::LyricSyllable>(content)) ++c.lyrics;
            if (std::holds_alternative<m::ChordSymbol>(content)) ++c.chord_symbols;
            break;
        }
        case m::ObjectKind::spanner: ++c.spanners; break;
        default: break;
        }
    });
    c.staff_bars = c.staves * c.bars;
    (void)o;
    return c;
}

} // namespace

model::DocumentId document_id(Score score) noexcept {
    const Word seed = score == Score::band ? 0x4A47314242313801ULL : 0x4A47314F52434803ULL;
    std::array<std::uint8_t, 16> bytes{};
    const Word a = scramble(seed), b = scramble(a);
    for (unsigned i = 0; i < 8; ++i) {
        bytes[i] = static_cast<std::uint8_t>(a >> (8 * i));
        bytes[8 + i] = static_cast<std::uint8_t>(b >> (8 * i));
    }
    return model::DocumentId::from_random_bytes(bytes);
}

core::Result<Generated> generate(const Options& options) noexcept {
    auto created = model::Score::create(document_id(options.score));
    if (!created) return core::fail(created.error());
    Builder builder{std::move(created).value()};
    try {
        Generator generator(options, builder);
        auto done = generator.run();
        if (!done) return core::fail(done.error());
    } catch (const std::bad_alloc&) {
        return core::fail(core::Error(core::ErrorCode::memory_nomem));
    }
    const auto counts = count(builder.score, options, builder.primitives);
    return Generated{std::move(builder.score), counts};
}

} // namespace jubelle::jg1
