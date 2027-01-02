#include "plan.h"
#include <cassert>
using namespace jubelle::arranging;
using jubelle::model::Letter;
int main() {
    const auto q=Rational::integer;
    auto p=[](Letter l,int alt=0) {
        return *SpelledPitch::make(l,Rational::integer(alt),4);
    };
    const auto c=p(Letter::C),d=p(Letter::D),e=p(Letter::E),g=p(Letter::G);
    // SPEC-021-R-009, R-129, R-133
    const Chord written{d};
    auto sounded=shift(written,jubelle::model::SpelledInterval::make(-1,q(-2)));
    assert(sounded && sounded->front()==c);
    assert(shift(*sounded,jubelle::model::SpelledInterval::make(2,q(4)))->front()==e);
    assert(!shift(written,jubelle::model::SpelledInterval::make(70,q(120))));
    // SPEC-021-R-086, R-138 and R-139
    Slice voices[]={{{},q(1),{},{c,g}},{{},q(1),{},{e,d}}};
    auto out=explode(voices,3,Fewer::lowest);
    assert(out && *out==std::vector<Chord>({{g},{e},{d,c}}));
    assert(explode(voices,5,Fewer::lowest)->back()==Chord{c});
    assert(explode(voices,5,Fewer::melody)->back()==Chord{g});
    assert(explode(voices,5,Fewer::rest)->back().empty());
    assert(implode(voices)->size()==1);
    voices[1].tuplets.push_back({*Rational::make(3,2),{}});
    assert(!explode(voices,4,Fewer::lowest) && implode(voices)->size()==2);
    voices[1].tuplets.clear();
    voices[1].concert={c,p(Letter::C,1),p(Letter::D,-1)};
    assert(implode(voices)->front().concert.size()==4);
    std::vector<Slice> many;
    for (int i=1; i<=9; ++i) many.push_back({{},q(i),{},{}});
    assert(!implode(many));
    // SPEC-141-R-04, R-05, R-10
    Passage a{jubelle::core::Id::from_value(1),{1,3},q(0),q(2)};
    Passage b{a.staff,{3,2},q(2),q(4)};
    assert(followerVoice(a,b,3)==2);
    b.from=q(1);
    assert(!disjoint(a,b));
    b.voices={2,4};
    assert(disjoint(a,b) && followerVoice(a,b,1)==2);
    b.voices={2,2};
    assert(!disjoint(a,b));
}
