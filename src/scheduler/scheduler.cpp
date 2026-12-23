#include <jubelle/scheduler.h>
#include <jubelle/platform/thread.h>
#include <algorithm>
#include <condition_variable>
#include <deque>
#include <list>
#include <map>
#include <mutex>
#include <set>
#include <thread>

namespace jubelle::scheduler {
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;
struct Node {
    Job job;
    Id id = 0;
    std::atomic_bool stop{false};
    std::weak_ptr<int> domain;
    std::optional<Class> before_age;
    bool running = false, started = false, finished = false;
    Duration queued{};
    Result result;
    std::weak_ptr<Node> parent;
    std::vector<std::weak_ptr<Node>> children;
    unsigned owner = 0;
    bool durable() const { return job.kind == Kind::journal || job.kind == Kind::save; }
};

namespace {
struct Role {
    platform::Context previous = platform::current_context();
    explicit Role(platform::Context role) { platform::set_current_context(role); }
    ~Role() { platform::set_current_context(previous); }
};
thread_local Node* executing = nullptr;
thread_local unsigned lane = 0;

class Scheduler final : public Executor {
    std::shared_ptr<int> domain = std::make_shared<int>();
    Options options;
    mutable std::mutex mutex;
    std::condition_variable changed;
    std::list<Handle> active;
    std::set<Id> closed;
    std::map<std::pair<Class,Id>,Id> served;
    Id sequence = 0, turn = 0;
    bool stopping = false;
    unsigned count = 1, slow_count = 1;
    std::deque<std::function<void()>> editor, commits;
    std::vector<platform::Thread> threads;
    std::atomic<Duration::rep> ticks{0};
    Trace record;
    Id state;
    std::size_t cursor = 0;

