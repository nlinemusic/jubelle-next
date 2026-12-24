// M01 exit (SPEC-901 section 6 table, "10^6 random primitive-operation
// sequences"; SPEC-001-R-201 items 1, 2, 4 and the invariants): random
// sequences of primitive operations on a small JG1 document (the first
// three players of BB-18x200, four bars). T-M01-11.
//
// Each case is a sequence of one to four operations, each generated against
// the document as the previous ones left it: pitch, tie and barline Sets;
// articulation, dynamic and hairpin creation; planned deletes of notes,
// attachments and spanners; ReplaceItems with a new rhythm; bar insertion
// and deletion; tempo and key Sets; ID allocation; and Sets with a wrong old
// value (which must fail). For every case:
//  1. the document it started from is unchanged afterwards (persistence);
//  2. if every primitive applied, the inverses in reverse order restore the
//     start canonically (SPEC-001-R-172, R-200);
//  3. the result is kept only if the full validator (validate_document)
//     passes, as a transaction would (SPEC-001-R-170), so every kept
//     document satisfies every invariant;
//  4. a failed sequence leaves the document unchanged, and applying the
//     whole sequence at once gives the same result (determinism).
// The document is reset to the start every 32 cases.
//
// Arguments: <seed> <cases>. Prints the counts actually run.
#include "document.h"
#include "events.h"

#include "jubelle/model/dump.h"
#include "jubelle/model/edit.h"
#include "jubelle/model/events.h"
#include "jubelle/model/primitive.h"
#include "jubelle/model/time.h"
#include "jubelle/model/validate.h"

#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

using namespace jubelle;
namespace m = jubelle::model;
using m::Id;
using m::Primitive;
using m::Slot;
#define CHECK(test) do { if (!(test)) { std::fprintf(stderr, "Failure at %d: %s (case %llu)\n", __LINE__, #test, static_cast<unsigned long long>(current_case)); std::abort(); } } while (false)

