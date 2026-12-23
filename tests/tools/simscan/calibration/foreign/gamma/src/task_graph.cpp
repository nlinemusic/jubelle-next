// Pseudo-foreign calibration code (invented for the scanner's self-test).
// Scheduling helpers: dependency ordering, a token bucket, a single-worker
// deadline planner and a hashed timer wheel.

#include <algorithm>
#include <cstdint>
#include <functional>
#include <map>
#include <queue>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace pgam {

struct JobNode {
    std::uint32_t id = 0;
    int priority = 0;                    // higher runs earlier among ready jobs
    std::vector<std::uint32_t> after;    // ids that must finish first
};

struct OrderResult {
    std::vector<std::uint32_t> order;
    std::vector<std::uint32_t> stuck;    // ids on or behind a cycle, ascending
    std::vector<std::uint32_t> missing;  // unknown ids named in 'after', ascending, once each
};

// Orders jobs so every job comes after the jobs it depends on. Among jobs
// that are ready at the same time, the higher priority goes first, then the
// lower id. Dependencies on unknown ids are reported and ignored. Jobs that
// can never become ready are reported as stuck.
OrderResult orderJobs(const std::vector<JobNode>& jobs)
{
    OrderResult res;
    std::map<std::uint32_t, std::size_t> index;
    for (std::size_t i = 0; i < jobs.size(); ++i) {
        if (!index.emplace(jobs[i].id, i).second) {
            throw std::invalid_argument("duplicate job id");
        }
    }
    std::vector<int> waiting(jobs.size(), 0);
    std::vector<std::vector<std::size_t>> unlocks(jobs.size());
    std::set<std::uint32_t> missing;
    for (std::size_t i = 0; i < jobs.size(); ++i) {
        std::set<std::uint32_t> seen;
        for (std::uint32_t dep : jobs[i].after) {
            if (!seen.insert(dep).second) {
                continue;
            }
            auto it = index.find(dep);
            if (it == index.end()) {
                missing.insert(dep);
                continue;
            }
            ++waiting[i];
            unlocks[it->second].push_back(i);
        }
    }
    auto worse = [&jobs](std::size_t a, std::size_t b) {
        if (jobs[a].priority != jobs[b].priority) {
            return jobs[a].priority < jobs[b].priority;
        }
        return jobs[a].id > jobs[b].id;
    };
    std::priority_queue<std::size_t, std::vector<std::size_t>, decltype(worse)> ready(worse);
    for (std::size_t i = 0; i < jobs.size(); ++i) {
        if (waiting[i] == 0) {
            ready.push(i);
        }
    }
    std::vector<bool> done(jobs.size(), false);
    while (!ready.empty()) {
        std::size_t i = ready.top();
        ready.pop();
        done[i] = true;
        res.order.push_back(jobs[i].id);
        for (std::size_t j : unlocks[i]) {
            if (--waiting[j] == 0) {
                ready.push(j);
            }
        }
    }
    for (std::size_t i = 0; i < jobs.size(); ++i) {
        if (!done[i]) {
            res.stuck.push_back(jobs[i].id);
        }
    }
    std::sort(res.stuck.begin(), res.stuck.end());
    res.missing.assign(missing.begin(), missing.end());
    return res;
}

// Token bucket: holds at most 'capacity' tokens, refilled continuously at
// 'ratePerSec'. Time is given by the caller in microseconds and must not go
// backwards (an earlier time is treated as no time passing).
class Bucket {
public:
    Bucket(double capacity, double ratePerSec, std::int64_t nowUs)
        : capacity_(capacity), rate_(ratePerSec), tokens_(capacity), lastUs_(nowUs)
    {
        if (capacity <= 0.0 || ratePerSec < 0.0) {
            throw std::invalid_argument("bad bucket settings");
        }
    }

    bool tryTake(double n, std::int64_t nowUs)
    {
        refill(nowUs);
        if (n <= 0.0) {
            return true;
        }
        if (n > tokens_ + 1e-9) {
            return false;
        }
        tokens_ = std::max(0.0, tokens_ - n);
        return true;
    }

    // Microseconds until n tokens would be available (0 if they are now; -1
    // if never, because n exceeds capacity or the rate is zero).
    std::int64_t waitFor(double n, std::int64_t nowUs)
    {
        refill(nowUs);
        if (n <= tokens_ + 1e-9) {
            return 0;
        }
        if (n > capacity_ || rate_ <= 0.0) {
            return -1;
        }
        double secs = (n - tokens_) / rate_;
        return static_cast<std::int64_t>(secs * 1e6 + 0.999999);
    }

private:
    void refill(std::int64_t nowUs)
    {
        if (nowUs > lastUs_) {
            tokens_ = std::min(capacity_, tokens_ + rate_ * static_cast<double>(nowUs - lastUs_) / 1e6);
            lastUs_ = nowUs;
        }
    }

