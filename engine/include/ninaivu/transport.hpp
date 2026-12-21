// Tape transport (§04.1): bounded first-order retiming law per head plus subtle embedded drift.
#pragma once
#include "dsp.hpp"

namespace nnv {

struct HeadState {
    double base = 0.0;   // controller output in samples (no drift)
    double D = 0.0;      // actual delay incl. drift, samples
    double prevD = 0.0;
    double speed = 1.0;  // 1 - dD
};

class Transport {
public:
    void prepare(double rate) {
        F_ = rate;
        gap_ = 0.5 * F_ * 0.016;
        dphi1_ = kTwoPi * 0.63 / F_;
        dphi2_ = kTwoPi * 5.71 / F_;
        s1d_ = std::sin(dphi1_); c1d_ = std::cos(dphi1_);
        s2d_ = std::sin(dphi2_); c2d_ = std::cos(dphi2_);
        resync();
    }
    // Hard (re)initialization at target (session restore, reset). Phases restart deterministically.
    void reset(double targetL, double targetR) {
        phi1_ = 0.0;
        phi2_ = kPi / 3.0;
        resync();
        for (int c = 0; c < 2; ++c) {
            const double t = c == 0 ? targetL : targetR;
            h_[c].base = t;
            h_[c].D = h_[c].prevD = t + drift();
            h_[c].speed = 1.0;
        }
    }
    void setDriftScale(double s) { driftScale_ = s; } // diagnostic only: 0, 1, 2

    // Advance one sample toward the targets (in samples). Returns actual delays.
    void tick(double targetL, double targetR) {
        const double dr = drift();
        for (int c = 0; c < 2; ++c) {
            HeadState& h = h_[c];
            const double target = c == 0 ? targetL : targetR;
            const double err = target - h.base;
            if (err != 0.0) {
                h.base += 0.5 * std::tanh(err / gap_);
                if (std::fabs(target - h.base) < 1e-6) h.base = target;
            }
            h.prevD = h.D;
            h.D = h.base + dr;
            h.speed = 1.0 - (h.D - h.prevD);
        }
        phi1_ = wrapTwoPi(phi1_ + dphi1_);
        phi2_ = wrapTwoPi(phi2_ + dphi2_);
        // sin(phi) by phasor rotation; exact recomputation every 4096 samples bounds the drift error
        if (++rot_ >= 4096) resync();
        else {
            const double s1 = s1_ * c1d_ + c1_ * s1d_, c1 = c1_ * c1d_ - s1_ * s1d_;
            const double s2 = s2_ * c2d_ + c2_ * s2d_, c2 = c2_ * c2d_ - s2_ * s2d_;
            s1_ = s1; c1_ = c1; s2_ = s2; c2_ = c2;
        }
    }
    const HeadState& head(int c) const { return h_[c]; }
    bool settled(double targetL, double targetR) const {
        return h_[0].base == targetL && h_[1].base == targetR;
    }

private:
    void resync() {
        rot_ = 0;
        s1_ = std::sin(phi1_); c1_ = std::cos(phi1_);
        s2_ = std::sin(phi2_); c2_ = std::cos(phi2_);
    }
    double drift() const {
        if (driftScale_ == 0.0) return 0.0;
        return driftScale_ * F_ * (0.000038 * s1_ + 0.000004 * s2_);
    }
    double s1_ = 0, c1_ = 1, s2_ = 0, c2_ = 1, s1d_ = 0, c1d_ = 1, s2d_ = 0, c2d_ = 1;
    int rot_ = 0;
    double F_ = 48000.0, gap_ = 384.0, dphi1_ = 0.0, dphi2_ = 0.0;
    double phi1_ = 0.0, phi2_ = kPi / 3.0;
    double driftScale_ = 1.0;
    HeadState h_[2];
};

} // namespace nnv
