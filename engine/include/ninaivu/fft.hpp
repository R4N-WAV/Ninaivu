// Minimal in-house iterative radix-2 complex FFT (float, split real/imaginary arrays).
// Plans are built in prepare(). Execution is resumable in fixed butterfly slices so the Pitch job can
// meet per-sample deadlines (§10.1). Per-stage contiguous twiddles keep inner loops vectorizable.
#pragma once
#include <complex>
#include <cstdint>
#include <vector>

namespace nnv {

using cf = std::complex<float>;

class FftPlan {
public:
    void prepare(int M); // power of two
    int size() const { return M_; }
    int log2Size() const { return lg_; }
    int64_t butterflies() const { return static_cast<int64_t>(M_ / 2) * lg_; }
    int swapCount() const { return static_cast<int>(swapA_.size()); }
    void permute(float* re, float* im, int from, int to) const;
    // Butterflies [from, to) in canonical stage order. Forward unscaled transform (e^{-i}).
    void butterfly(float* re, float* im, int64_t from, int64_t to) const;
    void forward(float* re, float* im) const {
        permute(re, im, 0, swapCount());
        butterfly(re, im, 0, butterflies());
    }
    // Convenience for interleaved complex data (tests).
    void forward(cf* x) const;
private:
    int M_ = 0, lg_ = 0;
    std::vector<float> twRe_, twIm_;   // stage s occupies [2^s - 1, 2^(s+1) - 1)
    std::vector<int> swapA_, swapB_;
};

} // namespace nnv
