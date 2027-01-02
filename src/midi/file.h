#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <map>
#include <numeric>
#include <optional>
#include <span>
#include <string>
#include <tuple>
#include <vector>

namespace jubelle::midi {
using Tick=std::uint64_t;
using Bytes=std::vector<std::uint8_t>;
struct Position { std::uint32_t n,d; }; // whole notes
struct Grid { unsigned ppqn; bool rounded; };
inline std::optional<Grid> grid(std::span<const Position> positions) {
    unsigned factor=1;
    for (auto [n,d]:positions) {
        if (!d) return {};
        const auto bottom=d/std::gcd(n,d);
        const auto extra=bottom/std::gcd(bottom,3840u*factor);
        if (extra>34/factor) factor=35;
        else factor*=extra;
    }
    if (factor>34) return Grid{960,true};
    return Grid{factor*960,false};
}
inline std::optional<Tick> tick(Position p,unsigned ppqn) {
    if (!p.d || ppqn==0 || ppqn>32767) return {};
    return (Tick(p.n)*4*ppqn+p.d/2)/p.d;
}
struct Tempo { unsigned micros; bool clipped; };
inline std::optional<Tempo> tempo(unsigned bpm,Position quarters) {
    if (!bpm || !quarters.n || !quarters.d) return {};
    const auto speed=Tick(bpm)*quarters.n;
    const auto us=(60000000ull*quarters.d+speed/2)/speed;
    return Tempo{unsigned(std::clamp<Tick>(us,1,0xffffff)),us>0xffffff || us==0};
}
inline std::optional<unsigned> bend(int cents,unsigned range) {
    if (range<2 || range>24 || cents < -int(range)*100 || cents>int(range)*100) return {};
    const int extent=int(range)*100;
    return unsigned(std::min(16383,((cents+extent)*8192+extent/2)/extent));
}
enum class Level { niente,ppppp,pppp,ppp,pp,p,mp,mf,f,ff,fff,ffff,fffff };
inline std::optional<unsigned> velocity(Level level,bool stress,bool accent,
                                        std::optional<unsigned> overrideValue={}) {
    constexpr unsigned levels[]={1,1,8,16,33,49,64,80,96,112,127,127,127};
    const auto i=unsigned(level);
    if (i>=std::size(levels)) return {};
    if (overrideValue) {
        if (!*overrideValue || *overrideValue>127) return {};
        return *overrideValue;
    }
    return std::min(127u,levels[i]+16u*unsigned(stress)+16u*unsigned(accent));
}

inline bool vlq(Bytes& out,Tick value) {
    if (value>0xfffffff) return false;
    unsigned shift=0;
    while ((value>>shift)>127) shift+=7;
    while (shift) {
        out.push_back(std::uint8_t(128|((value>>shift)&127)));
        shift-=7;
    }
    out.push_back(std::uint8_t(value&127));
    return true;
}
// Transactional read. The caller can still report the exact offset of failure.
inline std::optional<unsigned> readQuantity(std::span<const std::uint8_t>& input) {
    unsigned v=0;
    for (unsigned i=0; i<4 && i<input.size(); ++i) {
        v=(v<<7)|(input[i]&127u);
        if (input[i]<128) { input=input.subspan(i+1); return v; }
    }
    return {};
}

struct Note { Tick start,end; unsigned key,velocity; };
struct Part {
    std::string player,instrument;
    unsigned program{},volume{100},pan{64};
    bool percussion{};
    std::vector<Note> notes;
};
struct Change { Tick at; unsigned micros; };
struct File { Bytes bytes; unsigned restrikes{}; };

namespace detail {
inline void big(Bytes& b,unsigned value,unsigned count) {
    while (count) b.push_back(std::uint8_t(value>>(8*--count)));
}
inline bool label(Bytes& b,unsigned kind,const std::string& name) {
    if (name.size()>65536) return false;
    b.insert(b.end(),{0,255,std::uint8_t(kind)});
    if (!vlq(b,name.size())) return false;
    b.insert(b.end(),name.begin(),name.end());
    return true;
}
inline bool finish(Bytes& out,Bytes& track,Tick tail) {
    if (!vlq(track,tail)) return false;
    track.insert(track.end(),{255,47,0});
    if (track.size()>0xffffffffu) return false;
    out.insert(out.end(),{'M','T','r','k'});
    big(out,unsigned(track.size()),4);
    out.insert(out.end(),track.begin(),track.end());
    track.clear();
    return true;
}
struct Pulse { Tick at; bool on; unsigned key,speed; };
inline bool notes(Bytes& track,const Part& part,unsigned channel,Tick end,unsigned& merges) {
    auto sorted=part.notes;
    std::stable_sort(sorted.begin(),sorted.end(),[](auto a,auto b) {
        return std::tie(a.key,a.start)<std::tie(b.key,b.start);
    });
    std::vector<Pulse> pulses;
    for (auto n:sorted) {
        if (n.end<=n.start || n.end>end || n.key>127 || !n.velocity || n.velocity>127)
            return false;
        if (!pulses.empty() && pulses.back().key==n.key && pulses.back().at>n.start) {
            // Simultaneous attacks need a policy for conflicting equal-tick ordering.
            if (pulses[pulses.size()-2].at==n.start) return false;
            n.end=std::max(n.end,pulses.back().at);
            pulses.back().at=n.start;
            ++merges;
        }
        pulses.push_back({n.start,true,n.key,n.velocity});
        pulses.push_back({n.end,false,n.key,0});
    }
    std::sort(pulses.begin(),pulses.end(),[](auto a,auto b) {
        return std::tie(a.at,a.on,a.key)<std::tie(b.at,b.on,b.key);
    });
    Tick previous=0;
    for (auto p:pulses) {
        if (!vlq(track,p.at-previous)) return false;
        previous=p.at;
        track.insert(track.end(),{std::uint8_t((p.on ? 144 : 128)+channel),
                                  std::uint8_t(p.key),std::uint8_t(p.speed)});
    }
    return true;
}
}

// Format 1 subset. One fixed General MIDI instrument per part, one port,
// no shared channels. No route for host-specific setup or keyswitch data.
inline std::optional<File> encode(const std::string& title,unsigned ppqn,Tick end,
                                  std::span<const Change> tempoMap,std::span<const Part> parts) {
    if (parts.size()>16 || !ppqn || ppqn>32640 || ppqn%960) return {};
    File file;
    auto& out=file.bytes;
    out={'M','T','h','d',0,0,0,6,0,1};
    detail::big(out,unsigned(parts.size()+1),2);
    detail::big(out,ppqn,2);
    Bytes track;
    if (!detail::label(track,3,title)) return {};
    Tick cursor=0;
    for (auto c:tempoMap) {
        if (!c.micros || c.micros>0xffffff || c.at<cursor || c.at>end ||
            !vlq(track,c.at-cursor)) return {};
        track.insert(track.end(),{255,81,3});
        detail::big(track,c.micros,3);
        cursor=c.at;
    }
    if (!detail::finish(out,track,end-cursor)) return {};
    unsigned next=0;
    bool drum=false;
    for (const auto& p:parts) {
        if (p.program>127 || p.pan>127 || p.volume>127 ||
            !detail::label(track,3,p.player) || !detail::label(track,4,p.instrument)) return {};
        if (next==9) ++next;
        unsigned ch=p.percussion ? 9 : next++;
        if (ch>15 || (p.percussion && drum)) return {};
        drum|=p.percussion;
        track.insert(track.end(),{0,std::uint8_t(192+ch),std::uint8_t(p.program),
            0,std::uint8_t(176+ch),7,std::uint8_t(p.volume),
            0,std::uint8_t(176+ch),10,std::uint8_t(p.pan)});
        if (!detail::notes(track,p,ch,end,file.restrikes) || !detail::finish(out,track,0))
            return {};
    }
    return file;
}
}
