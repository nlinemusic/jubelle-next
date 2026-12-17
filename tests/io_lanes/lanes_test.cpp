#include <jubelle/io_lanes.h>
#include <jubelle/platform/file.h>
#include <jubelle/platform/thread.h>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <thread>

using namespace jubelle;
using namespace jubelle::io;

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "failed line %d\n", __LINE__); std::abort(); } } while (false)
#include "midi_test.h"

namespace {
struct Fake : Services {
    std::atomic<bool> stall{}, entered{};
    bool fail{}, pending{}, visible{};
    std::atomic<bool> holdIntent{}, inIntent{};
    Id retries{}, notices{}, brokenFile{}, deferred{};
    std::array<Id, 512> captured{};
    Id segments{};
    bool badRecord{}, holdAck{}, failBase{}, failOutput{};
    Capacity space{{}, 1'000'000'000, 42};
    unsigned queries{}, errors{}, writes{};
    Capacity capacity(Work w) noexcept override {
        CHECK(w.stage == Stage::preflight);
        ++queries;
        return space;
    }
    void spaceError(Work, std::string_view message) noexcept override {
        CHECK(message.find("disk space") != std::string_view::npos);
        ++errors;
    }
    Result reason{};
    platform::IoError warning{};
    void recoveryNotice(bool show, Result why, platform::IoError err) noexcept override {
        CHECK(visible != show);
        if (!show) CHECK(err.code == platform::IoError{}.code && !err.os_error);
        visible = show;
        ++notices;
        reason = why;
        warning = err;
    }
    platform::IoStatus captureBase(Id file, Id) noexcept override {
        CHECK(visible);
        captured.at(retries++) = file;
        return {};
    }
    Deferred timing{};
    void markDeferred(Deferred item) noexcept override {
        CHECK(!deferred || deferred == item.file);
        if (!deferred) timing = item;
        deferred = item.file;
    }
    bool takeDeferred(Deferred& item) noexcept override {
        if (!deferred) return false;
        item = timing;
        deferred = 0;
        return true;
    }
    unsigned received{}, snapshots{}, finished{}, retiredCount{}, replacements{};
    Id missing{}, last{}, recordFile{};
    Result result{};
    platform::IoError error{};
    std::array<Stage, 2048> stages{};
    std::atomic<unsigned> index{};

    Step run(Lane lane, Work work) noexcept override {
        stages.at(index++) = work.stage;
        if (lane == Lane::bulk) {
            entered = true;
#if JUBELLE_SINGLE_THREAD
            if (stall) return {{}, true};
#else
            while (stall) std::this_thread::yield();
#endif
        }
        if (work.stage == Stage::bulk || work.stage == Stage::durableBase) {
            ++writes;
            if (failOutput) return {platform::IoError{platform::IoErrc::disk_full, 8}};
        }
        if (work.stage == Stage::encodeBase) CHECK(lane == Lane::worker);
        if (work.stage == Stage::durableBase) {
            CHECK(lane == Lane::bulk);
            if ((failBase && work.request.file <= 128) || work.request.file == brokenFile)
                return {platform::IoError{platform::IoErrc::disk_full, 8}};
        }
        if (work.stage == Stage::segment || work.stage == Stage::checkpointBegin)
            CHECK(lane == Lane::journal);
        if (work.stage == Stage::checkpointBegin) {
            if (holdAck) return {{}, true};
            ++segments;
        }
        if (work.stage == Stage::record && badRecord)
            return {platform::IoError{platform::IoErrc::disk_full, 8}};
        if (work.stage == Stage::replace) {
            CHECK(lane == Lane::bulk);
            CHECK(work.id > last);
            last = work.id;
            ++replacements;
        }
        if (work.stage == Stage::record) recordFile = work.request.file;
        if (work.stage == Stage::prepare) CHECK(lane == Lane::worker);
        if (work.stage == Stage::record || work.stage == Stage::intent) CHECK(lane == Lane::journal);
#if !JUBELLE_SINGLE_THREAD
        if (work.stage == Stage::intent && holdIntent) {
            inIntent = true;
            while (holdIntent) std::this_thread::yield();
        }
#endif
        if (work.stage == Stage::intent && fail)
            return {platform::IoError{platform::IoErrc::disk_full, 8}};
        if (work.stage == Stage::intent && pending) return {{}, true};
        return {};
    }
    Id lastSent{};
    void send(Id id, Id) noexcept override { lastSent = id; }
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
    void recover() {
        clock.advance(100'000'000);
        step();
        drain();
    }
    void drain() {
        for (int n = 0; n < 1000 && !lanes.drained(); ++n) step();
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
    CHECK(t.fake.result == Result::ok && t.fake.warning.code == platform::IoErrc::disk_full);
    CHECK(t.fake.visible && t.fake.replacements == 1);

    t.fake.fail = false;
    CHECK(t.lanes.submit({Job::save, 1}));
    t.step();
    t.step();
    t.lanes.tick();
    CHECK(t.lanes.submit({Job::output, 2}));
    t.lanes.tick();
    CHECK(t.lanes.pump(Lane::bulk));
    t.lanes.tick();
    CHECK(t.lanes.pump(Lane::bulk));
    t.clock.advance(2'000'000'000);
    t.lanes.tick();
    CHECK(t.fake.finished == 2 && t.fake.retries == 0 && t.fake.notices == 1);
    CHECK(t.lanes.pump(Lane::bulk));
    t.lanes.tick();
    CHECK(t.fake.finished == 3 && t.fake.retiredCount == 2);

    CHECK(t.fake.visible);
    const auto before = t.fake.index.load();
    CHECK(t.lanes.pump(Lane::journal));
    CHECK(t.fake.index == before);
    t.drain();
    CHECK(t.fake.replacements == 2 && t.fake.finished == 3 && t.fake.retiredCount == 4 && t.fake.retries == 1);
    t.recover();
    CHECK(t.fake.segments == 1);
    CHECK(!t.fake.visible && t.fake.notices == 2);
    t.fake.pending = true;
    CHECK(t.lanes.submit({Job::save, 1}));
    for (int n = 0; n < 6; ++n) t.step();
    CHECK(t.fake.replacements == 2);
    CHECK(t.lanes.submit({Job::append, 1}));
    CHECK(t.lanes.submit({Job::flush, 2}));
    t.step();
    t.step();
    t.step();
    CHECK(t.fake.finished == 4 && t.fake.recordFile == 2); // unrelated flush only
    t.fake.pending = false;
    t.drain();
    CHECK(t.fake.replacements == 3);
}

#if !JUBELLE_SINGLE_THREAD
void activeTimeout() { // SPEC-020-R-60 SPEC-010-R-41
    Loop t;
    t.fake.holdIntent = true;
    CHECK(t.lanes.submit({Job::save, 1}));
    CHECK(t.lanes.submit({Job::save, 1}));
    t.step();
    t.step();
    t.lanes.tick();
    std::thread journal([&] { CHECK(t.lanes.pump(Lane::journal)); });
    while (!t.fake.inIntent) std::this_thread::yield();
    t.clock.advance(2'000'000'000);
    t.lanes.tick();
    CHECK(t.fake.visible && t.fake.reason == Result::timeout && t.fake.snapshots == 1);
    CHECK(t.lanes.pump(Lane::bulk));
    t.lanes.tick();
    CHECK(t.fake.finished == 1 && t.fake.retiredCount == 0 && t.fake.snapshots == 2);
    t.fake.holdIntent = false;
    journal.join();
    t.drain();
    CHECK(t.fake.finished == 2 && t.fake.replacements == 2 && t.fake.retiredCount == 2);
    CHECK(t.fake.visible && t.fake.notices == 1);
}
#endif

void independentProcess() { // SPEC-002-R-63 SPEC-002-R-68
    Loop t;
    CHECK(t.lanes.submit({Job::process, 1, 1, 100}));
    CHECK(t.lanes.submit({Job::save, 1}));
    for (int n = 0; n < 8; ++n) t.step();
    CHECK(t.fake.replacements == 1 && t.fake.finished == 1);
    t.clock.advance(100);
    t.drain();
    CHECK(t.fake.finished == 2 && t.fake.result == Result::timeout);
}

void queuedHostPull() { // SPEC-002-R-177 SPEC-010-R-52
    Loop t;
    CHECK(t.lanes.submit({Job::save, 1}));
    const Id second = t.lanes.submit({Job::save, 1, 1});
    CHECK(second && !t.fake.lastSent);
    CHECK(t.port.post(second, 1, 42));
    t.lanes.deliver(t.port);
    CHECK(!t.fake.received);
    CHECK(t.port.post(second, 1, 44));
    t.clock.advance(600'000'000);
    for (int n = 0; n < 12; ++n) t.step();
    CHECK(t.fake.lastSent == second && t.fake.replacements == 1 && t.fake.snapshots == 1);
    t.lanes.deliver(t.port);
    CHECK(!t.fake.received);
    t.clock.advance(499'999'999);
    CHECK(t.port.post(second, 1, 43));
    t.lanes.deliver(t.port);
    t.drain();
    CHECK(t.fake.received == 1 && !t.fake.missing && t.fake.replacements == 2);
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
    CHECK(t.fake.visible && t.fake.retries == 0 && t.fake.warning.code == platform::IoErrc::busy);
    t.recover();
    CHECK(!t.fake.visible); // SPEC-020-R-53
}

void retryTest() { // SPEC-020-R-53 SPEC-020-R-55 SPEC-020-R-128 SPEC-020-R-133
    Loop t;
    t.fake.badRecord = true;
    for (Id file : {1U, 1U, 2U}) CHECK(t.lanes.submit({Job::append, file}));
    t.drain();
    t.fake.brokenFile = 1;
    t.clock.advance(99'999'999);
    t.step();
    CHECK(!t.fake.retries);
    t.clock.advance(1);
    t.step();
    t.drain();
    CHECK(t.fake.retries == 2 && t.fake.segments == 1 && t.fake.visible);
    CHECK(t.fake.captured[0] == 1 && t.fake.captured[1] == 2);
    Time delay = 200'000'000;
    for (Id n = 0; n < 11; ++n) {
        t.clock.advance(delay - 1);
        t.step();
        CHECK(t.fake.retries == 2 + n);
        t.clock.advance(1);
        t.step();
        t.drain();
        CHECK(t.fake.retries == 3 + n && t.fake.visible);
        delay = std::min<Time>(30'000'000'000, delay * 2);
    }
    t.fake.brokenFile = 0;
    t.clock.advance(delay);
    t.step();
    t.drain();
    CHECK(!t.fake.visible && t.fake.segments == 2 && t.fake.notices == 2);

    // Invalidate an acknowledgement already in the mailbox via pressure.
    CHECK(t.lanes.submit({Job::append, 5}));
    t.drain();
    t.fake.badRecord = false;
    t.clock.advance(100'000'000);
    for (int n = 0; n < 5; ++n) t.step();
    CHECK(t.fake.segments == 3);
    for (int n = 0; n < 128; ++n) CHECK(t.lanes.submit({Job::append, 5}));
    CHECK(!t.lanes.submit({Job::flush, 5}));
    t.drain();
    CHECK(t.fake.visible);
    t.recover();
    CHECK(!t.fake.visible && t.fake.segments == 4);

    t.fake.badRecord = true;
    CHECK(t.lanes.submit({Job::append, 4}));
    t.drain();
    t.clock.advance(100'000'000);
    t.step();
    t.lanes.shutdown();
    t.drain();
    CHECK(t.fake.visible && t.lanes.recoveryPending());
}

void overflowRecovery() {
    Loop t;
    for (int n = 0; n < 128; ++n) CHECK(t.lanes.submit({Job::append, 1}));
    for (Id file = 1; file <= 129; ++file) CHECK(!t.lanes.submit({Job::flush, file}));
    CHECK(t.fake.deferred == 129 && t.fake.notices == 1);
    t.drain();
    t.recover();
    CHECK(!t.fake.deferred && t.fake.retries == 129);
    CHECK(!t.fake.visible && t.fake.segments == 129 && t.fake.notices == 2);
}

void deferredDuringBackoff() { // SPEC-020-R-53
    Loop t;
    t.fake.badRecord = true;
    t.fake.failBase = true;
    for (Id file = 1; file <= 128; ++file) CHECK(t.lanes.submit({Job::append, file}));
    t.drain();
    t.recover();
    CHECK(t.fake.retries == 128 && !t.fake.segments);
    CHECK(t.lanes.submit({Job::append, 129}));
    t.drain();
    t.clock.advance(100'000'000);
    for (int i = 0; i < 12; ++i) t.step();
    CHECK(t.fake.segments == 1 && t.fake.retries == 129 && t.fake.captured[128] == 129);
    CHECK(t.fake.visible);
    t.fake.failBase = false;
    t.recover();
    CHECK(!t.fake.visible && t.fake.segments == 129 && t.fake.retries == 257);
}

void retryFairness() {
    Loop t;
    t.fake.failBase = true;
    for (int n = 0; n < 128; ++n) CHECK(t.lanes.submit({Job::append, 1}));
    for (Id file = 1; file <= 129; ++file) CHECK(!t.lanes.submit({Job::flush, file}));
    CHECK(!t.lanes.submit({Job::flush, 129}));
    t.drain();
    t.recover();
    CHECK(t.fake.visible && t.fake.segments == 1 && t.fake.retries == 129);
    std::array<unsigned, 130> seen{};
    for (unsigned i = 0; i < 129; ++i) CHECK(++seen.at(t.fake.captured[i]) == 1);
    t.clock.advance(199'999'999);
    t.step();
    CHECK(t.fake.retries == 129);
    t.fake.failBase = false;
    t.clock.advance(1);
    t.step();
    t.drain();
    CHECK(!t.fake.visible && t.fake.segments == 129 && t.fake.retries == 257);

    t.fake.badRecord = true;
    CHECK(t.lanes.submit({Job::append, 1}));
    t.drain();
    t.fake.holdAck = true;
    t.clock.advance(100'000'000);
    for (int i = 0; i < 6; ++i) t.step();
    CHECK(t.fake.visible && !t.lanes.drained());
    CHECK(t.lanes.submit({Job::save, 1}));
    t.drain();
    CHECK(t.fake.replacements == 1 && t.fake.result == Result::ok && t.fake.visible);
    t.fake.holdAck = false;
    t.recover();
    CHECK(!t.fake.visible && t.fake.segments == 130);
}

void journalBudgetTest() { // SPEC-002-R-129 SPEC-020-R-53
    Loop a;
    Loop b;
    auto& shared = JournalBudget::process();
    Request full{Job::append, 1};
    full.journalBytes = 64'000'000;
    CHECK(a.lanes.submit(full));
    full.journalBytes = 1;
    CHECK(shared.used() == 64'000'000 && !b.lanes.submit(full));
    full.journalBytes = ~Id{0};
    CHECK(!b.lanes.submit(full) && b.fake.visible && b.fake.notices == 1);
    Request save{Job::save, 1};
    save.journalBytes = 10;
    CHECK(b.lanes.submit(save));
    b.drain();
    CHECK(b.fake.replacements == 1 && b.fake.result == Result::ok);
    CHECK(shared.used() == 64'000'000);
    a.fake.badRecord = true;
    a.step();
    CHECK(shared.used() == 64'000'000);
    a.drain();
    CHECK(!shared.used());
    a.recover();
    b.recover();
    CHECK(!a.fake.visible && !b.fake.visible);

    JournalBudget small(10);
    Lanes lanes(a.clock, a.fake, small);
    CHECK(lanes.submit(save));
    lanes.tick();
    CHECK(lanes.pump(Lane::worker));
    lanes.tick();
    CHECK(lanes.pump(Lane::bulk));
    lanes.tick();
    CHECK(small.used() == 10);
    a.clock.advance(2'000'000'000);
    lanes.tick();
    CHECK(lanes.pump(Lane::bulk));
    lanes.tick();
    CHECK(small.used() == 10 && !lanes.drained());
    lanes.shutdown();
    CHECK(lanes.pump(Lane::journal));
    lanes.tick();
    CHECK(!small.used() && lanes.drained() && !shared.used());

    full.journalBytes = 7;
    CHECK(b.lanes.submit(full));
    full.journalBytes = 64'000'000 - 7;
    CHECK(b.lanes.submit(full));
    CHECK(shared.used() == 64'000'000);
    b.lanes.shutdown();
    b.drain();
    CHECK(!shared.used());
}

void spaceTest() { // SPEC-002-R-140 SPEC-020-R-58
    Loop t;
    auto& f = t.fake;
    Request output{Job::output, 1};
    output.estimatedBytes = 43;
    f.space.available = 42;
    CHECK(t.lanes.submit(output));
    CHECK(!f.queries);
    t.lanes.tick();
    CHECK(!t.lanes.pump(Lane::worker) && !t.lanes.pump(Lane::journal));
    t.drain();
    CHECK(f.errors == 1 && f.error.code == platform::IoErrc::disk_full && !f.visible);
    f.space.available.reset();
    CHECK(t.lanes.submit(output));
    t.drain();
    CHECK(f.error.code == platform::IoErrc::not_supported);
    f.space.query.status = platform::IoError{platform::IoErrc::volume_gone, 17};
    CHECK(t.lanes.submit(output));
    t.drain();
    CHECK(f.error.os_error == 17);
    f.space = {{}, 43, {}};
    CHECK(t.lanes.submit({Job::output, 1}));
    t.drain();
    CHECK(f.errors == 4 && !f.writes);
    f.space.query.pending = true;
    CHECK(t.lanes.submit(output));
    t.step();
    t.step();
    CHECK(!f.writes);
    f.space.query.pending = false;
    t.drain();
    CHECK(f.writes == 1 && f.result == Result::ok);
    f.failOutput = true;
    CHECK(t.lanes.submit(output));
    t.drain();
    CHECK(f.writes == 2 && f.result == Result::failed && f.error.os_error == 8);
    f.failOutput = false;
    f.space = {{}, 499'999'999, 42};
    CHECK(t.lanes.submit({Job::checkpoint, 4}));
    t.drain();
    CHECK(f.visible && !t.lanes.recoveryPending() && f.writes == 3);
    f.space.available = 500'000'000;
    CHECK(t.lanes.submit({Job::journalSpace, 4}));
    t.drain();
    CHECK(!f.visible && f.writes == 3);
    f.space.available = 0;
    CHECK(t.lanes.submit({Job::checkpoint, 4}));
    t.drain();
    CHECK(f.visible && t.lanes.recoveryPending() && f.writes == 3);
    t.recover();
    CHECK(f.writes == 3 && f.errors == 5 && f.visible);
    t.clock.advance(200'000'000);
    t.step();
    t.drain();
    CHECK(f.errors == 5 && f.visible && f.writes == 3);
    const auto q = f.queries;
    CHECK(t.lanes.submit({Job::save, 4}));
    t.drain();
    CHECK(f.replacements == 1 && f.queries == q);
    f.space.available = 500'000'000;
    CHECK(t.lanes.submit({Job::journalSpace, 4}));
    t.drain();
    CHECK(f.visible);
    t.clock.advance(400'000'000);
    t.step();
    t.drain();
    CHECK(!f.visible && f.segments == 1 && f.writes == 4);

    // A superseded low-space result must not leave a spurious advisory.
    f.badRecord = true;
    CHECK(t.lanes.submit({Job::append, 4}));
    t.drain();
    f.space.available = 0;
    t.clock.advance(100'000'000);
    t.step();
    CHECK(t.lanes.submit({Job::save, 4}));
    t.drain();
    CHECK(f.errors == 5 && f.visible);
    f.space.available = 500'000'000;
    t.recover();
    CHECK(!f.visible && f.segments == 2);
}

void emergencySave() { // SPEC-020-R-53 SPEC-020-R-60
    for (unsigned bulk : {0U, 112U}) {
        Loop t;
        for (unsigned i = 0; i < bulk; ++i) CHECK(t.lanes.submit({Job::output, i}));
        for (unsigned i = bulk; i < 128; ++i) CHECK(t.lanes.submit({Job::append, 999}));
        CHECK(!t.lanes.submit({Job::flush, 999}));
        CHECK(t.fake.visible);
        CHECK(t.lanes.submit({Job::save, 999}));
        CHECK(!t.lanes.submit({Job::save, 999}));
        CHECK(!t.lanes.submit({Job::output, 999}));

        // Withhold the journal pump through staging and the whole gate.
        t.lanes.tick();
        CHECK(t.lanes.pump(Lane::worker));
        for (unsigned i = 0; i <= bulk * 2; ++i) {
            t.lanes.tick();
            CHECK(t.lanes.pump(Lane::bulk));
        }
        t.lanes.tick();
        t.clock.advance(1'999'999'999);
        t.lanes.tick();
        CHECK(!t.lanes.pump(Lane::bulk));
        t.clock.advance(1);
        t.lanes.tick();
        CHECK(t.lanes.pump(Lane::bulk));
        t.lanes.tick();
        CHECK(t.fake.replacements == 1 && t.fake.finished == bulk + 1);
        CHECK(t.fake.result == Result::ok && t.fake.retries == 1 && t.fake.notices == 1);
        t.drain();
        CHECK(t.fake.retiredCount == 130 && t.fake.finished == 129);
        t.recover();
        CHECK(!t.fake.visible && t.fake.notices == 2);
        CHECK(t.lanes.submit({Job::flush, 999}));
        t.drain();
    }
}

// SPEC-002-R-64 SPEC-002-R-65. Exercise actual file calls on an IO
// context using fixed bytes. No model, encoder or journal format required.
struct Disk : Fake {
    std::filesystem::path root = std::filesystem::temp_directory_path() /
        ("jubelle-lanes-" + std::to_string(platform::monotonic_ns()));
    const std::filesystem::path target = root / "target";
    const std::filesystem::path staged = root / "staged";
    const std::filesystem::path journal = root / "journal";
    const platform::Bytes oldBytes{std::byte{1}};
    const platform::Bytes newBytes{std::byte{2}};
    const platform::Bytes intent{std::byte{3}};
    bool durable{};
    bool missingSource{}, stagingFault{};

    Step run(Lane lane, Work work) noexcept override {
        using namespace platform;
        if (work.stage == Stage::prepare || work.stage == Stage::encodeBase) return Fake::run(lane, work);
        CHECK(current_context() == Context::IO);
        if (work.stage == Stage::durableBase || work.stage == Stage::segment ||
            work.stage == Stage::checkpointBegin) {
            const auto base = root / "base";
            const auto segment = root / "segment";
            if (work.stage == Stage::durableBase) {
                CHECK(save_file_atomically(base, newBytes, 123));
            } else if (work.stage == Stage::segment) {
                CHECK(read_file(base));
                CHECK(write_file(segment, {}, true));
            } else {
                CHECK(read_file(segment));
                CHECK(write_file(root / "checkpoint", intent, true));
                CHECK(write_file(segment, intent, true));
            }
            auto flush = flush_directory(root);
            CHECK(flush && flush.value() == FlushStrength::full);
            return Fake::run(lane, work);
        }
        if (work.stage == Stage::stageFile) {
            CHECK(lane == Lane::bulk);
            auto original = read_file(target);
            CHECK(original && original.value() == oldBytes);
            CHECK(write_file(root / "previous", original.value(), true));
            auto written = write_file(stagingFault ? root / "missing" / "stage" : staged, newBytes, true);
            if (!written) return {written.error()};
            CHECK(written.value() == FlushStrength::full);
        } else if (work.stage == Stage::intent) {
            CHECK(lane == Lane::journal);
            auto written = write_file(fail ? root / "missing" / "journal" : journal, intent, true);
            if (!written) return {written.error()};
            CHECK(written.value() == FlushStrength::full);
            auto flushed = flush_directory(root);
            CHECK(flushed && flushed.value() == FlushStrength::full);
            durable = true;
        } else {
            CHECK(work.stage == Stage::replace && lane == Lane::bulk && (durable || visible));
            const auto record = read_file(journal);
            CHECK(fail ? !record : (record && record.value() == intent));
            ++replacements;
            auto replaced = replace_file_durable(missingSource ? root / "absent" : staged,
                                                  target, {root / "backup", true});
            if (!replaced) return {replaced.error()};
        }
        return {};
    }
};

void diskTest() {
    using namespace platform;
    for (int fault = 0; fault < 4; ++fault) {
        Disk disk;
        disk.fail = fault == 1;
        disk.missingSource = fault == 2;
        disk.stagingFault = fault == 3;
        set_current_context(Context::IO);
        CHECK(std::filesystem::create_directory(disk.root));
        CHECK(write_file(disk.target, disk.oldBytes, true));
        ManualClock clock;
        Lanes lanes(clock, disk);
        set_current_context(Context::E);
        CHECK(lanes.submit({Job::save, 1}));
        for (int i = 0; i < 8 && !lanes.drained(); ++i) {
            lanes.tick();
            set_current_context(Context::W);
            (void)lanes.pump(Lane::worker);
            set_current_context(Context::IO);
            (void)lanes.pump(Lane::bulk);
            (void)lanes.pump(Lane::journal);
            set_current_context(Context::E);
        }
        CHECK(lanes.drained() && disk.finished == 1);
        CHECK(disk.result == (fault >= 2 ? Result::failed : Result::ok));
        CHECK(disk.replacements == (disk.stagingFault ? 0U : 1U));
        CHECK(disk.visible == disk.fail && disk.retries == 0);
        set_current_context(Context::IO);
        const auto bytes = read_file(disk.target);
        CHECK(bytes && bytes.value() == (fault >= 2 ? disk.oldBytes : disk.newBytes));
        const auto previous = read_file(disk.root / "previous");
        CHECK(previous && previous.value() == disk.oldBytes);
        if (disk.fail) {
            clock.advance(100'000'000);
            for (int n = 0; n < 8; ++n) {
                set_current_context(Context::E);
                lanes.tick();
                set_current_context(Context::W);
                (void)lanes.pump(Lane::worker);
                set_current_context(Context::IO);
                (void)lanes.pump(Lane::bulk);
                (void)lanes.pump(Lane::journal);
            }
            const auto segment = read_file(disk.root / "segment");
            CHECK(segment && segment.value() == disk.intent);
            CHECK(!disk.visible && disk.segments == 1 && lanes.drained());
        }
        CHECK(std::filesystem::remove_all(disk.root) > 0);
        set_current_context(Context::none);
    }
}

#if JUBELLE_SINGLE_THREAD
void isolation() { // SPEC-002-R-168 cooperative pending bulk operation
    Loop t;
    t.fake.stall = true;
    CHECK(t.lanes.submit({Job::save, 1}));
    t.step();
    t.step();
    CHECK(t.fake.entered);
    CHECK(t.lanes.submit({Job::output, 2}));
    CHECK(t.lanes.submit({Job::append, 1}));
    CHECK(t.lanes.submit({Job::flush, 1}));
    for (int i = 0; i < 5; ++i) t.step();
    CHECK(t.fake.finished == 2 && !t.fake.replacements);
    t.fake.stall = false;
    t.drain();
    CHECK(t.fake.finished == 4 && t.fake.replacements == 1);
}
#else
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
#endif
} // namespace

int main() {
    competing();
    gate();
#if !JUBELLE_SINGLE_THREAD
    activeTimeout();
#endif
    independentProcess();
    queuedHostPull();
    foreign();
    midiTest();
    timedMonitor();
    boundedMidi();
#if !JUBELLE_SINGLE_THREAD
    concurrentMidi();
    concurrentMidi(true);
    midiPressure();
#endif
    pressure();
    emergencySave();
    retryTest();
    spaceTest();
    journalBudgetTest();
    overflowRecovery();
    deferredDuringBackoff();
    retryFairness();
    diskTest();
    isolation();
}