namespace {

std::uint64_t current_case = 0;

struct Rng {
    jg1::Stream stream;
    unsigned below(unsigned n) { return n == 0 ? 0 : stream.uniform(0, n - 1); }
    bool chance(unsigned percent) { return jg1::chance(stream, percent); }
    Id pick(const std::vector<Id>& v) { return v.empty() ? Id() : v[below(static_cast<unsigned>(v.size()))]; }
};

// The document's objects by kind, recomputed for each operation.
struct Index {
    std::map<m::ObjectKind, std::vector<Id>> of;
    std::vector<Id> pitched_notes, sounding_events;
    explicit Index(const m::Score& s) {
        s.for_each_object([&](const m::Object& o) {
            of[o.kind()].push_back(o.id);
            if (const auto* n = std::get_if<m::NoteData>(&o.data); n && n->kind == m::PitchKind::pitched)
                pitched_notes.push_back(o.id);
            if (const auto* e = std::get_if<m::EventData>(&o.data); e && e->variant != m::EventVariant::space)
                sounding_events.push_back(o.id);
        });
    }
    const std::vector<Id>& kind(m::ObjectKind k) { return of[k]; }
};

using Ops = std::vector<Primitive>;

std::optional<m::SpelledPitch> near_pitch(Rng& rng, m::SpelledPitch p) {
    int letter = static_cast<int>(p.letter()) + static_cast<int>(rng.below(5)) - 2;
    int octave = p.octave();
    if (letter < 0) { letter += 7; --octave; }
    if (letter > 6) { letter -= 7; ++octave; }
    const int alteration = static_cast<int>(rng.below(3)) - 1;
    auto made = m::SpelledPitch::make(static_cast<m::Letter>(letter), m::Rational::integer(alteration), octave);
    if (!made) return std::nullopt;
    return *made;
}

std::uint64_t next_id(const m::Score& s) { return s.allocator().next_value(); }

// Appends an AllocateIds and a Create of one object as the last child.
Ops create_one(const m::Score& s, Id owner, Slot slot, m::ObjectData data) {
    const Id id = Id::from_value(next_id(s));
    const auto index = s.children(owner, slot).size();
    return {m::AllocateIdsPrimitive{1}, m::CreatePrimitive{owner, slot, index, {m::Object{id, owner, slot, std::move(data)}}}};
}

Ops plan_or_empty(core::Result<std::vector<Primitive>> plan) {
    return plan ? std::move(plan).value() : Ops{};
}

// A new rhythm for a voice filling its bar: quarters, eighth pairs, halves
// and quarter rests, with pitches near middle C.
Ops replace_voice(Rng& rng, const m::Score& s, Id voice) {
    const m::Object* v = s.find(voice);
    if (!v) return {};
    const m::Object* cell = s.find(v->parent);
    const auto& bar = std::get<m::BarData>(s.find(std::get<m::CellData>(cell->data).bar)->data);
    const auto d = bar.actual_duration;
    if (192 % d.den() != 0) return {};
    unsigned left = static_cast<unsigned>(d.num() * (192 / d.den()));
    struct Item { unsigned units; bool rest; };
    std::vector<Item> items;
    while (left >= 48) {
        const auto r = rng.below(4);
        if (r == 0 && left >= 96) { items.push_back({96, false}); left -= 96; }
        else if (r == 1) { items.push_back({24, false}); items.push_back({24, false}); left -= 48; }
        else if (r == 2) { items.push_back({48, true}); left -= 48; }
        else { items.push_back({48, false}); left -= 48; }
    }
    if (left != 0) return {};
    std::uint64_t count = 0;
    for (const auto& i : items) count += i.rest ? 1 : 2;
    Ops ops{m::AllocateIdsPrimitive{count}};
    std::uint64_t id = next_id(s);
    std::vector<m::Subtree> subs;
    for (const auto& i : items) {
        m::EventData e;
        e.variant = i.rest ? m::EventVariant::rest : m::EventVariant::chord;
        e.value = {i.units == 96 ? core::BaseValue::half : i.units == 48 ? core::BaseValue::quarter
                                                                         : core::BaseValue::eighth, 0};
        const Id eid = Id::from_value(id++);
        m::Subtree sub;
        if (!i.rest) {
            const Id nid = Id::from_value(id++);
            e.notes = {nid};
            sub.push_back({eid, voice, Slot::voice_items, e});
            m::NoteData n;
            n.pitch = m::SpelledPitch::make(static_cast<m::Letter>(rng.below(7)), m::Rational(), 4).value();
            sub.push_back({nid, eid, Slot::event_notes, n});
        } else {
            sub.push_back({eid, voice, Slot::voice_items, e});
        }
        subs.push_back(std::move(sub));
    }
    auto allocated = m::apply_primitive(s, ops.front());
    if (!allocated) return {};
    auto plan = m::plan_replace_items(*allocated, voice, std::move(subs));
    if (!plan) return {};
    for (auto& p : *plan) ops.push_back(std::move(p));
    return ops;
}

struct Stats { std::uint64_t cases{}, applied{}, committed{}, rejected_by_validator{}, failed{}, expected_failures{}; };

Ops random_op(Rng& rng, const m::Score& s, bool& expect_failure) {
    Index ix(s);
    const Id flow = ix.kind(m::ObjectKind::flow).empty() ? Id() : ix.kind(m::ObjectKind::flow).front();
    const auto bars = s.children(flow, Slot::flow_bars);
    switch (rng.below(16)) {
    case 0: case 1: { // pitch Set
        const Id n = rng.pick(ix.pitched_notes);
        if (!n.is_valid()) return {};
        auto p = near_pitch(rng, std::get<m::NoteData>(s.find(n)->data).pitch);
        if (!p) return {};
        auto set = m::make_set(s, n, m::Property::note_pitch, *p);
        return set ? Ops{*set} : Ops{};
    }
    case 2: { // articulation on an event
        const Id e = rng.pick(ix.sounding_events);
        if (!e.is_valid()) return {};
        m::AttachmentData a;
        a.content = m::Articulation{static_cast<m::ArticulationKind>(rng.below(8))};
        return create_one(s, e, Slot::event_attachments, a);
    }
    case 3: case 4: { // planned delete of an attachment, a spanner or a note
        const auto kind = rng.below(3);
        const Id x = rng.pick(ix.kind(kind == 0 ? m::ObjectKind::attachment
                                      : kind == 1 ? m::ObjectKind::spanner : m::ObjectKind::note));
        return x.is_valid() ? plan_or_empty(m::plan_delete(s, x)) : Ops{};
    }
    case 5: case 6: { // new rhythm
        const Id v = rng.pick(ix.kind(m::ObjectKind::voice));
        return v.is_valid() ? replace_voice(rng, s, v) : Ops{};
    }
    case 7: { // hairpin
        const Id st = rng.pick(ix.kind(m::ObjectKind::staff));
        if (!st.is_valid() || bars.empty()) return {};
        const auto b = rng.below(static_cast<unsigned>(bars.size()));
        m::SpannerData d;
        d.content = m::Hairpin{};
        d.ends.kind = m::AnchorKind::time;
        d.ends.start.position = {bars[b], m::Rational(), 0};
        d.ends.end.position = b + 1 < bars.size() ? m::Anchor{bars[b + 1], m::Rational(), 0}
            : m::Anchor{bars[b], std::get<m::BarData>(s.find(bars[b])->data).actual_duration, 0};
        d.scope = m::SpannerScope::staff;
        d.staff = st;
        return create_one(s, flow, Slot::flow_spanners, d);
    }
    case 8: { // dynamic on an existing timeline
        const Id tl = rng.pick(ix.kind(m::ObjectKind::staff_timeline));
        if (!tl.is_valid() || bars.empty()) return {};
        m::AttachmentData a;
        m::Dynamic dynamic;
        dynamic.kind = static_cast<m::DynamicKind>(rng.below(10));
        a.content = dynamic;
        a.position = {bars[rng.below(static_cast<unsigned>(bars.size()))], m::Rational(), 0};
        return create_one(s, tl, Slot::timeline_attachments, a);
    }
    case 9: { // barline
        const Id b = rng.pick(std::vector<Id>(bars.begin(), bars.end()));
        if (!b.is_valid()) return {};
        auto set = m::make_set(s, b, m::Property::bar_end_barline,
                               static_cast<m::BarlineKind>(rng.below(5)));
        return set ? Ops{*set} : Ops{};
    }
    case 10: { // tie to the next event's first note (same pitch first)
        const Id n = rng.pick(ix.pitched_notes);
        if (!n.is_valid()) return {};
        const Id e = s.find(n)->parent;
        const Id v = s.find(e)->parent;
        const auto items = s.children(v, Slot::voice_items);
        for (std::size_t i = 0; i + 1 < items.size(); ++i) {
            if (items[i] != e) continue;
            const auto next = s.children(items[i + 1], Slot::event_notes);
            if (next.empty()) return {};
            const auto pitch = std::get<m::NoteData>(s.find(n)->data).pitch;
            Ops ops;
            if (auto set = m::make_set(s, next.front(), m::Property::note_pitch, pitch)) ops.push_back(*set);
            else return {};
            auto after = m::apply_primitive(s, ops.front());
            if (!after) return {};
            if (auto tie = m::make_set(*after, n, m::Property::note_tie_target, next.front())) ops.push_back(*tie);
            return ops;
        }
        return {};
    }
    case 11: { // a Set with a wrong old value: must fail
        const Id b = rng.pick(std::vector<Id>(bars.begin(), bars.end()));
        if (!b.is_valid()) return {};
        auto set = m::make_set(s, b, m::Property::bar_end_barline, m::BarlineKind::dashed);
        if (!set) return {};
        const auto current = std::get<m::BarlineKind>(set->old_value);
        set->old_value = current == m::BarlineKind::heavy ? m::BarlineKind::tick : m::BarlineKind::heavy;
        expect_failure = true;
        return {*set};
    }
    case 12: { // insert a bar
        if (bars.size() >= 8) return {};
        return plan_or_empty(m::plan_insert_bars(s, flow, rng.below(static_cast<unsigned>(bars.size()) + 1), 1,
                                                 m::Rational::integer(1)));
    }
    case 13: { // delete a bar
        if (bars.size() <= 2) return {};
        const Id b = bars[rng.below(static_cast<unsigned>(bars.size()))];
        return plan_or_empty(m::plan_delete_bars(s, flow, std::span<const Id>(&b, 1)));
    }
    case 14: { // tempo or key Set
        if (rng.chance(50)) {
            const Id t = rng.pick(ix.kind(m::ObjectKind::tempo_mark));
            if (!t.is_valid()) return {};
            auto set = m::make_set(s, t, m::Property::tempo_bpm,
                                   m::Rational::integer(static_cast<std::int32_t>(60 + rng.below(140))));
            return set ? Ops{*set} : Ops{};
        }
        const Id k = rng.pick(ix.kind(m::ObjectKind::key_change));
        if (!k.is_valid()) return {};
        m::KeySignature key;
        key.fifths = static_cast<std::int64_t>(rng.below(15)) - 7;
        key.mode = m::KeyMode::major;
        auto set = m::make_set(s, k, m::Property::key_value, key);
        return set ? Ops{*set} : Ops{};
    }
    default: // allocation
        return {m::AllocateIdsPrimitive{1 + rng.below(3)}};
    }
}

std::string dump(const m::Score& s) {
    auto d = m::canonical_dump(s);
    CHECK(d.has_value());
    return std::move(d).value();
}

} // namespace

