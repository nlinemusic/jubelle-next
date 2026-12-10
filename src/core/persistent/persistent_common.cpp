// jubelle_core: shared machinery of the persistent containers (see
// jubelle/core/persistent_common.h).
#include "jubelle/core/persistent_common.h"

#include <atomic>
#include <new>

namespace jubelle::core {

namespace {
// Relaxed statistics counters (SPEC-002-R-16 allows relaxed ordering for
// counters that no decision depends on).
std::atomic<std::int64_t> g_live_nodes{0};
std::atomic<std::int64_t> g_live_bytes{0};
std::atomic<std::int64_t> g_allocated_nodes{0};
std::atomic<std::int64_t> g_allocated_bytes{0};
#if JUBELLE_CHECK_LEVEL >= 2
#define JUBELLE_PERSISTENT_FAILURE_INJECTION 1
thread_local std::int64_t t_fail_countdown = -1;
#else
#define JUBELLE_PERSISTENT_FAILURE_INJECTION 0
#endif
} // namespace

PersistentStats persistent_stats() noexcept {
    PersistentStats s;
    s.live_nodes = g_live_nodes.load(std::memory_order_relaxed);
    s.live_bytes = g_live_bytes.load(std::memory_order_relaxed);
    s.allocated_nodes_total = g_allocated_nodes.load(std::memory_order_relaxed);
    s.allocated_bytes_total = g_allocated_bytes.load(std::memory_order_relaxed);
    return s;
}

namespace persistent_detail {

bool allocation_failure_injection_available() noexcept {
    return JUBELLE_PERSISTENT_FAILURE_INJECTION != 0;
}

void inject_allocation_failure_after(std::int64_t allocations) noexcept {
#if JUBELLE_PERSISTENT_FAILURE_INJECTION
    t_fail_countdown = allocations < 0 ? -1 : allocations;
#else
    static_cast<void>(allocations);
#endif
}

void* allocate_node(std::size_t bytes) {
#if JUBELLE_PERSISTENT_FAILURE_INJECTION
    if (t_fail_countdown >= 0) {
        if (t_fail_countdown == 0) {
            t_fail_countdown = -1;
            throw std::bad_alloc();
        }
        --t_fail_countdown;
    }
#endif
    // [confirm] SPEC-002-R-31: nodes SHOULD come from per-document size-class
    // pools; until the runtime provides them, the default allocator is used
    // (which R-31 requires to work in any case).
    void* p = ::operator new(bytes);
    const auto signed_bytes = static_cast<std::int64_t>(bytes);
    g_live_nodes.fetch_add(1, std::memory_order_relaxed);
    g_live_bytes.fetch_add(signed_bytes, std::memory_order_relaxed);
    g_allocated_nodes.fetch_add(1, std::memory_order_relaxed);
    g_allocated_bytes.fetch_add(signed_bytes, std::memory_order_relaxed);
    return p;
}

void free_node(void* p, std::size_t bytes) noexcept {
    g_live_nodes.fetch_sub(1, std::memory_order_relaxed);
    g_live_bytes.fetch_sub(static_cast<std::int64_t>(bytes), std::memory_order_relaxed);
    ::operator delete(p);
}

namespace {
Error with_operation(ErrorCode code, StaticText operation) noexcept {
    Error e(code);
    e.add_context(ContextKind::operation, operation);
    return e;
}
} // namespace

Error allocation_failure(StaticText operation) noexcept {
    return with_operation(ErrorCode::memory_nomem, operation);
}

Error element_copy_failure(StaticText operation) noexcept {
    return with_operation(ErrorCode::internal_contract, operation);
}

Error precondition_failure(StaticText operation) noexcept {
    return with_operation(ErrorCode::model_precondition, operation);
}

Error overflow_failure(StaticText operation) noexcept {
    return with_operation(ErrorCode::model_overflow, operation);
}

} // namespace persistent_detail
} // namespace jubelle::core
