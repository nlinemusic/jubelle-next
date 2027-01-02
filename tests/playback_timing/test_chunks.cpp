#include "chunks.h"
#include <cassert>
#include <iostream>

using namespace jubelle::perform::clock;
using jubelle::core::Id;
using Row=std::tuple<ChunkKey,RelativeAttack,Tick,Tick>;
static auto dump(const Chunks& c) {
    std::vector<Row> rows;
    c.for_each([&](auto... fields){ rows.emplace_back(fields...); });
    return rows;
}

int main() {
    // SPEC-060-R-60, R-61, R-62. Simulate repeated bars in two instruments.
    std::vector<VisitInput> visits;
    for (unsigned i=0; i<120; ++i)
        for (unsigned player:{1u,2u})
            visits.push_back({{Id::from_value(10+i%60),Id::from_value(player),1+i/60},
                              Tick(i)*1000,1});
    unsigned calls=0;
    auto build=[&](VisitInput v)->std::optional<Attacks> {
        ++calls;
        return Attacks{{{Id::from_value(400),v.key.bar,v.key.occurrence},-20,1200,
                        {60,0},unsigned(v.dependencies.value_or(1)%127)+1}};
    };
    Chunks cached,full;
    assert(cached.update(visits,true,build));
    for (unsigned i=0; i<500; ++i) {
        const auto bar=Id::from_value(10+(i*37)%60);
        for (auto& v:visits) {
            if (v.key.bar==bar) v.dependencies=i+2;
            if (v.key.occurrence==2) v.origin+=1;
        }
        calls=0;
        assert(cached.update(visits,false,build) && calls==4);
        assert(full.update(visits,true,build));
        assert(dump(cached)==dump(full));
    }
    visits.front().dependencies.reset();
    calls=0;
    assert(cached.update(visits,false,build) && calls==1);
    assert(cached.update(visits,false,build) && calls==2);
    const auto before=dump(cached);
    visits.push_back(visits.back());
    assert(!cached.update(visits,false,build) && before==dump(cached));
    visits.pop_back();
    visits.back().origin=std::numeric_limits<Tick>::max();
    assert(!cached.update(visits,false,build) && before==dump(cached));
    std::cout<<"500 incremental chunk comparisons passed\n";
}