int main(int argc, char** argv) {
    const std::uint64_t seed = argc > 1 ? std::strtoull(argv[1], nullptr, 10) : 1;
    const std::uint64_t cases = argc > 2 ? std::strtoull(argv[2], nullptr, 10) : 10000;
    jg1::Options options;
    options.score = jg1::Score::band;
    options.players = 3;
    options.bars = 4;
    auto generated = jg1::generate(options);
    CHECK(generated.has_value());
    const m::Score base = generated->score;
    CHECK(m::validate_document(base).has_value());
    Stats stats;
    Rng rng{jg1::stream(jg1::Score::band, jg1::Purpose::other, 0x7FFF, static_cast<unsigned>(seed), 1)};
    rng.stream.state ^= jg1::scramble(seed);
    m::Score cur = base;
    for (current_case = 0; current_case < cases; ++current_case) {
        if (current_case % 32 == 0) cur = base;
        ++stats.cases;
        const m::Score start = cur;
        const bool deep = current_case % 64 == 0;
        const std::string start_dump = deep ? dump(cur) : std::string();
        m::Score work = cur;
        std::vector<Primitive> sequence;
        bool failed = false, expect_failure = false;
        const unsigned length = 1 + rng.below(4);
        for (unsigned k = 0; k < length && !failed; ++k) {
            for (auto& p : random_op(rng, work, expect_failure)) {
                auto next = m::apply_primitive(work, p);
                sequence.push_back(std::move(p));
                if (!next) { failed = true; break; }
                work = std::move(next).value();
            }
        }
        CHECK(cur == start); // 1
        if (deep) CHECK(dump(cur) == start_dump);
        auto whole = m::apply_all(cur, sequence); // 4: all at once
        CHECK(whole.has_value() == !failed);
        if (expect_failure) CHECK(failed);
        if (failed) {
            ++stats.failed;
            if (expect_failure) ++stats.expected_failures;
            continue;
        }
        CHECK(*whole == work);
        ++stats.applied;
        m::Score undo = work; // 2
        for (auto it = sequence.rbegin(); it != sequence.rend(); ++it) {
            auto inv = m::inverse(*it);
            CHECK(inv.has_value());
            if (inv->has_value()) {
                auto next = m::apply_primitive(undo, **inv);
                CHECK(next.has_value());
                undo = std::move(next).value();
            }
        }
        CHECK(m::canonically_equal(undo, cur, m::CompareAllocator::no, m::CompareSaveStamps::yes));
        if (m::validate_document(work).has_value()) { // 3
            cur = std::move(work);
            ++stats.committed;
        } else {
            ++stats.rejected_by_validator;
        }
    }
    auto v = m::find_document_violations(cur);
    CHECK(v.has_value() && v->empty());
    std::printf("property sequences: seed %llu, cases %llu, applied %llu, committed %llu, rejected by the "
                "validator %llu, failed %llu (of which expected %llu)\n",
                static_cast<unsigned long long>(seed), static_cast<unsigned long long>(stats.cases),
                static_cast<unsigned long long>(stats.applied), static_cast<unsigned long long>(stats.committed),
                static_cast<unsigned long long>(stats.rejected_by_validator),
                static_cast<unsigned long long>(stats.failed),
                static_cast<unsigned long long>(stats.expected_failures));
    CHECK(stats.cases == cases);
    CHECK(stats.committed > cases / 4);
    CHECK(stats.rejected_by_validator > 0);
    CHECK(stats.expected_failures > 0);
    return 0;
}
