// Signal analysis helpers for the C++ tests (double precision, deterministic, test-only).
#pragma once
#include <ninaivu/dsp.hpp>
#include <ninaivu/engine.hpp>
#include <ninaivu/fft.hpp>
#include <harness.hpp>
#include <algorithm>
#include <cmath>
#include <complex>
#include <numeric>
#include <vector>

namespace na {
using cd = std::complex<double>;
using nnv::kPi;
using nnv::kTwoPi;

inline int nextPow2(size_t n) { int p = 1; while (static_cast<size_t>(p) < n) p <<= 1; return p; }

// In-place radix-2 FFT (double). Independent of the production float FFT.
inline void fft(std::vector<cd>& a, bool inverse = false) {
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i) {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap(a[i], a[j]);
    }
    for (size_t len = 2; len <= n; len <<= 1) {
        const double ang = (inverse ? 2 : -2) * kPi / static_cast<double>(len);
        const cd wl(std::cos(ang), std::sin(ang));
        for (size_t i = 0; i < n; i += len) {
            cd w(1);
            for (size_t k = 0; k < len / 2; ++k) {
                const cd u = a[i + k], v = a[i + k + len / 2] * w;
                a[i + k] = u + v;
                a[i + k + len / 2] = u - v;
                w *= wl;
            }
        }
    }
    if (inverse) for (auto& x : a) x /= static_cast<double>(n);
}

inline std::vector<cd> spectrum(const std::vector<double>& x, int nfft) {
    std::vector<cd> a(static_cast<size_t>(nfft));
    for (size_t i = 0; i < x.size() && i < a.size(); ++i) a[i] = x[i];
    fft(a);
    return a;
}

// Group delay (samples) of y relative to template t by phase-slope fit over [f0,f1] Hz.
inline double delayByPhaseSlope(const std::vector<double>& y, const std::vector<double>& tmpl, double F, double f0, double f1) {
    const int n = nextPow2(std::max(y.size(), tmpl.size()) * 2);
    auto Y = spectrum(y, n), T = spectrum(tmpl, n);
    std::vector<double> w, ph;
    double prev = 0, acc = 0;
    bool first = true;
    for (int k = 1; k < n / 2; ++k) {
        const double f = k * F / n;
        if (f < f0 || f > f1) continue;
        const double p = std::arg(Y[static_cast<size_t>(k)] / T[static_cast<size_t>(k)]);
        if (first) { acc = p; first = false; }
        else { double d = p - prev; d -= kTwoPi * std::round(d / kTwoPi); acc += d; }
        prev = p;
        w.push_back(kTwoPi * k / n);
        ph.push_back(acc);
    }
    // least squares slope
    const double mw = std::accumulate(w.begin(), w.end(), 0.0) / w.size();
    const double mp = std::accumulate(ph.begin(), ph.end(), 0.0) / ph.size();
    double num = 0, den = 0;
    for (size_t i = 0; i < w.size(); ++i) { num += (w[i] - mw) * (ph[i] - mp); den += (w[i] - mw) * (w[i] - mw); }
    return -num / den;
}

// Frequency of a (mostly) single tone over [a,b) by least-squares fit of unwrapped analytic phase.
inline double toneFrequency(const std::vector<double>& x, size_t a, size_t b, double F) {
    std::vector<double> seg(x.begin() + static_cast<long>(a), x.begin() + static_cast<long>(b));
    const int n = nextPow2(seg.size());
    std::vector<cd> s(static_cast<size_t>(n));
    for (size_t i = 0; i < seg.size(); ++i) s[i] = seg[i];
    fft(s);
    for (int k = 1; k < n / 2; ++k) s[static_cast<size_t>(k)] *= 2.0;
    for (int k = n / 2 + 1; k < n; ++k) s[static_cast<size_t>(k)] = 0.0;
    fft(s, true);
    const size_t m0 = seg.size() / 8, m1 = seg.size() - seg.size() / 8; // avoid edges
    std::vector<double> t, ph;
    double prev = std::arg(s[m0]), acc = prev;
    for (size_t i = m0; i < m1; ++i) {
        const double p = std::arg(s[i]);
        double d = p - prev; d -= kTwoPi * std::round(d / kTwoPi);
        acc += (i == m0) ? 0.0 : d;
        prev = p;
        t.push_back(static_cast<double>(i));
        ph.push_back(acc);
    }
    const double mt = std::accumulate(t.begin(), t.end(), 0.0) / t.size();
    const double mp = std::accumulate(ph.begin(), ph.end(), 0.0) / ph.size();
    double num = 0, den = 0;
    for (size_t i = 0; i < t.size(); ++i) { num += (t[i] - mt) * (ph[i] - mp); den += (t[i] - mt) * (t[i] - mt); }
    return num / den * F / kTwoPi;
}

