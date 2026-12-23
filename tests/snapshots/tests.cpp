#include "snapshots.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <string_view>

using namespace jubelle::snapshots;
using Clock = std::chrono::steady_clock;
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "%d: %s\n", __LINE__, #x); std::abort(); } } while (false)

struct Host final : Services {
    std::atomic<Word> now{};
    alignas(64) std::atomic<Word> logs{}, kind{}, charge{}, wakes{};
    std::atomic<bool> high{};
    bool cancelled{}, dropped{};
    Word milliseconds() noexcept override { return now.load(); }
    void schedule(bool p) noexcept override { high = p; ++wakes; }
    void cancelJobs() noexcept override { cancelled = true; }
    void dropHistory() noexcept override { dropped = true; }
    void infoLongHold(Word k) noexcept override { ++logs; kind = k; }
    void chargeHistory(Word, Word b) noexcept override { charge = b; }
};
void drain(Document& d) {
    auto limit = Clock::now() + std::chrono::seconds(5);
    while (d.backlog()) {
        d.batch();
        CHECK(Clock::now() < limit);
    }
}
Word checksum(Word r) { return (r * 997) ^ (r >> 3); }
void commit(Document& d, Word r, bool reuse = false) {
    d.publish(d.prepare({r, 80, d.makeNode<Word>(8, checksum(r)), r, nullptr, reuse}));
}
void verify(const Handle& h) {
    CHECK(h && *static_cast<const Word*>(h.model()) == checksum(h.revision()));
}
struct Listener final : Subscriber {
    Document* doc{};
    unsigned* order{};
    unsigned index{};
    void record(Notice n) noexcept override {
        CHECK(doc->acquire({0, 2}).revision() == n.revision);
        CHECK((*order)++ % 2 == index);
    }
};

// SPEC-002-R-13 SPEC-002-R-18 SPEC-002-R-19 SPEC-002-R-20 SPEC-002-R-21
// SPEC-002-R-22 SPEC-002-R-23 SPEC-002-R-24 SPEC-002-R-32 SPEC-002-R-33
void serial() {
    Host host;
    Document a(host, 16), b(host, 1);
    Pending key;
    unsigned count{};
    Listener listeners[2];
    for (unsigned i = 0; i < 2; ++i) {
        listeners[i].doc = &a;
        listeners[i].order = &count;
        listeners[i].index = i;
        a.subscribe(listeners[i]);
    }
    a.subscribe(key);
    commit(a, 1);
    commit(b, 42);
    auto pin = a.acquire({0, 7});
    auto other = b.acquire({0, 1});
    {
        auto overflow = other;
        verify(overflow);
        CHECK(b.inspect().untracked == 1);
    }
    CHECK(!b.inspect().untracked);
    auto* value = pin.install(a.makeNode<int>(4, 55));
    commit(a, 2, true);
    CHECK(a.acquire({0, 1}).derived() == value);
    commit(a, 4);
    CHECK(!a.acquire({0, 1}).derived());
    Word r{}, mask{};
    CHECK(count == 6 && key.take(r, mask) && r == 4 && mask == 7 && !key.take(r, mask));
    verify(pin);
    verify(other);
    host.now = 600000;
    CHECK(a.inspect().live == 2 && !host.logs);
    ++host.now;
    auto m = a.inspect();
    CHECK(m.exclusiveBytes == 80 && m.oldestMs == 600001 && m.queueBytes >= 160);
    a.inspect();
    CHECK(host.logs == 1 && host.kind == 7);
    a.accountHistory(pin);
    CHECK(host.charge == 80);
    a.batch();
    CHECK(host.high);
    a.close();
    b.close();
    drain(a);
    drain(b);
    CHECK(host.cancelled && host.dropped && !a.acquire({0, 0}));
    verify(pin);
    pin = {};
    other = {};
    drain(a);
    drain(b);
    CHECK(!a.inspect().live && !b.inspect().live);
}

