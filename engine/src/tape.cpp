#include "ninaivu/tape.hpp"
#include "ninaivu/simd.hpp"

namespace nnv {

OversamplingFir::OversamplingFir() {
    // scipy.signal.firwin(257, .94/4, window=('kaiser', 9)) equivalent.
    const double cut = 0.94 / kL;
    const double beta = 9.0;
    const double i0b = besselI0(beta);
    double sum = 0.0;
    for (int n = 0; n < kTaps; ++n) {
        const double m = n - kCenter;
        const double r = 2.0 * n / (kTaps - 1) - 1.0;
        const double w = besselI0(beta * std::sqrt(std::max(0.0, 1.0 - r * r))) / i0b;
        h[static_cast<size_t>(n)] = cut * sinc(cut * m) * w;
        sum += h[static_cast<size_t>(n)];
    }
    for (auto& v : h) v /= sum;
    // Interpolation: u[4n+k] = L * sum_i h[k+4i] x[n-i]. Store reversed: index (kPolyLen-1-i).
    for (int k = 0; k < kL; ++k) {
        for (int i = 0; i < kPolyLen; ++i) {
            const int t = k + kL * i;
            const double c = (t < kTaps) ? kL * h[static_cast<size_t>(t)] : 0.0;
            poly[static_cast<size_t>(k)][static_cast<size_t>(kPolyLen - 1 - i)] = static_cast<float>(c);
        }
    }
    // Decimation: y = sum_j h[j] v[m-j], j=0..256. History window oldest first of length 260.
    dec.fill(0.0f);
    for (int j = 0; j < kTaps; ++j) dec[static_cast<size_t>(259 - j)] = static_cast<float>(h[static_cast<size_t>(j)]);
}

const OversamplingFir& OversamplingFir::instance() {
    static const OversamplingFir fir;
    return fir;
}

void RecordChannel::prepare(double baseRate) {
    (void)OversamplingFir::instance();
    Fh_ = baseRate * OversamplingFir::kL;
    p_ = std::exp(-kTwoPi * 3200.0 / Fh_);
    alphaAtt_ = std::exp(-1.0 / (Fh_ * 0.003));
    alphaRel_ = std::exp(-1.0 / (Fh_ * 0.090));
    bMem_ = std::exp(-1.0 / (Fh_ * 0.000055));
    reset();
}

void RecordChannel::reset() {
    lp_ = e_ = m_ = prev_ = out_ = 0.0;
    xin_.fill(0.0f);
    vos_.fill(0.0f);
    xinPos_ = vosPos_ = 0;
}

inline double RecordChannel::coreTick(double u) {
    double y;
    switch (model_) {
    case RecordModel::FirPairOnly: return u;
    case RecordModel::Linear: {
        lp_ = p_ * lp_ + (1.0 - p_) * u;
        y = (1.0 + kA) * u - kA * lp_;
        break;
    }
    case RecordModel::Memoryless: {
        lp_ = p_ * lp_ + (1.0 - p_) * u;
        const double v = (1.0 + kA) * u - kA * lp_;
        y = std::tanh(g_ * v) * invG_;
        break;
    }
    default: {
        lp_ = p_ * lp_ + (1.0 - p_) * u;
        const double v = (1.0 + kA) * u - kA * lp_;
        const double v2 = v * v;
        const double alpha = (v2 > e_) ? alphaAtt_ : alphaRel_;
        e_ = alpha * e_ + (1.0 - alpha) * v2;
        const double z = g_ * v / std::sqrt(1.0 + c_ * g_ * g_ * e_);
        m_ = bMem_ * m_ + (1.0 - bMem_) * std::tanh(z);
        y = std::tanh(q1_ * z + q_ * m_) * invG_;
        break;
    }
    }
    // De-emphasis (inverse of the pre-emphasis pair).
    out_ = (y - p_ * prev_ + (1.0 + kA) * p_ * out_) / (1.0 + kA * p_);
    prev_ = y;
    return out_;
}

float RecordChannel::tick(float u, double s) {
    const auto& fir = OversamplingFir::instance();
    constexpr int K = OversamplingFir::kPolyLen;
    // drive terms once per base sample, recomputed only when the smoothed drive moves
    if (s != lastS_) {
        lastS_ = s;
        if (updated_) {
            const double S = s + voice_.curve * s * (1.0 - s);
            g_ = 0.85 * std::pow(8.0, S);
            c_ = 0.08 + voice_.loadSlope * s;
            q_ = 0.085 + voice_.memSlope * s;
            q1_ = 1.0 - q_;
        } else {
            g_ = 0.85 * std::pow(8.0, s);
            c_ = 0.08 + 0.25 * s;
            q_ = 0.085;
            q1_ = 0.915;
        }
        invG_ = 1.0 / g_;
    }
    // push base input into mirrored history (oldest..newest = xin_[pos+1 .. pos+K])
    // mirrored ring: write at w and w+K, advance; window oldest..newest = buf[w .. w+K-1]
    xin_[static_cast<size_t>(xinPos_)] = u;
    xin_[static_cast<size_t>(xinPos_ + K)] = u;
    xinPos_ = (xinPos_ + 1) % K;
    const float* hist = xin_.data() + xinPos_;
    constexpr int D = 260;
    for (int k = 0; k < OversamplingFir::kL; ++k) {
        const float acc = dot(fir.poly[static_cast<size_t>(k)].data(), hist, K);
        const double y = coreTick(acc);
        vos_[static_cast<size_t>(vosPos_)] = static_cast<float>(y);
        vos_[static_cast<size_t>(vosPos_ + D)] = static_cast<float>(y);
        vosPos_ = (vosPos_ + 1) % D;
        if (k == 0) {
            // phase 0: decimated output uses v up to os index 4n
            // dec[0..2] are zero padding: the 257 live taps start at index 3
            decOut_ = dot(fir.dec.data() + 3, vos_.data() + vosPos_ + 3, D - 3);
        }
    }
    return decOut_;
}

} // namespace nnv
