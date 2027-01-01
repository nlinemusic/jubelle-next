#include "occurrences.h"
#include <algorithm>
#include <cassert>
#include <iostream>
#include <random>
#include <vector>

using namespace jubelle::perform::clock;
using Q = jubelle::core::Rational;
using Id = jubelle::core::Id;
using Index = std::uint32_t;

namespace {
constexpr auto bar = Id::from_value(42);
constexpr auto one = Q::integer(1);
constexpr Index sentinel = 0xffffffffu;

void compare(const std::vector<PlayedRange>& plan, Index bars, Index divisions) {
    std::vector<VisitChange> changes(plan.size() * 2);
    std::vector<VisitNode> pool(*Occurrences::node_bound(plan.size()));
    Occurrences index;
    assert(index.build(plan, changes, pool) == Failure::none);
    std::vector<Index> out(plan.size() + 1);
    for (Index id = 1; id <= bars + 1; ++id) {
        for (Index t = 0; t <= divisions; ++t) {
            const auto offset = *Q::make(t, divisions);
            std::vector<Index> expected;
            for (Index i = 0; i < plan.size(); ++i) {
                const auto& r = plan[i];
                if (r.bar.value() == id && r.from <= offset && offset < r.to)
                    expected.push_back(i);
            }
            std::fill(out.begin(), out.end(), sentinel);
            const auto found = index.find(Id::from_value(id), offset, out);
            assert(found.failure == Failure::none && found.count == expected.size());
            assert(std::equal(expected.begin(), expected.end(), out.begin()));
            assert(out[found.count] == sentinel);
            if (!expected.empty()) {
                std::fill(out.begin(), out.end(), sentinel);
                const auto small = index.find(Id::from_value(id), offset,
                                              std::span(out).first(expected.size() - 1));
                assert(small.failure == Failure::overflow && small.count == expected.size());
                assert(std::all_of(out.begin(), out.end(), [](Index x) { return x == sentinel; }));
            }
        }
    }
}
} // namespace

int main() {
    // SPEC-060-R-07, R-25: pickups, jump exits, landings and repeated partial bars.
    const auto third = *Q::make(1, 3);
    const auto a = Id::from_value(1);
    const auto b = Id::from_value(2);
    compare({}, 2, 12);
    compare({{a, {}, third}}, 2, 12);
    compare({{a, {}, one}, {b, {}, third}, {a, third, one},
             {a, {}, third}, {b, third, one}, {a, third, one}}, 3, 12);

    std::mt19937 rng(600725);
    for (int trial = 0; trial < 200; ++trial) {
        std::vector<PlayedRange> ranges;
        const Index bars = 1 + static_cast<Index>(rng() % 9);
        const auto size = 2 + rng() % 250;
        for (std::size_t i = 0; i < size; ++i) {
            const auto start = static_cast<Index>(rng() % 48);
            const auto end = start + 1 + static_cast<Index>(rng() % (48 - start));
            ranges.push_back({Id::from_value(1 + rng() % bars),
                              *Q::make(start, 48), *Q::make(end, 48)});
        }
        compare(ranges, bars, 48);
    }

    Occurrences index;
    VisitChange scratch[4]{};
    PlayedRange repeated[]{{bar, {}, one}, {bar, {}, one}};
    assert(index.build(repeated, scratch, {}) == Failure::overflow);
    assert(index.find(bar, {}, {}).failure == Failure::overflow);
    assert(index.build(repeated, {}, {}) == Failure::overflow);
    assert(index.build({}, {}, {}) == Failure::none);
    assert(index.find({}, {}, {}).failure == Failure::invalid);
    assert(index.find(bar, Q::integer(-1), {}).failure == Failure::invalid);
    for (auto r : {PlayedRange{{}, {}, one}, PlayedRange{bar, one, one},
                   PlayedRange{bar, one, {}}, PlayedRange{bar, Q::integer(-1), one}}) {
        assert(index.build({&r, 1}, scratch, {}) == Failure::invalid);
        assert(index.find(bar, {}, {}).failure == Failure::invalid);
    }

    // SPEC-060-R-16: S1 enforces the limit. Exercise the full permitted input.
    constexpr Index limit = 200000;
    std::vector<PlayedRange> large(limit);
    std::vector<VisitChange> changes(limit * 2);
    std::vector<Index> output(limit);
    for (Index i = 0; i < limit; ++i) large[i] = {Id::from_value(limit - i), {}, one};
    assert(index.build(large, changes, {}) == Failure::none);
    assert(index.find(bar, third, output).count == 1 && output[0] == limit - 42);
    std::fill(large.begin(), large.end(), repeated[0]);
    std::vector<VisitNode> nodes(limit - 1);
    assert(index.build(large, changes, nodes) == Failure::none);
    assert(index.find(bar, third, output).count == limit);
    for (Index i = 0; i < limit; ++i) assert(output[i] == i);
    assert(index.find(bar, one, output).count == 0);
    assert(index.build(large, changes, std::span(nodes).first(limit - 2)) == Failure::overflow);
    assert(index.find(bar, third, output).failure == Failure::overflow);
    assert(index.build({}, {}, {}) == Failure::none);
    assert(index.find(bar, third, output).count == 0);
    std::cout << "Endpoint storage: " << changes.size() * sizeof(VisitChange)
              << " bytes, shared-range nodes: " << nodes.size() * sizeof(VisitNode)
              << " bytes\n";
    std::cout << "203 occurrence plans and two 200000-visit stress cases passed\n";
}