// SPEC-002-R-18 SPEC-002-R-23 SPEC-002-R-24 SPEC-002-R-29
void frameDelivery() {
    struct Target final : FrameTarget {
        Handle held;
        Word calls{}, mask{};
        bool accept{};
        Document* editOnSubmit{};
        bool submit(Handle h, Word bits) noexcept override {
            ++calls;
            if (editOnSubmit) commit(*std::exchange(editOnSubmit, nullptr), 16);
            if (!accept) return false;
            held = std::move(h);
            mask = bits;
            return true;
        }
    } layout, playback;
    Host host;
    Document d(host, 8);
    FrameSubscription a(d, {0, 1}, layout), b(d, {1, 2}, playback);
    playback.accept = true;
    commit(d, 1);
    commit(d, 2);
    CHECK(a.frameTick(0) == FrameResult::retry);
    CHECK(b.frameTick(0) == FrameResult::submitted);
    CHECK(playback.held.revision() == 2 && playback.mask == 3);
    commit(d, 4);
    CHECK(a.frameTick(0) == FrameResult::idle && b.frameTick(0) == FrameResult::idle);
    CHECK(layout.calls == 1 && playback.calls == 1);
    layout.accept = true;
    CHECK(a.frameTick(1) == FrameResult::submitted);
    CHECK(layout.mask == 7 && layout.held.revision() == 4);
    CHECK(b.frameTick(1) == FrameResult::submitted && playback.mask == 4);
    CHECK(a.frameTick(2) == FrameResult::idle);
    commit(d, 8);
    CHECK(a.frameTick(1) == FrameResult::idle && a.frameTick(2) == FrameResult::idle);
    CHECK(a.frameTick(3) == FrameResult::submitted && layout.mask == 8);
    CHECK(layout.held.revision() == 8 && playback.held.revision() == 4);
    layout.accept = false;
    layout.editOnSubmit = &d;
    commit(d, 32);
    CHECK(a.frameTick(4) == FrameResult::retry);
    layout.accept = true;
    CHECK(a.frameTick(5) == FrameResult::submitted);
    CHECK(layout.mask == 48 && layout.held.revision() == 16);
    commit(d, 0);
    CHECK(a.frameTick(6) == FrameResult::submitted);
    CHECK(!layout.mask && !layout.held.revision());
    d.close();
    CHECK(b.frameTick(7) == FrameResult::closed && playback.calls == 2);
    verify(layout.held);
    verify(playback.held);
    layout.held = {};
    playback.held = {};
    drain(d);
}

// SPEC-002-R-19 SPEC-002-R-27 SPEC-002-R-32
void accounting() {
    Host host;
    Document d(host, 2);
    host.now = 100;
    commit(d, 1);
    auto first = d.acquire({0, 7});
    commit(d, 2);
    auto second = d.acquire({0, 8});
    CHECK(d.inspect().live == 2 && !d.inspect().untracked);
    auto excess = d.acquire({0, 9});
    CHECK(d.inspect().untracked == 1);
    excess = {};
    first = {};
    auto again = d.acquire({0, 10});
    CHECK(!d.inspect().untracked && d.inspect().live == 1);
    host.now = 10;
    CHECK(!d.inspect().oldestMs && !host.logs);
    d.batch();
    CHECK(d.backlog() && !host.high);
    host.now = 2101;
    d.batch();
    CHECK(d.backlog() && host.high);
    drain(d);
    host.now = 600101;
    d.inspect();
    CHECK(host.logs == 2);
    second = {};
    auto replacement = d.acquire({0, 11});
    host.now = 1200102;
    d.inspect();
    CHECK(host.logs == 3 && host.kind == 11);
    again = {};
    replacement = {};
    d.close();
    CHECK(!host.high);
    drain(d);
}

