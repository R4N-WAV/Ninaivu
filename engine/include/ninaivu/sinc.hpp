// Shared immutable 48-tap Kaiser-windowed sinc table (§04.2).
// 65 cutoff levels in [0.28, 1] x 1025 fractional phases x 48 taps, float coefficients made in double.
// Built once per process, off the audio thread, and shared by every instance.
#pragma once
#include "history.hpp"
#include <cmath>
#include <cstdint>
#include <vector>

namespace nnv {

class SincTable {
public:
    static constexpr int kTaps = 48;          // T
    static constexpr int kHalf = kTaps / 2;   // offsets j = 1-T/2 .. T/2  -> -23..24
    static constexpr int kPhases = 1025;
    static constexpr int kLevels = 65;
    static constexpr double kMinCut = 0.28;
    static constexpr double kBeta = 8.6;

    // Thread-safe lazy construction. Call from prepare(), never from process().
    static const SincTable& instance();

    size_t bytes() const { return coef_.size() * sizeof(float); }

    // Cutoff law: c = 1 below |v|=1.001, smoothstep blend to 1/|v| - 5/T over 1.001..1.04, law above.
    static double cutoffForSpeed(double v);

    // Kernel for fractional part mu in [0,1) and cutoff c in [kMinCut,1]. Writes 48 floats,
    // weights for samples i-23 .. i+24 where the read position is i + mu.
    void kernel(double mu, double c, float* out) const;

    // Read one channel at absolute position pos (double) with cutoff c.
    float read(const History& h, int64_t i, double mu, const float* kernel48) const;

    // Direct double-precision kernel (reference oracle for tests).
    static void referenceKernel(double mu, double c, double* out);

private:
    SincTable();
    const float* row(int level, int phase) const {
        return coef_.data() + (static_cast<size_t>(level) * kPhases + static_cast<size_t>(phase)) * kTaps;
    }
    std::vector<float> coef_;
};

// Split a read position r = n - delay into integer base and fraction precisely.
struct ReadPos { int64_t i; double mu; };
inline ReadPos splitPosition(int64_t n, double delay) {
    const double fl = std::floor(delay);
    const double frac = delay - fl;
    int64_t i = n - static_cast<int64_t>(fl);
    double mu = 0.0;
    if (frac > 0.0) { i -= 1; mu = 1.0 - frac; }
    return {i, mu};
}

} // namespace nnv
