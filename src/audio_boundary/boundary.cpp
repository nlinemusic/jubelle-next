#include "boundary.h"
#include <cfenv>
#if defined(__x86_64__) || defined(_M_X64)
#include <xmmintrin.h>
#endif

namespace jubelle::audio {
namespace {
// RT-safe. Audio computations on x64 use SSE. Also restore x87 via fenv.
#if defined(__x86_64__) || defined(_M_X64)
constexpr unsigned flush = 0x8040U;
unsigned control() noexcept { return _mm_getcsr(); }
void set(unsigned value) noexcept { _mm_setcsr(value); }
#elif defined(__aarch64__)
constexpr unsigned flush = 1U << 24;
unsigned control() noexcept {
    unsigned long long value;
    asm volatile("mrs %0, fpcr" : "=r"(value));
    return static_cast<unsigned>(value);
}
void set(unsigned value) noexcept {
    asm volatile("msr fpcr, %0" : : "r"(static_cast<unsigned long long>(value)) : "memory");
}
#else
constexpr unsigned flush = 0;
unsigned control() noexcept { return 0; }
void set(unsigned) noexcept {}
#endif
}
AudioScope::AudioScope() noexcept : previous(control()) {
    std::fegetenv(&environment);
    std::fesetenv(FE_DFL_ENV);
    set(control() | flush);
}
AudioScope::~AudioScope() noexcept {
    std::fesetenv(&environment);
    set(previous);
}
bool environmentMatches(bool audio) noexcept {
    return std::fegetround() == FE_TONEAREST && (control() & flush) == (audio ? flush : 0U);
}
void beginJob() noexcept {
    assert(environmentMatches(false));
    std::fesetenv(FE_DFL_ENV);
    set(control() & ~flush);
}
}
