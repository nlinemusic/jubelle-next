// CF-002 boilerplate, R-76 (c): loops and searches
#include <cstddef>
#include <functional>
#include <map>
#include <queue>
#include <set>
#include <vector>

namespace name {

struct Node {
    int value = 0;
    std::vector<Node*> children;
};

// L01 linear search returning index or minus one
inline int l01(const std::vector<int>& items, int value)
{
    for (std::size_t i = 0; i < items.size(); ++i) {
        if (items[i] == value) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

// L02 linear search with int index
inline int l02(const int* items, int count, int value)
{
    for (int i = 0; i < count; i++) {
        if (items[i] == value)
            return i;
    }
    return -1;
}

// L03 classic binary search on a sorted array
inline int l03(const std::vector<int>& items, int value)
{
    int lo = 0;
    int hi = static_cast<int>(items.size()) - 1;
    while (lo <= hi) {
        int mid = lo + (hi - lo) / 2;
        if (items[mid] == value) {
            return mid;
        }
        if (items[mid] < value) {
            lo = mid + 1;
        } else {
            hi = mid - 1;
        }
    }
    return -1;
}

// L04 half-open binary search for first not less
inline std::size_t l04(const std::vector<int>& items, int value)
{
    std::size_t lo = 0;
    std::size_t hi = items.size();
    while (lo < hi) {
        std::size_t mid = lo + (hi - lo) / 2;
        if (items[mid] < value) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return lo;
}

// L05 lower_bound, upper_bound and binary_search
inline bool l05(const std::vector<int>& items, int value)
{
    auto lo = std::lower_bound(items.begin(), items.end(), value);
    auto hi = std::upper_bound(items.begin(), items.end(), value);
    auto range = std::equal_range(items.begin(), items.end(), value);
    (void)range;
    return lo != hi || std::binary_search(items.begin(), items.end(), value);
}

// L06 insert into a sorted vector keeping order
inline void l06(std::vector<int>& items, int value)
{
    auto it = std::lower_bound(items.begin(), items.end(), value);
    items.insert(it, value);
}

// L07 nested loops over rows and columns
inline int l07(const std::vector<std::vector<int>>& grid)
{
    int total = 0;
    for (std::size_t row = 0; row < grid.size(); ++row) {
        for (std::size_t col = 0; col < grid[row].size(); ++col) {
            total += grid[row][col];
        }
    }
    return total;
}

// L08 flat index of a two-dimensional array
inline int l08(const std::vector<int>& cells, int width, int height)
{
    int total = 0;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            total += cells[y * width + x];
        }
    }
    return total;
}

// L09 backwards loop with unsigned index
inline int l09(const std::vector<int>& items)
{
    int total = 0;
    for (std::size_t i = items.size(); i-- > 0;) {
        total += items[i];
    }
    for (int i = static_cast<int>(items.size()) - 1; i >= 0; --i) {
        total -= items[i];
    }
    return total;
}

// L10 loop skipping with continue, stopping with break
inline int l10(const std::vector<int>& items)
{
    int total = 0;
    for (int x : items) {
        if (x < 0) {
            continue;
        }
        if (x > 100) {
            break;
        }
        total += x;
    }
    return total;
}

// L11 found flag set inside a loop
inline bool l11(const std::vector<int>& items, int value)
{
    bool found = false;
    for (const auto& x : items) {
        if (x == value) {
            found = true;
            break;
        }
    }
    return found;
}

// L12 while loop with index
inline int l12(const std::vector<int>& items)
{
    std::size_t i = 0;
    int total = 0;
    while (i < items.size()) {
        total += items[i];
        ++i;
    }
    return total;
}

// L13 do-while loop
inline int l13(int count)
{
    int n = 0;
    do {
        ++n;
    } while (n < count);
    return n;
}

// L14 adjacent pairs with i plus one
inline int l14(const std::vector<int>& items)
{
    int total = 0;
    for (std::size_t i = 0; i + 1 < items.size(); ++i) {
        total += items[i + 1] - items[i];
    }
    for (std::size_t i = 1; i < items.size(); ++i) {
        total += items[i] - items[i - 1];
    }
    return total;
}

// L15 all unordered pairs, i before j
inline int l15(const std::vector<int>& items)
{
    int count = 0;
    for (std::size_t i = 0; i < items.size(); ++i) {
        for (std::size_t j = i + 1; j < items.size(); ++j) {
            if (items[i] == items[j]) {
                ++count;
            }
        }
    }
    return count;
}

// L16 range loop with a separate index counter
inline int l16(const std::vector<int>& items)
{
    int index = 0;
    int total = 0;
    for (const auto& x : items) {
        total += x * index;
        ++index;
    }
    return total;
}

// L17 merge of two sorted sequences
inline std::vector<int> l17(const std::vector<int>& a, const std::vector<int>& b)
{
    std::vector<int> out;
    std::size_t i = 0;
    std::size_t j = 0;
    while (i < a.size() && j < b.size()) {
        if (a[i] <= b[j]) {
            out.push_back(a[i++]);
        } else {
            out.push_back(b[j++]);
        }
    }
    while (i < a.size()) {
        out.push_back(a[i++]);
    }
    while (j < b.size()) {
        out.push_back(b[j++]);
    }
    return out;
}

// L18 two pointers moving inward
inline bool l18(const std::vector<int>& items)
{
    if (items.empty()) {
        return true;
    }
    std::size_t i = 0;
    std::size_t j = items.size() - 1;
    while (i < j) {
        if (items[i] != items[j]) {
            return false;
        }
        ++i;
        --j;
    }
    return true;
}

// L19 track best value while scanning
inline int l19(const std::vector<int>& items)
{
    int best = items.empty() ? 0 : items[0];
    int bestIndex = 0;
    for (std::size_t i = 1; i < items.size(); ++i) {
        if (items[i] > best) {
            best = items[i];
            bestIndex = static_cast<int>(i);
        }
    }
    return bestIndex;
}

// L20 recursive depth-first walk over children
inline int l20(const Node* node)
{
    if (!node) {
        return 0;
    }
    int total = node->value;
    for (const Node* child : node->children) {
        total += l20(child);
    }
    return total;
}

// L21 iterative depth-first walk with a stack
inline int l21(Node* root)
{
    int total = 0;
    std::vector<Node*> stack;
    stack.push_back(root);
    while (!stack.empty()) {
        Node* node = stack.back();
        stack.pop_back();
        total += node->value;
        for (Node* child : node->children) {
            stack.push_back(child);
        }
    }
    return total;
}

// L22 breadth-first search with queue and visited
inline std::vector<int> l22(const std::vector<std::vector<int>>& edges, int start)
{
    std::vector<int> order;
    std::vector<bool> visited(edges.size(), false);
    std::queue<int> queue;
    queue.push(start);
    visited[start] = true;
    while (!queue.empty()) {
        int u = queue.front();
        queue.pop();
        order.push_back(u);
        for (int v : edges[u]) {
            if (!visited[v]) {
                visited[v] = true;
                queue.push(v);
            }
        }
    }
    return order;
}

// L23 recursive lambda through std::function
inline int l23(const Node* root)
{
    std::function<int(const Node*)> visit = [&](const Node* node) {
        int total = node->value;
        for (const Node* child : node->children) {
            total += visit(child);
        }
        return total;
    };
    return root ? visit(root) : 0;
}

// L24 find first and last matching element
inline int l24(const std::vector<int>& items)
{
    auto first = std::find_if(items.begin(), items.end(), [](int x) { return x > 0; });
    auto last = std::find_if(items.rbegin(), items.rend(), [](int x) { return x > 0; });
    if (first == items.end() || last == items.rend()) {
        return 0;
    }
    return *first + *last;
}

// L25 fixed iteration count with early return
inline bool l25(int limit)
{
    for (int attempt = 0; attempt < limit; ++attempt) {
        if (attempt * attempt > limit) {
            return true;
        }
    }
    return false;
}

// L26 infinite loop with exit condition
inline int l26(int value)
{
    int steps = 0;
    for (;;) {
        if (value <= 1) {
            break;
        }
        value = (value % 2 == 0) ? value / 2 : 3 * value + 1;
        ++steps;
    }
    while (true) {
        if (steps >= 0) {
            break;
        }
    }
    return steps;
}

// L27 sliding window sum
inline int l27(const std::vector<int>& items, std::size_t width)
{
    int sum = 0;
    int best = 0;
    for (std::size_t i = 0; i < items.size(); ++i) {
        sum += items[i];
        if (i >= width) {
            sum -= items[i - width];
        }
        if (i + 1 >= width && sum > best) {
            best = sum;
        }
    }
    return best;
}

// L28 prefix sums array
inline std::vector<int> l28(const std::vector<int>& items)
{
    std::vector<int> prefix(items.size() + 1, 0);
    for (std::size_t i = 0; i < items.size(); ++i) {
        prefix[i + 1] = prefix[i] + items[i];
    }
    return prefix;
}

// L29 runs of equal consecutive values
inline int l29(const std::vector<int>& items)
{
    int runs = 0;
    std::size_t i = 0;
    while (i < items.size()) {
        std::size_t j = i;
        while (j < items.size() && items[j] == items[i]) {
            ++j;
        }
        ++runs;
        i = j;
    }
    return runs;
}

// L30 visiting map entries in key order
inline int l30(const std::map<int, int>& map, int from, int to)
{
    int total = 0;
    for (auto it = map.lower_bound(from); it != map.end() && it->first < to; ++it) {
        total += it->second;
    }
    return total;
}

} // namespace name
