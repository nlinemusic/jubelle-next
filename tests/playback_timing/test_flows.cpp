#include "flows.h"
#include <cassert>
#include <iostream>
#include <limits>

using namespace jubelle::perform::clock;
using Q = jubelle::core::Rational;

int main() {
    // SPEC-060-R-06, R-08, R-24. Two visits to a pickup with a section pause.
    const Q pickup = *Q::make(1, 8);
    const Tick note = frequency / 4;
    const Tick pause = frequency / 10;
    Segment rows[2]{};
    Timeline line(rows);
    for (std::size_t i = 0; i < 2; ++i)
        assert(line.append({i, {}}, pickup, Q::integer(120)) == Failure::none);
    Wait marks[]{{0, 0, 0, pause}, {note, note, 0, pause}};
    Boundary points[2]{};
    auto waits = index_waits(marks, points);
    Flow input[]{{&line, waits}, {&line, {{}, Failure::none}}, {&line, waits}};
    FlowSpan spans[3]{};
    FlowMap map;
    assert(map.build(input, spans) == Failure::none);
    const Tick first = 2 * (note + pause);
    assert(map.duration() == 2 * first + 2 * note + 4 * frequency);
    assert(map.times({0, {0, {}}})->departure == pause);
    assert(map.times({0, {1, {}}})->departure == note + 2 * pause);
    assert(map.locate(first)->flow == 0);
    assert(!map.locate(first + 1) && !map.locate(first + flow_gap - 1));
    assert(map.locate(first + flow_gap)->flow == 1);
    assert(map.locate(map.duration())->flow == 2);
    assert(!map.locate(map.duration() + 1) && !map.locate(-1));
    assert(!map.times({3, {}}));
    for (std::size_t flow = 0; flow < 3; ++flow) {
        for (std::size_t visit = 0; visit < 2; ++visit) {
            const Beat beat{visit, *Q::make(1, 16)};
            auto time = map.times({flow, beat});
            assert(time);
            const auto cursor = map.locate(time->departure);
            assert(cursor && cursor->flow == flow && cursor->beat == beat);
        }
    }
    assert(map.build(input, {}) == Failure::overflow && !map.locate(0));
    Wait huge{0, 0, 0, std::numeric_limits<Tick>::max() - 2 * note};
    input[0].waits = index_waits({&huge, 1}, points);
    assert(map.build(input, spans) == Failure::overflow && map.duration() == 0);
    input[0].timeline = nullptr;
    assert(map.build(input, spans) == Failure::invalid);
    assert(map.build({}, {}) == Failure::none && !map.locate(0));
    std::cout << "Flow order, gaps, pickup repeats and overflow passed\n";
}
