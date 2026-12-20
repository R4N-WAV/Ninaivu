// Small mathematical primitives. Header-only, no allocation, no platform dependencies.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace nnv {

inline constexpr double kPi = 3.14159265358979323846;
inline constexpr double kTwoPi = 2.0 * kPi;

inline double clampd(double x, double lo, double hi) { return x < lo ? lo : (x > hi ? hi : x); }
inline double smoothstep01(double u) {
    u = clampd(u, 0.0, 1.0);
    return u * u * (3.0 - 2.0 * u);
}
inline double lerp(double a, double b, double t) { return a + t * (b - a); }
// Raised cosine 0..1 over u in [0,1].
inline double raisedCos(double u) { return 0.5 - 0.5 * std::cos(kPi * clampd(u, 0.0, 1.0)); }
inline double sinc(double t) {
    if (t == 0.0) return 1.0;
    const double r = std::nearbyint(t);
    if (r == t) return 0.0; // exact integers: exact zeros (keeps integral reads exact)
    return std::sin(kPi * t) / (kPi * t);
}
// Modified Bessel function of the first kind, order 0 (power series, double).
inline double besselI0(double x) {
    double sum = 1.0, term = 1.0;
    const double q = 0.25 * x * x;
    for (int k = 1; k < 200; ++k) {
        term *= q / (static_cast<double>(k) * k);
        sum += term;
        if (term < sum * 1e-17) break;
    }
    return sum;
}
inline double wrapTwoPi(double p) {
    if (p >= kTwoPi || p < 0.0) p -= kTwoPi * std::floor(p / kTwoPi);
    if (p >= kTwoPi) p = 0.0;
    return p;
}
inline double wrapPi(double p) {
    p = std::fmod(p + kPi, kTwoPi);
    if (p < 0.0) p += kTwoPi;
    return p - kPi;
}
inline double dbToGain(double db) { return std::pow(10.0, db / 20.0); }

// Sample-rate independent one-pole smoother (§03.2). Snaps when the error is tiny.
struct Smoother {
    double value = 0.0, target = 0.0, coef = 1.0, snap = 1e-7;
    void setTau(double tauSeconds, double rate) {
        coef = (tauSeconds > 0.0) ? 1.0 - std::exp(-1.0 / (rate * tauSeconds)) : 1.0;
    }
    void reset(double v) { value = target = v; }
    bool settled() const { return value == target; }
    double tick() {
        if (value != target) {
            value += coef * (target - value);
            if (std::fabs(target - value) < snap) value = target;
        }
        return value;
    }
};

// Asymmetric one-pole envelope follower.
struct EnvFollower {
    double att = 0.0, rel = 0.0, e = 0.0;
    void setTimes(double attackS, double releaseS, double rate) {
        att = std::exp(-1.0 / (rate * attackS));
        rel = std::exp(-1.0 / (rate * releaseS));
    }
    double tick(double x) {
        const double c = (x > e) ? att : rel;
        e = c * e + (1.0 - c) * x;
        return e;
    }
};

// §08.2 fixed 32-bit xorshift generator: <<13, >>17, <<5.
struct XorShift32 {
    uint32_t s = 0x4E494E41u;
    uint32_t next() {
        s ^= s << 13;
        s ^= s >> 17;
        s ^= s << 5;
        return s;
    }
    double uniform01() { return static_cast<double>(next()) / 4294967296.0; }
    double signedUnit() { return 2.0 * uniform01() - 1.0; }
};

// §05.3 first-order bilinear section: k = tan(pi f / F), y = (b0 x + b1 xPrev - (k-1) yPrev)/(1+k).
struct FirstOrder {
    double xPrev = 0.0, yPrev = 0.0;
    void reset() { xPrev = yPrev = 0.0; }
    static double kFor(double f, double rate) {
        f = std::min(f, 0.49 * rate);
        return std::tan(kPi * f / rate);
    }
    double lowpass(double x, double k) {
        const double y = (k * x + k * xPrev - (k - 1.0) * yPrev) / (1.0 + k);
        xPrev = x;
        yPrev = y;
        return y;
    }
    double highpass(double x, double k) {
        const double y = (x - xPrev - (k - 1.0) * yPrev) / (1.0 + k);
        xPrev = x;
        yPrev = y;
        return y;
    }
};

// Linked soft knee (§06.1): unchanged below thr, asymptote thr+span above.
inline double kneeScale(double peak, double thr, double span) {
    if (peak <= thr) return 1.0;
    return (thr + span * std::tanh((peak - thr) / span)) / peak;
}

// Scoped flush-to-zero / denormals-are-zero. Restores the host FP environment.
class ScopedDenormals {
public:
    ScopedDenormals() noexcept;
    ~ScopedDenormals() noexcept;
    ScopedDenormals(const ScopedDenormals&) = delete;
    ScopedDenormals& operator=(const ScopedDenormals&) = delete;
private:
    unsigned int saved_ = 0;
};

} // namespace nnv
