// Counts heap allocations while armed (wrapped around Engine::process in T16 and other tests).
#include "test.hpp"
#include <atomic>
#include <cstdlib>
#include <new>
static std::atomic<bool> g_armed{false};
static std::atomic<long long> g_count{0};
namespace nt {
void armAllocations(bool on) { if (on) g_count = 0; g_armed = on; }
long long allocationsWhileArmed() { return g_count.load(); }
}
void* operator new(std::size_t n) { if (g_armed) ++g_count; if (void* p = std::malloc(n ? n : 1)) return p; throw std::bad_alloc(); }
void* operator new[](std::size_t n) { if (g_armed) ++g_count; if (void* p = std::malloc(n ? n : 1)) return p; throw std::bad_alloc(); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete[](void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
void operator delete[](void* p, std::size_t) noexcept { std::free(p); }
void* operator new(std::size_t n, const std::nothrow_t&) noexcept { if (g_armed) ++g_count; return std::malloc(n ? n : 1); }
void* operator new[](std::size_t n, const std::nothrow_t&) noexcept { if (g_armed) ++g_count; return std::malloc(n ? n : 1); }
void operator delete(void* p, const std::nothrow_t&) noexcept { std::free(p); }
void operator delete[](void* p, const std::nothrow_t&) noexcept { std::free(p); }
