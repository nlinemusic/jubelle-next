#include <jubelle/runtime/log.h>
#include <jubelle/platform/thread.h>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <new>

// Standalone opt-in probe. Do not replace sanitizer allocation hooks.
// Counts ordinary scalar and array new calls, including library code.
#ifdef JUBELLE_LOG_PROBE
namespace {
thread_local bool measuring{};
thread_local std::size_t allocations{};
}
void* operator new(std::size_t size) {
    if (measuring) ++allocations;
    if (auto* p=std::malloc(size?size:1)) return p;
    throw std::bad_alloc();
}
void* operator new[](std::size_t size) { return ::operator new(size); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete[](void* p) noexcept { ::operator delete(p); }
void operator delete(void* p,std::size_t) noexcept { ::operator delete(p); }
void operator delete[](void* p,std::size_t) noexcept { ::operator delete(p); }
#endif

using namespace jubelle::runtime;
namespace {
struct Discard final : LogFiles {
    bool open(std::int64_t) noexcept override { return true; }
    bool append(std::string_view) noexcept override { return true; }
    bool flush() noexcept override { return true; }
    void close() noexcept override {}
};
bool measure(Logger& log,bool rt,bool full) {
    using namespace jubelle::platform;
    std::array<std::int64_t,32768> samples{};
    set_current_context(Context::LOG);
    log.drain();
    auto before=log.dropped();
    auto producer=rt?Context::RT:Context::E;
    set_current_context(producer);
    if (full) {
        if (rt) {
            for (unsigned n=0;n<Logger::rtCapacity;++n) log.rtDropout(n,64);
        } else {
            for (unsigned n=0;n<Logger::capacity;++n) log.write<Key::stall>(std::uint64_t{n});
        }
    }
#ifdef JUBELLE_LOG_PROBE
    allocations=0;
#endif
    std::size_t i=0;
    for (auto& sample:samples) {
        if (!full && i%Logger::capacity==0) {
            set_current_context(Context::LOG);
            log.drain();
            set_current_context(producer);
        }
        ++i;
#ifdef JUBELLE_LOG_PROBE
        measuring=true;
#endif
        auto t=monotonic_ns();
        if (rt) log.rtDropout(i,64);
        else if (full) log.write<Key::stall>(std::uint64_t{i});
        else log.write<Key::revision>(std::uint64_t{i});
        sample=monotonic_ns()-t;
#ifdef JUBELLE_LOG_PROBE
        measuring=false;
#endif
    }
    set_current_context(Context::LOG);
    std::sort(samples.begin(),samples.end());
    std::printf("%s %s ns median=%lld p99=%lld max=%lld",rt?"RT":"E",full?"full":"normal",
        static_cast<long long>(samples[samples.size()/2]),
        static_cast<long long>(samples[samples.size()*99/100]),
        static_cast<long long>(samples.back()));
#ifdef JUBELLE_LOG_PROBE
    std::printf(" new_calls=%zu",allocations);
    if (allocations) return false;
#endif
    std::puts("");
    return log.dropped()-before==(!rt && full?samples.size():0);
}
}
int main() {
    jubelle::platform::SystemClock clock;
    Discard files;
    auto log=Logger::create(clock,files);
    if (!log) return 1;
    for (bool full:{false,true})
        for (bool rt:{false,true})
            if (!measure(*log,rt,full)) return 1;
    return 0;
}
