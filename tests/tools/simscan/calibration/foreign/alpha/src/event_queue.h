// Pseudo-foreign calibration code (invented for the scanner's self-test).
// A time-ordered event queue for playback scheduling, with stable ordering of
// events at the same time and cancellation by handle.
#pragma once

#include <cstdint>
#include <functional>
#include <unordered_map>
#include <utility>
#include <vector>

namespace alpha {

using EventHandle = std::uint64_t;

template <typename Payload>
class EventQueue {
public:
    struct Entry {
        double time = 0.0;
        int priority = 0;
        std::uint64_t serial = 0;
        EventHandle handle = 0;
        Payload payload;
    };

    EventHandle push(double time, Payload payload, int priority = 0)
    {
        Entry e;
        e.time = time;
        e.priority = priority;
        e.serial = nextSerial_++;
        e.handle = nextHandle_++;
        e.payload = std::move(payload);
        heap_.push_back(std::move(e));
        position_[heap_.back().handle] = heap_.size() - 1;
        siftUp(heap_.size() - 1);
        return heap_[position_[e.handle]].handle;
    }

    bool cancel(EventHandle h)
    {
        auto it = position_.find(h);
        if (it == position_.end()) {
            return false;
        }
        std::size_t i = it->second;
        removeAt(i);
        return true;
    }

    bool reschedule(EventHandle h, double newTime)
    {
        auto it = position_.find(h);
        if (it == position_.end()) {
            return false;
        }
        std::size_t i = it->second;
        double old = heap_[i].time;
        heap_[i].time = newTime;
        if (newTime < old) {
            siftUp(i);
        } else {
            siftDown(i);
        }
        return true;
    }

    bool empty() const { return heap_.empty(); }
    std::size_t size() const { return heap_.size(); }
    const Entry& top() const { return heap_.front(); }

    Entry pop()
    {
        Entry e = heap_.front();
        removeAt(0);
        return e;
    }

    // Removes and returns every event due at or before 'until', in order.
    std::vector<Entry> drainUntil(double until)
    {
        std::vector<Entry> out;
        while (!heap_.empty() && heap_.front().time <= until) {
            out.push_back(pop());
        }
        return out;
    }

    void forEachPending(const std::function<void(const Entry&)>& fn) const
    {
        std::vector<Entry> copy = heap_;
        std::sort(copy.begin(), copy.end(), [](const Entry& a, const Entry& b) { return before(a, b); });
        for (const Entry& e : copy) {
            fn(e);
        }
    }

    void clear()
    {
        heap_.clear();
        position_.clear();
    }

private:
    static bool before(const Entry& a, const Entry& b)
    {
        if (a.time != b.time) {
            return a.time < b.time;
        }
        if (a.priority != b.priority) {
            return a.priority > b.priority;
        }
        return a.serial < b.serial;
    }

    void swapAt(std::size_t i, std::size_t j)
    {
        std::swap(heap_[i], heap_[j]);
        position_[heap_[i].handle] = i;
        position_[heap_[j].handle] = j;
    }

    void siftUp(std::size_t i)
    {
        while (i > 0) {
            std::size_t parent = (i - 1) / 2;
            if (!before(heap_[i], heap_[parent])) {
                break;
            }
            swapAt(i, parent);
            i = parent;
        }
    }

    void siftDown(std::size_t i)
    {
        const std::size_t n = heap_.size();
        for (;;) {
            std::size_t l = 2 * i + 1;
            std::size_t r = l + 1;
            std::size_t m = i;
            if (l < n && before(heap_[l], heap_[m])) {
                m = l;
            }
            if (r < n && before(heap_[r], heap_[m])) {
                m = r;
            }
            if (m == i) {
                return;
            }
            swapAt(i, m);
            i = m;
        }
    }

    void removeAt(std::size_t i)
    {
        position_.erase(heap_[i].handle);
        if (i + 1 == heap_.size()) {
            heap_.pop_back();
            return;
        }
        heap_[i] = std::move(heap_.back());
        heap_.pop_back();
        position_[heap_[i].handle] = i;
        if (i > 0 && before(heap_[i], heap_[(i - 1) / 2])) {
            siftUp(i);
        } else {
            siftDown(i);
        }
    }

    std::vector<Entry> heap_;
    std::unordered_map<EventHandle, std::size_t> position_;
    std::uint64_t nextSerial_ = 1;
    EventHandle nextHandle_ = 1;
};

// A fixed-rate clock that converts between seconds and sample frames, used
// to place queue events on audio block boundaries.
class FrameClock {
public:
    explicit FrameClock(double sampleRate) : rate_(sampleRate) {}

    std::int64_t frameAt(double seconds) const
    {
        return static_cast<std::int64_t>(seconds * rate_ + 0.5);
    }

    double secondsAt(std::int64_t frame) const
    {
        return static_cast<double>(frame) / rate_;
    }

    // Splits [start, start + frames) into the offsets at which events fall.
    template <typename Payload>
    std::vector<std::pair<std::int64_t, Payload>> eventsInBlock(EventQueue<Payload>& q, std::int64_t start,
                                                                std::int64_t frames) const
    {
        std::vector<std::pair<std::int64_t, Payload>> out;
        double until = secondsAt(start + frames) - 1e-12;
        for (auto& e : q.drainUntil(until)) {
            std::int64_t f = frameAt(e.time) - start;
            if (f < 0) {
                f = 0;
            }
            out.emplace_back(f, std::move(e.payload));
        }
        return out;
    }

private:
    double rate_;
};

} // namespace alpha
