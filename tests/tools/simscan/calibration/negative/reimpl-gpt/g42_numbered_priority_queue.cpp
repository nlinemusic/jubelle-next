#include <map>
#include <set>
#include <utility>
#include <stdexcept>

class NumberedPriorityQueue {
    std::map<int, int> priorities;
    std::set<std::pair<int, int>> queue;
public:
    bool contains(int number) const { return priorities.count(number) != 0; }
    void setPriority(int number, int priority) {
        auto pos = priorities.find(number);
        if (pos != priorities.end()) queue.erase({pos->second, number});
        priorities[number] = priority;
        queue.emplace(priority, number);
    }
    bool remove(int number) {
        auto pos = priorities.find(number);
        if (pos == priorities.end()) return false;
        queue.erase({pos->second, number});
        priorities.erase(pos);
        return true;
    }
    std::pair<int, int> take() {
        if (queue.empty()) throw std::out_of_range("Empty queue");
        auto [priority, number] = *queue.begin();
        queue.erase(queue.begin());
        priorities.erase(number);
        return {number, priority};
    }
};
