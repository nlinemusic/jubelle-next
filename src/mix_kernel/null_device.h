#pragma once
#include "mix.h"
#include <chrono>
#include <thread>
#include <vector>

namespace jubelle::mix {
// Measurement driver. Sleeping and allocation occur outside the callback.
// The owner calls run on a dedicated worker and provides a nonblocking stop
// check. Pace against a common origin to avoid rounding drift across periods.
class NullDevice {
    unsigned rate;
    std::vector<Pair> buffer;
public:
    NullDevice(unsigned hz,unsigned period)
        : rate(hz),buffer(hz>=8000 && hz<=384000 && period<=hz ? period : 0) {}

    template<class Process,class Stop,class Wait>
    std::uint64_t pump(std::uint64_t frames,Process process,Stop stop,Wait wait) {
        if (buffer.empty()) return 0;
        std::uint64_t sent=0;
        while (sent<frames && !stop()) {
            const auto size=std::min<std::uint64_t>(frames-sent,buffer.size());
            process(std::span(buffer).first(static_cast<std::size_t>(size)));
            sent+=size;
            const auto sec=sent/rate;
            const auto fraction=sent%rate;
            wait(sec,fraction*1000000000/rate);
        }
        return sent;
    }
    template<class Process,class Stop>
    std::uint64_t run(std::uint64_t frames,Process process,Stop stop) {
        using namespace std::chrono;
        // Bound the pacing interval and avoid unrepresentable clock deadlines.
        if (frames>std::uint64_t(rate)*86400) return 0;
        const auto start=steady_clock::now();
        return pump(frames,process,stop,[&](auto secondsPart,auto nanos) {
            std::this_thread::sleep_until(start+seconds(secondsPart)+nanoseconds(nanos));
        });
    }
};
}
