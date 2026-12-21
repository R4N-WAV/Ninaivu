// Pitch cartridge (§09, §10): stereo-linked peak-region phase vocoder with deadline-sliced jobs.
// Fixed frame grid; analysis frame at start s contributes output from s+P, P = N + H.
#pragma once
#include "fft.hpp"
#include <array>
#include <cstdint>
#include <vector>

namespace nnv {

struct PitchDiagnostics {
    uint64_t frames = 0;
    uint64_t overruns = 0;       // deadline misses (engineering failure)
    uint64_t clampHits = 0;      // formant gain clamp hits
    uint64_t transients = 0;
    uint64_t phaseResets = 0;
    int lastPeaks = 0;
    int64_t worstSlackSamples = 1 << 30; // min remaining samples at job completion
};

class PitchShifter {
public:
    static constexpr int kMaxPeaks = 128;

    void prepare(double F);
    void reset();
    // One sample of early-read input; shift in semitones (incl. fine), formant 0..1.
    void tick(double eL, double eR, double shiftSt, double formant, double& oL, double& oR);

    int N() const { return N_; }
    int H() const { return H_; }
    int M() const { return M_; }
    int P() const { return N_ + H_; }
    int64_t clock() const { return t_; }
    const PitchDiagnostics& diag() const { return diag_; }
    // Diagnostics: identity spectrum (bypass all spectral processing).
    void setIdentity(bool on) { identity_ = on; }
    void setTransientBlend(bool on) { transientBlend_ = on; }
    int64_t workUnitsPerFrame() const { return totalUnits_; }
    int quotaPerSample() const { return quota_; }
    size_t bytes() const;

private:
    enum Stage : int { kWindow, kPermF, kFftF, kUnpack, kPeaks, kTracks, kEnv, kClear, kScatter,
                       kPack, kPermI, kFftI, kOla, kDone };
    void launch(int64_t frameStart);
    void advance(int64_t units);
    int64_t stageUnits(int st) const;
    void runStage(int st, int64_t from, int64_t to);
    void finishFrame();
    void tracksStage();
    void envelopeAll();
    double envAt(double t) const;

    double F_ = 48000;
    int q_ = 1, N_ = 1536, H_ = 192, M_ = 4096, half_ = 2048;
    double skirtBin_ = 0.0;
    FftPlan plan_;
    std::vector<float> win_;
    // input / output rings
    std::vector<float> inL_, inR_, olaL_, olaR_;
    int inMask_ = 0, olaMask_ = 0;
    int64_t t_ = 0;
    // job state
    int stage_ = kDone;
    int64_t cursor_ = 0;
    int64_t frameStart_ = 0, launchedAt_ = 0;
    double ratio_ = 1.0, formant_ = 0.0;
    int64_t totalUnits_ = 0;
    int quota_ = 0;
    // spectra
    std::vector<float> wRe_, wIm_;
    std::vector<cf> XL_, XR_, PL_, PR_, YL_, YR_;
    std::vector<float> A_, Ap_;
    std::vector<double> envL_, envE_, envS_, envTmp_, prefix_;
    bool envValid_ = false;
    double maxA_ = 0, sumA_ = 0, flux_ = 0, sumA2_ = 0, sumAp2_ = 0, frameEnergy_ = 0;
    bool havePrev_ = false;
    // peaks / tracks
    struct Track { int bin; double omega, psi, delta, mag; int age; float phRe, phIm, conf; double shiftBins; };
    std::array<int, kMaxPeaks> pk_{};
    std::array<float, kMaxPeaks> pkMag_{};
    int npk_ = 0;
    std::array<Track, kMaxPeaks> cur_{}, prev_{};
    int ncur_ = 0, nprev_ = 0;
    std::vector<int16_t> region_;
    // onset / transient
    int transientHop_ = 0, refractory_ = 0;
    bool identity_ = false, transientBlend_ = true;
    PitchDiagnostics diag_{};
};

} // namespace nnv
