// Minimal in-house iterative radix-2 complex FFT (float). Plans are built in prepare().
// Supports resumable execution in fixed butterfly slices for deadline scheduling (§10.1).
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
    // Bit-reverse permutation for indices [from, to) of the swap list.
    int swapCount() const { return static_cast<int>(swaps_.size()); }
    void permute(cf* x, int from, int to) const;
    // Butterflies [from, to) in canonical stage order. Forward unscaled transform (e^{-i}).
    void butterfly(cf* x, int64_t from, int64_t to) const;
    // Convenience: full forward transform in one go (tests, oracles).
    void forward(cf* x) const {
        permute(x, 0, swapCount());
        butterfly(x, 0, butterflies());
    }
private:
    int M_ = 0, lg_ = 0;
    std::vector<cf> tw_;
    std::vector<std::pair<int, int>> swaps_;
};

} // namespace nnv
