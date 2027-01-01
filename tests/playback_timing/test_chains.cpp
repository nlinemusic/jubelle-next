#include "chains.h"
#include "navigation.h"
#include <cassert>
#include <iostream>

using namespace jubelle::perform::clock;
using Q = jubelle::core::Rational;
constexpr auto id = jubelle::core::Id::from_value;
int main() {
    // SPEC-060-R-29 to R-33, R-40, R-43, R-66. T-17 and T-21.
    Segment storage[3]{};
    Timeline line(storage);
    const auto one = Q::integer(1);
    for (std::size_t i=0;i<3;++i)
        assert(line.append({i,{}},one,Q::integer(120)) == Failure::none);
    Tone a[]{{id(11),{72,0},id(12)}, {id(10),{65,0}}};
    Tone b[]{{id(12),{72,0},id(13)}};
    Tone c[]{{id(13),{72,0}}};
    Tone other[]{{id(9),{72,0}}};
    Chord score[]{
        {id(1),id(4),id(7),{id(21),{},one},{0,{}},one,1,a},
        {id(2),id(4),id(7),{id(22),{},one},{1,{}},one,1,b},
        {id(3),id(4),id(7),{id(23),{},one},{2,{}},one,1,c},
        {id(8),id(5),id(7),{id(21),{},one},{0,{}},one,1,other}
    };
    ChainNote notes[5]{};
    std::size_t ends[5]{};
    auto run = [&]() {
        auto r = assemble(line,{{},Failure::none},score,notes,ends);
        assert(r.failure == Failure::none);
        return r.attacks;
    };
    assert(run() == 3);
    assert(notes[0].event == notes[2].event && notes[0].window.start == notes[2].window.start);
    assert(notes[1].voice != notes[2].voice && !notes[1].next);
    assert(notes[2].next == 3 && notes[3].next == 4 && notes[2].window.end == 6*frequency);
    assert(notes[3].continuation && notes[4].continuation);
    // A repeated body diverts the original tie to a different ending.
    b[0].note = id(42);
    assert(run() == 4 && notes[2].window.end == 2*frequency);
    b[0].elsewhere = true;
    assert(run() == 3);
    b[0].pitch.hundredth_cents = 1;
    assert(run() == 5);
    b[0].pitch.hundredth_cents = 0;
    a[0].let_ring = true;
    assert(run() == 4);
    a[0].let_ring = false;
    score[0].instrument_change = frequency;
    assert(run() == 4 && notes[2].window.end == frequency);
    score[0].instrument_change.reset();
    score[1].instrument = id(99);
    assert(run() == 5);
    score[1].instrument = id(7);
    b[0].note = id(12);
    b[0].elsewhere = false;
    score[1].copy_run = 1;
    score[2].copy_run = 1;
    assert(run() == 4 && !notes[2].next && notes[3].next == 4);
    score[0].copy_run = 1;
    assert(run() == 3 && notes[2].key.played_bar == id(21));
    b[0].flags.skip = true;
    assert(run() == 4 && !notes[3].continuation);
    assert(assemble(line,{{},Failure::none},score,{},ends).failure == Failure::overflow);
    // Feed real alternate-ending visits to the chain builder. The initial
    // unison sustains into ending one and reattacks before ending two.
    SignBar written[]{{id(21),one},{id(22),one,false,false,2},{id(23),one}};
    Number first[]{1}, second[]{2};
    Volta voltas[]{{1,2,first},{2,3,second}};
    VoltaGroup groups[]{{voltas}};
    SectionState states[3]{};
    PlayedBar visits[4]{};
    Pass passes[3]{};
    Ending choices[2]{};
    const auto order = navigate(written,{},states,{},visits,groups,{choices,passes});
    assert(order.error == NavigationError::none && order.visits.size() == 4);
    Segment repeated_rows[4]{};
    Timeline repeated(repeated_rows);
    Chord played[4]{};
    b[0].flags.skip = false;
    b[0].forward = {};
    c[0].elsewhere = true;
    for (std::size_t i = 0; i < 4; ++i) {
        const auto& visit = visits[i];
        assert(repeated.append({i,{}},one,Q::integer(120)) == Failure::none);
        played[i] = score[visit.range.bar.value()-21];
        played[i].copy_run = 0;
        played[i].beat.visit = i;
        played[i].occurrence = visit.pass;
        played[i].tones = played[i].tones.first(1);
    }
    const auto result = assemble(repeated,{{},Failure::none},played,notes,ends);
    assert(result.attacks == 2 && notes[0].next == 1 && notes[2].next == 3);
    assert(notes[0].window.end == notes[2].window.start);
    assert(notes[0].key.note == notes[2].key.note && notes[0].key != notes[2].key);
    assert(notes[3].key.note == id(13) && notes[2].window.end == 8*frequency);
    std::cout << "Ties, endings, repeated bars, chords and instrument changes passed\n";
}
