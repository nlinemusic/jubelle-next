#include <jubelle/runtime/log.h>
#include <jubelle/platform/thread.h>
#include <algorithm>
#include <cstdio>

using namespace jubelle::runtime;
namespace {
struct Discard final : LogFiles {
    bool open(std::int64_t) noexcept override { return true; }
    bool append(std::string_view) noexcept override { return true; }
    bool flush() noexcept override { return true; }
    void close() noexcept override {}
};
void measure(Logger& log,bool rt) {
    std::array<std::int64_t,32768> samples{};
    std::size_t i=0;
    for (auto& sample : samples) {
        if (i++%Logger::capacity==0) log.drain();
        auto t=jubelle::platform::monotonic_ns();
        if (rt) log.rtDropout(i,64);
        else log.write<Key::revision>(std::uint64_t{i});
        sample=jubelle::platform::monotonic_ns()-t;
    }
    std::sort(samples.begin(),samples.end());
    std::printf("%s ns median=%lld p99=%lld max=%lld\n",rt?"RT":"E",
        static_cast<long long>(samples[samples.size()/2]),
        static_cast<long long>(samples[samples.size()*99/100]),
        static_cast<long long>(samples.back()));
}
}
int main() {
    jubelle::platform::SystemClock clock;
    Discard files;
    auto log=Logger::create(clock,files);
    if (!log) return 1;
    jubelle::platform::set_current_context(jubelle::platform::Context::E);
    measure(*log,false);
    measure(*log,true);
    return log->dropped()?1:0;
}
