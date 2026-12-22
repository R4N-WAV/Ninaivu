// Ripple, Resonance (§07), Fold, Grain (§08). One sounding cartridge at a time (§11).
#pragma once
#include "dsp.hpp"
#include "history.hpp"
#include "sinc.hpp"
#include "voicing.hpp"
#include <array>
#include <complex>

namespace nnv {

// Stereo history of the normal colored read b, written before any cartridge reads it.
struct SlotHistory {
    History L, R;
    void allocate(int frames) { L.allocate(frames); R.allocate(frames); }
    void write(float l, float r) { L.write(l); R.write(r); }
    int64_t now() const { return L.writeIndex() - 1; } // absolute index of the latest written b
    void invalidate() { L.invalidate(); R.invalidate(); }
    void hardReset() { L.hardReset(); R.hardReset(); }
};

// Physical control values for the sounding cartridge (already smoothed in the engine).
struct CartControls {
    double p0 = 0, p1 = 0, p2 = 0; // the three faceplate controls in physical units
};

// ------------------------------------------------------------------------------------------
class Ripple {
public:
    static constexpr int kTaps = 12;
    static constexpr int kUpdate = 16;
    void prepare(double F) { F_ = F; gap_ = 0.5 * F * 0.016; }
    void setLagLaw(double lin, double ex) { lagLin_ = lin; lagRest_ = 1.0 - lin; lagExp_ = ex; }
    void setLegacyLagLaw() { lagLin_ = 0.36; lagRest_ = 0.64; lagExp_ = 1.65; }
    void reset(const CartControls& c);
    void tick(const SlotHistory& h, double bL, double bR, const CartControls& c, double& oL, double& oR);
    // test access
    const std::array<double, kTaps>& weights() const { return w_; }
    const std::array<double, kTaps>& lags() const { return lag_; }
    void targets(const CartControls& c, std::array<double, kTaps>& lag, std::array<double, kTaps>& w,
                 std::array<double, kTaps>& k) const;
private:
    double F_ = 48000, gap_ = 384;
    double lagLin_ = 0.36, lagRest_ = 0.64, lagExp_ = 1.65;
    int count_ = 0;
    std::array<double, kTaps> lag_{}, lagT_{}, w_{}, w0_{}, w1_{}, k_{}, k0_{}, k1_{};
    std::array<FirstOrder, kTaps> lpL_{}, lpR_{};
};

// ------------------------------------------------------------------------------------------
class Resonance {
public:
    static constexpr int kModes = 12;
    static constexpr int kUpdate = 8;
    void prepare(double F) { F_ = F; envRel_ = std::exp(-1.0 / (F * 0.080)); capRise_ = 1.0 / (0.002 * F); }
    void reset(const CartControls& c);
    void tick(double bL, double bR, const CartControls& c, double& oL, double& oR);
    // Pole/endpoint computation (exposed for tests).
    struct Coefs {
        std::array<std::complex<double>, kModes> p{};
        std::array<double, kModes> g{}, v{};
        std::array<bool, kModes> active{};
        std::array<double, kModes> f{}, T{};
    };
    Coefs compute(const CartControls& c) const;
    double kneeEngagements() const { return kneeCount_; }
    // Linear (pre-knee) diagnostic.
    void setKnee(bool on) { knee_ = on; }
    // Updated voice: the linked modal peak may not exceed cap times an input reference that releases with
    // max(refMin, Decay/ln 1000) seconds. cap <= 0: the v0.1.0 behaviour (knee only).
    void setCap(double cap, double refMinS) { cap_ = cap; refMin_ = refMinS; }
    uint64_t capEngagements() const { return capCount_; }
    double inputReference() const { return ref_; }
    double modalPeak() const { return env_; }
private:
    double F_ = 48000;
    int count_ = 0;
    Coefs a_{}, b_{};
    std::array<std::complex<double>, kModes> zL_{}, zR_{};
    double kneeCount_ = 0;
    bool knee_ = true;
    double cap_ = 0.0, refMin_ = 0.25;
    double ref_ = 0.0, refRel_ = 0.0, refRelA_ = 0.0, refRelB_ = 0.0, capGain_ = 1.0, capRise_ = 0.0;
    uint64_t capCount_ = 0;
    double refRelease(const CartControls& c) const { return std::exp(-1.0 / (F_ * std::max(refMin_, c.p1 / std::log(1000.0)))); }
    double env_ = 0.0, envRel_ = 0.0; // linked peak envelope driving the knee gain (decision D-008)
};

// ------------------------------------------------------------------------------------------
class Fold {
public:
    void prepare(double F) { F_ = F; }
    void setDepthCurve(double c) { depthCurve_ = c; }
    void reset();
    void tick(const SlotHistory& h, double bL, double bR, const CartControls& c, double& oL, double& oR);
    // analytic lag shape and speed for tests
    static double shape(double u, double A, double h);
    static double speed(double u, double A, double h);
    bool pending() const { return pending_; }
    double lastSpeed() const { return lastSpeed_; }
    double unityWeight(const CartControls& c) const { return 1.0 - smoothstep01(c.p0 / 100.0 / 0.05); }
private:
    double F_ = 48000;
    int64_t L_ = 0, age_ = 0;
    double a_ = 0, s_ = 0, depthCurve_ = 0;
    bool pending_ = false;
    double lastSpeed_ = 1.0;
};

// ------------------------------------------------------------------------------------------
class Grain {
public:
    static constexpr int kPerCohort = 4;
    void prepare(double F) { F_ = F; }
    // scatter offset law: legacy S*S; updated S*(lin + (1-lin)*S)
    void setScatterLaw(bool updated, double lin) { scatterNew_ = updated; scatterLin_ = lin; }
    void reset(const CartControls& c);
    void tick(const SlotHistory& h, double bL, double bR, const CartControls& c, double& oL, double& oR);
    double unityWeight(const CartControls& c) const;
    // test access
    double lastWeightSum() const { return lastWsum_; }
    bool exchanging() const { return xfLen_ > 0; }
    int cohortLength() const { return co_[active_].L; }
    uint64_t launches() const { return launches_; }
    double maxReadLagFromNow() const { return maxLag_; }
private:
    struct G {
        bool alive = false;
        int64_t birth = 0; // absolute index at which age = 0
        double lag0 = 0, rate = 1, gl = 1, gr = 1;
        int L = 4;
    };
    struct Cohort {
        std::array<G, kPerCohort> g{};
        int L = 4;
        int next = 0;         // slot to reuse
        int64_t nextLaunch = 0;
        XorShift32 rng;
        bool on = false;
    };
    int roundedLength(double ms) const;
    void launch(Cohort& co, int64_t birth, double pitchSt, double scatter);
    void startCohort(Cohort& co, int L, int64_t now, double pitchSt, double scatter, bool prerollZero);
    double cohortOut(Cohort& co, const SlotHistory& h, int64_t now, double& oL, double& oR);

    double F_ = 48000;
    std::array<Cohort, 2> co_{};
    int active_ = 0;
    int64_t xfStart_ = 0, xfLen_ = 0;
    int pendingL_ = 0;
    int64_t stableSince_ = 0;
    double lastWsum_ = 0, maxLag_ = 0;
    bool scatterNew_ = false;
    double scatterLin_ = 0.6;
    uint64_t launches_ = 0;
};

inline constexpr std::array<double, 5> kLoopTrim{1.0, 0.72, 0.84, 0.88, 0.82};

} // namespace nnv
