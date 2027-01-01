#include "passes.h"
#include "timeline.h"
#include <cassert>
#include <iostream>
#include <array>
using namespace jubelle::perform::clock;
using Q = jubelle::core::Rational;
using Id = jubelle::core::Id;

int main() {
    Pass scratch[12]{};
    PlayedBar bars[32]{};
    constexpr auto ok = Failure::none;
    const auto one = Q::integer(1);
    const PlayedRange body[]{{Id::from_value(1), {}, one}, {Id::from_value(2), {}, one}};
    const PlayedRange a[]{{Id::from_value(3), {}, one}};
    const PlayedRange b[]{{Id::from_value(4), {}, one}};
    const std::span<const PlayedRange> ranges[]{a, b};
    // SPEC-060-R-10. A three-pass section feeds the real timeline.
    auto plain = resolve_passes(3, true, {}, {}, scratch);
    auto order = expand_section(plain, body, {}, bars);
    assert(order.failure == ok && order.bars.size() == 6);
    const WrittenSegment marks[]{{body[0], Q::integer(120)}, {body[1], Q::integer(120)}};
    PrintedTempo tempo;
    assert(tempo.bind(marks) == ok);
    Segment rows[6]{};
    Timeline timeline(rows);
    for (std::size_t i = 0; i < 6; ++i) {
        assert(bars[i].pass == 1 + i / 2);
        assert(timeline.append_visit(bars[i].range, tempo) == ok);
    }
    assert(timeline.segments().back().end == 12 * frequency);
    assert(resolve_passes(3, false, {}, {}, scratch).order.size() == 1);
    assert(resolve_passes(3, true, {}, {true,true,false}, scratch).order.front().number == 3);

    // SPEC-060-R-11 and R-12. A skipped first ending preserves pass two.
    const Number first[]{1}, second[]{2}, third[]{3}, shared[]{2,1};
    Ending endings[]{{first,true,true,true}, {second}};
    auto play = [&](Entry entry = {}) {
        const auto plan = resolve_passes(2, true, endings, entry, scratch);
        assert(plan.failure == ok);
        return plan.order;
    };
    auto verify = [&](std::initializer_list<int> expected) {
        const auto result = expand_section({play(),ok}, body, ranges, bars);
        assert(result.failure == ok && result.bars.size() == expected.size());
        std::size_t i = 0;
        for (int n : expected) {
            auto bar = result.bars[i++];
            assert(bar.pass * 10 + bar.range.bar.value() == static_cast<unsigned>(n));
        }
    };
    verify({11,12,13,21,22,24});
    endings[0].repeat_enabled = false;
    verify({21,22,24});
    endings[1].play = false;
    verify({11,12});
    endings[0].repeat_enabled = true;
    verify({11,12,13});
    endings[1].play = true;
    endings[1].own_repeat = true;
    verify({11,12,13,21,22,24,31,32});
    endings[1] = {third};
    verify({11,12,13,21,22});
    endings[0].numbers = shared;
    verify({11,12,13,21,22,23,31,32,34});

    // SPEC-060-R-13, R-15. Previously heard vs new sections after a jump.
    assert(play({true,true,false}).front().number == 3);
    assert(play({false,true,false}).size() == 3);
    assert(play({true,true,true}).size() == 3);
    const auto landed = play({false,true,false,0});
    assert(landed.size() == 2 && landed[0].starts_inside_ending);
    assert(!landed[0].last_for_ending && landed[1].last_for_ending);
    assert(!landed[1].starts_inside_ending);
    assert(play({true,true,false,0}).front().number == 2);
    endings[0].play = false;
    assert(play({true,true,false,0}).front().number == 1);
    endings[0].numbers = third;
    assert(resolve_passes(2,true,endings,{},scratch).failure == Failure::invalid);
    assert(resolve_passes(2,true,{}, {}, {}).failure == Failure::overflow);

    // All nonempty subsets of eight enabled endings plus the all-off case.
    for (unsigned mask = 0; mask < 256; ++mask) {
        std::array<Number,8> labels{};
        std::array<Ending,8> variants{};
        for (unsigned i = 0; i < 8; ++i) {
            labels[i] = 8 - i;
            variants[i] = {{&labels[i],1}, bool(mask & (1u << (7-i)))};
        }
        auto plan = resolve_passes(2,true,variants,{},scratch);
        assert(plan.failure == ok);
        std::size_t k = 0;
        for (unsigned i = 0; i < 8; ++i)
            if (mask & (1u << i)) assert(plan.order[k++].number == i+1);
        assert(plan.order.size() == (mask ? k : 1));
        if (!mask) assert(!plan.order.front().ending);
    }
    std::cout << "Repeat sections, jumps and 256 ending combinations passed\n";
}
