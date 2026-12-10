// Negative control for SPEC-906-R-104 (a), description 4.
// Written by session T-M01-04b from the plain-language description only.
#include <cstddef>
#include <list>
#include <string>
#include <unordered_map>
#include <utility>

namespace calib_s2 {

template <typename Value>
class BudgetedCache {
public:
    explicit BudgetedCache(std::size_t budget) : m_budget(budget) {}

    void put(const std::string& key, Value value, std::size_t cost)
    {
        auto found = m_index.find(key);
        if (found != m_index.end()) {
            m_spent -= found->second->cost;
            m_order.erase(found->second);
            m_index.erase(found);
        }
        if (cost > m_budget)
            return; // could never fit
        m_order.push_front(Slot{key, std::move(value), cost});
        m_index[key] = m_order.begin();
        m_spent += cost;
        shrinkToBudget();
    }

    // Returns a pointer to the cached value, or nullptr; a hit moves the
    // entry to the "most recently used" end.
    Value* get(const std::string& key)
    {
        auto found = m_index.find(key);
        if (found == m_index.end())
            return nullptr;
        m_order.splice(m_order.begin(), m_order, found->second);
        return &found->second->value;
    }

    std::size_t spent() const { return m_spent; }
    std::size_t size() const { return m_index.size(); }

private:
    struct Slot {
        std::string key;
        Value value;
        std::size_t cost;
    };

    void shrinkToBudget()
    {
        while (m_spent > m_budget && !m_order.empty()) {
            const Slot& oldest = m_order.back();
            m_spent -= oldest.cost;
            m_index.erase(oldest.key);
            m_order.pop_back();
        }
    }

    std::size_t m_budget;
    std::size_t m_spent = 0;
    std::list<Slot> m_order; // front = newest use
    std::unordered_map<std::string, typename std::list<Slot>::iterator> m_index;
};

template class BudgetedCache<std::string>;

} // namespace calib_s2
