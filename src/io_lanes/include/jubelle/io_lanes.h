#pragma once

#include <jubelle/platform/clock.h>
#include <jubelle/platform/io_result.h>

#include <array>
#include <atomic>
#include <cstdint>

namespace jubelle::io {

using Id = std::uint64_t;
using Time = std::int64_t;
enum class Job { save, append, flush, checkpoint, output, backup, folder, load, scan, process };
enum class Stage { hosts, prepare, stageFile, intent, replace, record, bulk, decode, scan };
enum class Lane : unsigned { journal, bulk, worker };
enum class Result { ok, failed, timeout }; // timeout maps to E-TIMEOUT
struct Request {
    Job job;
    Id file; // stable destination identity, independent of spelling
    Id hosts = 0; // bit per requested host
    Time processBudgetNs = 0;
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

struct Services {
    virtual ~Services() = default;
    // Called only by the indicated pump. File adapters use platform exclusively.
    // intent success certifies durable flush. Pending resumes by id on next pump.
    // Cooperative adapters MUST return pending instead of blocking.
    virtual Step run(Lane, Work) noexcept = 0;
    // Remaining hooks are bounded, non-reentrant editor continuations.
    virtual void send(Id, Id) noexcept = 0;
    virtual void receive(Event) noexcept = 0;
    // Commit pulled states, then capture snapshot. Missing bits use cached state.
    virtual platform::IoStatus snapshot(Id, Id missing) noexcept = 0;
    // On save success apply stamps before dirty notification. On timeout retain
    // backing storage for running work until retired().
    virtual void finish(Work, Result, platform::IoError) noexcept = 0;
    virtual void retired(Id) noexcept = 0;
};

// Host drives tick on E and one serial pump per lane (or all in one loop).
// Keep services alive through drain and stop pumps before destruction.
// [confirm] SPEC-002-R-63: 128 descriptors, last 16 reserved for journal;
// payload byte limits are enforced by the injected journal owner.
class Lanes {
public:
    Lanes(const platform::Clock& clock, Services& services) : clock_(clock), services_(services) {}
    [[nodiscard]] Id submit(Request request) noexcept; // zero: rejected, caller retains work
    void deliver(Port& port) noexcept;
    void tick() noexcept;
    bool pump(Lane lane) noexcept;
    void shutdown() noexcept { closing_ = true; }
    bool drained() const noexcept { return count_ == 0; }
private:
    struct Entry {
        Work work{};
        Id order{}, missing{}, journalOrder{};
        Time start{};
        bool active{}, expired{};
    };
    enum class State { idle, ready, done };
    struct Mail {
        std::atomic<State> state{State::idle};
        Work work{};
        Step step{};
        Time started{}, completed{};
    };
    const platform::Clock& clock_;
    Services& services_;
    std::array<Entry, 128> entries_{};
    std::array<Mail, 3> mail_{};
    Id serial_{}, count_{};
    bool closing_{};
    void complete(Entry&, Result, platform::IoError = {}) noexcept;
    bool eligible(const Entry&) const noexcept;
    void advance(Entry&, Step) noexcept;
};
} // namespace jubelle::io
