// jubelle_platform: threads, names, context tags, priorities (SPEC-002-R-10, R-11, R-149).
// [confirm] SPEC-002-R-11: the Windows and macOS priority code is untested; the macOS audio
// workgroup join and the exact real-time policy numbers belong to SPEC-070 and are not done here.
#include "jubelle/platform/thread.h"

#include <future>
#include <utility>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <avrt.h>
#else
#include <pthread.h>
#include <sched.h>
#if defined(__APPLE__)
#include <mach/mach.h>
#include <mach/mach_time.h>
#include <mach/thread_policy.h>
#else
#include <sys/resource.h>
#include <sys/syscall.h>
#include <unistd.h>
#endif
#endif

namespace jubelle::platform {
namespace {
thread_local Context t_context = Context::none;
} // namespace

Context current_context() noexcept { return t_context; }
void set_current_context(Context c) noexcept { t_context = c; }

#if defined(_WIN32)
namespace {
[[maybe_unused]] void set_name(const std::string& name) {
    // SetThreadDescription (Windows 10 1607+):
    // https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-setthreaddescription
    std::wstring w(name.begin(), name.end()); // names are ASCII (jn-W3)
    ::SetThreadDescription(::GetCurrentThread(), w.c_str());
}
} // namespace

PriorityOutcome set_current_thread_priority(ThreadPriority p) noexcept {
    // SetThreadPriority: https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-setthreadpriority
    int level = THREAD_PRIORITY_NORMAL;
    switch (p) {
    case ThreadPriority::audio_realtime: level = THREAD_PRIORITY_NORMAL; break; // MMCSS raises it
    case ThreadPriority::interactive:
    case ThreadPriority::normal: level = THREAD_PRIORITY_NORMAL; break;
    case ThreadPriority::below_normal: level = THREAD_PRIORITY_BELOW_NORMAL; break;
    case ThreadPriority::utility: level = THREAD_PRIORITY_BELOW_NORMAL; break; // [confirm] not LOWEST
    }
    if (!::SetThreadPriority(::GetCurrentThread(), level)) return PriorityOutcome::not_permitted;
    if (p == ThreadPriority::audio_realtime) {
        // MMCSS "Pro Audio" task: https://learn.microsoft.com/en-us/windows/win32/procthread/multimedia-class-scheduler-service
        // (AvSetMmThreadCharacteristicsW, link avrt.lib)
        DWORD index = 0;
        if (!::AvSetMmThreadCharacteristicsW(L"Pro Audio", &index)) return PriorityOutcome::not_permitted;
    }
    return PriorityOutcome::applied;
}
std::string current_thread_name() {
    PWSTR w = nullptr;
    std::string out;
    if (SUCCEEDED(::GetThreadDescription(::GetCurrentThread(), &w)) && w) {
        for (const wchar_t* c = w; *c; ++c) out.push_back(static_cast<char>(*c));
        ::LocalFree(w);
    }
    return out;
}
#elif defined(__APPLE__)
namespace {
[[maybe_unused]] void set_name(const std::string& name) { ::pthread_setname_np(name.c_str()); } // names the calling thread
} // namespace

PriorityOutcome set_current_thread_priority(ThreadPriority p) noexcept {
    // QoS classes (SPEC-002-R-11): pthread_set_qos_class_self_np, Apple pthread/qos.h.
    qos_class_t qos = QOS_CLASS_DEFAULT;
    int rel = 0;
    switch (p) {
    case ThreadPriority::audio_realtime: {
        // Real-time policy: thread_policy_set(THREAD_TIME_CONSTRAINT_POLICY), Apple Kernel Programming Guide.
        // [confirm] SPEC-002-R-11 / SPEC-070: period and computation values are placeholders for a 128-frame
        // block at 48 kHz (about 2.7 ms period).
        mach_timebase_info_data_t tb{};
        ::mach_timebase_info(&tb);
        auto to_abs = [&](double ns) { return static_cast<uint32_t>(ns * tb.denom / tb.numer); };
        thread_time_constraint_policy_data_t pol{};
        pol.period = to_abs(2'700'000.0);
        pol.computation = to_abs(1'000'000.0);
        pol.constraint = to_abs(2'000'000.0);
        pol.preemptible = 1;
        kern_return_t kr = ::thread_policy_set(::mach_thread_self(), THREAD_TIME_CONSTRAINT_POLICY,
                                               reinterpret_cast<thread_policy_t>(&pol),
                                               THREAD_TIME_CONSTRAINT_POLICY_COUNT);
        return kr == KERN_SUCCESS ? PriorityOutcome::applied : PriorityOutcome::not_permitted;
    }
    case ThreadPriority::interactive: qos = QOS_CLASS_USER_INTERACTIVE; break;
    case ThreadPriority::normal: qos = QOS_CLASS_USER_INITIATED; break;
    case ThreadPriority::below_normal: qos = QOS_CLASS_USER_INITIATED; rel = -1; break;
    case ThreadPriority::utility: qos = QOS_CLASS_UTILITY; break;
    }
    return ::pthread_set_qos_class_self_np(qos, rel) == 0 ? PriorityOutcome::applied : PriorityOutcome::not_permitted;
}
std::string current_thread_name() {
    char buf[64] = {};
    ::pthread_getname_np(::pthread_self(), buf, sizeof buf);
    return buf;
}
#else
namespace {
[[maybe_unused]] void set_name(const std::string& name) {
    // Linux limits a thread name to 15 characters plus the terminator (pthread_setname_np(3)).
    ::pthread_setname_np(::pthread_self(), name.substr(0, 15).c_str());
}
} // namespace

PriorityOutcome set_current_thread_priority(ThreadPriority p) noexcept {
    // Linux (CI and tests only): nice values per thread, and SCHED_FIFO for the audio class
    // when the process is allowed to. Raising above normal is not attempted.
    if (p == ThreadPriority::audio_realtime) {
        sched_param sp{};
        sp.sched_priority = 10;
        return ::pthread_setschedparam(::pthread_self(), SCHED_FIFO, &sp) == 0 ? PriorityOutcome::applied
                                                                             : PriorityOutcome::not_permitted;
    }
    int nice = 0;
    if (p == ThreadPriority::below_normal) nice = 5;
    if (p == ThreadPriority::utility) nice = 10;
    if (nice == 0) return PriorityOutcome::applied;
    const auto tid = static_cast<id_t>(::syscall(SYS_gettid));
    return ::setpriority(PRIO_PROCESS, tid, nice) == 0 ? PriorityOutcome::applied : PriorityOutcome::not_permitted;
}
std::string current_thread_name() {
    char buf[32] = {};
    ::pthread_getname_np(::pthread_self(), buf, sizeof buf);
    return buf;
}
#endif

IoResult<Thread> Thread::start(ThreadOptions options, std::function<void()> body) {
#if defined(JUBELLE_SINGLE_THREAD) && JUBELLE_SINGLE_THREAD
    (void)options; (void)body;
    return IoError{IoErrc::not_supported, 0}; // R-149: no threads in this mode
#else
    std::promise<PriorityOutcome> ready;
    auto fut = ready.get_future();
    Thread t;
    t.t_ = std::thread([opts = std::move(options), fn = std::move(body), &ready]() mutable {
        set_name(opts.name);
        set_current_context(opts.context);
        ready.set_value(set_current_thread_priority(opts.priority));
        fn();
    });
    t.outcome_ = fut.get();
    return t;
#endif
}

} // namespace jubelle::platform
