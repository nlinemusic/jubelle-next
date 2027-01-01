#include "projection.h"
#include <cassert>
#include <iostream>
#include <limits>
using namespace jubelle::perform::clock;
using Q = jubelle::core::Rational;
constexpr auto id = jubelle::core::Id::from_value;
constexpr auto one = Q::integer(1);
constexpr auto ok = Failure::none;

int main() {
    // SPEC-060-R-66. Resolve cascading staff-specific signs, then play
    // the original notes under a different instrument and tempo.
    SourceBar sources[16]{};
    RepeatSign signs[]{{4,8,4},{8,12,2},{12,16,1}};
    assert(resolve_sources(signs,sources) == ok);
    const std::size_t expected[]{0,1,2,3,0,1,2,3,2,3,2,3,3,3,3,3};
    for (unsigned i=0;i<16;++i) assert(sources[i].index == expected[i]);
    for (RepeatSign bad : {RepeatSign{0,2,2},RepeatSign{4,5,2},RepeatSign{3,6,3},
                           RepeatSign{4,20,4}}) {
        assert(resolve_sources({&bad,1},sources) == Failure::invalid);
        assert(sources[8].index == 2);
    }
    Tone a[]{{id(12),{60,0},id(13)}}, b[]{{id(13),{60,0}}};
    WrittenEvent first[]{{id(30),id(40),{},one,a}};
    WrittenEvent second[]{{id(31),id(40),{},one,b}};
    std::span<const WrittenEvent> events[16]{};
    events[2] = first;
    events[3] = second;
    StaffVisit visits[]{{{id(102),{},one},2,1,id(50)},{{id(103),{},one},3,1,id(50)},
                         {{id(108),{},one},8,1,id(51)},{{id(109),{},one},9,1,id(51)}};
    Chord chords[4]{};
    auto data = project(visits,sources,events,chords);
    assert(data.failure == ok && data.chords.size() == 4);
    assert(project(visits,sources,events,std::span(chords).first(3)).chords.empty());
    Segment storage[4]{};
    Timeline timeline(storage);
    for (unsigned i=0;i<4;++i)
        assert(timeline.append({i,{}},one,Q::integer(i<2 ? 120 : 60)) == ok);
    ChainNote notes[4]{};
    std::size_t ends[4]{};
    auto result = assemble(timeline,{{},ok},data.chords,notes,ends);
    assert(result.attacks == 2 && notes[2].instrument == id(51));
    assert(notes[2].key.note == id(12) && notes[2].key.played_bar == id(108));
    assert(notes[2].window.start == frequency*4 && notes[2].window.end == frequency*12);

    // SPEC-060-R-35, T-39. Shift group, principal and hard limits together.
    const Q values[]{*Q::make(1,16),*Q::make(1,16)};
    GraceSlice out[2]{};
    GraceContext context{0,Q::integer(60),Placement::after};
    const Tick shift = frequency*3/100;
    auto group = place_graces(notes[2],context,values,out,shift);
    assert(group.failure == ok && group.principal_start == frequency*4+shift);
    assert(out[0].shift == group.principal_limit);
    assert(out[1].shift+out[1].duration == frequency*12+shift);
    context.placement = Placement::before;
    assert(place_graces(notes[0],context,values,out).failure == ok && out[0].shift < 0);
    assert(place_graces(notes[0],context,values,out,std::numeric_limits<Tick>::min()).failure
           == Failure::overflow);
    context.placement = Placement::on;
    assert(place_graces(notes[0],context,values,out).principal_start == frequency/2);
    assert(place_graces(notes[1],context,values,out).failure == Failure::invalid);

    // SPEC-060-R-39. Later starts win only on the intended instrument.
    MarkSettings mark{Mark::staccato};
    mark.overrides[2].percent = 75;
    Passage passages[]{{id(1),id(51),{},Q::integer(4),mark.kind,{60}},
                       {id(2),id(51),one,Q::integer(2),mark.kind,{40}}};
    auto pick = [&](int time, bool enabled = true) {
        auto m = apply_passage(mark,id(51),Q::integer(time),passages,enabled);
        return resolve_marks({&m,1},0)->percent.value();
    };
    assert(pick(1).value == 40 && pick(1).passage == id(2));
    assert(pick(2).value == 60 && pick(4).value == 75 && pick(1,false).value == 75);
    assert(!apply_passage(mark,id(50),one,passages).passage.is_valid());
    mark.overrides[0].percent = 90;
    assert(pick(1).value == 90);
    std::cout << "Bar-repeat projection, grace integration and passage overrides passed\n";
}