#if !JUBELLE_SINGLE_THREAD
std::atomic<int> stage{};
std::atomic<bool> stopped{};
void pauseAt(unsigned n) noexcept {
    if (stage == static_cast<int>(n)) {
        stopped = true;
        while (stage >= 0) std::this_thread::yield();
    }
}
// SPEC-002-R-14 SPEC-002-R-15 SPEC-002-R-17 SPEC-002-R-179
void paused(bool closeEarly) {
    for (int i = 0; i < 4; ++i) {
        Host host;
        Document d(host);
        commit(d, 1);
        stage = i;
        stopped = false;
        std::thread reader([&] {
            auto h = d.acquire({0, 9, pauseAt});
            if (closeEarly && i < 2) {
                CHECK(!h);
                return;
            }
            verify(h);
            if (i >= 2) CHECK(h.revision() == 1);
        });
        while (!stopped) std::this_thread::yield();
        for (Word j = 2; j <= 500; ++j) {
            commit(d, j);
            d.batch();
        }
        if (closeEarly) {
            d.close();
            CHECK(!d.acquire({1, 9}));
        }
        for (int k = 0; k < 20; ++k) d.batch();
        CHECK(d.backlog() == ((i == 1 || i == 2) ? 1U : 0U));
        stage = -1;
        reader.join();
        if (!closeEarly) d.close();
        drain(d);
    }
}

// SPEC-002-R-16 SPEC-002-R-21 SPEC-002-R-28 SPEC-002-R-29
void stress(unsigned threads) {
    Host host;
    Document d(host);
    commit(d, 1);
    std::atomic<unsigned> ready{};
    std::atomic<bool> done{};
    std::vector<std::thread> pool;
    std::thread cleaner([&] {
        unsigned iterations{};
        while (!done || d.backlog()) {
            d.batch();
            if (++iterations % 64 == 0) {
                // A concurrent clock sample may precede any observed publication.
                auto m = d.inspect();
                CHECK(m.live && m.oldestMs <= 3000 && !m.untracked);
            }
        }
    });
    for (unsigned i = 0; i < threads; ++i) pool.emplace_back([&, i] {
        auto old = d.acquire({i, 4});
        auto* winner = old.install(d.makeNode<int>(4, 22));
        ++ready;
        Word seed = i;
        do {
            auto h = d.acquire({i, 4});
            auto copy = h;
            seed = checksum(seed + 1);
            if (!(seed % 13)) std::this_thread::yield();
            verify(copy);
        } while (!done);
        verify(old);
        CHECK(old.revision() == 1 && old.derived() == winner);
    });
    while (ready != threads) std::this_thread::yield();
    for (Word j = 2; j <= 3000; ++j) {
        host.now = (j % 2) ? j : 0;
        commit(d, j);
    }
    done = true;
    for (auto& t : pool) t.join();
    cleaner.join();
    d.close();
    drain(d);
}

#endif

// SPEC-002-R-25 SPEC-002-R-26 SPEC-002-R-27 SPEC-002-R-30 SPEC-002-R-31
void chain() {
    struct Edge {
        Payload child;
        int& destroyed;
        ~Edge() { ++destroyed; }
    };
    Host host;
    Document d(host, 32);
    int destroyed{};
    Payload top;
    for (int i = 0; i < 20000; ++i)
        top = d.makeNode<Edge>(70000000, top, destroyed);
    top.reset();
    CHECK(!destroyed && host.high && host.wakes);
    d.batch();
    CHECK(destroyed <= 10000 && d.backlog());
    drain(d);
    CHECK(destroyed == 20000);
    d.close();
}

