#pragma once
#include "chord.h"
#include <tuple>

namespace jubelle::geometry {
enum class FirstPage { byNumber, left, right };
struct Margin { int inner, outer, top, bottom; };
struct Page { bool right; Q left, top, width, height, commonWidth; };
inline std::optional<Page> page(int width,int height,Margin odd,Margin even,
                                bool duplex,FirstPage side,unsigned first,unsigned index) {
    auto valid=[&](Margin m) {
        return std::min({m.inner,m.outer,m.top,m.bottom})>=0 &&
               Q(width)-m.inner-m.outer>=40000 && Q(height)-m.top-m.bottom>=40000;
    };
    if (!valid(odd) || (duplex && !valid(even))) return {};
    bool right=!duplex || (side==FirstPage::byNumber ? (first+index)%2==1 :
                            (side==FirstPage::right)==(index%2==0));
    const auto m=right ? odd : even;
    const Q w=Q(width)-m.inner-m.outer;
    const Q common=duplex ? Q(width)-std::max(odd.inner+odd.outer,even.inner+even.outer) : w;
    return Page{right,right ? m.inner : m.outer,m.top,w,Q(height)-m.top-m.bottom,common};
}

struct Contour { int below, above; };
struct Between {
    std::size_t column;
    int top, bottom; // offsets relative to numerator/denominator of gap
    int numerator, denominator;
};
inline std::optional<Q> staffGap(int minimum,int clearance,std::span<const Contour> ink,
                                  std::span<const Between> middle) {
    if (minimum<0 || clearance<0) return {};
    Q gap=minimum;
    for (auto c:ink) gap=std::max(gap,Q(c.below)+c.above+clearance);
    for (auto b:middle) {
        if (b.column>=ink.size() || b.numerator<=0 || b.numerator>=b.denominator ||
            b.denominator>1000000 || b.top>b.bottom) return {};
        auto c=ink[b.column];
        auto required=[&](Q distance,Q divisor) {
            return (std::max<Q>(distance,0)*b.denominator+divisor-1)/divisor;
        };
        gap=std::max({gap,required(Q(c.below)+clearance-b.top,b.numerator),
                      required(Q(c.above)+clearance+b.bottom,b.denominator-b.numerator)});
    }
    return gap;
}

struct End { int used; bool keep, badTurn; };
// Candidate list is a nonempty prefix of feasible system ends through k_max.
inline std::optional<std::size_t> pageBreak(std::span<const End> candidates,
                                           std::size_t backtrack,int minFill,bool turn) {
    if (candidates.empty()) return {};
    auto last=candidates.size()-1;
    auto chosen=last;
    auto penalty=[&](std::size_t i) {
        auto e=candidates[i];
        return std::pair{e.keep,turn && e.badTurn};
    };
    for (auto i=last; i>last-std::min(last,backtrack); --i)
        if (candidates[i-1].used>=minFill && penalty(i-1)<penalty(chosen)) chosen=i-1;
    return chosen;
}
}
