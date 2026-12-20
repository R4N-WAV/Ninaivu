#include "ninaivu/sinc.hpp"
#include "ninaivu/dsp.hpp"
#include <mutex>

namespace nnv {

void SincTable::referenceKernel(double mu, double c, double* out) {
    double sum = 0.0;
    for (int t = 0; t < kTaps; ++t) {
        const int j = t - (kHalf - 1); // -23..24
        const double z = j - mu;
        const double r = 2.0 * z / kTaps;
        const double w = besselI0(kBeta * std::sqrt(std::max(0.0, 1.0 - r * r)));
        out[t] = sinc(c * z) * w;
        sum += out[t];
    }
    for (int t = 0; t < kTaps; ++t) out[t] /= sum;
}

SincTable::SincTable() {
    coef_.resize(static_cast<size_t>(kLevels) * kPhases * kTaps);
    double tmp[kTaps];
    for (int l = 0; l < kLevels; ++l) {
        const double c = kMinCut + (1.0 - kMinCut) * l / (kLevels - 1);
        for (int p = 0; p < kPhases; ++p) {
            referenceKernel(static_cast<double>(p) / (kPhases - 1), c, tmp);
            float* dst = coef_.data() + (static_cast<size_t>(l) * kPhases + p) * kTaps;
            for (int t = 0; t < kTaps; ++t) dst[t] = static_cast<float>(tmp[t]);
        }
    }
}

const SincTable& SincTable::instance() {
    static const SincTable table; // C++11 thread-safe static init, first call from prepare()
    return table;
}

double SincTable::cutoffForSpeed(double v) {
    const double a = std::fabs(v);
    if (a <= 1.001) return 1.0;
    const double law = std::max(kMinCut, 1.0 / a - 5.0 / kTaps);
    if (a >= 1.04) return law;
    const double t = smoothstep01((a - 1.001) / (1.04 - 1.001));
    return 1.0 + t * (law - 1.0);
}

void SincTable::kernel(double mu, double c, float* out) const {
    const double pf = mu * (kPhases - 1);
    int p0 = static_cast<int>(pf);
    if (p0 >= kPhases - 1) p0 = kPhases - 2;
    const float fp = static_cast<float>(pf - p0);
    if (c >= 1.0) {
        const float* a = row(kLevels - 1, p0);
        const float* b = a + kTaps;
        if (fp == 0.0f) {
            for (int t = 0; t < kTaps; ++t) out[t] = a[t];
        } else {
            for (int t = 0; t < kTaps; ++t) out[t] = a[t] + fp * (b[t] - a[t]);
        }
        return;
    }
    const double lf = (std::max(c, kMinCut) - kMinCut) / (1.0 - kMinCut) * (kLevels - 1);
    int l0 = static_cast<int>(lf);
    if (l0 >= kLevels - 1) l0 = kLevels - 2;
    const float fl = static_cast<float>(lf - l0);
    const float* a0 = row(l0, p0);
    const float* a1 = a0 + kTaps;
    const float* b0 = row(l0 + 1, p0);
    const float* b1 = b0 + kTaps;
    for (int t = 0; t < kTaps; ++t) {
        const float lo = a0[t] + fp * (a1[t] - a0[t]);
        const float hi = b0[t] + fp * (b1[t] - b0[t]);
        out[t] = lo + fl * (hi - lo);
    }
}

float SincTable::read(const History& h, int64_t i, double mu, const float* k) const {
    float tmp[kTaps];
    const int64_t start = i - (kHalf - 1);
    const float* s = h.span(start, kTaps);
    if (!s) { h.gather(start, kTaps, tmp); s = tmp; }
    float acc = 0.0f;
    for (int t = 0; t < kTaps; ++t) acc += k[t] * s[t];
    (void)mu;
    return acc;
}

} // namespace nnv
