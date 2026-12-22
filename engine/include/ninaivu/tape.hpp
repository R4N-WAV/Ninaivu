// The studio tape voice (§05): 4x oversampled record circuit and playback reproduction.
#pragma once
#include "dsp.hpp"
#include "voicing.hpp"
#include <array>
#include <vector>

namespace nnv {

// Bench / diagnostic variants of the record core (§05.1). Never exposed as product parameters.
enum class RecordModel : uint8_t {
    Full = 0,        // C: emphasis + two-timescale nonlinear core
    Memoryless = 1,  // B: same linear sections, memoryless tanh
    Linear = 2,      // A: emphasis pair with nonlinear and memory components bypassed
    FirPairOnly = 3, // timing diagnostic: interpolation/decimation FIR pair only
};

// Shared immutable oversampling FIR (L=4, 257 taps, cutoff .94/L, Kaiser beta 9, DC sum 1).
struct OversamplingFir {
    static constexpr int kL = 4;
    static constexpr int kTaps = 64 * kL + 1;  // 257
    static constexpr int kCenter = 32 * kL;    // 128 oversampled = 32 base samples
    static constexpr int kPolyLen = 65;        // taps per interpolation polyphase (padded)
    std::array<double, kTaps> h{};
    // Interpolation polyphases, reversed for contiguous history (oldest first), scaled by L.
    alignas(64) std::array<std::array<float, kPolyLen>, kL> poly{};
    // Decimation filter reversed, padded to 260.
    alignas(64) std::array<float, 260> dec{};
    static const OversamplingFir& instance();
private:
    OversamplingFir();
};

class RecordChannel {
public:
    void prepare(double baseRate);
    void reset();
    // One base-rate sample in, one base-rate sample out (64 base samples later in time).
    float tick(float u, double saturation);
    void setModel(RecordModel m) { model_ = m; }
    // nullptr: the v0.1.0 drive law, arithmetic unchanged. Real-time safe.
    void setVoice(const RecordVoice* v) { updated_ = v != nullptr; if (v) voice_ = *v; lastS_ = -1.0; }

    // Inspectable state for tests.
    double envelope() const { return e_; }
    double memory() const { return m_; }

private:
    double coreTick(double u);

    RecordModel model_ = RecordModel::Full;
    double Fh_ = 192000.0;
    double p_ = 0.0, alphaAtt_ = 0.0, alphaRel_ = 0.0, bMem_ = 0.0;
    static constexpr double kA = 0.55;
    // per-sample drive terms
    double g_ = 0.85, c_ = 0.08, invG_ = 1.0 / 0.85, lastS_ = 0.0;
    RecordVoice voice_{};
    bool updated_ = false;
    double q_ = 0.085, q1_ = 0.915;   // memory share and its complement
    // states
    double lp_ = 0.0, e_ = 0.0, m_ = 0.0, prev_ = 0.0, out_ = 0.0;
    // FIR histories (mirrored linear buffers)
    alignas(64) std::array<float, 2 * OversamplingFir::kPolyLen> xin_{};
    int xinPos_ = 0;
    alignas(64) std::array<float, 2 * 260> vos_{};
    int vosPos_ = 0;
    float decOut_ = 0.0f;
};

// Playback reproduction for one channel (§05.3): fixed 15200 Hz LP and 25 Hz HP,
// then the user Low Cut (HP) and High Cut (LP), all first-order, with 8 ms endpoint bypass fades.
class PlaybackChannel {
public:
    void reset() { lpFixed_.reset(); hpFixed_.reset(); hpUser_.reset(); lpUser_.reset(); }
    // kLp/kHp fixed coefficients; kLc/kHc user; wLc/wHc user-filter engagement 0..1.
    double tick(double x, double kLpFix, double kHpFix, double kLc, double wLc, double kHc, double wHc,
                bool fixedEnabled) {
        double y = x;
        if (fixedEnabled) {
            y = lpFixed_.lowpass(y, kLpFix);
            y = hpFixed_.highpass(y, kHpFix);
        }
        const double h = hpUser_.highpass(y, kLc); // always warm
        y = (wLc >= 1.0) ? h : (wLc <= 0.0 ? y : y + wLc * (h - y));
        const double l = lpUser_.lowpass(y, kHc);
        y = (wHc >= 1.0) ? l : (wHc <= 0.0 ? y : y + wHc * (l - y));
        return y;
    }
private:
    FirstOrder lpFixed_, hpFixed_, hpUser_, lpUser_;
};

} // namespace nnv
