// Description 39: fixed-capacity FIFO ring with a choice of overflow behaviour.
#include <cstddef>
#include <optional>
#include <stdexcept>
#include <vector>

namespace reimpl_s3 {

enum class WhenFull { Reject, DropOldest };

template <typename T>
class Ring {
public:
    Ring(std::size_t capacity, WhenFull policy) : policy_(policy) {
        if (capacity == 0) throw std::invalid_argument("ring capacity must be positive");
        slots_.resize(capacity);
    }

    bool push(const T& item) {
        if (count_ == slots_.size()) {
            if (policy_ == WhenFull::Reject) return false;
            head_ = (head_ + 1) % slots_.size();
            --count_;
            ++dropped_;
        }
        slots_[(head_ + count_) % slots_.size()] = item;
        ++count_;
        return true;
    }

    std::optional<T> pop() {
        if (count_ == 0) return std::nullopt;
        T item = slots_[head_];
        head_ = (head_ + 1) % slots_.size();
        --count_;
        return item;
    }

    const T& at(std::size_t position) const {
        if (position >= count_) throw std::out_of_range("ring position out of range");
        return slots_[(head_ + position) % slots_.size()];
    }

    std::size_t size() const { return count_; }
    std::size_t capacity() const { return slots_.size(); }
    std::size_t dropped() const { return dropped_; }

private:
    std::vector<T> slots_;
    WhenFull policy_;
    std::size_t head_ = 0;
    std::size_t count_ = 0;
    std::size_t dropped_ = 0;
};

}  // namespace reimpl_s3

#ifdef REIMPL_S3_CHECK
#include "check.h"
int main() {
    using namespace reimpl_s3;
    Ring<int> strict(2, WhenFull::Reject);
    CHECK(strict.push(1) && strict.push(2) && !strict.push(3));
    CHECK(strict.at(0) == 1 && strict.dropped() == 0);
    Ring<int> lossy(2, WhenFull::DropOldest);
    lossy.push(1);
    lossy.push(2);
    lossy.push(3);
    CHECK(lossy.dropped() == 1 && lossy.at(0) == 2 && lossy.at(1) == 3);
    CHECK(lossy.pop() == 2 && lossy.pop() == 3 && !lossy.pop());
    bool threw = false;
    try {
        lossy.at(0);
    } catch (const std::out_of_range&) {
        threw = true;
    }
    CHECK(threw);
    threw = false;
    try {
        Ring<int> bad(0, WhenFull::Reject);
    } catch (const std::invalid_argument&) {
        threw = true;
    }
    CHECK(threw);
    return CHECK_RESULT();
}
#endif
