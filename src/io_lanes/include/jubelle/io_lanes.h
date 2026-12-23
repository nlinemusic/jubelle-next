#pragma once

#include <jubelle/platform/clock.h>
#include <jubelle/platform/io_result.h>

#include <array>
#include <atomic>
#include <cstdint>
#include <optional>
#include <string_view>

namespace jubelle::io {

using Id = std::uint64_t;
using Time = std::int64_t;
enum class Job { save, append, flush, checkpoint, output, backup, folder, load, scan, process, journalSpace };
enum class Stage { preflight, hosts, prepare, stageFile, intent, replace, record, bulk, decode, scan, encodeBase, durableBase, segment, checkpointBegin };
enum class Lane : unsigned { journal, bulk, worker };
enum class Result { ok, failed, timeout }; // timeout maps to E-TIMEOUT
struct Request {
    Job job;
    Id file; // stable destination identity, independent of spelling
    Id hosts = 0; // bit per requested host
    Time processBudgetNs = 0;
    std::optional<Id> estimatedBytes{}; // peak additional bytes including temporaries
    // Immutable upper bound on external bytes retained by the queued journal
    // record or intent. Zero means a control-only request with no payload.
    Id journalBytes = 0;
};
struct Work {
    Id id;
    Request request;
    Stage stage;
};
struct Event {
    Id id; // zero for unsolicited monitor/device events
    Id hostBit;
    Id payload; // opaque handle, storage owned by host
    Time timestamp;
};

// One producer per port, one editor consumer. Overflow is explicit.
class Port {
public:
    explicit Port(const platform::Clock& clock) : clock_(clock) {}
    [[nodiscard]] bool post(Id id, Id hostBit, Id payload) noexcept;
    bool pop(Event& event) noexcept;
private:
    static_assert(std::atomic<unsigned>::is_always_lock_free);
    const platform::Clock& clock_;
    std::array<Event, 65> events_{};
    std::atomic<unsigned> head_{0}, tail_{0};
};

struct Step {
    platform::IoStatus status{};
    bool pending = false;
};

struct Deferred {
    Id file{};
    Time since{}, delay{};
};

struct Capacity {
    Step query{};
    std::optional<Id> available{};
    std::optional<Id> estimate{}; // injected estimate if omitted in request
};

struct Services {
    virtual ~Services() = default;
    // Called only by the indicated pump. File adapters use platform exclusively.
    // intent success certifies durable flush. Pending resumes by id on next pump.
    // Pending steps retain no borrowed storage between calls. Intent uses
    // immutable input independent of replace, which may run after timeout.
    // Cooperative adapters MUST return pending instead of blocking.
    virtual Step run(Lane, Work) noexcept = 0;
    // Bulk only. Query the destination volume via platform. For checkpoints
    // and journalSpace use the application-data volume. Host may submit
    // journalSpace periodically between rotations without delaying appends.
    virtual Capacity capacity(Work) noexcept = 0;
    // Remaining hooks are bounded, non-reentrant editor continuations.
    virtual void spaceError(Work, std::string_view message) noexcept = 0;
    virtual void send(Id, Id) noexcept = 0;
    virtual void receive(Event) noexcept = 0;
    // Commit pulled states, then capture snapshot. Missing bits use cached state.
    virtual platform::IoStatus snapshot(Id, Id missing) noexcept = 0;
    // On save success apply stamps before dirty notification. On timeout retain
    // backing storage for running work until retired().
    virtual void finish(Work, Result, platform::IoError) noexcept = 0;
    // SPEC-020-R-53: one persistent, nonmodal safety-copy notice.
    virtual void recoveryNotice(bool visible, Result, platform::IoError) noexcept = 0;
    // O(1) checkpoint barrier: pin current snapshot and last enqueued
    // record sequence (SPEC-020-R-128). run() then encodes on W, installs
    // durableBase (rename + folder flush) on bulk, creates segment and
    // flushes its folder on journal before checkpointBegin appends and
    // flushes Checkpoint/Begin. Keep appending to old segment until then.
    virtual platform::IoStatus captureBase(Id file, Id attempt) noexcept = 0;
    // Overflow uses a bounded intrusive FIFO on open documents. One
    // timing record per file; repeated marks preserve position and backoff.
    // Both hooks are O(1), editor-only; take unlinks the oldest record.
    virtual void markDeferred(Deferred) noexcept = 0;
    virtual bool takeDeferred(Deferred&) noexcept = 0;
    virtual void retired(Id) noexcept = 0;
};

// [confirm] SPEC-002-R-129: decimal MB. Fixed descriptors are separately
// bounded. All producers sharing a process use the same budget by default.
class JournalBudget {
public:
    explicit constexpr JournalBudget(Id limit = 64'000'000) : limit_(limit) {}
    Id used() const noexcept { return used_.load(); }
    static JournalBudget& process() noexcept;
private:
    friend class Lanes;
    static_assert(std::atomic<Id>::is_always_lock_free);
    const Id limit_;
    std::atomic<Id> used_{0};
    bool charge(Id bytes) noexcept;
    void release(Id bytes) noexcept { if (bytes) used_.fetch_sub(bytes); }
};

// Host drives tick on E and one serial pump per lane (or all in one loop).
// Keep services alive through drain and stop pumps before destruction.
// [confirm] SPEC-002-R-63: 112 shared descriptors, 16 journal-only,
// and one extra save-only slot so a safety-copy failure cannot crowd out Save;
// the budget must outlive the drained lanes.
class Lanes {
public:
    Lanes(const platform::Clock& clock, Services& services,
          JournalBudget& budget = JournalBudget::process())
        : clock_(clock), services_(services), budget_(budget) {}
    [[nodiscard]] Id submit(Request request) noexcept; // zero: rejected, caller retains work
    bool recoveryPending() const noexcept { return affected_ || overflow_; }
    void deliver(Port& port) noexcept;
    void tick() noexcept;
    bool pump(Lane lane) noexcept;
    void shutdown() noexcept { closing_ = true; }
    bool drained() const noexcept { return count_ == 0 && !runningRetries_; }
private:
    struct Entry {
        Work work{};
        Id order{}, missing{}, journalOrder{};
        Time start{};
        bool active{}, lateIntent{}, finished{}, awaitingTurn{};
        Id charged{};
    };
    enum class State { idle, ready, done };
    struct Mail {
        std::atomic<State> state{State::idle};
        Work work{};
        Step step{};
        Capacity space{};
        Time started{}, completed{};
    };
    const platform::Clock& clock_;
    Services& services_;
    JournalBudget& budget_;
    static constexpr unsigned saveSlot = 128;
    static constexpr unsigned retryStart = saveSlot + 1;
    static constexpr unsigned retrySlots = 128;
    struct Retry {
        Id file{}, generation{};
        Time since{}, delay{};
    };
    std::array<Entry, retryStart + retrySlots> entries_{};
    std::array<Retry, retrySlots> retries_{};
    std::array<Mail, 3> mail_{};
    Id serial_{}, count_{};
    bool closing_{};
    unsigned affected_{}, runningRetries_{}, cursor_{};
    bool overflow_{}, lowSpace_{};
    Step preflight(Work, Capacity, bool retry) noexcept;
    void retryTick(Time now) noexcept;
    void advanceRetry(Entry&, Step) noexcept;
    void track(Retry&, Id file) noexcept;
    void degraded(Id file, Result reason, platform::IoError error = {}) noexcept;
    void bypass(Entry&, Result, platform::IoError = {}) noexcept;
    void retire(Entry&) noexcept;
    void complete(Entry&, Result, platform::IoError = {}) noexcept;
    bool eligible(const Entry&) const noexcept;
    void advance(Entry&, Step) noexcept;
};
} // namespace jubelle::io
