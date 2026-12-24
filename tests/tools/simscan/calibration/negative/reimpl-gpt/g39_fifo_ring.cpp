#include <vector>
#include <optional>
#include <stdexcept>

class Ring {
    std::vector<int> data;
    std::size_t first = 0, used = 0, lost = 0;
    bool overwrite;
public:
    explicit Ring(std::size_t capacity, bool dropOldest)
        : data(capacity), overwrite(dropOldest) {
        if (!capacity) throw std::invalid_argument("Zero capacity");
    }
    bool push(int item) {
        if (used == data.size()) {
            if (!overwrite) return false;
            data[first] = item;
            first = (first + 1) % data.size();
            ++lost;
        } else {
            data[(first + used) % data.size()] = item;
            ++used;
        }
        return true;
    }
    std::optional<int> pop() {
        if (!used) return std::nullopt;
        int item = data[first];
        first = (first + 1) % data.size();
        --used;
        return item;
    }
    int at(std::size_t index) const {
        if (index >= used) throw std::out_of_range("Ring index");
        return data[(first + index) % data.size()];
    }
    std::size_t size() const { return used; }
    std::size_t dropped() const { return lost; }
};
