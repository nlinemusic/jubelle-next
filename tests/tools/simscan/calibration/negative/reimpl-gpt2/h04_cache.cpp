#include <list>
#include <unordered_map>
#include <utility>

template<class Key, class Value>
class CostCache {
    struct Entry {
        Key key;
        Value value;
        std::size_t cost;
    };
    std::list<Entry> recent;
    std::unordered_map<Key, typename std::list<Entry>::iterator> index;
    std::size_t available;
public:
    explicit CostCache(std::size_t budget) : available(budget) {}
    CostCache(const CostCache&) = delete;
    CostCache& operator=(const CostCache&) = delete;

    const Value* get(const Key& key) {
        auto found = index.find(key);
        if (found == index.end())
            return nullptr;
        recent.splice(recent.begin(), recent, found->second);
        return &recent.front().value;
    }

    void put(Key key, Value value, std::size_t cost) {
        auto old = index.find(key);
        if (old != index.end()) {
            available += old->second->cost;
            recent.erase(old->second);
            index.erase(old);
        }
        while (available < cost && !recent.empty()) {
            available += recent.back().cost;
            index.erase(recent.back().key);
            recent.pop_back();
        }
        if (cost <= available) {
            recent.push_front({std::move(key), std::move(value), cost});
            index.emplace(recent.front().key, recent.begin());
            available -= cost;
        }
    }
};
