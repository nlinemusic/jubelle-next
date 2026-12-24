#include <vector>
#include <algorithm>
#include <numeric>
#include <stdexcept>

class DisjointGroups {
    std::vector<std::size_t> parent, groupSize;
    std::size_t groups;
public:
    explicit DisjointGroups(std::size_t n) : parent(n), groupSize(n, 1), groups(n) {
        std::iota(parent.begin(), parent.end(), 0);
    }
    std::size_t root(std::size_t item) {
        if (item >= parent.size()) throw std::out_of_range("Group item");
        while (parent[item] != item) {
            parent[item] = parent[parent[item]];
            item = parent[item];
        }
        return item;
    }
    bool join(std::size_t a, std::size_t b) {
        a = root(a); b = root(b);
        if (a == b) return false;
        if (groupSize[a] < groupSize[b] || (groupSize[a] == groupSize[b] && a > b))
            std::swap(a, b);
        parent[b] = a;
        groupSize[a] += groupSize[b];
        --groups;
        return true;
    }
    std::size_t size(std::size_t item) { return groupSize[root(item)]; }
    std::size_t count() const { return groups; }
};
