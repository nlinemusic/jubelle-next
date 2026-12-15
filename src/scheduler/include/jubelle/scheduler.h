#pragma once
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace jubelle::scheduler {
using Id = std::uint64_t;
using Duration = std::chrono::microseconds;
enum class Mode { cooperative, deterministic, pool };
enum class Profile { low, balanced, high, automatic };
enum class Class { interactive, preparation, background, bulk, housekeeping };
enum class Kind { layout, playback, analysis, export_file, script, journal, save, maintenance };
enum class Error { none, busy, shutdown, cycle, invalid, cancelled, failed };
struct Stamp {
    Id document = 0; // 0 denotes no document
    Id revision = 0;
    std::optional<Id> epoch;
    bool operator==(const Stamp&) const = default;
};
using Value = std::shared_ptr<const void>;
struct Result {
    Stamp stamp;
    Value value;
    Error error = Error::none;
};
struct Node;
using Handle = std::shared_ptr<Node>;
struct [[nodiscard]] Submission {
    Handle handle;
    Error error;
};
struct Slice {
    bool done = false; // false returns the job to the scheduler at a checkpoint
    Value value;
};
struct Context {
    const std::atomic_bool& cancelled;
    Duration checkpoint;
    const std::vector<Result>& inputs;
};
struct Job {
    Kind kind = Kind::analysis;
    Class priority = Class::background;
    Stamp stamp;
    std::optional<Id> key; // scoped to document
    bool user_waiting = false;
    std::vector<Handle> dependencies;
    // Capture immutable or exclusively owned inputs. Return at least once
    // per checkpoint interval. Only publish through result destinations.
    std::function<Slice(Context)> step;
    std::function<void(Result)> on_worker;
    std::function<void(Result)> on_editor;
};
enum class Event { run, editor, commit, cancel, advance };
struct Choice {
    Event event;
    Id target;
    bool operator==(const Choice&) const = default;
};
struct Trace {
    Id seed;
    std::string build;
    std::vector<Choice> choices;
};
struct Options {
    Mode mode = Mode::cooperative;
    Profile profile = Profile::automatic;
    unsigned processors = 0; // 0 detects hardware
    bool battery = false;
    Id seed = 0;
    std::string build;
    std::array<unsigned,5> weights{8,4,2,0,1};
    std::optional<std::vector<Choice>> replay;
    // Called at delivery, must be thread safe. Save/journal deliberately
    // retain their original stamp. The host owns model and cache policy.
    std::function<bool(Stamp)> current;
    std::function<void(Profile)> cache_profile;
    std::function<void(Error)> contract;
    std::function<void()> wake_editor;
};
class Executor {
public:
    virtual ~Executor() = default;
    virtual Submission submit(Job) = 0;
    virtual Error depend(Handle job, Handle prerequisite) = 0;
    virtual void cancel(Handle) = 0;
    virtual void cancel_key(Id document, Id key) = 0;
    virtual void change(Handle, Class) = 0;
    // W only. Fresh, independent children. Results in submission order.
    virtual std::vector<Result> join(std::vector<Job>) = 0;
    virtual void post(std::function<void()>) = 0;
    virtual void script_commit(std::function<void()>) = 0;
    // E only. Pool mode pumps E exclusively. False when idle.
    virtual bool runSlice(Duration budget = std::chrono::milliseconds(8)) = 0;
    virtual void close(Id document) = 0;
    virtual void shutdown() = 0; // nonblocking, destroy off E after draining
    virtual void configure(Profile, bool battery) = 0;
    virtual unsigned workers() const = 0;
    virtual Trace trace() const = 0;
    virtual Duration now() const = 0;
};
std::unique_ptr<Executor> create(Options = {});
} // namespace jubelle::scheduler