    double capacity_;
    double rate_;
    double tokens_;
    std::int64_t lastUs_;
};

struct WorkItem {
    std::uint32_t id = 0;
    std::int64_t release = 0;  // may not start earlier
    std::int64_t length = 0;   // runs without interruption
    std::int64_t due = 0;
};

struct PlannedItem {
    std::uint32_t id = 0;
    std::int64_t start = 0;
    std::int64_t finish = 0;
    std::int64_t lateness = 0; // finish - due, never negative
};

// Plans work on one worker without interruption: whenever the worker is
// free, it takes the released item with the earliest due time (ties: earlier
// release, then lower id); if nothing is released it waits for the next
// release. Returns the plan in execution order.
std::vector<PlannedItem> planByDeadline(std::vector<WorkItem> items)
{
    std::sort(items.begin(), items.end(), [](const WorkItem& a, const WorkItem& b) {
        if (a.release != b.release) {
            return a.release < b.release;
        }
        return a.id < b.id;
    });
    auto later = [](const WorkItem& a, const WorkItem& b) {
        if (a.due != b.due) {
            return a.due > b.due;
        }
        if (a.release != b.release) {
            return a.release > b.release;
        }
        return a.id > b.id;
    };
    std::priority_queue<WorkItem, std::vector<WorkItem>, decltype(later)> pool(later);
    std::vector<PlannedItem> plan;
    std::size_t next = 0;
    std::int64_t now = items.empty() ? 0 : items.front().release;
    while (next < items.size() || !pool.empty()) {
        while (next < items.size() && items[next].release <= now) {
            pool.push(items[next++]);
        }
        if (pool.empty()) {
            now = items[next].release;
            continue;
        }
        WorkItem w = pool.top();
        pool.pop();
        PlannedItem p;
        p.id = w.id;
        p.start = now;
        p.finish = now + std::max<std::int64_t>(0, w.length);
        p.lateness = std::max<std::int64_t>(0, p.finish - w.due);
        plan.push_back(p);
        now = p.finish;
    }
    return plan;
}

// Timer wheel with a fixed number of slots, one tick per slot. Timers due
// more than one revolution ahead stay in their slot with a remaining round
// count. advance() moves time forward tick by tick and returns the ids that
// fire, in tick order and, within a tick, in the order they were added.
class TickWheel {
public:
    explicit TickWheel(std::size_t slots) : slots_(slots)
    {
        if (slots == 0) {
            throw std::invalid_argument("wheel needs slots");
        }
    }

    // Schedules 'id' to fire 'delay' ticks from now (0 means the next tick).
    void add(std::uint64_t id, std::uint64_t delay)
    {
        std::uint64_t when = now_ + 1 + delay;
        std::size_t slot = static_cast<std::size_t>(when % slots_.size());
        std::uint64_t rounds = (when - now_ - 1) / slots_.size();
        slots_[slot].push_back(Entry{id, rounds, seq_++});
        cancelled_.erase(id);
    }

    void cancel(std::uint64_t id) { cancelled_.insert(id); }

    std::vector<std::uint64_t> advance(std::uint64_t ticks)
    {
        std::vector<std::uint64_t> fired;
        for (std::uint64_t t = 0; t < ticks; ++t) {
            ++now_;
            auto& bucket = slots_[static_cast<std::size_t>(now_ % slots_.size())];
            std::vector<Entry> keep;
            std::vector<Entry> due;
            for (Entry& e : bucket) {
                if (e.rounds == 0) {
                    due.push_back(e);
                } else {
                    --e.rounds;
                    keep.push_back(e);
                }
            }
            bucket.swap(keep);
            std::sort(due.begin(), due.end(), [](const Entry& a, const Entry& b) { return a.seq < b.seq; });
            for (const Entry& e : due) {
                if (cancelled_.erase(e.id) == 0) {
                    fired.push_back(e.id);
                }
            }
        }
        return fired;
    }

    std::uint64_t now() const { return now_; }

private:
    struct Entry {
        std::uint64_t id;
        std::uint64_t rounds;
        std::uint64_t seq;
    };
    std::vector<std::vector<Entry>> slots_;
    std::set<std::uint64_t> cancelled_;
    std::uint64_t now_ = 0;
    std::uint64_t seq_ = 0;
};

} // namespace pgam
