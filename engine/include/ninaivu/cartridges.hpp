// Ripple, Resonance (§07), Fold, Grain (§08). One sounding cartridge at a time (§11).
#pragma once
#include "dsp.hpp"
#include "history.hpp"
#include "sinc.hpp"
#include "voicing.hpp"
#include <array>
#include <complex>
#include <vector>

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
    // Movement: opposite lags per ear on the later taps, q times Radius, mirrored between the two taps of a pair.
    // 0: the shared-tap code above, unchanged.
    void setSpread(double q) { spread_ = q; }
    const std::array<double, kTaps>& offsets() const { return off_; }
private:
    void offsetTargets(const CartControls& c);
    double spread_ = 0.0;
    std::array<double, kTaps> off_{}, offT_{};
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
    Coefs compute(const CartControls& c, double detuneCents = 0.0) const;
    // Movement: L modes `cents` flat, R modes sharp, same decay and excitation. 0: one shared set of modes.
    void setSpread(double cents) { spread_ = cents; }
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
    Coefs aR_{}, bR_{};              // R modes, only while spread
    double spread_ = 0.0;
    bool split_ = false, ramp2_ = false;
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
    // Movement: the two ears read q times Scale apart, closing to nothing at each turn-round. 0: one shared read.
    void setSpread(double q) { spread_ = q; }
private:
    double F_ = 48000;
    double spread_ = 0.0, prevLag_[2] = {32.0, 32.0};
    bool havePrev_ = false;
    int64_t L_ = 0, age_ = 0;
    double a_ = 0, s_ = 0, depthCurve_ = 0;
    bool pending_ = false;
    double lastSpeed_ = 1.0;
};

// ------------------------------------------------------------------------------------------
// Grain continuity (v0.4.0). Overlapping grains read the same past from different distances; on a held note their phases
// are random against each other and cancel. At launch the new grain may start a few milliseconds earlier or later, where
// its waveform matches a reference (waveform-similarity search, Verhelst and Roelands 1993). Unpitched, the reference is
// the direct echo: every grain in phase with it is in phase with the others and with the Amount blend. Pitched, there is
// no such common phase, so it is the preceding grain. Only past samples are read; the choice is kept for the life of the
// grain. Off for LOOP and the older sounds.
struct GrainAlign {
    enum Mode : uint8_t { Off = 0, Short = 1, Long = 2, LongFull = 3 };   // LongFull: no decimation, the quality reference
    Mode mode = Off;
    enum Ref : uint8_t { Echo = 0, Previous = 1, Either = 2 };              // unpitched reference (Either: echo, then previous)
    Ref ref = Echo;
    bool pitched = true;          // also at a held pitch other than 0 (both grains then run at the same rate)
    double apartMs = 1.0;         // against the preceding grain: not its own spot in the past, that would undo the scatter
    bool level = true;            // see Grain::coherence()
    double minCorr = 0.75, minGain = 0.10, penalty = 0.05, halfCorr = 0.60;
    double floorDb = -60.0, onsetDb = 6.0;
};
struct GrainMotion {
    double pan = 0.0;             // 0: the v0.3.0 pan law; else equal-power balance depth, mirrored in pairs of grains
    bool paired = true;
    double rightLength = 1.0;     // R window length relative to L (splice experiment, bench)
};
// Bench probe of one output sample.
struct GrainProbe { double weight = 0, net[3] = {0, 0, 0}, sum[3] = {0, 0, 0}; };   // L, R, mono

class Grain {
public:
    static constexpr int kPerCohort = 5;   // four in use; the fifth only for a longer R window
    void prepare(double F);
    void setAlign(const GrainAlign& a) { al_ = a; }
    void setMotion(const GrainMotion& m) { mo_ = m; }
    void enableProbe(bool on) { probeOn_ = on; }
    const GrainProbe& probe() const { return probe_; }
    // Share of the sounding window weight held by matched grains, 0..1, smooth like the windows. The cartridge trim and
    // the blend make-up exist because unrelated grains lose level against each other; matched ones do not.
    double coherence() const { return al_.level ? coherent_ : 0.0; }
    // The same, matched to the direct echo.
    double coherenceWithEcho() const { return al_.level ? coherentEcho_ : 0.0; }
    uint64_t alignTried() const { return tried_; }
    uint64_t alignTaken() const { return taken_; }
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
        int R = 4;         // R window length (== L but for the splice experiment)
        uint8_t match = 0; // 0 as drawn, 1 with the preceding grain, 2 with the direct echo
    };
    struct Cohort {
        std::array<G, kPerCohort> g{};
        int L = 4;
        int next = 0;         // slot to reuse
        int64_t nextLaunch = 0;
        XorShift32 rng;
        bool on = false;
        int last = -1;        // slot of the preceding launch
        int run = 0;          // launches in a row at this rate
        double pairV = 0.0;   // pan draw of the first grain of a pair
        bool second = false;
    };
    int roundedLength(double ms) const;
    void launch(Cohort& co, int64_t birth, double pitchSt, double scatter, const SlotHistory* h);
    // true: found, j is the extra distance (it may be 0: the drawn place already fits)
    bool searchOffset(const SlotHistory& h, int64_t n, int64_t dRef, int64_t d, double rate, int life, int apart, int64_t& j);
    void startCohort(Cohort& co, int L, int64_t now, double pitchSt, double scatter, bool prerollZero);
    double cohortOut(Cohort& co, const SlotHistory& h, int64_t now, double& oL, double& oR);
    double cohortOutSplice(Cohort& co, const SlotHistory& h, int64_t now, double& oL, double& oR);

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
    GrainAlign al_{};
    GrainMotion mo_{};
    GrainProbe probe_{};
    bool probeOn_ = false;
    uint64_t tried_ = 0, taken_ = 0;
    double coherent_ = 0.0, coherentEcho_ = 0.0, wMatch_ = 0.0, wEcho_ = 0.0;
    std::vector<float> ref_, cand_, refD_, candD_;   // search scratch, allocated in prepare()
    std::vector<double> sq_;
};

inline constexpr std::array<double, 5> kLoopTrim{1.0, 0.72, 0.84, 0.88, 0.82};

} // namespace nnv
