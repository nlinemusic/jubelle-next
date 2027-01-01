#include "notes.h"
#include <cassert>
#include <iostream>
#include <limits>

using namespace jubelle::perform::clock;
using Q = jubelle::core::Rational;
using Id = jubelle::core::Id;
int main() {
    // SPEC-060-R-26. Print visibility is orthogonal to playback eligibility.
    for (unsigned bits = 0; bits < 128; ++bits) {
        const NoteFlags f{bool(bits&1), bool(bits&2), bool(bits&4), bool(bits&8),
                          bool(bits&16), bool(bits&32), bool(bits&64)};
        assert(audible(f) == (bits == 1 || bits == 3));
    }
    // SPEC-060-R-28. Written D5 on Bb trumpet already stores concert C5.
    assert(sounding_pitch(720000, 0) == (Pitch{72,0}));
    for (int key = 0; key <= 127; ++key) {
        for (int offset = -5000; offset < 5000; ++offset) {
            assert(sounding_pitch(key*10000, offset) == (Pitch{key,offset}));
        }
        if (key < 127) assert(sounding_pitch(key*10000,5000) == (Pitch{key+1,-5000}));
    }
    assert(!sounding_pitch(0,-5001) && !sounding_pitch(1270000,5000));
    constexpr auto high = std::numeric_limits<std::int32_t>::max();
    assert(!sounding_pitch(high,high));

    // SPEC-060-R-32. Preserve kit identity independently of the mapped key.
    const auto component = Id::from_value(75), variant = Id::from_value(76);
    auto hit = percussion({component,variant,42});
    assert(hit && hit->component == component && hit->variant == variant);
    assert(hit->pitch == (Pitch{42,0}));
    assert(!percussion({component,variant,{}}) && !percussion({component,variant,128}));

    // SPEC-060-R-27, R-30, R-31, R-40, R-66.
    Segment rows[2]{};
    Timeline line(rows);
    const auto half = *Q::make(1,2);
    const auto quarter = *Q::make(1,4);
    const auto one = Q::integer(1);
    assert(line.append({0,quarter},half,Q::integer(120)) == Failure::none);
    assert(line.append({0,half},one,Q::integer(60)) == Failure::none);
    const PlayedRange range{Id::from_value(4),quarter,one};
    const WaitIndex straight{{},Failure::none};
    auto tuplet = note_window(line,straight,range,{0,quarter},*Q::make(1,15));
    assert(tuplet && tuplet->start == 0 && tuplet->end == frequency*2/15);
    assert(!note_window(line,straight,range,{0,{}},half));
    assert(!note_window(line,straight,range,{0,one},quarter));
    auto clipped = note_window(line,straight,range,{0,quarter},one);
    assert(clipped && clipped->clipped && clipped->end == frequency*5/2);
    Wait w{0,frequency/2,100,200};
    Boundary point{};
    auto waits = index_waits({&w,1},{&point,1});
    auto a = note_window(line,waits,range,{0,quarter},quarter);
    auto b = note_window(line,waits,range,{0,half},quarter);
    assert(a && b && a->held && !b->held && a->end == frequency/2+100);
    assert(b->start == a->end+200);
    const AttackKey source{Id::from_value(5),range.bar,1};
    const AttackKey repeated{source.note,Id::from_value(8),1};
    assert(source != repeated && source.note == repeated.note);
    assert(source != (AttackKey{source.note,range.bar,2}));
    std::cout << "Note windows, 128 flag combinations and 1280000 pitch cases passed\n";
}