// Dominant frequency by zero-padded Hann spectrum peak with parabolic interpolation (robust for mixtures).
inline double peakFrequency(const std::vector<double>& x, size_t a, size_t b, double F, double fmin = 20, double fmax = 20000) {
    const size_t L = b - a;
    const int n = nextPow2(L * 8);
    std::vector<cd> s(static_cast<size_t>(n));
    for (size_t i = 0; i < L; ++i) s[i] = x[a + i] * (0.5 - 0.5 * std::cos(kTwoPi * i / L));
    fft(s);
    int best = 1; double bm = 0;
    for (int k = 1; k < n / 2 - 1; ++k) {
        const double f = k * F / n;
        if (f < fmin || f > fmax) continue;
        if (std::abs(s[static_cast<size_t>(k)]) > bm) { bm = std::abs(s[static_cast<size_t>(k)]); best = k; }
    }
    const double l = std::log(std::abs(s[static_cast<size_t>(best - 1)]) + 1e-300), c = std::log(bm + 1e-300), r = std::log(std::abs(s[static_cast<size_t>(best + 1)]) + 1e-300);
    const double off = 0.5 * (l - r) / (l - 2 * c + r);
    return (best + off) * F / n;
}

inline double rms(const std::vector<double>& x, size_t a, size_t b) {
    double s = 0;
    for (size_t i = a; i < b; ++i) s += x[i] * x[i];
    return std::sqrt(s / static_cast<double>(std::max<size_t>(1, b - a)));
}
inline double peakAbs(const std::vector<double>& x, size_t a, size_t b) {
    double m = 0;
    for (size_t i = a; i < b && i < x.size(); ++i) m = std::max(m, std::fabs(x[i]));
    return m;
}
inline double db(double v) { return 20.0 * std::log10(std::max(v, 1e-300)); }
inline double cents(double f, double ref) { return 1200.0 * std::log2(f / ref); }

inline std::vector<double> chan(const std::vector<float>& v) { return std::vector<double>(v.begin(), v.end()); }

// Coherent single-bin amplitude (rectangular window over an integer number of cycles).
inline double binAmplitude(const std::vector<double>& x, size_t a, size_t n, double f, double F) {
    cd acc = 0;
    for (size_t i = 0; i < n; ++i) acc += x[a + i] * std::polar(1.0, -kTwoPi * f * static_cast<double>(i) / F);
    return 2.0 * std::abs(acc) / static_cast<double>(n);
}

// Convenience: fixture with a silent stereo input.
inline nnvtool::Fixture baseFixture(double F, int64_t frames) {
    nnvtool::Fixture fx;
    fx.rate = F;
    fx.frames = frames;
    fx.input.rate = F;
    fx.input.L.assign(static_cast<size_t>(frames), 0.f);
    fx.input.R.assign(static_cast<size_t>(frames), 0.f);
    fx.tempo = {{0, 140.0, true}};
    fx.blocks = {512};
    return fx;
}
inline void setPhys(nnvtool::Fixture& fx, uint32_t id, double v) {
    fx.params.emplace_back(id, nnv::toNormalized(nnv::desc(nnv::paramIndex(id)), v));
}
inline void setIdx(nnvtool::Fixture& fx, uint32_t id, int idx) {
    fx.params.emplace_back(id, static_cast<double>(idx) / nnv::desc(nnv::paramIndex(id)).steps);
}
inline void linearDiag(nnvtool::Fixture& fx) {
    fx.diag.record = nnv::RecordModel::FirPairOnly;
    fx.diag.playbackFixedFilters = false;
    fx.diag.userFiltersEnabled = false;
    fx.diag.driftScale = 0.0;
}
// FIR pair base-rate impulse response (interp + decim, centre 64), from the production coefficients.
std::vector<double> firPairResponse();

} // namespace na
