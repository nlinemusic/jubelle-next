// jubelle_platform: threads with names, context tags and named priorities
// (SPEC-002-R-09, R-10, R-11, R-12, R-149).
// Only the runtime creates threads, and only through this interface.
// Context: any non-RT.
#pragma once

#include "jubelle/platform/io_result.h"

#include <functional>
#include <string>
#include <thread>

namespace jubelle::platform {

// The execution contexts of SPEC-002-R-01.
enum class Context : std::uint8_t { none, E, W, IO, RT, F, LOG };

// Named priorities (SPEC-002-R-11). The mapping to OS values is private to the
// platform layer.
enum class ThreadPriority : std::uint8_t {
    audio_realtime,  // RT
    interactive,     // E: foreground UI thread; macOS QoS user-interactive
    normal,          // W (macOS user-initiated), journal IO lane
    below_normal,    // W may use it
    utility,         // bulk IO lane and LOG (macOS QoS utility)
};

// How far the requested priority could be applied. An unprivileged process may
// be refused (e.g. Linux real-time classes); that is reported, never fatal.
enum class PriorityOutcome : std::uint8_t { applied, partially_applied, not_permitted, not_supported };

struct ThreadOptions {
    std::string name;           // e.g. "jn-W3", "jn-IO-journal" (R-10); the OS may truncate it
    Context context = Context::none;
    ThreadPriority priority = ThreadPriority::normal;
};

// Context tag of the calling thread (R-10). Threads not created here, and the
// main thread until it calls set_current_context, have Context::none.
Context current_context() noexcept;
// For the thread that adopts a role without being created here (the main thread is E).
void set_current_context(Context c) noexcept;

// Applies a priority to the calling thread. No other code may change priorities (R-11).
PriorityOutcome set_current_thread_priority(ThreadPriority p) noexcept;

// True when this build has no threads (single-threaded mode, R-149).
constexpr bool threads_available() noexcept {
#if defined(JUBELLE_SINGLE_THREAD) && JUBELLE_SINGLE_THREAD
    return false;
#else
    return true;
#endif
}

// A joinable runtime thread.
class Thread {
public:
    Thread() = default;
    Thread(Thread&&) noexcept = default;
    Thread& operator=(Thread&&) noexcept = default;
    ~Thread() { join(); }
    bool joinable() const noexcept { return t_.joinable(); }
    void join() { if (t_.joinable()) t_.join(); }
    PriorityOutcome priority_outcome() const noexcept { return outcome_; }

    // Starts a thread: sets its name, context tag and priority, then runs `body`.
    // Returns after the thread has applied them. In single-threaded builds it
    // returns not_supported and runs nothing (R-149).
    static IoResult<Thread> start(ThreadOptions options, std::function<void()> body);

private:
    std::thread t_;
    PriorityOutcome outcome_ = PriorityOutcome::not_supported;
};

// Name of the calling thread as the OS reports it (for tests and the logger).
std::string current_thread_name();

} // namespace jubelle::platform
