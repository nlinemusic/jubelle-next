#pragma once
#include <jubelle/live_midi.h>

namespace {
using namespace jubelle::io;

void midiTest() { // SPEC-002-R-66 SPEC-002-R-129
    jubelle::platform::ManualClock clock;
    LiveMidi pipe(clock);
    MidiEvent monitor, editor;
    constexpr MidiMessage on{0x92, 64, 99}, off{0x82, 64, 0};
    constexpr MidiMessage sequence[]{on, {0xb2, 64, 127}, {0xe2, 0, 64},
                                     {0xc2, 5, 0}, {0xf8, 0, 0}, off};
    for (int pass = 0; pass < 200; ++pass) {
        for (auto msg : sequence) {
            clock.advance(7);
            auto sent = pipe.post(msg);
            CHECK(sent.monitor == MidiDelivery::queued && sent.editor == MidiDelivery::queued);
            clock.advance(3);
            CHECK(pipe.readMonitor(monitor) && pipe.readEditor(editor));
            CHECK(monitor.kind == MidiKind::message && editor.kind == MidiKind::message);
            CHECK(monitor.bytes == msg && editor.bytes == msg);
            CHECK(monitor.timestamp == clock.monotonic_ns() - 3 && editor.timestamp == monitor.timestamp);
        }
    }

    // Simulate a sounding note and saturate only the RT side. Even without
    // another event the lost note-off must force an explicit release.
    CHECK(pipe.post(on).monitor == MidiDelivery::queued);
    CHECK(pipe.readMonitor(monitor) && pipe.readEditor(editor));
    bool sounding = monitor.bytes == on;
    CHECK(sounding);
    for (unsigned i = 0; i < LiveMidi::capacity; ++i) {
        CHECK(pipe.post({0xf8}).monitor == MidiDelivery::queued);
        CHECK(pipe.readEditor(editor));
    }
    auto lost = pipe.post(off);
    CHECK(lost.monitor == MidiDelivery::overflow && lost.editor == MidiDelivery::queued);
    CHECK(pipe.readEditor(editor) && editor.bytes == off);
    CHECK(pipe.readMonitor(monitor) && monitor.kind == MidiKind::reset);
    CHECK(monitor.timestamp == clock.monotonic_ns());
    if (monitor.kind == MidiKind::reset) sounding = false;
    CHECK(!sounding && !pipe.readMonitor(monitor));

    for (unsigned i = 0; i < LiveMidi::capacity; ++i) {
        CHECK(pipe.post(on).editor == MidiDelivery::queued);
        CHECK(pipe.readMonitor(monitor));
    }
    lost = pipe.post(off);
    CHECK(lost.monitor == MidiDelivery::queued && lost.editor == MidiDelivery::overflow);
    CHECK(pipe.readMonitor(monitor) && monitor.bytes == off);
    CHECK(pipe.post(on).editor == MidiDelivery::resetting);
    CHECK(pipe.readMonitor(monitor) && monitor.bytes == on);
    CHECK(pipe.readEditor(editor) && editor.kind == MidiKind::reset);
    CHECK(!pipe.readEditor(editor));

    CHECK(pipe.post(on).editor == MidiDelivery::queued);
    pipe.disconnect();
    CHECK(pipe.post(off).monitor == MidiDelivery::disconnected);
    CHECK(pipe.readMonitor(monitor) && monitor.kind == MidiKind::reset);
    pipe.reconnect();
    auto resumed = pipe.post(on);
    CHECK(resumed.monitor == MidiDelivery::queued && resumed.editor == MidiDelivery::resetting);
    CHECK(pipe.readEditor(editor) && editor.kind == MidiKind::reset);
    pipe.reset();
    pipe.reset();
    CHECK(pipe.readMonitor(monitor) && monitor.kind == MidiKind::reset);
    CHECK(pipe.readEditor(editor) && editor.kind == MidiKind::reset);
    CHECK(!pipe.readMonitor(monitor) && !pipe.readEditor(editor));
    CHECK(pipe.post(off).monitor == MidiDelivery::queued);
    CHECK(pipe.readMonitor(monitor) && pipe.readEditor(editor));
    CHECK(monitor.bytes == off && editor.bytes == off);
}

void timedMonitor() { // SPEC-002-R-66
    jubelle::platform::ManualClock clock;
    LiveMidi pipe(clock);
    std::array<MidiEvent, LiveMidi::monitorLimit + 1> out{};
    constexpr MidiMessage on{0x90, 60, 99}, off{0x80, 60, 0}, pedal{0xb0, 64, 127};
    for (unsigned pass = 0; pass < 200; ++pass) {
        const auto start = clock.monotonic_ns();
        CHECK(pipe.post(on).monitor == MidiDelivery::queued);
        clock.advance(10);
        CHECK(pipe.post(pedal).monitor == MidiDelivery::queued);
        CHECK(pipe.post(off).monitor == MidiDelivery::queued);
        CHECK(pipe.drainMonitorBefore(start + 10, {}) == 0);
        CHECK(pipe.drainMonitorBefore(start + 10, out) == 1 && out[0].bytes == on);
        CHECK(pipe.drainMonitorBefore(start + 10, out) == 0);
        CHECK(pipe.drainEditor(out) == 3 && out[2].bytes == off);
        CHECK(pipe.drainMonitorBefore(start + 11, std::span(out).first(1)) == 1);
        CHECK(out[0].bytes == pedal && out[0].timestamp == start + 10);
        CHECK(pipe.drainMonitorBefore(start + 11, out) == 1 && out[0].bytes == off);
        clock.advance(1);
    }
    const auto end = clock.monotonic_ns();
    for (unsigned i = 0; i <= LiveMidi::monitorLimit; ++i)
        CHECK(pipe.post(on).monitor == MidiDelivery::queued);
    CHECK(pipe.drainMonitorBefore(end + 1, out) == LiveMidi::monitorLimit);
    clock.advance(2);
    pipe.disconnect();
    CHECK(pipe.drainMonitorBefore(end + 1, out) == 1 && out[0].kind == MidiKind::reset);
    CHECK(pipe.monitorLoss().discarded == 1);
    CHECK(pipe.drainMonitorBefore(end + 1, out) == 0);
    pipe.reconnect();
    for (unsigned i = 0; i < LiveMidi::capacity; ++i)
        CHECK(pipe.post(on).monitor == MidiDelivery::queued);
    CHECK(pipe.drainMonitorBefore(end + 2, out) == 0);
    CHECK(pipe.post(off).monitor == MidiDelivery::overflow);
    CHECK(pipe.drainMonitorBefore(end + 2, out) == 1 && out[0].kind == MidiKind::reset);
    CHECK(pipe.monitorLoss().discarded == LiveMidi::capacity + 1);
}

void boundedMidi() { // SPEC-002-R-66
    jubelle::platform::ManualClock clock;
    LiveMidi pipe(clock);
    std::array<MidiEvent, LiveMidi::capacity> events{};
    for (unsigned i = 0; i < LiveMidi::capacity; ++i) {
        const auto r = pipe.post({0xf8});
        CHECK(r.monitor == MidiDelivery::queued && r.editor == MidiDelivery::queued);
    }
    CHECK(pipe.drainMonitor({}) == 0);
    CHECK(pipe.drainMonitor(events) == LiveMidi::monitorLimit);
    CHECK(pipe.drainEditor(events) == LiveMidi::editorLimit);
    CHECK(pipe.drainEditor(std::span(events).first(3)) == 3);
    pipe.reset();
    CHECK(pipe.drainMonitor(events) == 1 && events[0].kind == MidiKind::reset);
    CHECK(pipe.drainEditor(events) == 1 && events[0].kind == MidiKind::reset);
    CHECK(pipe.monitorLoss().discarded == LiveMidi::capacity - LiveMidi::monitorLimit);
    CHECK(pipe.editorLoss().discarded == LiveMidi::capacity - LiveMidi::editorLimit - 3);

    // One pedal-held note and another key down. Release both on the very
    // next buffer even if the dropped note-off is the final incoming event.
    std::array<bool, 128> keys{}, sounding{};
    bool pedal = false;
    auto render = [&] {
        const unsigned count = pipe.drainMonitor(events);
        for (unsigned i = 0; i < count; ++i) {
            if (events[i].kind == MidiKind::reset) {
                keys.fill(false);
                sounding.fill(false);
                pedal = false;
                continue;
            }
            const auto m = events[i].bytes;
            if (m.status == 0xb0 && m.first == 64) pedal = m.second >= 64;
            if (m.status == 0x90) keys[m.first] = sounding[m.first] = true;
            if (m.status == 0x80) {
                keys[m.first] = false;
                if (!pedal) sounding[m.first] = false;
            }
        }
    };
    constexpr MidiMessage chord[]{{0xb0, 64, 127}, {0x90, 60, 90}, {0x90, 64, 90}, {0x80, 60}};
    for (auto message : chord) CHECK(pipe.post(message).monitor == MidiDelivery::queued);
    render();
    CHECK(pedal && !keys[60] && keys[64] && sounding[60] && sounding[64]);
    CHECK(pipe.drainEditor(events) == 4);
    for (unsigned i = 0; i < LiveMidi::capacity; ++i) {
        CHECK(pipe.post({0xf8}).monitor == MidiDelivery::queued);
        CHECK(pipe.drainEditor(events) == 1);
    }
    CHECK(pipe.post({0x80, 64}).monitor == MidiDelivery::overflow);
    render();
    CHECK(!pedal && !keys[64] && !sounding[60] && !sounding[64]);
    CHECK(pipe.monitorLoss().overflow == 1 && !pipe.editorLoss().overflow);
    CHECK(pipe.monitorLoss().discarded == 2 * LiveMidi::capacity - LiveMidi::monitorLimit);
    pipe.disconnect();
    pipe.reconnect();
    CHECK(pipe.drainEditor(events) == 1);
    CHECK(pipe.post({0xf8}).monitor == MidiDelivery::resetting);
    CHECK(pipe.monitorLoss().suppressed == 1 && !pipe.editorLoss().suppressed);
}

#if !JUBELLE_SINGLE_THREAD
void midiPressure() { // SPEC-002-R-66
    jubelle::platform::SystemClock clock;
    LiveMidi pipe(clock);
    std::atomic<bool> done{};
    constexpr unsigned attempts = 25'000;
    // Force overflow on both paths before the readers start.
    for (unsigned i = 0; i <= LiveMidi::capacity; ++i) (void)pipe.post({0xf8});
    auto reader = [&](bool rt) {
        std::array<MidiEvent, LiveMidi::capacity> events{};
        std::uint64_t delivered = 0;
        bool reset = false;
        for (;;) {
            const auto finished = done.load();
            const auto n = rt ? pipe.drainMonitor(events) : pipe.drainEditor(events);
            CHECK(n <= (rt ? LiveMidi::monitorLimit : LiveMidi::editorLimit));
            if (finished && !n) break;
            for (unsigned i = 0; i < n; ++i) {
                reset = events[i].kind == MidiKind::reset;
                if (!reset) ++delivered;
            }
        }
        const auto lost = rt ? pipe.monitorLoss() : pipe.editorLoss();
        CHECK(reset && lost.overflow > 0);
        CHECK(delivered + lost.overflow + lost.discarded + lost.suppressed ==
              attempts + LiveMidi::capacity + 1);
    };
    std::thread monitor(reader, true);
    std::thread editor(reader, false);
    for (unsigned i = 0; i < attempts; ++i) {
        if (i % 73 == 0) {
            pipe.disconnect();
            pipe.reconnect();
        }
        if (i % 139 == 0) pipe.reset();
        (void)pipe.post({0x90, 69, 100});
    }
    pipe.disconnect();
    done = true;
    monitor.join();
    editor.join();
}

void concurrentMidi(bool timed = false) { // SPEC-002-R-66
    jubelle::platform::SystemClock clock;
    LiveMidi pipe(clock);
    constexpr unsigned total = 20'000;
    std::atomic<unsigned> monitored{}, edited{};
    auto message = [](unsigned i) -> MidiMessage {
        return {0x91, static_cast<std::uint8_t>(i % 128), static_cast<std::uint8_t>((i / 128) % 128)};
    };
    auto consume = [&](bool rt) {
        MidiEvent event;
        std::int64_t previous = 0;
        for (unsigned i = 0; i < total; ++i) {
            if (rt && timed) {
                while (!pipe.drainMonitorBefore(clock.monotonic_ns(), {&event, 1}))
                    std::this_thread::yield();
            } else {
                while (!(rt ? pipe.readMonitor(event) : pipe.readEditor(event))) std::this_thread::yield();
            }
            CHECK(event.kind == MidiKind::message && event.bytes == message(i));
            CHECK(event.timestamp >= previous);
            previous = event.timestamp;
            (rt ? monitored : edited).store(i + 1);
        }
    };
    std::thread rt(consume, true);
    std::thread editor(consume, false);
    for (unsigned i = 0; i < total; ++i) {
        // Test harness pacing only. The transport never waits for readers.
        while (i - std::min(monitored.load(), edited.load()) >= LiveMidi::capacity)
            std::this_thread::yield();
        auto result = pipe.post(message(i));
        CHECK(result.monitor == MidiDelivery::queued && result.editor == MidiDelivery::queued);
    }
    rt.join();
    editor.join();
}
#endif
} // namespace