#if !JUBELLE_SINGLE_THREAD
using Samples = std::vector<long long>;
long long elapsed(Clock::time_point t) {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - t).count();
}
long long report(const char* name, Samples& samples) {
    CHECK(!samples.empty());
    std::sort(samples.begin(), samples.end());
    std::printf("%s n=%zu p99=%lld ns\n", name, samples.size(), samples[samples.size()*99/100]);
    return samples[samples.size()*99/100];
}
// SPEC-002-R-159 SPEC-002-R-160 SPEC-002-R-161 SPEC-002-R-162 SPEC-002-R-165
long long measure(bool loaded) {
    Host host;
    Document d(host);
    commit(d, 0);
    Samples pub, read, drop, notify, total;
    struct alignas(64) ReaderSamples { Samples values; };
    std::array<ReaderSamples, 16> reads;
    std::atomic<unsigned> active{};
    pub.reserve(1000);
    total.reserve(1000);
    for (auto* samples : {&read, &drop, &notify}) samples->reserve(2000);
    std::vector<std::thread> workers;
    std::atomic<bool> done{};
    if (loaded) for (std::size_t i = 0; i < reads.size(); ++i)
        workers.emplace_back([&, i] {
            auto& local = reads[i].values;
            local.reserve(100000);
            verify(d.acquire({i, 1}));
            ++active;
            while (!done) {
                auto t = Clock::now();
                auto h = d.acquire({i, 1});
                auto ns = elapsed(t);
                if (local.size() < 100000) local.push_back(ns);
            }
        });
    if (loaded) while (active.load() != reads.size()) std::this_thread::yield();
    Pending key;
    long long publishDuration{}, worstLate{};
    auto start = Clock::now();
    for (Word i = 1; i <= 2000; ++i) {
        const auto deadline = start + std::chrono::milliseconds(i);
        std::this_thread::sleep_until(deadline);
        worstLate = std::max(worstLate, elapsed(deadline));
        if (i == 1001) d.subscribe(key);
        auto draft = d.prepare({i, 8, d.makeNode<Word>(8, i), i});
        auto t = Clock::now();
        d.publish(std::move(draft));
        (i <= 1000 ? pub : total).push_back(elapsed(t));
        t = Clock::now();
        auto h = d.acquire({16, 1});
        read.push_back(elapsed(t));
        t = Clock::now();
        h = {};
        drop.push_back(elapsed(t));
        t = Clock::now();
        key.record({i, i, nullptr});
        notify.push_back(elapsed(t));
        d.batch();
        if (i == 1000) publishDuration = elapsed(start);
    }
    const auto duration = elapsed(start);
    done = true;
    for (auto& t : workers) t.join();
    if (loaded) {
        read.clear();
        for (auto& s : reads) {
            CHECK(!s.values.empty());
            read.insert(read.end(), s.values.begin(), s.values.end());
        }
    }
    auto t = Clock::now();
    auto cpu = std::clock();
    d.close();
    drain(d);
    std::printf("readers=%d close=%lld ns cpu_ticks=%lld\n", loaded ? 16 : 0,
                elapsed(t), static_cast<long long>(std::clock() - cpu));
    std::printf("publish rate=%.1f/s combined rate=%.1f/s worst wake delay=%lld ns\n",
                1.0e12 / static_cast<double>(publishDuration),
                1.0e12 / static_cast<double>(duration - publishDuration), worstLate);
    const auto publish = report("publish", pub);
    report("acquire", read);
    report("drop", drop);
    report("subscriber", notify);
    report("combined", total);
    return publish;
}
int main(int argc, char** argv) {
    if (argc > 1 && std::string_view(argv[1]) == "--bench") {
        const auto baseline = measure(false);
        const auto loaded = measure(true);
        if (baseline > 0)
            std::printf("publish p99 change=%+.1f%% (target within 10%%)\n",
                        100.0 * static_cast<double>(loaded - baseline) / static_cast<double>(baseline));
        return 0;
    }
#else
int main() {
#endif
    serial();
    accounting();
    frameDelivery();
    chain();
#if !JUBELLE_SINGLE_THREAD
    paused(false);
    paused(true);
    for (unsigned n : {1U, 2U, 8U, 32U}) stress(n);
    std::puts("10 scenarios passed");
#else
    std::puts("4 serial scenarios passed");
#endif
}