    Id draw() {
        auto x = (state += 0x9e3779b97f4a7c15ULL);
        x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
        x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
        return x ^ (x >> 31);
    }
    bool simulated() const { return options.mode == Mode::deterministic; }
    bool pooled() const { return options.mode == Mode::pool; }
    bool owns(const Handle& h) const {
        return std::find(active.begin(),active.end(),h) != active.end();
    }
    static bool reaches(const Handle& h, const Handle& goal) {
        if (h == goal) return true;
        for (auto& d : h->job.dependencies)
            if (reaches(d,goal)) return true;
        return false;
    }
    // Updated under mutex whenever a job enters, leaves or changes
    // a queue. Admission depends on document count, not backlog size.
    std::map<std::pair<Class,Id>,unsigned> queued;
    void entered(const Job& j) { ++queued[{j.priority,j.stamp.document}]; }
    void left(const Job& j) {
        auto it = queued.find({j.priority,j.stamp.document});
        if (--it->second == 0) queued.erase(it);
    }
    void reprioritize(const Handle& h, Class p) {
        if (!h->running) left(h->job);
        h->job.priority = p;
        if (!h->running) entered(h->job);
    }
    void inherit(const Handle& h, Class p) {
        if (h->finished || p >= h->job.priority) return;
        reprioritize(h,p);
        for (auto& d : h->job.dependencies) inherit(d,p);
        for (auto& w : h->children)
            if (auto c = w.lock()) inherit(c,p);
    }
    // Detach executable state under lock. Its captures are destroyed by
    // the caller after unlocking, including on queued cancellation.
    void finish(const Handle& h, Error error, std::vector<Job>& retired, bool detached = false) {
        if (!h->running) left(h->job);
        h->finished = true;
        h->running = false;
        h->result.error = error;
        if (error != Error::none) h->stop = true;
        // Swap the captures out rather than moving the Job: a moved-from
        // std::function is unspecified, and libc++ copies a small target and
        // leaves the source holding it, so the Node would keep the captures.
        Job& out = retired.emplace_back();
        out.step.swap(h->job.step);
        out.on_worker.swap(h->job.on_worker);
        out.on_editor.swap(h->job.on_editor);
        out.dependencies.swap(h->job.dependencies);
        if (!detached) active.remove(h);
        changed.notify_all();
    }
    template<class Predicate>
    void remove_if(Predicate match, std::vector<Job>& retired) {
        for (auto it = active.begin(); it != active.end();) {
            auto current = it++;
            auto h = *current;
            auto parent = h->parent.lock();
            if (!match(h) && !(parent && parent->stop)) continue;
            h->stop = true;
            if (!h->running) {
                active.erase(current);
                finish(h,Error::cancelled,retired,true);
            }
        }
        changed.notify_all();
    }
    Submission enqueue(Job job, Node* parent) {
        auto h = std::make_shared<Node>();
        if (!job.step || (job.on_editor && job.on_worker)) return {{},Error::invalid};
        if (job.kind == Kind::script)
            job.priority = job.user_waiting ? Class::interactive : Class::background;
        h->domain = domain;
        h->job = std::move(job);
        auto& j = h->job;
        h->result.stamp = j.stamp;
        std::vector<Job> retired;
        std::unique_lock lock(mutex);
        if ((stopping || closed.contains(j.stamp.document)) && !(parent && parent->durable()))
            return {{},Error::shutdown};
        if (parent) {
            if (parent->stop) return {{},Error::cancelled};
            auto it = std::find_if(active.begin(),active.end(),[&](auto& a){return a.get()==parent;});
            if (it == active.end() || !j.dependencies.empty() || j.kind == Kind::script)
                return {{},Error::invalid};
            j.priority = parent->job.priority;
            h->parent = *it;
            parent->children.push_back(h);
        }
        for (auto& d : j.dependencies) {
            if (!d || d->domain.lock() != domain) return {{},Error::invalid};
            if (d->result.stamp.document && d->result.stamp.document == j.stamp.document &&
                d->result.stamp != j.stamp) return {{},Error::invalid};
        }
        if (queued[{j.priority,j.stamp.document}] >= 10000) return {{},Error::busy};
        if (j.key) remove_if([&](auto& a){
            return a->job.key == j.key && a->job.stamp.document == j.stamp.document &&
                a->job.stamp.revision < j.stamp.revision;
        },retired);
        for (auto& d : j.dependencies) inherit(d,j.priority);
        h->queued = now();
        h->id = ++sequence;
        h->owner = parent ? lane : static_cast<unsigned>(sequence % count);
        active.push_back(h);
        entered(j);
        lock.unlock();
        changed.notify_all();
        return {h,Error::none};
    }

    // Each lane's jobs live in the same ordered list. An idle worker
    // steals another lane's head when local work loses on policy or is absent.
    std::vector<Handle> candidates(Node* joining) {
        auto time = now();
        bool reserve = count > 1 && lane == 0 && !joining;
        Class best = Class::housekeeping;
        std::vector<Handle> ready, slow;
        for (auto& h : active) {
            if (h->running) continue;
            auto p = h->job.priority;
            if (!h->started && !h->before_age) {
                auto age = time - h->queued;
                if (p == Class::background && age > 200ms) p = Class::preparation;
                else if (p == Class::bulk && age > 1s) p = Class::background;
                if (p != h->job.priority) { h->before_age = h->job.priority; inherit(h,p); }
            }
            if (std::any_of(h->job.dependencies.begin(),h->job.dependencies.end(),
                [](auto& d){ return !d->finished; })) continue;
            if (joining && h->parent.lock().get() != joining) continue;
            if (p == Class::interactive && time-h->queued > 1ms) reserve = false;
            if (p == Class::background || p == Class::bulk) {
                if (lane >= slow_count && !joining) continue;
                slow.push_back(h);
            }
            if (p < best) { best = p; ready.clear(); }
            if (p == best) ready.push_back(h);
        }
        if (reserve && !slow.empty()) {
            // [confirm] SPEC-002-R-37 alternate reserved opportunities
            // between the two classes when both remain backlogged.
            auto preferred = reserve_bulk ? Class::bulk : Class::background;
            ready = std::move(slow);
            if (std::any_of(ready.begin(),ready.end(),[&](auto& h){return h->job.priority==preferred;}))
                std::erase_if(ready,[&](auto& h){return h->job.priority!=preferred;});
        }
        Id oldest = turn;
        std::set<Id> seen;
        std::vector<Handle> heads;
        for (auto& h : ready) {
            auto doc = h->job.stamp.document;
            if (!seen.insert(doc).second) continue;
            auto last = served[{h->job.priority,doc}];
            if (last < oldest) { oldest = last; heads.clear(); }
            if (last == oldest) heads.push_back(h);
        }
        return heads;
    }
    bool reserve_bulk = false;

