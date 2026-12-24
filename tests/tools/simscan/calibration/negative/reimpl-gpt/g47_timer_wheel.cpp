#include <algorithm>
#include <cstdint>
#include <vector>
#include <list>
#include <unordered_set>

class TimerWheel {
    struct Timer { std::uint64_t tick; int number; };
    std::vector<std::list<Timer>> slots;
    std::unordered_set<int> cancelled;
    std::uint64_t now = 0;
public:
    explicit TimerWheel(std::size_t count) : slots(std::max<std::size_t>(1, count)) {}
    void add(int number, std::uint64_t delay) {
        std::uint64_t due = now + delay + 1;
        slots[due % slots.size()].push_back({due, number});
        cancelled.erase(number);
    }
    void cancel(int number) { cancelled.insert(number); }
    std::vector<int> advance(std::uint64_t ticks) {
        std::vector<int> fired;
        while (ticks--) {
            ++now;
            auto& slot = slots[now % slots.size()];
            for (auto it = slot.begin(); it != slot.end();) {
                if (it->tick != now) { ++it; continue; }
                if (!cancelled.erase(it->number)) fired.push_back(it->number);
                it = slot.erase(it);
            }
        }
        return fired;
    }
    std::uint64_t currentTick() const { return now; }
};
