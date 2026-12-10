// Pseudo-foreign calibration code (invented for the scanner's self-test).
// A least-recently-used cache with a cost budget, used for rendered glyph
// runs and laid-out systems.
#pragma once

#include <cstddef>
#include <functional>
#include <list>
#include <optional>
#include <unordered_map>
#include <utility>

namespace beta {

template <typename Key, typename Value, typename Hash = std::hash<Key>>
class CostCache {
public:
    explicit CostCache(std::size_t budget) : budget_(budget) {}

    std::optional<Value> get(const Key& key)
    {
        auto it = map_.find(key);
        if (it == map_.end()) {
            ++misses_;
            return std::nullopt;
        }
        ++hits_;
        order_.splice(order_.begin(), order_, it->second);
        return it->second->value;
    }

    // Inserts or replaces an entry; evicts the least recently used entries
    // until the total cost fits the budget again. An entry whose own cost
    // exceeds the budget is not stored at all.
    bool put(const Key& key, Value value, std::size_t cost)
    {
        if (cost > budget_) {
            erase(key);
            return false;
        }
        auto it = map_.find(key);
        if (it != map_.end()) {
            used_ -= it->second->cost;
            it->second->value = std::move(value);
            it->second->cost = cost;
            used_ += cost;
            order_.splice(order_.begin(), order_, it->second);
        } else {
            order_.push_front(Node{key, std::move(value), cost});
            map_.emplace(key, order_.begin());
            used_ += cost;
        }
        evictToBudget();
        return true;
    }

    template <typename Make>
    Value getOrMake(const Key& key, Make&& make, std::function<std::size_t(const Value&)> costOf)
    {
        if (auto v = get(key)) {
            return *v;
        }
        Value v = make();
        put(key, v, costOf(v));
        return v;
    }

    bool erase(const Key& key)
    {
        auto it = map_.find(key);
        if (it == map_.end()) {
            return false;
        }
        used_ -= it->second->cost;
        order_.erase(it->second);
        map_.erase(it);
        return true;
    }

    void setBudget(std::size_t budget)
    {
        budget_ = budget;
        evictToBudget();
    }

    void clear()
    {
        order_.clear();
        map_.clear();
        used_ = 0;
    }

    std::size_t size() const { return map_.size(); }
    std::size_t used() const { return used_; }
    std::size_t budget() const { return budget_; }
    std::size_t hits() const { return hits_; }
    std::size_t misses() const { return misses_; }

    double hitRate() const
    {
        std::size_t total = hits_ + misses_;
        return total == 0 ? 0.0 : static_cast<double>(hits_) / static_cast<double>(total);
    }

    void onEvict(std::function<void(const Key&, const Value&)> fn) { evicted_ = std::move(fn); }

private:
    struct Node {
        Key key;
        Value value;
        std::size_t cost;
    };

    void evictToBudget()
    {
        while (used_ > budget_ && !order_.empty()) {
            Node& last = order_.back();
            if (evicted_) {
                evicted_(last.key, last.value);
            }
            used_ -= last.cost;
            map_.erase(last.key);
            order_.pop_back();
        }
    }

    std::size_t budget_;
    std::size_t used_ = 0;
    std::size_t hits_ = 0;
    std::size_t misses_ = 0;
    std::list<Node> order_;
    std::unordered_map<Key, typename std::list<Node>::iterator, Hash> map_;
    std::function<void(const Key&, const Value&)> evicted_;
};

// Hash combiner for composite cache keys (glyph, size, colour, ...).
inline std::size_t combineHash(std::size_t seed, std::size_t value)
{
    return seed ^ (value + 0x9e3779b97f4a7c15ULL + (seed << 6) + (seed >> 2));
}

struct GlyphRunKey {
    std::u32string text;
    int fontId = 0;
    int sizeQuarterPoints = 0;
    unsigned colour = 0;

    bool operator==(const GlyphRunKey& o) const
    {
        return fontId == o.fontId && sizeQuarterPoints == o.sizeQuarterPoints && colour == o.colour && text == o.text;
    }
};

struct GlyphRunKeyHash {
    std::size_t operator()(const GlyphRunKey& k) const
    {
        std::size_t h = std::hash<std::u32string>()(k.text);
        h = combineHash(h, static_cast<std::size_t>(k.fontId));
        h = combineHash(h, static_cast<std::size_t>(k.sizeQuarterPoints));
        return combineHash(h, k.colour);
    }
};

} // namespace beta
