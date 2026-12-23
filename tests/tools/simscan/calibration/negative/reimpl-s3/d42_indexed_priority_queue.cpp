// Description 42: priority queue of numbered entries with in-place updates.
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <unordered_map>
#include <utility>
#include <vector>

namespace reimpl_s3 {

class NumberedQueue {
public:
    struct Entry {
        std::int64_t number;
        double priority;
    };

    void set(std::int64_t number, double priority) {
        auto it = where_.find(number);
        if (it == where_.end()) {
            heap_.push_back({number, priority});
            where_[number] = heap_.size() - 1;
            rise(heap_.size() - 1);
            return;
        }
        const std::size_t i = it->second;
        heap_[i].priority = priority;
        rise(i);
        sink(where_[number]);
    }

    bool remove(std::int64_t number) {
        auto it = where_.find(number);
        if (it == where_.end()) return false;
        const std::size_t i = it->second;
        const std::size_t last = heap_.size() - 1;
        if (i != last) swap_at(i, last);
        heap_.pop_back();
        where_.erase(number);
        if (i < heap_.size()) {
            rise(i);
            sink(i);
        }
        return true;
    }

    bool contains(std::int64_t number) const { return where_.count(number) != 0; }
    bool empty() const { return heap_.empty(); }
    std::size_t size() const { return heap_.size(); }

    Entry take() {
        if (heap_.empty()) throw std::logic_error("take from an empty queue");
        const Entry top = heap_.front();
        remove(top.number);
        return top;
    }

private:
    static bool before(const Entry& a, const Entry& b) {
        if (a.priority != b.priority) return a.priority < b.priority;
        return a.number < b.number;
    }

    void swap_at(std::size_t i, std::size_t j) {
        std::swap(heap_[i], heap_[j]);
        where_[heap_[i].number] = i;
        where_[heap_[j].number] = j;
    }

    void rise(std::size_t i) {
        while (i > 0) {
            const std::size_t up = (i - 1) / 2;
            if (!before(heap_[i], heap_[up])) break;
            swap_at(i, up);
            i = up;
        }
    }

    void sink(std::size_t i) {
        for (;;) {
            const std::size_t l = 2 * i + 1;
            const std::size_t r = l + 1;
            std::size_t best = i;
            if (l < heap_.size() && before(heap_[l], heap_[best])) best = l;
            if (r < heap_.size() && before(heap_[r], heap_[best])) best = r;
            if (best == i) return;
            swap_at(i, best);
            i = best;
        }
    }

    std::vector<Entry> heap_;
    std::unordered_map<std::int64_t, std::size_t> where_;
};

}  // namespace reimpl_s3

#ifdef REIMPL_S3_CHECK
#include "check.h"
int main() {
    reimpl_s3::NumberedQueue q;
    q.set(5, 3.0);
    q.set(2, 3.0);
    q.set(9, 1.0);
    q.set(7, 4.0);
    q.set(9, 10.0);  // update in place
    CHECK(q.size() == 4 && q.contains(9));
    CHECK(q.take().number == 2);
    CHECK(q.remove(7) && !q.remove(7));
    CHECK(q.take().number == 5);
    CHECK(q.take().number == 9);
    CHECK(q.empty());
    bool threw = false;
    try {
        q.take();
    } catch (const std::logic_error&) {
        threw = true;
    }
    CHECK(threw);
    return CHECK_RESULT();
}
#endif
