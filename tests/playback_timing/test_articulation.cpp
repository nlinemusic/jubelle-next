#include "articulation.h"
#include <cassert>
#include <iostream>
using namespace jubelle::perform::clock;
int main() {
    // SPEC-060-R-54. Verify the table and exact inverse at every velocity.
    assert(!millibels(0) && !millibels(128));
    assert(velocity(-6000)==1 && velocity(1500)==127);
    assert(velocity(0)==80 && velocity(-400)==64 && velocity(400)==96);
    for (int i = 1; i <= 127; ++i) assert(velocity(*millibels(i)) == i);
    for (int level = -3000; level < 1100; ++level)
        assert(velocity(level) <= velocity(level+1));

    // SPEC-060-R-37 to R-39, R-44 to R-46.
    constexpr Tick ms = frequency / 1000;
    NoteWindow note{0,500*ms,false,false};
    assert(sounding_end(note,0,{},false).time == 475*ms);
    assert(sounding_end(note,0,{},true).time == 500*ms);
    assert(sounding_end({0,2000*ms,false,false},0,{},false).time == 1970*ms);
    const int lengths[]{250,150,500,375,475,375,475,500,475};
    const int additions[]{0,100,0,0,400,600,200,200,-200};
    for (int a = 0; a < 9; ++a) {
        const MarkSettings mark{static_cast<Mark>(a)};
        const auto single = resolve_marks({&mark,1},0);
        assert(single && single->addition->value == additions[a]);
        assert(sounding_end(note,0,*single,false).time == lengths[a]*ms);
        for (int b = 0; b < 9; ++b) {
            MarkSettings pair[]{mark,{static_cast<Mark>(b)}};
            const auto style = resolve_marks(pair,0);
            assert(style && style->addition->value == std::max(additions[a],additions[b]));
            const int expected = lengths[a] == 475 ? lengths[b] :
                lengths[b] == 475 ? lengths[a] : std::min(lengths[a],lengths[b]);
            assert(sounding_end(note,0,*style,false).time == expected*ms);
        }
    }
    MarkSettings m{Mark::marcato};
    m.passage = jubelle::core::Id::from_value(17);
    m.overrides[3].percent = 80;
    m.overrides[2].percent = 70;
    m.overrides[1].percent = 60;
    m.overrides[0].addition = Addition{16,true};
    const auto style = resolve_marks({&m,1},0);
    assert(style && style->percent->source == Source::passage);
    assert(style->percent->passage == m.passage && style->percent->value == 60);
    assert(style->addition->source == Source::element && style->addition->value == 400);
    assert(resolve_marks({&m,1},0,800)->addition->value == 800);
    assert(sounding_end(note,0,*style,true).time == 300*ms);
    assert(sounding_end(note,0,*style,false,200*ms).time == 200*ms);
    note.held = true;
    assert(sounding_end(note,0,*style,false).time == note.end);
    assert(sounding_end({0,2*ms,false,false},0,*style,false).time == 10*ms);
    assert(sounding_end(note,0,*style,false,5*ms).time == 5*ms);
    std::cout << "All 81 mark pairs, override layers and 127 velocity round trips passed\n";
}