    Choice choose(const std::vector<Handle>& heads) {
        std::array<std::vector<Id>,5> targets;
        for (auto& h : heads) targets[0].push_back(h->id);
        if (!editor.empty()) targets[1].push_back(0);
        if (!commits.empty()) targets[2].push_back(0);
        for (auto& h : active)
            if (!h->durable() && !h->stop) targets[3].push_back(h->id);
        targets[4].push_back(1000);
        Choice result{Event::advance,1000};
        if (options.replay) {
            while (cursor < options.replay->size()) {
                auto c = (*options.replay)[cursor++];
                auto index = static_cast<unsigned>(c.event);
                if (index >= targets.size()) continue;
                auto& ids = targets[index];
                if (std::find(ids.begin(),ids.end(),c.target)!=ids.end()) return c;
            }
            // Deterministic fallback for a shortened trace.
            for (unsigned i=0;i<3;++i)
                if (!targets[i].empty()) return {static_cast<Event>(i),targets[i].front()};
        }
        Id total = 0;
        for (unsigned i=0;i<5;++i)
            if (!targets[i].empty()) total += options.weights[i];
        auto ticket = draw() % total;
        for (unsigned i=0;i<5;++i) {
            if (targets[i].empty()) continue;
            if (ticket < options.weights[i]) {
                result = {static_cast<Event>(i),targets[i][draw()%targets[i].size()]};
                break;
            }
            ticket -= options.weights[i];
        }
        return result;
    }
    bool dispatch(std::unique_lock<std::mutex>& lock, Node* joining = nullptr, bool pump = false) {
        std::vector<Job> retired;
        auto heads = pump ? std::vector<Handle>{} : candidates(joining);
        Choice choice{Event::run,0};
        if (simulated()) {
            if (heads.empty() && (joining || editor.empty()) && commits.empty()) return false;
            choice = choose(heads);
            record.choices.push_back(choice);
        } else if (!joining && (!pooled() || pump) && !editor.empty() &&
                   (heads.empty() || heads.front()->job.priority != Class::interactive)) {
            choice.event = Event::editor;
        } else if (heads.empty()) return false;
        else {
            auto it = std::find_if(heads.begin(),heads.end(),[](auto& h){ return h->owner == lane; });
            choice.target = (it == heads.end() ? heads.front() : *it)->id;
        }
        if (choice.event == Event::advance) {
            ticks += static_cast<Duration::rep>(choice.target);
            return true;
        }
        if (choice.event == Event::cancel) {
            remove_if([&](auto& a){return a->id==choice.target;},retired);
            lock.unlock();
            retired.clear();
            lock.lock();
            return true;
        }
        if (choice.event != Event::run) {
            auto& q = choice.event == Event::editor ? editor : commits;
            auto call = std::move(q.front());
            q.pop_front();
            lock.unlock();
            {
                Role role(platform::Context::E);
                try { call(); } catch (...) { if (options.contract) options.contract(Error::failed); }
                call = {};
            }
            lock.lock();
            return true;
        }
        auto h = *std::find_if(heads.begin(),heads.end(),[&](auto& a){return a->id==choice.target;});
        heads.clear();
        auto& j = h->job;
        auto p = j.priority;
        served[{p,j.stamp.document}] = ++turn;
        if (!lane && (p==Class::background || p==Class::bulk)) reserve_bulk = p==Class::background;
        left(j);
        if (h->before_age) {
            j.priority = *h->before_age;
            h->before_age.reset();
        }
        h->running = h->started = true;
        h->owner = lane;
        lock.unlock();
        std::vector<Result> inputs;
        Slice slice;
        Error error = Error::none;
        {
            Role role(platform::Context::W);
            auto previous = executing;
            executing = h.get();
            try {
                for (auto& d : j.dependencies) {
                    if (d->result.error != Error::none) { error = Error::cancelled; break; }
                    inputs.push_back(d->result);
                }
                if (error == Error::none && !h->stop)
                    slice = j.step({h->stop,p <= Class::preparation && j.kind != Kind::script ? 2ms : 1ms,inputs});
            } catch (...) { error = Error::failed; }
            executing = previous;
        }
        lock.lock();
        if (h->stop) error = Error::cancelled;
        bool wake = false;
        const bool durable_job = h->durable();
        std::function<void(Result)> worker;
        if (error != Error::none || slice.done) {
            if (error == Error::none) {
                h->result.value = std::move(slice.value);
                worker = std::move(j.on_worker);
                if (j.on_editor) {
                    auto durable = h->durable();
                    editor.emplace_back([this,h,durable,callback=std::move(j.on_editor)]{
                        {
                            std::lock_guard guard(mutex);
                            if (!durable && (stopping || closed.contains(h->result.stamp.document))) return;
                        }
                        if (!h->stop && (durable || !options.current || options.current(h->result.stamp)))
                            callback(h->result);
                    });
                    wake = true;
                }
            }
            finish(h,error,retired);
        } else {
            h->running = false;
            entered(j);
            h->queued = now();
            changed.notify_all();
        }
        lock.unlock();
        try {
            Role role(platform::Context::W);
            if (worker && (durable_job || !options.current || options.current(h->result.stamp))) worker(h->result);
            if (wake && options.wake_editor) options.wake_editor();
        } catch (...) { if (options.contract) options.contract(Error::failed); }
        retired.clear();
        worker = {};
        inputs.clear();
        slice.value.reset();
        h.reset();
        lock.lock();
        return true;
    }
    void loop(unsigned index) {
        lane = index;
        std::unique_lock lock(mutex);
        while (!stopping || !active.empty()) {
            if (index < count && dispatch(lock)) continue;
            changed.wait(lock);
        }
    }
public:
    explicit Scheduler(Options o) : options(std::move(o)), record{options.seed,options.build,{}},
        state(options.seed) {
        if (pooled() && !platform::threads_available()) options.mode = Mode::cooperative;
        configure(options.profile,options.battery);
    }
    ~Scheduler() override {
        shutdown();
        if (!pooled()) while (runSlice(8ms)) {}
        for (auto& t : threads) t.join();
    }
    Duration now() const override {
        return simulated() ? Duration(ticks.load()) :
            std::chrono::duration_cast<Duration>(Clock::now().time_since_epoch());
    }
    Trace trace() const override { std::lock_guard lock(mutex); return record; }
    unsigned workers() const override { std::lock_guard lock(mutex); return count; }
    // Called by the host serially at profile transitions. Surplus lanes
    // park at boundaries and are reused when the profile increases.
    void configure(Profile profile, bool battery) override {
        if (options.cache_profile) options.cache_profile(profile);
        if (!pooled()) return;
        unsigned n = std::max(1u,options.processors ? options.processors : std::thread::hardware_concurrency());
        // [confirm] SPEC-002-R-47 cap and automatic battery policy.
        unsigned wanted = std::min(16u,std::max(1u,profile == Profile::low ? n/4 :
            profile == Profile::balanced ? n/2 : n-1));
        while (threads.size() < wanted) {
            auto i = static_cast<unsigned>(threads.size());
            auto t = platform::Thread::start({"jn-W"+std::to_string(i),platform::Context::W,
                platform::ThreadPriority::normal},[this,i]{loop(i);});
            if (!t) break;
            threads.push_back(std::move(t).value());
        }
        std::lock_guard lock(mutex);
        if (threads.empty()) options.mode = Mode::cooperative;
        count = std::max(1u,std::min(wanted,static_cast<unsigned>(threads.size())));
        slow_count = battery && profile == Profile::automatic ? std::max(1u,count/2) : count;
        changed.notify_all();
    }
    Submission submit(Job j) override { return enqueue(std::move(j),nullptr); }
    Error depend(Handle h, Handle d) override {
        std::unique_lock lock(mutex);
        if (!owns(h) || h->started || !owns(d) || !h->parent.expired()) return Error::invalid;
        if (reaches(d,h)) {
            lock.unlock();
#if JUBELLE_CHECK_LEVEL > 0
            if (options.contract) options.contract(Error::cycle);
#endif
            return Error::cycle;
        }
        if (d->result.stamp.document && d->result.stamp.document == h->result.stamp.document &&
            d->result.stamp != h->result.stamp) return Error::invalid;
        inherit(d,h->job.priority);
        h->job.dependencies.push_back(d);
        changed.notify_all();
        return Error::none;
    }
    void cancel(Handle h) override {
        std::vector<Job> retired;
        std::lock_guard lock(mutex);
        remove_if([&](auto& a){return a==h;},retired);
    }
    void cancel_key(Id doc, Id key) override {
        std::vector<Job> retired;
        std::lock_guard lock(mutex);
        remove_if([&](auto& a){return a->job.stamp.document==doc && a->job.key==key;},retired);
    }
    void close(Id doc) override {
        std::vector<Job> retired;
        std::lock_guard lock(mutex);
        closed.insert(doc);
        remove_if([&](auto& a){return !a->durable() && a->job.stamp.document==doc;},retired);
    }
    void shutdown() override {
        std::vector<Job> retired;
        std::lock_guard lock(mutex);
        stopping = true;
        remove_if([](auto& a){return !a->durable();},retired);
    }
    void change(Handle h, Class p) override {
        std::lock_guard lock(mutex);
        if (!owns(h)) return;
        h->before_age.reset();
        if (p < h->job.priority) inherit(h,p);
        else if (h->parent.expired() && h->job.kind != Kind::script) reprioritize(h,p);
        changed.notify_all();
    }
    std::vector<Result> join(std::vector<Job> jobs) override {
        std::vector<Submission> children;
        for (auto& j : jobs)
            children.push_back(executing && platform::current_context()==platform::Context::W ?
                enqueue(std::move(j),executing) : Submission{{},Error::invalid});
        std::vector<Result> results;
        std::unique_lock lock(mutex);
        for (auto& child : children) {
            if (!child.handle) { results.push_back({{},{},child.error}); continue; }
            while (!child.handle->finished)
                if (!dispatch(lock,executing)) changed.wait(lock);
            results.push_back(child.handle->result);
        }
        return results;
    }
    void post(std::function<void()> fn) override {
        { std::lock_guard lock(mutex); editor.push_back(std::move(fn)); }
        if (options.wake_editor) options.wake_editor();
    }
    void script_commit(std::function<void()> fn) override {
        if (!simulated()) return post(std::move(fn));
        std::lock_guard lock(mutex);
        commits.push_back(std::move(fn));
    }
    bool runSlice(Duration budget) override {
        auto end = now()+budget;
        bool progress = false;
        std::unique_lock lock(mutex);
        while (now()<end && dispatch(lock,nullptr,pooled())) progress = true;
        return progress;
    }
};
} // namespace
std::unique_ptr<Executor> create(Options options) {
    for (unsigned i=0;i<3;++i) if (!options.weights[i]) options.weights[i]=1;
    return std::make_unique<Scheduler>(std::move(options));
}
} // namespace jubelle::scheduler
