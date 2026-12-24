#include <vector>
#include <map>
#include <set>
#include <queue>
#include <stdexcept>

struct Job { int number, priority; std::vector<int> follows; };
struct JobOrder { std::vector<int> order, unknown, blocked; };

JobOrder orderJobs(const std::vector<Job>& jobs) {
    std::map<int, std::size_t> index;
    for (std::size_t i = 0; i < jobs.size(); ++i)
        if (!index.emplace(jobs[i].number, i).second)
            throw std::invalid_argument("Duplicate job number");
    std::set<int> missing;
    std::vector<std::vector<std::size_t>> dependents(jobs.size());
    std::vector<std::size_t> wait(jobs.size(), 0);
    for (std::size_t i = 0; i < jobs.size(); ++i) {
        std::set<int> unique(jobs[i].follows.begin(), jobs[i].follows.end());
        for (int prerequisite : unique) {
            auto pos = index.find(prerequisite);
            if (pos == index.end()) missing.insert(prerequisite);
            else {
                dependents[pos->second].push_back(i);
                ++wait[i];
            }
        }
    }
    auto lowerPriority = [&](std::size_t a, std::size_t b) {
        if (jobs[a].priority != jobs[b].priority) return jobs[a].priority < jobs[b].priority;
        return jobs[a].number > jobs[b].number;
    };
    std::priority_queue<std::size_t, std::vector<std::size_t>, decltype(lowerPriority)> ready(lowerPriority);
    for (std::size_t i = 0; i < jobs.size(); ++i) if (!wait[i]) ready.push(i);
    JobOrder result;
    while (!ready.empty()) {
        auto i = ready.top();
        ready.pop();
        result.order.push_back(jobs[i].number);
        for (auto j : dependents[i]) if (--wait[j] == 0) ready.push(j);
    }
    result.unknown.assign(missing.begin(), missing.end());
    for (auto entry : index) if (wait[entry.second] != 0) result.blocked.push_back(entry.first);
    return result;
}
