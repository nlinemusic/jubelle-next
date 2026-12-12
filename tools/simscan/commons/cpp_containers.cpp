// CF-002 boilerplate, R-76 (c): container idioms
#include <algorithm>
#include <deque>
#include <iterator>
#include <map>
#include <numeric>
#include <queue>
#include <set>
#include <stack>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace name {

// K01 erase-remove idiom, the standard removal form
inline void k01(std::vector<int>& items, int value)
{
    items.erase(std::remove(items.begin(), items.end(), value), items.end());
}

// K02 erase-remove_if with a predicate lambda
inline void k02(std::vector<int>& items)
{
    items.erase(std::remove_if(items.begin(), items.end(), [](int x) { return x < 0; }), items.end());
}

// K03 C++20 erase_if, one natural spelling
inline void k03(std::vector<int>& items)
{
    std::erase_if(items, [](int x) { return x == 0; });
}

// K04 map lookup with a default value
inline int k04(const std::map<std::string, int>& map, const std::string& key, int fallback)
{
    auto it = map.find(key);
    if (it == map.end()) {
        return fallback;
    }
    return it->second;
}

// K05 map lookup returning a pointer or null
inline const int* k05(const std::unordered_map<int, int>& map, int key)
{
    auto it = map.find(key);
    return it != map.end() ? &it->second : nullptr;
}

// K06 counting occurrences with operator[]
inline std::map<int, int> k06(const std::vector<int>& items)
{
    std::map<int, int> counts;
    for (int x : items) {
        ++counts[x];
    }
    return counts;
}

// K07 grouping values into a map of vectors
inline std::map<int, std::vector<int>> k07(const std::vector<int>& items)
{
    std::map<int, std::vector<int>> groups;
    for (int x : items) {
        groups[x % 10].push_back(x);
    }
    return groups;
}

// K08 insert, emplace and try_emplace into maps
inline void k08(std::map<int, std::string>& map, int key, const std::string& value)
{
    map.insert({key, value});
    map.emplace(key, value);
    map.try_emplace(key, value);
    map.insert_or_assign(key, value);
    auto [it, inserted] = map.emplace(key, value);
    if (!inserted) {
        it->second = value;
    }
}

// K09 membership tests: count, find, contains
inline bool k09(const std::set<int>& set, const std::unordered_set<int>& hashed, int value)
{
    if (set.count(value) > 0) {
        return true;
    }
    if (set.find(value) != set.end()) {
        return true;
    }
    if (hashed.contains(value)) {
        return true;
    }
    return std::find(set.begin(), set.end(), value) != set.end();
}

// K10 reserve then fill in a loop
inline std::vector<int> k10(const std::vector<int>& items)
{
    std::vector<int> out;
    out.reserve(items.size());
    for (const auto& x : items) {
        out.push_back(x * 2);
    }
    return out;
}

// K11 std::transform with a back_inserter
inline std::vector<int> k11(const std::vector<int>& items)
{
    std::vector<int> out;
    std::transform(items.begin(), items.end(), std::back_inserter(out), [](int x) { return x + 1; });
    return out;
}

// K12 transform in place
inline void k12(std::vector<int>& items)
{
    std::transform(items.begin(), items.end(), items.begin(), [](int x) { return -x; });
}

// K13 copy_if to filter a range
inline std::vector<int> k13(const std::vector<int>& items)
{
    std::vector<int> out;
    std::copy_if(items.begin(), items.end(), std::back_inserter(out), [](int x) { return x > 0; });
    return out;
}

// K14 sum with std::accumulate
inline long long k14(const std::vector<int>& items)
{
    return std::accumulate(items.begin(), items.end(), 0LL);
}

// K15 accumulate with a lambda
inline int k15(const std::vector<int>& items)
{
    return std::accumulate(items.begin(), items.end(), 0, [](int acc, int x) { return acc + x * x; });
}

// K16 min and max element with empty check
inline int k16(const std::vector<int>& items)
{
    if (items.empty()) {
        return 0;
    }
    auto lo = std::min_element(items.begin(), items.end());
    auto hi = std::max_element(items.begin(), items.end());
    auto [a, b] = std::minmax_element(items.begin(), items.end());
    return *hi - *lo + (*b - *a);
}

// K17 any_of, all_of, none_of predicates
inline bool k17(const std::vector<int>& items)
{
    bool any = std::any_of(items.begin(), items.end(), [](int x) { return x > 0; });
    bool all = std::all_of(items.begin(), items.end(), [](int x) { return x >= 0; });
    bool none = std::none_of(items.begin(), items.end(), [](int x) { return x < 0; });
    return any && all && none;
}

// K18 count and count_if
inline long k18(const std::vector<int>& items, int value)
{
    auto n = std::count(items.begin(), items.end(), value);
    auto m = std::count_if(items.begin(), items.end(), [](int x) { return x % 2 == 0; });
    return static_cast<long>(n + m);
}

