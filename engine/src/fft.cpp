#include "ninaivu/fft.hpp"
#include "ninaivu/dsp.hpp"
#include <algorithm>

namespace nnv {

void FftPlan::prepare(int M) {
    M_ = M;
    lg_ = 0;
    while ((1 << lg_) < M) ++lg_;
    twRe_.assign(static_cast<size_t>(M), 0.0f);
    twIm_.assign(static_cast<size_t>(M), 0.0f);
    for (int s = 0; s < lg_; ++s) {
        const int half = 1 << s;
        for (int k = 0; k < half; ++k) {
            const double a = -kPi * k / half;
            twRe_[static_cast<size_t>(half - 1 + k)] = static_cast<float>(std::cos(a));
            twIm_[static_cast<size_t>(half - 1 + k)] = static_cast<float>(std::sin(a));
        }
    }
    swapA_.clear();
    swapB_.clear();
    for (int i = 0; i < M; ++i) {
        int r = 0;
        for (int b = 0; b < lg_; ++b)
            if (i & (1 << b)) r |= 1 << (lg_ - 1 - b);
        if (r > i) { swapA_.push_back(i); swapB_.push_back(r); }
    }
}

void FftPlan::permute(float* re, float* im, int from, int to) const {
    for (int s = from; s < to; ++s) {
        const int a = swapA_[static_cast<size_t>(s)], b = swapB_[static_cast<size_t>(s)];
        std::swap(re[a], re[b]);
        std::swap(im[a], im[b]);
    }
}

void FftPlan::butterfly(float* __restrict re, float* __restrict im, int64_t from, int64_t to) const {
    const int64_t halfM = M_ / 2;
    int64_t b = from;
    while (b < to) {
        const int s = static_cast<int>(b / halfM);
        const int half = 1 << s;
        const int64_t idx = b - s * halfM;
        int64_t block = idx >> s;
        int k0 = static_cast<int>(idx & (half - 1));
        const float* wr = twRe_.data() + (half - 1);
        const float* wi = twIm_.data() + (half - 1);
        const int64_t stageEnd = std::min<int64_t>(to, (s + 1) * halfM);
        while (b < stageEnd) {
            const int k1 = static_cast<int>(std::min<int64_t>(half, k0 + (stageEnd - b)));
            float* xr = re + (block << (s + 1));
            float* xi = im + (block << (s + 1));
            float* yr = xr + half;
            float* yi = xi + half;
            for (int k = k0; k < k1; ++k) {
                const float tr = wr[k] * yr[k] - wi[k] * yi[k];
                const float ti = wr[k] * yi[k] + wi[k] * yr[k];
                yr[k] = xr[k] - tr;
                yi[k] = xi[k] - ti;
                xr[k] = xr[k] + tr;
                xi[k] = xi[k] + ti;
            }
            b += k1 - k0;
            k0 = 0;
            ++block;
        }
    }
}

void FftPlan::forward(cf* x) const {
    std::vector<float> re(static_cast<size_t>(M_)), im(static_cast<size_t>(M_));
    for (int i = 0; i < M_; ++i) { re[static_cast<size_t>(i)] = x[i].real(); im[static_cast<size_t>(i)] = x[i].imag(); }
    forward(re.data(), im.data());
    for (int i = 0; i < M_; ++i) x[i] = cf(re[static_cast<size_t>(i)], im[static_cast<size_t>(i)]);
}

} // namespace nnv
