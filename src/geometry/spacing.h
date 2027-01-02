#pragma once
#include "chord.h"
#include <array>
#include <limits>
#include <tuple>

namespace jubelle::geometry {
inline Q nearest(Q n,Q d) {
    const auto r=n%d, a=n/d;
    return a+(r>d-r || (r==d-r && a%2));
}

// Exact products for a quarter-space coefficient and up to 33 octave
// factors. 16 base-1e9 digits exceed the largest product including rounding.
class Product {
    std::array<std::uint32_t,16> digits{};
public:
    Product() { digits.back()=1; }
    Product times(std::uint64_t by) const {
        Product out;
        if (by>=1000000000) {
            auto high=times(by/1000000000);
            auto low=times(by%1000000000);
            std::uint32_t c=0;
            for (auto i=digits.size(); i--;) {
                const auto v=low.digits[i]+c+(i+1<digits.size() ? high.digits[i+1] : 0u);
                out.digits[i]=v%1000000000;
                c=v/1000000000;
            }
            return out;
        }
        std::uint64_t carry=0;
        for (auto i=digits.size(); i--;) {
            auto v=digits[i]*by+carry;
            out.digits[i]=std::uint32_t(v%1000000000);
            carry=v/1000000000;
        }
        return out;
    }
    auto operator<=>(const Product&) const = default;
};

// Positive logical whole-note fraction, settings in thousandths. Refuse
// unsupported magnitudes explicitly instead of approximating the result.
inline std::optional<Q> rhythmic(int num,int den,int quarter=3500,int ratio=1414,
                                 std::optional<int> increment={}) {
    if (num<=0 || den<=0 || quarter<1000 || quarter>10000 || ratio<1000 || ratio>2000)
        return {};
    Q a=4*Q(num),b=den;
    int e=0;
    while (a>=2*b) { b*=2; ++e; }
    while (a<b) { a*=2; --e; }
    if (increment) {
        if (*increment<0 || *increment>5000) return {};
        Q base=quarter*b;
        Q value=base+*increment*(e*b+a-b);
        return nearest(1024*std::max(base,4*value),4000*b);
    }
    // a/b = 1+t. Interpolated numerator = 1000*b+(ratio-1000)*(a-b).
    Q factor=1000*b+(ratio-1000)*(a-b);
    Product top=Product{}.times(1024).times(unsigned(quarter));

    top=top.times(static_cast<std::uint64_t>(factor));
    auto bottom=Product{}.times(1000).times(1000).times(static_cast<std::uint64_t>(b));
    for (int i=0; i<std::abs(e); ++i) {
        top=top.times(unsigned(e>0 ? ratio : 1000));
        bottom=bottom.times(unsigned(e>0 ? 1000 : ratio));
    }
    Q lo=0,hi=1LL<<32;
    if (bottom.times(static_cast<std::uint64_t>(hi))<=top) return {};
    while (lo+1<hi) {
        Q mid=(lo+hi)/2;
        if (bottom.times(static_cast<std::uint64_t>(mid))<=top) lo=mid;
        else hi=mid;
    }
    auto twice=top.times(2), split=bottom.times(static_cast<std::uint64_t>(2*lo+1));
    return lo+(twice>split || (twice==split && lo%2));
}

struct Grace { int left, right, space, gap; };
struct Run { int principalLeft, principalGap; std::vector<Grace> nearestFirst; };
inline std::vector<Q> grace(std::span<const Run> runs) {
    std::vector<Q> x;
    for (std::size_t i=0;; ++i) {
        Q at=std::numeric_limits<Q>::max();
        for (auto& r:runs) if (i<r.nearestFirst.size()) {
            auto g=r.nearestFirst[i];
            Q limit=i ? x.back()-std::max<Q>(g.space,Q(g.right)+g.gap-r.nearestFirst[i-1].left)
                      : Q(r.principalLeft)-r.principalGap-g.right;
            at=std::min(at,limit);
        }
        if (at==std::numeric_limits<Q>::max()) return x;
        x.push_back(at);
    }
}

struct Rod { std::size_t from, to; int width; };
struct Line { std::vector<Q> x; Q stretch{}; bool overflow{}; };
// k=1. Keep Q16 fractional positions until final emission. All sums
// checked against the range of the accumulator before constructing a line.
inline std::optional<Line> justify(std::span<const int> springs,std::span<const Rod> rods,
                                   int available,bool ragged=false) {
    constexpr Q unit=65536;
    if (available<0 || springs.empty()) return {};
    std::vector<std::vector<Rod>> incoming(springs.size()+1);
    Q budget=std::numeric_limits<Q>::max()/unit;
    for (auto r:rods) {
        if (r.from>=r.to || r.to>springs.size() || r.width<0) return {};
        if ((budget-=r.width)<0) return {};
        incoming[r.to].push_back(r);
    }
    std::size_t last=0;
    for (std::size_t i=0; i<springs.size(); ++i) {
        if (springs[i]<0 || (budget-=Q(springs[i])*64)<0) return {};
        if (springs[i]) last=i+1;
    }
    Line l;
    l.x.resize(incoming.size());
    auto width=[&](Q stretch) {
        for (std::size_t i=1; i<l.x.size(); ++i) {
            l.x[i]=l.x[i-1]+stretch*springs[i-1];
            for (auto r:incoming[i]) l.x[i]=std::max(l.x[i],l.x[r.from]+unit*r.width);
        }
        return l.x.back();
    };
    Q right=unit*available;
    l.overflow=width(0)>right;
    if (!l.overflow) {
        if (ragged || !last) l.stretch=unit;
        else {
            Q hi=64*unit+1;
            while (l.stretch+1<hi) {
                Q m=(l.stretch+hi)/2;
                if (width(m)<=right) l.stretch=m;
                else hi=m;
            }
        }
        Q residual=right-width(l.stretch);
        if (!ragged && last)
            for (auto i=last; i<l.x.size(); ++i) l.x[i]+=residual;
    }
    for (auto& v:l.x) v=nearest(v,unit);
    return l;
}

struct Fit { bool allowed, fallback, soft; Q natural; };
template<class Candidate>
std::size_t firstFit(std::size_t begin,std::size_t end,int available,int fill,
                     std::size_t minimum,std::size_t maximum,Candidate candidate) {
    if (begin>=end || fill<=0 || available<0) return begin;
    std::size_t clean=begin,any=begin,first=begin,fallback=begin;
    for (auto j=begin+1; j<=end; ++j) {
        auto c=candidate(j);
        if (!c.allowed) continue;
        if (c.fallback) { if (fallback==begin) fallback=j; continue; }
        if (first==begin) first=j;
        if ((maximum && j-begin>maximum) || c.natural>Q(available)*1000/fill) continue;
        any=j;
        if (!c.soft) clean=j;
    }
    auto j=clean>begin ? clean : any>begin ? any : first>begin ? first : fallback;
    if (j==begin) return j;
    while (j<end && j-begin<minimum && candidate(j+1).allowed) ++j;
    return j;
}
}
