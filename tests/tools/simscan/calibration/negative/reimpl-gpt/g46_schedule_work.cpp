#include <algorithm>
#include <cstdint>
#include <queue>
#include <tuple>
#include <vector>

struct WorkItem { int number; std::int64_t release, duration, due; };
struct ScheduledItem { int number; std::int64_t start, finish, lateness; };

std::vector<ScheduledItem> scheduleWork(std::vector<WorkItem> items) {
    if (items.empty()) return {};
    std::sort(items.begin(), items.end(), [](auto a, auto b) { return a.release < b.release; });
    auto later = [](WorkItem a, WorkItem b) {
        return std::tie(a.due, a.release, a.number) > std::tie(b.due, b.release, b.number);
    };
    std::priority_queue<WorkItem, std::vector<WorkItem>, decltype(later)> ready(later);
    std::int64_t time = items.front().release;
    std::size_t next = 0;
    std::vector<ScheduledItem> result;
    while (next < items.size() || !ready.empty()) {
        if (ready.empty() && next < items.size()) time = std::max(time, items[next].release);
        while (next < items.size() && items[next].release <= time) ready.push(items[next++]);
        auto job = ready.top();
        ready.pop();
        auto end = time + std::max<std::int64_t>(0, job.duration);
        result.push_back({job.number, time, end, std::max<std::int64_t>(0, end-job.due)});
        time = end;
    }
    return result;
}
