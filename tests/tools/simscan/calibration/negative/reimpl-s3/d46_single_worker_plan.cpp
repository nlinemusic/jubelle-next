// Description 46: non-preemptive single-worker plan, earliest due time first.
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace reimpl_s3 {

struct WorkItem {
    std::int64_t number = 0;
    std::int64_t release = 0;
    std::int64_t length = 0;
    std::int64_t due = 0;
};

struct PlannedItem {
    std::int64_t number = 0;
    std::int64_t start = 0;
    std::int64_t finish = 0;
    std::int64_t lateness = 0;
};

std::vector<PlannedItem> plan_single_worker(std::vector<WorkItem> items) {
    std::vector<PlannedItem> plan;
    if (items.empty()) return plan;

    std::sort(items.begin(), items.end(), [](const WorkItem& a, const WorkItem& b) {
        if (a.release != b.release) return a.release < b.release;
        return a.number < b.number;
    });

    auto runs_before = [](const WorkItem& a, const WorkItem& b) {
        if (a.due != b.due) return a.due < b.due;
        if (a.release != b.release) return a.release < b.release;
        return a.number < b.number;
    };

    std::vector<WorkItem> released;
    std::size_t next = 0;
    std::int64_t clock = items.front().release;
    while (next < items.size() || !released.empty()) {
        while (next < items.size() && items[next].release <= clock) released.push_back(items[next++]);
        if (released.empty()) {
            clock = items[next].release;
            continue;
        }
        auto pick = std::min_element(released.begin(), released.end(), runs_before);
        const WorkItem item = *pick;
        released.erase(pick);

        PlannedItem p;
        p.number = item.number;
        p.start = clock;
        p.finish = clock + std::max<std::int64_t>(item.length, 0);
        p.lateness = std::max<std::int64_t>(p.finish - item.due, 0);
        plan.push_back(p);
        clock = p.finish;
    }
    return plan;
}

}  // namespace reimpl_s3

#ifdef REIMPL_S3_CHECK
#include "check.h"
int main() {
    using namespace reimpl_s3;
    auto p = plan_single_worker({{1, 0, 4, 10}, {2, 1, 2, 3}, {3, 20, 1, 21}, {4, 1, 3, 3}});
    CHECK(p.size() == 4);
    CHECK(p[0].number == 1 && p[0].start == 0 && p[0].finish == 4);
    CHECK(p[1].number == 2 && p[1].start == 4 && p[1].lateness == 3);
    CHECK(p[2].number == 4 && p[2].finish == 9 && p[2].lateness == 6);
    CHECK(p[3].number == 3 && p[3].start == 20 && p[3].lateness == 0);
    auto neg = plan_single_worker({{7, 5, -2, 0}});
    CHECK(neg.size() == 1 && neg[0].finish == 5 && neg[0].lateness == 5);
    return CHECK_RESULT();
}
#endif
