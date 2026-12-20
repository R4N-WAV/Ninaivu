#include "ninaivu/fft.hpp"
#include "ninaivu/dsp.hpp"

namespace nnv {

void FftPlan::prepare(int M) {
    M_ = M;
    lg_ = 0;
    while ((1 << lg_) < M) ++lg_;
    tw_.resize(static_cast<size_t>(M / 2));
    for (int k = 0; k < M / 2; ++k) {
        const double a = -kTwoPi * k / M;
        tw_[static_cast<size_t>(k)] = cf(static_cast<float>(std::cos(a)), static_cast<float>(std::sin(a)));
    }
    swaps_.clear();
    for (int i = 0; i < M; ++i) {
        int r = 0;
        for (int b = 0; b < lg_; ++b)
            if (i & (1 << b)) r |= 1 << (lg_ - 1 - b);
        if (r > i) swaps_.emplace_back(i, r);
    }
}

void FftPlan::permute(cf* x, int from, int to) const {
    for (int s = from; s < to; ++s) std::swap(x[swaps_[static_cast<size_t>(s)].first], x[swaps_[static_cast<size_t>(s)].second]);
}

void FftPlan::butterfly(cf* x, int64_t from, int64_t to) const {
    const int64_t halfM = M_ / 2;
    int64_t b = from;
    while (b < to) {
        const int s = static_cast<int>(b / halfM);          // stage 0..lg-1
        const int64_t idx = b % halfM;
        const int half = 1 << s;
        const int twStep = M_ >> (s + 1);
        // run contiguous butterflies of this stage until 'to' or stage end
        const int64_t stageEnd = std::min<int64_t>(to, (s + 1) * halfM);
        for (int64_t q = idx; q < idx + (stageEnd - b); ++q) {
            const int64_t block = q >> s;
            const int k = static_cast<int>(q & (half - 1));
            const int64_t i = (block << (s + 1)) + k;
            const int64_t j = i + half;
            const cf w = tw_[static_cast<size_t>(k * twStep)];
            const cf xj = x[j];
            const cf t(w.real() * xj.real() - w.imag() * xj.imag(), w.real() * xj.imag() + w.imag() * xj.real());
            const cf xi = x[i];
            x[j] = cf(xi.real() - t.real(), xi.imag() - t.imag());
            x[i] = cf(xi.real() + t.real(), xi.imag() + t.imag());
        }
        b = stageEnd;
    }
}

} // namespace nnv
