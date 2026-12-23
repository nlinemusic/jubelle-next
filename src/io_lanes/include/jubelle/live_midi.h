#pragma once

#include <jubelle/platform/clock.h>

#include <array>
#include <atomic>
#include <cstdint>
#include <span>

namespace jubelle::io {

// [confirm] SPEC-002-R-66: one transport per input source, 256 short
// messages per destination. The host obtains device permission and supplies
// complete MIDI 1.0 short messages (status present, unused bytes zero).
// Framing, variable-length messages and device access belong to the adapter.
struct MidiMessage {
    std::uint8_t status{}, first{}, second{};
    bool operator==(const MidiMessage&) const = default;
};

enum class MidiKind { message, reset };
struct MidiEvent {
    MidiKind kind{};
    MidiMessage bytes{};
    std::int64_t timestamp{};
};

enum class MidiDelivery { queued, overflow, resetting, disconnected };
// Independent lifetime totals. A snapshot may straddle an update.
struct MidiLoss {
    std::uint64_t overflow{};   // incoming message found the ring full
    std::uint64_t discarded{};  // queued messages dropped on reset acknowledgement
    std::uint64_t suppressed{}; // arrivals while awaiting acknowledgement
};

struct MidiReceipt {
    MidiDelivery monitor;
    MidiDelivery editor;
};

// One serialized F producer owns post/reset/disconnect/reconnect. Only RT
// reads monitor events, only E reads the editor copy. Stop callbacks and
// both readers before destruction. The F-safe monotonic clock must outlive
// the transport. No call waits, allocates or invokes a subscriber.
//
// Poll even when input goes quiet. On reset the consumer MUST release all
// notes and pedal state for this source before processing further events.
// E also discards incomplete input gestures. A reset is out of band so a
// lost note-off is handled even if no more MIDI messages ever arrive.
class LiveMidi {
public:
    static constexpr unsigned capacity = 256;
    // [confirm] SPEC-002-R-66: call once per buffer / editor turn. Each
    // reset counts against this budget. Apply returned events in order.
    static constexpr unsigned monitorLimit = 64;
    static constexpr unsigned editorLimit = 128;

    explicit LiveMidi(const platform::Clock& clock) noexcept : clock_(clock) {}

    [[nodiscard]] MidiReceipt post(MidiMessage message) noexcept {
        if (!connected_) return {MidiDelivery::disconnected, MidiDelivery::disconnected};
        const MidiEvent event{MidiKind::message, message, clock_.monotonic_ns()};
        return {monitor_.push(event), editor_.push(event)};
    }

    void reset() noexcept {
        const auto now = clock_.monotonic_ns();
        monitor_.reset(now);
        editor_.reset(now);
    }
    void disconnect() noexcept {
        connected_ = false;
        reset();
    }
    // A reader that hasn't acknowledged disconnect remains fenced until
    // its own reset. Reconnecting never bypasses that barrier.
    void reconnect() noexcept { connected_ = true; }

    [[nodiscard]] bool readMonitor(MidiEvent& event) noexcept { return monitor_.pop(event); }
    [[nodiscard]] bool readEditor(MidiEvent& event) noexcept { return editor_.pop(event); }

    [[nodiscard]] unsigned drainMonitor(std::span<MidiEvent> out) noexcept {
        return monitor_.drain(out, monitorLimit);
    }
    // [confirm] SPEC-002-R-66: host supplies an exclusive monotonic
    // cutoff in ns. Late events remain eligible. Discontinuities always
    // take priority, even when the first queued note lies beyond the cutoff.
    [[nodiscard]] unsigned drainMonitorBefore(std::int64_t endNs,
                                              std::span<MidiEvent> out) noexcept {
        return monitor_.drain(out, monitorLimit, &endNs);
    }
    [[nodiscard]] unsigned drainEditor(std::span<MidiEvent> out) noexcept {
        return editor_.drain(out, editorLimit);
    }
    [[nodiscard]] MidiLoss monitorLoss() const noexcept { return monitor_.loss(); }
    [[nodiscard]] MidiLoss editorLoss() const noexcept { return editor_.loss(); }

private:
    struct Ring {
        static_assert(std::atomic<unsigned>::is_always_lock_free);
        static_assert(std::atomic<bool>::is_always_lock_free);
        std::array<MidiEvent, capacity + 1> events{};
        std::atomic<unsigned> head{}, tail{};
        std::atomic<bool> resetting{};
        std::int64_t resetTime{};
        static_assert(std::atomic<std::uint64_t>::is_always_lock_free);
        std::atomic<std::uint64_t> overflow{}, discarded{}, suppressed{};

        MidiLoss loss() const noexcept {
            return {overflow.load(), discarded.load(), suppressed.load()};
        }

        unsigned drain(std::span<MidiEvent> out, unsigned limit,
                       const std::int64_t* endNs = nullptr) noexcept {
            unsigned n = 0;
            while (n < limit && n < out.size() && pop(out[n], endNs)) ++n;
            return n;
        }

        void reset(std::int64_t time) noexcept {
            if (resetting.load()) return; // coalesce until acknowledged
            resetTime = time;
            resetting.store(true);
        }

        MidiDelivery push(MidiEvent event) noexcept {
            if (resetting.load()) {
                suppressed.store(suppressed.load() + 1);
                return MidiDelivery::resetting;
            }
            const auto slot = tail.load();
            const auto next = (slot + 1) % (capacity + 1);
            if (next == head.load()) {
                overflow.store(overflow.load() + 1);
                reset(event.timestamp);
                return MidiDelivery::overflow;
            }
            events[slot] = event;
            tail.store(next);
            return MidiDelivery::queued;
        }

        bool pop(MidiEvent& event, const std::int64_t* endNs = nullptr) noexcept {
            if (resetting.load()) {
                // Producer cannot publish until we finish reading resetTime
                // and drop every event preceding the discontinuity.
                event = {MidiKind::reset, {}, resetTime};
                const auto end = tail.load();
                const auto dropped = (end + capacity + 1 - head.load()) % (capacity + 1);
                discarded.store(discarded.load() + dropped);
                head.store(end);
                resetting.store(false);
                return true;
            }
            const auto slot = head.load();
            if (slot == tail.load()) return false;
            if (endNs && events[slot].timestamp >= *endNs) return false;
            event = events[slot];
            head.store((slot + 1) % (capacity + 1));
            return true;
        }
    };

    const platform::Clock& clock_;
    Ring monitor_{}, editor_{};
    bool connected_ = true;
};
} // namespace jubelle::io
