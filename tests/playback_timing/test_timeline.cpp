#include "timeline.h"
#include "occurrences.h"
#include <cassert>
#include <iostream>
#include <random>
#include <vector>

using namespace jubelle::perform::clock;
using Q = jubelle::core::Rational;
constexpr WaitIndex straight{{}, Failure::none};
constexpr auto ok = Failure::none;
constexpr auto one = Q::integer(1);
constexpr auto rate = Q::integer(120);

int main() {
    // SPEC-060-R-19, R-20, R-25. A partial return into a slowdown.
    Segment storage[64]{};
    Timeline line(storage);
    assert(!line.locate(0, straight));
    assert(line.append({1, {}}, one, rate) == Failure::invalid);
    assert(line.append({0, {}}, one, rate) == ok);
    assert(line.append({0, {}}, one, rate) == Failure::invalid);
    const auto half = *Q::make(1, 2);
    const auto quarter = *Q::make(1, 4);
    TempoStep steps[32]{};
    const Ramp change{one, rate, Q::integer(60)};
    const auto clip = index_ramp(0, change, half, one, steps);
    assert(line.append_ramp({1, quarter}, clip) == ok);
    assert(line.segments().back().end == 2 * frequency + clip.end.time);
    assert(line.segments().back().limit == *Q::make(3, 4));
    assert(!line.times({1, {}}, straight));
    assert(!line.times({1, one}, straight));
    assert(!line.locate(-1, straight));
    assert(!line.locate(line.segments().back().end + 1, straight));
    assert(line.append_ramp({2, {}}, clip) == Failure::overflow);
    assert(line.segments().size() == 33);

    // SPEC-060-R-23, R-24. A fermata and silence before the second visit.
    Wait event{0, 2 * frequency, frequency, frequency / 2};
    Boundary boundary{};
    auto waits = index_waits({&event, 1}, {&boundary, 1});
    const Beat landing{1, quarter};
    const auto p = line.times(landing, waits);
    assert(p && p->arrival == 2 * frequency && p->release == 3 * frequency);
    assert(p->departure == 7 * frequency / 2);
    assert(line.times({0, one}, waits)->release == p->release);
    for (Tick t : {p->arrival, p->release, p->departure - 1, p->departure})
        assert(line.locate(t, waits) == landing);
    for (const auto& s : line.segments()) {
        auto point = line.times(s.begin, waits);
        assert(point && line.locate(point->departure, waits) == s.begin);
    }

    const auto bar = jubelle::core::Id::from_value(19);
    PlayedRange plan[]{{bar, {}, one}, {bar, quarter, *Q::make(3, 4)}};
    VisitChange edits[4]{};
    VisitNode pool[4]{};
    Occurrences index;
    assert(index.build(plan, edits, pool) == ok);
    std::uint32_t result[2]{};
    assert(index.find(bar, half, result).count == 2);
    assert(line.times({result[0], half}, waits)->departure == frequency);
    assert(line.times({result[1], half}, waits)->departure > p->departure);

    // SPEC-060-R-22. The same written changes are clipped anew on each visit.
    WrittenSegment printed[]{{{bar, {}, half}, rate}, {{bar, half, one}, Q::integer(60)}};
    PrintedTempo source;
    assert(source.bind(printed) == ok);
    assert(source.segments_for({bar, half, one}).size() == 1);
    assert(source.segments_for({bar, {}, half}).size() == 1);
    Segment room[5]{};
    Timeline performance(room);
    for (auto visit : plan) assert(performance.append_visit(visit, source) == ok);
    assert(performance.segments().size() == 4);
    assert(performance.times({1, quarter}, straight)->departure == 3 * frequency);
    assert(performance.times({1, half}, straight)->departure == 7 * frequency / 2);
    assert(performance.segments().back().end == 9 * frequency / 2);
    assert(performance.append_visit(plan[0], source) == Failure::overflow);
    assert(performance.segments().size() == 4);
    assert(source.bind(std::span(printed).first(1)) == ok);
    assert(performance.append_visit(plan[0], source) == Failure::invalid);
    assert(performance.segments().size() == 4);
    printed[1].range.from = quarter;
    assert(source.bind(printed) == Failure::invalid);
    assert(source.segments_for(plan[0]).empty());

    // SPEC-060-R-19. Fresh rounding origins inside a constant tempo.
    const auto third = *Q::make(1, 3);
    const auto two_thirds = *Q::make(2, 3);
    const auto odd = Q::integer(121);
    const WrittenSegment constant{{bar, {}, one}, odd};
    assert(source.bind({&constant, 1}) == ok);
    const Q breaks[]{{}, third, third, two_thirds, one};
    Segment split_rows[3]{};
    Timeline split(split_rows);
    const Q unordered[]{two_thirds, third};
    assert(split.append_visit(plan[0], source, unordered) == Failure::invalid);
    assert(split.append_visit(plan[1], source, breaks) == Failure::invalid);
    assert(split.append_visit(plan[0], source, breaks) == ok);
    const Tick step = position(0, third, odd, quarter).time;
    assert(step * 3 == 1399537191 && position(0, one, odd, quarter).time == 1399537190);
    assert(split.segments().size() == 3 && split.segments().back().end == step * 3);
    Wait pauses[]{{step, step, 0, 123}, {step * 2, step * 2, 0, 345}};
    Boundary points[2]{};
    auto paused = index_waits(pauses, points);
    assert(split.times({0, one}, paused)->departure == step * 3 + 468);
    const Beat middle{0, two_thirds};
    assert(split.locate(step * 2 + 124, paused) == middle);
    Timeline short_plan(std::span<Segment>(split_rows, 2));
    assert(short_plan.append_visit(plan[0], source, breaks) == Failure::overflow);
    assert(short_plan.segments().empty());

    // SPEC-060-R-25. Large origins and grid BPM overflow the exact center
    // even though nearby representable offsets round to the requested tick.
    Segment large_row{};
    Timeline large({&large_row, 1});
    const auto origin = Q::integer(100000);
    const auto fractional = *Q::make(123456789, 1048576);
    assert(large.append({0, origin}, Q::integer(100200), fractional) == ok);
    assert(!Q::make(1, 240 * frequency)->multiply(fractional)->add(origin));
    for (Tick t : {Tick{1}, Tick{123456789123}, large_row.end - 1}) {
        const auto found = large.locate(t, straight);
        assert(found && large.times(*found, straight)->departure == t);
    }

    // T-15. Random tempo maps and exact tick round trips.
    std::mt19937_64 random(6025);
    std::vector<Segment> rows(1000);
    Timeline many(rows);
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const auto bpm = Q::integer(static_cast<int>(30 + random() % 250));
        assert(many.append({i, {}}, one, bpm) == ok);
        assert(many.locate(rows[i].start, straight) == rows[i].begin);
    }
    for (int i = 0; i < 50000; ++i) {
        const Tick t = static_cast<Tick>(random() % static_cast<std::uint64_t>(rows.back().end));
        const auto beat = many.locate(t, straight);
        assert(beat && many.times(*beat, straight)->departure == t);
        assert(many.locate(t + 1, straight) > beat);
    }
    std::cout << "Timeline integration and 50000 tick round trips passed\n";
}
