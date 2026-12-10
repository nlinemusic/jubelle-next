// jubelle_core: shared machinery of the persistent containers
// (jubelle/core/persistent_vector.h, jubelle/core/persistent_map.h).
// T-M01-02; SPEC-001-R-182 to R-185, SPEC-002-R-16, R-25, R-27, R-32, R-78,
// R-179.
//
// Nodes are immutable once constructed and shared between versions by
// reference counting (SPEC-002-R-25). The count is atomic:
// - an increment is relaxed: the incrementing thread already holds a counted
//   reference to the node, or to a parent that holds one (SPEC-002-R-179
//   item 3);
// - a decrement is a release operation, and the thread that brings the count
//   to zero executes an acquire fence before destroying the node (the
//   standard pattern, SPEC-002-R-179 item 3). This makes every write that
//   built a node, and every read of it by any holder, happen before its
//   destruction.
// Nodes form a tree (path copying never creates cycles, SPEC-002-R-25), and a
// subtree whose last reference is dropped is freed iteratively with a bounded
// explicit stack, never by recursion (SPEC-002-R-27), because the trees have
// a fixed maximum depth.
//
// Allocation failure in a container operation is reported as a Result
// (memory.E-NOMEM), never as an exception crossing the module (SPEC-002-R-78,
// R-182); the container the operation was applied to is unchanged and no
// memory is leaked.
#pragma once

#include "jubelle/core/result.h"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <new>

#if defined(__SANITIZE_THREAD__)
#define JUBELLE_PERSISTENT_TSAN 1
#elif defined(__has_feature)
#if __has_feature(thread_sanitizer)
#define JUBELLE_PERSISTENT_TSAN 1
#endif
#endif
#ifndef JUBELLE_PERSISTENT_TSAN
#define JUBELLE_PERSISTENT_TSAN 0
#endif

namespace jubelle::core {

// Process-wide statistics of the persistent-container nodes that are alive,
// for accounting (SPEC-002-R-32), leak tests and benchmarks. Statistics only:
// no decision depends on them (relaxed counters, SPEC-002-R-16).
struct PersistentStats {
    std::int64_t live_nodes = 0;
    std::int64_t live_bytes = 0;
    std::int64_t allocated_nodes_total = 0; // nodes ever allocated (monotonic)
    std::int64_t allocated_bytes_total = 0; // bytes ever allocated (monotonic)
};
PersistentStats persistent_stats() noexcept;

namespace persistent_detail {

// Allocation of node storage, with statistics. allocate() reports failure by
// std::bad_alloc, which never leaves the container's public functions.
void* allocate_node(std::size_t bytes);
void free_node(void* p, std::size_t bytes) noexcept;

// Failure-injection point "persistent node allocation" (SPEC-002-R-90): when
// armed with n >= 0 on a thread, the (n+1)-th following node allocation on
// that thread fails with std::bad_alloc and the point disarms itself; n < 0
// disarms it. Per thread, so tests running on other threads are unaffected.
// [confirm] SPEC-002-R-90: injection points are "compiled only into Test
// builds"; there is no Test flavour yet, so this point is compiled into the
// builds with contract-check level 2 or higher (Debug and Sanitizer) and is
// absent from Release builds, where arming it has no effect.
bool allocation_failure_injection_available() noexcept;
void inject_allocation_failure_after(std::int64_t allocations) noexcept;

// The error of a failed container operation: memory.E-NOMEM for allocation
// failure, internal.E-CONTRACT for any other exception raised by an element
// type's copy (SPEC-002-R-182).
// [confirm] SPEC-002-R-182: the engine's single internal unwinding failure
// type is not defined yet; until it is, every exception other than
// std::bad_alloc raised by an element's copy is reported as
// internal.E-CONTRACT.
Error allocation_failure(StaticText operation) noexcept;
Error element_copy_failure(StaticText operation) noexcept;
Error precondition_failure(StaticText operation) noexcept;
Error overflow_failure(StaticText operation) noexcept;

// The reference count at the start of every node.
class RefCount {
public:
    RefCount() noexcept = default;
    RefCount(const RefCount&) = delete;
    RefCount& operator=(const RefCount&) = delete;

    // The holder already owns a reference (SPEC-002-R-179 item 3).
    void retain() noexcept { count_.fetch_add(1, std::memory_order_relaxed); }

    // Returns true when this call dropped the last reference; the caller then
    // owns the node exclusively and must destroy it.
    bool release() noexcept {
#if JUBELLE_PERSISTENT_TSAN
        // ThreadSanitizer does not model stand-alone fences, so under it the
        // decrement itself is acquire-release, which orders at least as
        // strongly as the release decrement plus acquire fence below.
        return count_.fetch_sub(1, std::memory_order_acq_rel) == 1;
#else
        if (count_.fetch_sub(1, std::memory_order_release) == 1) {
            std::atomic_thread_fence(std::memory_order_acquire);
            return true;
        }
        return false;
#endif
    }

    // Diagnostic only (tests): the count at the moment of reading.
    std::uint32_t load_for_diagnostics() const noexcept { return count_.load(std::memory_order_relaxed); }

private:
    std::atomic<std::uint32_t> count_{1};
};

// The explicit stack used to free a subtree iteratively. Its capacity covers
// the deepest tree either container can build (at most 14 levels of at most
// 32 children; a level holds at most 31 pending siblings).
inline constexpr std::size_t release_stack_capacity = 512;

constexpr std::size_t round_up(std::size_t n, std::size_t alignment) noexcept {
    return (n + alignment - 1) / alignment * alignment;
}

} // namespace persistent_detail
} // namespace jubelle::core
