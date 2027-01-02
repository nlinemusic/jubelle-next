#include "null_device.h"
#include "quantum.h"
#include <cassert>

using namespace jubelle::mix;
namespace {
struct Fake {
    enum class Signal { normal, underrun, lost, changed };
    std::vector<Pair> recorded;
    bool open{};
    bool start(bool refuse) { open=!refuse; return open; }
    template<class Process>
    bool request(unsigned n,Signal signal,Process process) {
        if (!open) return false;
        if (signal==Signal::lost || signal==Signal::changed) {
            open=false;
            return false;
        }
        const auto pos=recorded.size();
        recorded.resize(pos+n);
        process(std::span(recorded).subspan(pos),signal==Signal::underrun);
        return true;
    }
};
struct Source {
    float sampleValue{};
    void start(Frame) noexcept { sampleValue=0; }
    void release() noexcept { sampleValue=0; }
    void event(unsigned token) noexcept { sampleValue=float(token); }
    Pair sample() noexcept { return {sampleValue,0}; }
};
}

int main() {
    // SPEC-070-R-52, R-54, R-55, R-56. Refusal, variable periods and loss.
    for (auto rate:{44100u,48000u,96000u,384000u}) {
        Quantum<8> q;
        Source source;
        const Stamp e[]={{1,1},{64,2}};
        assert(q.prepare(rate,e) && q.send({Action::play,1,0,65}));
        auto callback=[&](std::span<Pair> out,bool underrun) {
            q.process(out,source,underrun,[]() noexcept -> std::uint64_t { return 0; });
        };
        Fake device;
        assert(!device.start(true) && !device.request(1,Fake::Signal::normal,callback));
        assert(device.start(false));
        assert(device.request(63,Fake::Signal::normal,callback));
        assert(device.request(3,Fake::Signal::underrun,callback));
        assert(device.recorded.size()==66 && device.recorded[0].left==0);
        assert(device.recorded[1].left==1 && device.recorded[64].left==2);
        assert(device.recorded[65].left==0);
        Report r;
        assert(q.poll(r) && q.poll(r) && r.underruns==1);
        assert(!device.request(1,Fake::Signal::changed,callback));
        assert(!device.request(1,Fake::Signal::normal,callback));
        assert(device.start(false) && !device.request(1,Fake::Signal::lost,callback));
        assert(device.recorded.size()==66);

        NullDevice null(rate,257);
        std::uint64_t frames=0,deadline=0;
        auto consume=[&](std::span<Pair> out) {
            frames+=out.size();
            callback(out,false);
        };
        auto wait=[&](std::uint64_t s,std::uint64_t fraction) {
            deadline=s*1000000000+fraction;
            assert(deadline==frames*1000000000/rate);
        };
        assert(null.pump(rate,consume,[]{return false;},wait)==rate);
        assert(deadline==1000000000);
        frames=0;
        assert(null.pump(rate,consume,[&]{return frames>=500;},wait)==514);
    }
    NullDevice paced(48000,48);
    const auto begin=std::chrono::steady_clock::now();
    assert(paced.run(480,[](std::span<Pair>){},[]{return false;})==480);
    assert(std::chrono::steady_clock::now()-begin>=std::chrono::milliseconds(10));
}
