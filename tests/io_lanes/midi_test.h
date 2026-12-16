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

#if !JUBELLE_SINGLE_THREAD
void concurrentMidi() { // SPEC-002-R-66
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
            while (!(rt ? pipe.readMonitor(event) : pipe.readEditor(event))) std::this_thread::yield();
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
