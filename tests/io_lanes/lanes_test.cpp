#include <jubelle/io_lanes.h>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <thread>

using namespace jubelle;
using namespace jubelle::io;

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "failed line %d\n", __LINE__); std::abort(); } } while (false)

namespace {
struct Fake final : Services {
    std::atomic<bool> stall{}, entered{};
    bool fail{}, pending{};
    unsigned received{}, snapshots{}, finished{}, retiredCount{}, replacements{};
    Id missing{}, last{}, recordFile{};
    Result result{};
    platform::IoError error{};
    std::array<Stage, 512> stages{};
    std::atomic<unsigned> index{};

    Step run(Lane lane, Work work) noexcept override {
        stages.at(index++) = work.stage;
        if (lane == Lane::bulk) {
            entered = true;
            while (stall) std::this_thread::yield();
        }
        if (work.stage == Stage::replace) {
            CHECK(lane == Lane::bulk);
            CHECK(work.id > last);
            last = work.id;
            ++replacements;
        }
        if (work.stage == Stage::record) recordFile = work.request.file;
        if (work.stage == Stage::prepare) CHECK(lane == Lane::worker);
        if (work.stage == Stage::record || work.stage == Stage::intent) CHECK(lane == Lane::journal);
        if (work.stage == Stage::intent && fail)
            return {platform::IoError{platform::IoErrc::disk_full, 8}};
        if (work.stage == Stage::intent && pending) return {{}, true};
        return {};
    }
    void send(Id, Id) noexcept override {}
    void receive(Event) noexcept override { ++received; }
    platform::IoStatus snapshot(Id, Id bits) noexcept override {
        ++snapshots;
        missing = bits;
        return {};
    }
    void finish(Work, Result r, platform::IoError err) noexcept override {
        ++finished;
        result = r;
        error = err;
    }
    void retired(Id) noexcept override { ++retiredCount; }
};

struct Loop {
    platform::ManualClock clock;
    Fake fake;
    Lanes lanes{clock, fake};
    Port port{clock};
    void step() {
        lanes.tick();
        for (Lane lane : {Lane::worker, Lane::bulk, Lane::journal}) (void)lanes.pump(lane);
    }
    void drain() {
        for (int n = 0; n < 500 && !lanes.drained(); ++n) step();
        CHECK(lanes.drained());
    }
};

void competing() { // SPEC-002-R-63 SPEC-002-R-177
    Loop t;
    CHECK(t.lanes.submit({Job::save, 1}));
    CHECK(t.lanes.submit({Job::save, 1}));
    t.lanes.shutdown();
    CHECK(!t.lanes.submit({Job::append, 1}));
    t.drain();
    CHECK(t.fake.replacements == 2 && t.fake.retiredCount == 2);
    const Stage expected[]{Stage::prepare, Stage::stageFile, Stage::intent, Stage::replace};
    for (unsigned i = 0; i < 8; ++i) CHECK(t.fake.stages[i] == expected[i % 4]);
}

void gate() { // SPEC-002-R-64 SPEC-002-R-65
    Loop t;
    t.fake.fail = true;
    CHECK(t.lanes.submit({Job::save, 1}));
    t.drain();
    CHECK(t.fake.result == Result::failed && t.fake.error.code == platform::IoErrc::disk_full);
    t.fake.fail = false;
    CHECK(t.lanes.submit({Job::save, 1}));
    t.step();
    t.step();
    t.lanes.tick();
    CHECK(t.lanes.submit({Job::output, 2}));
    t.lanes.tick();
    CHECK(t.lanes.pump(Lane::bulk));
    t.clock.advance(2'000'000'000);
    t.lanes.tick();
    CHECK(t.fake.result == Result::timeout && t.fake.finished == 3);
    const auto before = t.fake.index.load();
    CHECK(t.lanes.pump(Lane::journal));
    CHECK(t.fake.index == before);
    t.drain();
    CHECK(!t.fake.replacements && t.fake.finished == 3);
    t.fake.pending = true;
    CHECK(t.lanes.submit({Job::save, 1}));
    for (int n = 0; n < 6; ++n) t.step();
    CHECK(!t.fake.replacements);
    CHECK(t.lanes.submit({Job::append, 1}));
    CHECK(t.lanes.submit({Job::flush, 2}));
    t.step();
    t.step();
    t.step();
    CHECK(t.fake.finished == 4 && t.fake.recordFile == 2); // unrelated flush only
    t.fake.pending = false;
    t.drain();
    CHECK(t.fake.replacements == 1);
}

void foreign() { // SPEC-002-R-66 SPEC-002-R-68 SPEC-002-R-177
    Loop t;
    const Id id = t.lanes.submit({Job::save, 1, 3});
    CHECK(id && t.port.post(id, 1, 42) && t.port.post(id, 1, 42));
    t.lanes.deliver(t.port);
    t.step();
    CHECK(!t.fake.snapshots);
    t.clock.advance(500'000'000);
    CHECK(t.port.post(id, 2, 43));
    t.lanes.deliver(t.port);
    t.drain();
    CHECK(t.fake.received == 1 && t.fake.missing == 2 && t.fake.replacements == 1);
    CHECK(t.lanes.submit({Job::process, 0, 1, 5}));
    t.clock.advance(5);
    t.step();
    CHECK(t.fake.result == Result::timeout);
    for (unsigned n = 0; n < 64; ++n) CHECK(t.port.post(0, 0, n));
    CHECK(!t.port.post(0, 0, 0));
    t.lanes.deliver(t.port);
    CHECK(t.fake.received == 65);
}

void pressure() { // SPEC-002-R-63
    Loop t;
    for (unsigned n = 0; n < 112; ++n) CHECK(t.lanes.submit({Job::output, n}));
    CHECK(!t.lanes.submit({Job::output, 113}));
    for (unsigned n = 0; n < 16; ++n) CHECK(t.lanes.submit({Job::append, 1}));
    CHECK(!t.lanes.submit({Job::flush, 1}));
    t.drain();
    CHECK(t.fake.finished == 128);
}

void isolation() { // SPEC-002-R-168 synthetic stalled save + queued export
    platform::SystemClock clock;
    Fake fake;
    Lanes lanes(clock, fake);
    CHECK(lanes.submit({Job::save, 1}));
    lanes.tick();
    CHECK(lanes.pump(Lane::worker));
    lanes.tick();
    fake.stall = true;
    std::thread bulk([&] { CHECK(lanes.pump(Lane::bulk)); });
    while (!fake.entered) std::this_thread::yield();
    CHECK(lanes.submit({Job::output, 2}));
    std::atomic<bool> stop{};
    std::thread journal([&] { while (!stop) (void)lanes.pump(Lane::journal); });
    std::array<Time, 200> writes{}, flushes{};
    for (unsigned i = 0; i < writes.size(); ++i) {
        const auto start = clock.monotonic_ns();
        CHECK(lanes.submit({Job::append, 1}));
        CHECK(lanes.submit({Job::flush, 1}));
        while (fake.finished < i * 2 + 1) lanes.tick();
        writes[i] = clock.monotonic_ns() - start;
        while (fake.finished < i * 2 + 2) lanes.tick();
        flushes[i] = clock.monotonic_ns() - start;
    }
    stop = true;
    fake.stall = false;
    journal.join();
    bulk.join();
    std::sort(writes.begin(), writes.end());
    std::sort(flushes.begin(), flushes.end());
    std::printf("synthetic p99 ns append %lld flush %lld\n",
                static_cast<long long>(writes[197]), static_cast<long long>(flushes[197]));
    CHECK(writes[197] <= 50'000'000 && flushes[197] <= 1'000'000'000);
    lanes.shutdown();
    for (int i = 0; i < 10; ++i) {
        lanes.tick();
        (void)lanes.pump(Lane::journal);
        (void)lanes.pump(Lane::bulk);
    }
    CHECK(lanes.drained() && fake.replacements == 1);
}
} // namespace

int main() {
    competing();
    gate();
    foreign();
    pressure();
    isolation();
}
