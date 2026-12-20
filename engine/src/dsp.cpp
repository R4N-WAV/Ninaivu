#include "ninaivu/dsp.hpp"
#if defined(__SSE__) || defined(_M_X64) || defined(_M_IX86) || defined(__x86_64__)
#include <xmmintrin.h>
#define NNV_HAS_MXCSR 1
#endif

namespace nnv {
ScopedDenormals::ScopedDenormals() noexcept {
#ifdef NNV_HAS_MXCSR
    saved_ = _mm_getcsr();
    _mm_setcsr(saved_ | 0x8040u); // FTZ | DAZ
#endif
}
ScopedDenormals::~ScopedDenormals() noexcept {
#ifdef NNV_HAS_MXCSR
    _mm_setcsr(saved_);
#endif
}
} // namespace nnv
