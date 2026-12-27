// The heap counter of the model performance tests (T-M01-12; SPEC-001-R-190,
// R-194; SPEC-900 PB-113, PB-119): this executable's replaceable global
// allocation functions count the bytes requested and the number of
// allocations. Each block carries a header holding its size, so the count is
// exact on every platform (the bytes asked for, not the allocator's
// rounding). Not compiled into sanitizer builds, which bring their own
// allocator: there heap_counting_active() is false.
#include "perf_support.h"

#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <new>

namespace {

std::atomic<std::int64_t> g_live{0};
std::atomic<std::int64_t> g_count{0};

} // namespace

namespace jm_perf {

HeapCounts heap_counts() noexcept {
    return HeapCounts{g_live.load(std::memory_order_relaxed), g_count.load(std::memory_order_relaxed)};
}

#if !JUBELLE_SANITIZER_BUILD
bool heap_counting_active() noexcept { return true; }
#else
bool heap_counting_active() noexcept { return false; }
#endif

} // namespace jm_perf

#if !JUBELLE_SANITIZER_BUILD

namespace {

// The header before each block: the requested size and the offset from the
// start of the underlying allocation.
struct alignas(alignof(std::max_align_t)) Header {
    std::size_t size;
    std::size_t offset;
};

void* counted_alloc(std::size_t size, std::size_t align) noexcept {
    if (align < alignof(Header)) {
        align = alignof(Header);
    }
    const std::size_t front = (sizeof(Header) + align - 1) / align * align;
    void* raw = std::malloc(front + size + align);
    if (raw == nullptr) {
        return nullptr;
    }
    auto base = reinterpret_cast<std::uintptr_t>(raw);
    std::uintptr_t user = (base + front + align - 1) / align * align;
    auto* h = reinterpret_cast<Header*>(user - sizeof(Header));
    h->size = size;
    h->offset = static_cast<std::size_t>(user - base);
    g_live.fetch_add(static_cast<std::int64_t>(size), std::memory_order_relaxed);
    g_count.fetch_add(1, std::memory_order_relaxed);
    return reinterpret_cast<void*>(user);
}

void counted_free(void* p) noexcept {
    if (p == nullptr) {
        return;
    }
    auto user = reinterpret_cast<std::uintptr_t>(p);
    auto* h = reinterpret_cast<Header*>(user - sizeof(Header));
    g_live.fetch_sub(static_cast<std::int64_t>(h->size), std::memory_order_relaxed);
    std::free(reinterpret_cast<void*>(user - h->offset));
}

void* checked(std::size_t size, std::size_t align) {
    if (void* p = counted_alloc(size, align)) {
        return p;
    }
    throw std::bad_alloc();
}

} // namespace

void* operator new(std::size_t size) { return checked(size, 0); }
void* operator new[](std::size_t size) { return checked(size, 0); }
void* operator new(std::size_t size, const std::nothrow_t&) noexcept { return counted_alloc(size, 0); }
void* operator new[](std::size_t size, const std::nothrow_t&) noexcept { return counted_alloc(size, 0); }
void* operator new(std::size_t size, std::align_val_t a) { return checked(size, static_cast<std::size_t>(a)); }
void* operator new[](std::size_t size, std::align_val_t a) { return checked(size, static_cast<std::size_t>(a)); }
void* operator new(std::size_t size, std::align_val_t a, const std::nothrow_t&) noexcept {
    return counted_alloc(size, static_cast<std::size_t>(a));
}
void* operator new[](std::size_t size, std::align_val_t a, const std::nothrow_t&) noexcept {
    return counted_alloc(size, static_cast<std::size_t>(a));
}
void operator delete(void* p) noexcept { counted_free(p); }
void operator delete[](void* p) noexcept { counted_free(p); }
void operator delete(void* p, std::size_t) noexcept { counted_free(p); }
void operator delete[](void* p, std::size_t) noexcept { counted_free(p); }
void operator delete(void* p, const std::nothrow_t&) noexcept { counted_free(p); }
void operator delete[](void* p, const std::nothrow_t&) noexcept { counted_free(p); }
void operator delete(void* p, std::align_val_t) noexcept { counted_free(p); }
void operator delete[](void* p, std::align_val_t) noexcept { counted_free(p); }
void operator delete(void* p, std::size_t, std::align_val_t) noexcept { counted_free(p); }
void operator delete[](void* p, std::size_t, std::align_val_t) noexcept { counted_free(p); }
void operator delete(void* p, std::align_val_t, const std::nothrow_t&) noexcept { counted_free(p); }
void operator delete[](void* p, std::align_val_t, const std::nothrow_t&) noexcept { counted_free(p); }

#endif
