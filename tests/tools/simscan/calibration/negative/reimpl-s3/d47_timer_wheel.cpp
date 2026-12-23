// Description 47: a timer wheel with a fixed number of slots.
#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>

namespace reimpl_s3 {

class TimerWheel {
public:
    explicit TimerWheel(std::size_t slots) : slots_(slots < 1 ? 1 : slots) {}

    void add(std::int64_t number, std::uint64_t delay_ticks) {
        const std::uint64_t due = now_ + delay_ticks + 1;
        slots_[due % slots_.size()].push_back({number, due});
        cancelled_.erase(number);
    }

    void cancel(std::int64_t number) { ++cancelled_[number]; }

    std::vector<std::int64_t> advance(std::uint64_t ticks) {
        std::vector<std::int64_t> fired;
        for (std::uint64_t k = 0; k < ticks; ++k) {
            ++now_;
            std::vector<Timer>& slot = slots_[now_ % slots_.size()];
            std::vector<Timer> waiting;
            for (const Timer& t : slot) {
                if (t.due != now_) {
                    waiting.push_back(t);  // a later lap around the wheel
                    continue;
                }
                auto c = cancelled_.find(t.number);
                if (c != cancelled_.end()) {
                    if (--c->second == 0) cancelled_.erase(c);
                    continue;
                }
                fired.push_back(t.number);
            }
            slot.swap(waiting);
        }
        return fired;
    }

    std::uint64_t now() const { return now_; }

private:
    struct Timer {
        std::int64_t number;
        std::uint64_t due;
    };

    std::vector<std::vector<Timer>> slots_;
    std::map<std::int64_t, int> cancelled_;
    std::uint64_t now_ = 0;
};

}  // namespace reimpl_s3

#ifdef REIMPL_S3_CHECK
#include "check.h"
int main() {
    reimpl_s3::TimerWheel w(4);
    w.add(1, 0);
    w.add(2, 5);
    w.add(3, 0);
    w.add(4, 1);
    auto a = w.advance(1);
    CHECK(a.size() == 2 && a[0] == 1 && a[1] == 3);
    auto b = w.advance(1);
    CHECK(b.size() == 1 && b[0] == 4);
    w.cancel(2);
    auto c = w.advance(10);
    CHECK(c.empty() && w.now() == 12);
    w.add(5, 2);
    w.cancel(5);
    w.add(5, 2);  // clears the pending cancel
    auto d = w.advance(3);
    CHECK(d.size() == 2 && d[0] == 5 && d[1] == 5);
    return CHECK_RESULT();
}
#endif