// K19 structured bindings over a map
inline int k19(const std::map<int, int>& map)
{
    int total = 0;
    for (const auto& [key, value] : map) {
        total += key * value;
    }
    for (const auto& entry : map) {
        total += entry.first + entry.second;
    }
    return total;
}

// K20 erase at index and insert at position
inline void k20(std::vector<int>& items, std::size_t index, int value)
{
    if (index < items.size()) {
        items.erase(items.begin() + static_cast<std::ptrdiff_t>(index));
    }
    items.insert(items.begin(), value);
    items.insert(items.end(), value);
}

// K21 swap with last then pop_back
inline void k21(std::vector<int>& items, std::size_t index)
{
    std::swap(items[index], items.back());
    items.pop_back();
}

// K22 append one range to another
inline void k22(std::vector<int>& items, const std::vector<int>& more)
{
    items.insert(items.end(), more.begin(), more.end());
}

// K23 index of a value via std::distance
inline int k23(const std::vector<int>& items, int value)
{
    auto it = std::find(items.begin(), items.end(), value);
    if (it == items.end()) {
        return -1;
    }
    return static_cast<int>(std::distance(items.begin(), it));
}

// K24 deduplicate through a set
inline std::vector<int> k24(const std::vector<int>& items)
{
    std::set<int> seen(items.begin(), items.end());
    return std::vector<int>(seen.begin(), seen.end());
}

// K25 keep first occurrence, preserving order
inline std::vector<int> k25(const std::vector<int>& items)
{
    std::unordered_set<int> seen;
    std::vector<int> out;
    for (int x : items) {
        if (seen.insert(x).second) {
            out.push_back(x);
        }
    }
    return out;
}

// K26 reverse iteration and std::reverse
inline int k26(std::vector<int>& items)
{
    int last = 0;
    for (auto it = items.rbegin(); it != items.rend(); ++it) {
        last = *it;
    }
    std::reverse(items.begin(), items.end());
    return last;
}

// K27 clear, resize, assign and shrink
inline void k27(std::vector<int>& items, std::size_t count)
{
    items.clear();
    items.resize(count);
    items.assign(count, 0);
    std::fill(items.begin(), items.end(), 0);
    std::iota(items.begin(), items.end(), 0);
    items.shrink_to_fit();
}

// K28 front and back access with guards
inline int k28(const std::vector<int>& items)
{
    if (!items.empty()) {
        return items.front() + items.back();
    }
    return 0;
}

// K29 stack push, top, pop loop
inline int k29(std::stack<int>& stack)
{
    int total = 0;
    while (!stack.empty()) {
        total += stack.top();
        stack.pop();
    }
    return total;
}

// K30 queue drain loop
inline int k30(std::queue<int>& queue)
{
    int total = 0;
    while (!queue.empty()) {
        int x = queue.front();
        queue.pop();
        total += x;
    }
    return total;
}

// K31 priority queue with greater for min-heap
inline int k31(const std::vector<int>& items)
{
    std::priority_queue<int, std::vector<int>, std::greater<int>> heap(items.begin(), items.end());
    int total = 0;
    while (!heap.empty()) {
        total += heap.top();
        heap.pop();
    }
    return total;
}

// K32 deque push and pop at both ends
inline int k32(std::deque<int>& items, int value)
{
    items.push_front(value);
    items.push_back(value);
    int x = items.front();
    items.pop_front();
    items.pop_back();
    return x;
}

// K33 map keys and values into vectors
inline void k33(const std::map<int, int>& map, std::vector<int>& keys, std::vector<int>& values)
{
    keys.reserve(map.size());
    values.reserve(map.size());
    for (const auto& [key, value] : map) {
        keys.push_back(key);
        values.push_back(value);
    }
}

// K34 iterator loop erasing matching entries
inline void k34(std::map<int, int>& map)
{
    for (auto it = map.begin(); it != map.end();) {
        if (it->second == 0) {
            it = map.erase(it);
        } else {
            ++it;
        }
    }
}

// K35 concatenating two vectors into a new one
inline std::vector<int> k35(const std::vector<int>& a, const std::vector<int>& b)
{
    std::vector<int> out;
    out.reserve(a.size() + b.size());
    out.insert(out.end(), a.begin(), a.end());
    out.insert(out.end(), b.begin(), b.end());
    return out;
}

// K36 set union and intersection of sorted ranges
inline std::vector<int> k36(const std::vector<int>& a, const std::vector<int>& b)
{
    std::vector<int> both;
    std::vector<int> either;
    std::set_intersection(a.begin(), a.end(), b.begin(), b.end(), std::back_inserter(both));
    std::set_union(a.begin(), a.end(), b.begin(), b.end(), std::back_inserter(either));
    std::set_difference(a.begin(), a.end(), b.begin(), b.end(), std::back_inserter(either));
    return both;
}

} // namespace name
