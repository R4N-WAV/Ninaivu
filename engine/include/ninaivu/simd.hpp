// Dot products with a fixed 8-lane accumulation order. Plain C++ the compiler maps to SSE2 (x64
// baseline) or wider when enabled; no ISA is assumed. A scalar reference path (strict sequential
// summation) is retained for regression tests (§14.2 "retain a scalar path in tests").
#pragma once
namespace nnv {
namespace detail { inline bool g_scalarReference = false; } // tests only; set before processing
inline void setScalarReference(bool on) { detail::g_scalarReference = on; }

inline float dotScalar(const float* a, const float* b, int n) {
    float acc = 0.0f;
    for (int i = 0; i < n; ++i) acc += a[i] * b[i];
    return acc;
}
inline float dot(const float* __restrict a, const float* __restrict b, int n) {
    if (detail::g_scalarReference) return dotScalar(a, b, n);
    float acc[8] = {0, 0, 0, 0, 0, 0, 0, 0};
    int i = 0;
    for (; i + 8 <= n; i += 8)
        for (int j = 0; j < 8; ++j) acc[j] += a[i + j] * b[i + j];
    float tail = 0.0f;
    for (; i < n; ++i) tail += a[i] * b[i];
    return ((acc[0] + acc[4]) + (acc[1] + acc[5])) + ((acc[2] + acc[6]) + (acc[3] + acc[7])) + tail;
}
} // namespace nnv
