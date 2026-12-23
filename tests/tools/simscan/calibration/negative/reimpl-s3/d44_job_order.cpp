// Description 44: order jobs by their prerequisites, with priorities and cycle reporting.
#include <algorithm>
#include <cstdint>
#include <map>
#include <queue>
#include <set>
#include <string>
#include <vector>

namespace reimpl_s3 {

struct Job {
    std::int64_t number = 0;
    int priority = 0;
    std::vector<std::int64_t> after;  // jobs this one must follow
};

struct JobOrder {
    bool ok = true;
    std::string error;
    std::vector<std::int64_t> order;
    std::vector<std::int64_t> unknown_references;
    std::vector<std::int64_t> blocked;  // in a cycle, or following one
};

JobOrder order_jobs(const std::vector<Job>& jobs) {
    JobOrder result;
    std::map<std::int64_t, int> priority;
    for (const Job& j : jobs) {
        if (!priority.emplace(j.number, j.priority).second) {
            result.ok = false;
            result.error = "duplicate job number " + std::to_string(j.number);
            return result;
        }
    }

    std::map<std::int64_t, std::vector<std::int64_t>> followers;
    std::map<std::int64_t, int> waiting_on;
    std::set<std::int64_t> unknown;
    for (const Job& j : jobs) {
        waiting_on[j.number];
        std::set<std::int64_t> seen;
        for (std::int64_t dep : j.after) {
            if (!seen.insert(dep).second) continue;
            if (priority.count(dep) == 0) {
                unknown.insert(dep);
                continue;
            }
            followers[dep].push_back(j.number);
            ++waiting_on[j.number];
        }
    }
    result.unknown_references.assign(unknown.begin(), unknown.end());

    auto later = [&priority](std::int64_t a, std::int64_t b) {
        if (priority[a] != priority[b]) return priority[a] < priority[b];
        return a > b;
    };
    std::priority_queue<std::int64_t, std::vector<std::int64_t>, decltype(later)> ready(later);
    for (const auto& [number, count] : waiting_on) {
        if (count == 0) ready.push(number);
    }
    while (!ready.empty()) {
        const std::int64_t next = ready.top();
        ready.pop();
        result.order.push_back(next);
        for (std::int64_t f : followers[next]) {
            if (--waiting_on[f] == 0) ready.push(f);
        }
    }
    for (const auto& [number, count] : waiting_on) {
        if (count > 0) result.blocked.push_back(number);
    }
    return result;
}

}  // namespace reimpl_s3

#ifdef REIMPL_S3_CHECK
#include "check.h"
int main() {
    using namespace reimpl_s3;
    auto r = order_jobs({{1, 0, {}}, {2, 5, {}}, {3, 0, {1, 1, 42}}, {4, 9, {3}}});
    CHECK(r.ok);
    CHECK((r.order == std::vector<std::int64_t>{2, 1, 3, 4}));
    CHECK((r.unknown_references == std::vector<std::int64_t>{42}));
    auto c = order_jobs({{1, 0, {2}}, {2, 0, {1}}, {3, 0, {2}}, {4, 0, {}}});
    CHECK((c.order == std::vector<std::int64_t>{4}));
    CHECK((c.blocked == std::vector<std::int64_t>{1, 2, 3}));
    auto d = order_jobs({{1, 0, {}}, {1, 2, {}}});
    CHECK(!d.ok);
    auto tie = order_jobs({{8, 1, {}}, {3, 1, {}}});
    CHECK((tie.order == std::vector<std::int64_t>{3, 8}));
    return CHECK_RESULT();
}
#endif
