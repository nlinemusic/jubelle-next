// Description 41: disjoint groups (union by size, path shortening).
#include <cstddef>
#include <utility>
#include <vector>

namespace reimpl_s3 {

class Groups {
public:
    explicit Groups(std::size_t n) : parent_(n), size_(n, 1), groups_(n) {
        for (std::size_t i = 0; i < n; ++i) parent_[i] = i;
    }

    std::size_t root(std::size_t x) {
        std::size_t r = x;
        while (parent_[r] != r) r = parent_[r];
        while (parent_[x] != r) {
            const std::size_t next = parent_[x];
            parent_[x] = r;
            x = next;
        }
        return r;
    }

    bool join(std::size_t a, std::size_t b) {
        std::size_t ra = root(a);
        std::size_t rb = root(b);
        if (ra == rb) return false;
        if (size_[ra] < size_[rb] || (size_[ra] == size_[rb] && rb < ra)) std::swap(ra, rb);
        parent_[rb] = ra;
        size_[ra] += size_[rb];
        --groups_;
        return true;
    }

    std::size_t group_size(std::size_t x) { return size_[root(x)]; }
    std::size_t group_count() const { return groups_; }

private:
    std::vector<std::size_t> parent_;
    std::vector<std::size_t> size_;
    std::size_t groups_;
};

}  // namespace reimpl_s3

#ifdef REIMPL_S3_CHECK
#include "check.h"
int main() {
    reimpl_s3::Groups g(6);
    CHECK(g.group_count() == 6);
    CHECK(g.join(3, 1));
    CHECK(g.root(3) == 1);  // equal sizes: lower-numbered root
    CHECK(g.join(4, 1));
    CHECK(g.root(4) == 1);
    CHECK(!g.join(3, 4));
    CHECK(g.join(5, 0));
    CHECK(g.join(0, 3));
    CHECK(g.root(5) == 1);  // larger group's root stays
    CHECK(g.group_size(0) == 5 && g.group_count() == 2);
    return CHECK_RESULT();
}
#endif
