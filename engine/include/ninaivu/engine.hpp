// NINAIVU standalone engine (§02, §11). Pure C++20, no SDK, GUI, filesystem or platform dependency.
#pragma once
#include "cartridges.hpp"
#include "history.hpp"
#include "params.hpp"
#include "pitch.hpp"
#include "space.hpp"
#include "spatial.hpp"
#include "split.hpp"
#include "studio.hpp"
#include "tape.hpp"
#include "transport.hpp"
#include "voicing.hpp"
#include <array>
#include <cstdint>

namespace nnv {

struct PrepareSpec {
    double rate = 48000.0;
    int maxFrames = 512;   // informational; process() accepts any size without scratch buffers
};

struct Clock {
    double bpm = 120.0;
    bool tempoValid = false;
    bool playing = false;
    int64_t projectSample = 0;
    bool discontinuity = false; // adapter-detected genuine seek
};

// One host automation point in normalized space, offset relative to the block start.
struct ParamPoint {
    int32_t offset;
    uint32_t id;
    double value;
};

enum class ResetReason : uint8_t { Prepare, HostReset, Seek, Preset };

// Bench / diagnostic switches. Never part of the parameter tree (§15.0).
struct DiagnosticConfig {
    RecordModel record = RecordModel::Full;
    bool playbackFixedFilters = true;
    double driftScale = 1.0;       // 0 = movement off, 1 = product, 2 = exaggerated listening check
    bool returnProtection = true;  // energy factor + knee (bench comparison only)
    bool pitchIdentity = false;
    bool pitchTransientBlend = true;
    bool resonanceKnee = true;
    bool userFiltersEnabled = true;
    // v0.4.0 mechanisms, each with its own hard switch (only heard on SoundMode::Space)
    bool split = true, mixLaw = true, grainAlign = true, movement = true;
};

// Values behind the Movement switch, one per cartridge; 0 leaves that cartridge as it is. Only Grain passed; the others
// failed their tests (docs/reports/V0.4.0_REPORT.md) and stay as bench arms.
struct MotionVoice {
    double rippleQ = 0.0;      // share of Radius
    double resCents = 0.0;
    double foldQ = 0.0;        // share of Scale
    double grainPan = 0.7;     // balance depth at Scatter 38 % and above
    bool grainPaired = true;
    double grainRight = 1.0;   // R window length ratio
};

struct Diagnostics {
    uint64_t samples = 0;
    uint64_t nonfiniteInput = 0;
    uint64_t sanitizeClamps = 0;     // wet-path input beyond +-16
    uint64_t feedbackKnee = 0;       // samples where the feedback knee engaged
    uint64_t emergencyWetKnee = 0;   // samples where the audible emergency knee engaged
    uint64_t tailTerminations = 0;   // emergency silent-tail fades (a normal test must have 0)
    uint64_t quarantines = 0;        // nonfinite state events
    uint64_t quietClears = 0;        // natural quiet invalidations (CPU saving)
    uint64_t exchanges = 0;
    uint64_t pitchOverruns = 0;
    uint64_t pitchMinTimeSamples = 0;
    int64_t pitchWorstSlack = 0;
    double maxTapeAbs = 0.0;
    double minEnergyFactor = 1.0;
    bool tempoFallback = false;
    bool syncLimitedL = false, syncLimitedR = false;
    bool pitchMinTime = false;
    bool quiet = false;
    uint32_t lastError = 0;
};

// Read-only display telemetry (target vs actual, flags). Published by the adapter, never by the engine.
struct Telemetry {
    double targetMsL = 0, targetMsR = 0, actualMsL = 0, actualMsR = 0;
    double pitchNominalMs = 0; // effective processed-branch centre time when Pitch is sounding
    int soundingCartridge = -1;
    double exchangeFactor = 0;
    double duckDb = 0;
    bool tempoFallback = false, limitL = false, limitR = false, pitchMinTime = false;
    double splitMs = 0;        // R minus L heard now
    uint8_t splitNote = 0;     // SplitNote
};

// Optional per-sample trace for the non-real-time harness only.
struct TraceRow {
    int64_t n;
    double targetL, targetR, actualL, actualR, speedL, speedR;
    double bL, bR, aL, aR, retPeak, energyFactor, wetL, wetR;
    double pitchFloorMs;
    int sounding;
    double xf;
    bool tempoValid;
};
struct TraceSink {
    virtual ~TraceSink() = default;
    virtual void row(const TraceRow&) = 0;
};

class Engine {
public:
    explicit Engine(SoundMode sound = defaultSound());
    // Sound of engines constructed without an explicit mode. The product never changes it; the test runner does, so
    // the whole regression suite runs on both voices.
    static SoundMode& defaultSound();
    // Not real-time ordered: call before reset(), or use requestSnapshot during playback.
    void setSoundMode(SoundMode m) noexcept { sound_ = m; applySound(); }
    SoundMode soundMode() const { return sound_; }
    void setVoicing(const Voicing& v) { vc_ = v; applySound(); }   // bench only
    const Voicing& voicing() const { return vc_; }
    void setStudioVoice(const StudioVoice& v) { sv_ = v; }          // bench only, before prepare()
    const StudioVoice& studioVoice() const { return sv_; }
    void setGrainAlign(const GrainAlign& a) { ga_ = a; applyPost(true); }     // bench only
    void setMotionVoice(const MotionVoice& m) { mv_ = m; applyPost(true); }   // bench only
    // Audio thread, or before reset(). Glides to the new settings; the tape is not touched. No effect on other sounds.
    void setSpace(const SpaceSettings& s) noexcept;
    const SpaceSettings& space() const { return space_; }
    bool prepare(const PrepareSpec& spec);   // allocate, touch, precompute. Not real-time.
    void reset(ResetReason why) noexcept;    // O(1) tape invalidation, deterministic restart
    // Stereo in-place-safe processing. Points must be sorted by offset (stable). Any frame count >= 0.
    void process(const float* inL, const float* inR, float* outL, float* outR, int frames,
                 const ParamPoint* points, int numPoints, const Clock& clock) noexcept;

    // Non-real-time state access (host edit thread / restore). Values are normalized.
    void setParamNormalized(uint32_t id, double value);       // also snaps smoothing if not prepared
    double paramNormalized(uint32_t id) const;
    void snapControls();                                        // initialize smoothers at targets
    // Preset transaction during playback (§11.2): fade wet down, apply, invalidate, fade back up.
    // Audio-thread call; the adapter hands over a validated, fixed-size snapshot (no allocation).
    void requestSnapshot(const std::array<double, kNumParams>& norm) noexcept { requestSnapshot(norm, sound_, space_); }
    // The sound version travels in the same transaction as the values it belongs to.
    void requestSnapshot(const std::array<double, kNumParams>& norm, SoundMode sound, const SpaceSettings& space = {}) noexcept;
    bool snapshotPending() const { return snapPhase_ != 0; }

    void setDiagnostics(const DiagnosticConfig& d);
    const DiagnosticConfig& diagnosticsConfig() const { return dc_; }
    void setTrace(TraceSink* t) { trace_ = t; }
    const Diagnostics& diagnostics() const { return diag_; }
    Telemetry telemetry() const;
    void enableGrainProbe(bool on) { grain_.enableProbe(on); }                // bench only

    double rate() const { return F_; }
    int pitchP() const { return pitch_.P(); }
    size_t privateBytes() const;
    static size_t sharedBytes();
    bool outputWasSilent() const { return lastBlockSilent_; }
    // Tail declaration in samples (§12.1): ceil(921 F).
    int64_t tailSamples() const { return static_cast<int64_t>(std::ceil(921.0 * F_)); }

    // Exposed internals for white-box tests only.
    const PitchShifter& pitch() const { return pitch_; }
    const Grain& grain() const { return grain_; }
    const Ripple& ripple() const { return ripple_; }
    const Resonance& resonance() const { return resonance_; }
    const Fold& fold() const { return fold_; }
    const Transport& transport() const { return transport_; }

private:
    struct Ramp { double prevVal; int prevOff; int cursor; bool active; };
    void beginBlock(const ParamPoint* pts, int n, int frames);
    void advanceEvents(int i);
    void updateTargets();
    void tickSmoothers();
    double timeTargetMs(int ch, bool& limited) const;
    void processSample(double xL, double xR, double& oL, double& oR);
    void quarantine(uint32_t code);
    void clearWet();
    void applySound() noexcept;
    bool postRoute() const { return routeTo_ == 0.0 && routeW_ == 0.0; }
    double splitWish() const;                 // samples; 0 when the split does not apply
    double splitGuard() const { return 96.0 + (sounding_ == static_cast<int>(Cartridge::Pitch) ? pitch_.P() : 0.0); }
    bool postExtras() const;                  // something Output Only is still sounding
    void applyPost(bool force) noexcept;      // hands Output Only treatments to the cartridges, or takes them back
    void readSplit(SplitPath::Branch&, double cL, double cR, const ReadPos& centre, const float* kernel, double& l, double& r) const;
    void readEarlySplit(int P, double& eL, double& eR);
    void hardSpace() noexcept;
    int desiredCartridge() const;
    void tickSlot();
    void startCartridge(int c, bool cold);
    void runCartridge(double bL, double bR, double& cL, double& cR, int64_t nTape);
    CartControls cartControls(int c) const;
    double unityWeight(int c) const;

    // configuration
    double F_ = 48000.0;
    bool prepared_ = false;
    DiagnosticConfig dc_{};
    SoundMode sound_ = kCurrentSound, snapSound_ = kCurrentSound;
    SpaceSettings space_{}, snapSpace_{};
    GrainAlign ga_{};
    MotionVoice mv_{};
    Voicing vc_{};
    StudioVoice sv_{};
    TraceSink* trace_ = nullptr;

    // controls
    std::array<double, kNumParams> norm_{};
    std::array<Smoother, kNumParams> sm_{};       // physical (or log-physical) smoothed values
    std::array<bool, kNumParams> logDomain_{};
    bool dirty_ = true;
    // event cursors for the current block
    const ParamPoint* pts_ = nullptr;
    int npts_ = 0;
    std::array<int, kNumParams> headIdx_{};
    std::array<Ramp, kNumParams> ramp_{};
    std::array<int, 4096> nextIdx_{};
    std::array<int, kNumParams> activeList_{};
    int nActive_ = 0;
    double bpm_ = 120.0, lastValidBpm_ = 120.0;
    bool tempoFallback_ = true;

    // discrete state
    Mode mode_ = Mode::Single;
    // mode matrices (inject, return), interpolated with a 15 ms raised cosine
    std::array<double, 4> inj_{1, 0, 0, 1}, ret_{1, 0, 0, 1};
    std::array<double, 4> inj0_{1, 0, 0, 1}, ret0_{1, 0, 0, 1}, inj1_{1, 0, 0, 1}, ret1_{1, 0, 0, 1};
    double modeProg_ = 1.0;
    double routeW_ = 0.0, routeFrom_ = 0.0, routeTo_ = 0.0, routeProg_ = 1.0;
    double bypassW_ = 0.0, bypassFrom_ = 0.0, bypassTo_ = 0.0, bypassProg_ = 1.0;
    double lcW_ = 1.0, lcFrom_ = 1.0, lcTo_ = 1.0, lcProg_ = 1.0;
    double hcW_ = 1.0, hcFrom_ = 1.0, hcTo_ = 1.0, hcProg_ = 1.0;
    double inc15_ = 0, inc8_ = 0;

    // signal path
    History tapeL_, tapeR_;
    Transport transport_;
    RecordChannel recL_, recR_;
    RecordStudio recStudio_;
    StudioReturn retStudio_;
    FirstOrder shelfL_, shelfR_;
    double kShelf_ = 0.0, shelfG_ = 0.0;
    PlaybackChannel playL_, playR_, earlyL_, earlyR_;
    // audible split (v0.4.0): its own reads and playback filters; the centred ones above keep feeding the return
    SplitPath split_;
    PlaybackChannel splitL_, splitR_;
    bool retire_ = false;                     // a change to another mode or to IN FEEDBACK waits for the centred echo
    bool postOn_ = false;
    double moveW_ = 0.0, moveGiven_ = -1.0;
    double lawW_ = 0.0, trimG_ = 1.0, trimTo_ = 1.0, kTrim_ = 0.0;
    double mixAt_ = -1.0, lawAt_ = -1.0;
    MixGains mg_{1.0, 0.0};
    double trimDbAt_ = 0.0, trimLinAt_ = 1.0;
    double kLpFix_ = 0, kHpFix_ = 0;
    double lcHz_ = -1, hcHz_ = -1, kLc_ = 0, kHc_ = 0;
    Width width_;
    Ducker ducker_;
    SlotHistory slotHist_;
    Ripple ripple_;
    Resonance resonance_;
    Fold fold_;
    Grain grain_;
    PitchShifter pitch_;
    double prevEarlyL_ = 0, prevEarlyR_ = 0;
    double unitySmooth_ = 0.0;

    // slot exchange (§11.2)
    enum class XState : uint8_t { Idle, FadeOut, Warm, FadeIn, Steady };
    XState xs_ = XState::Idle;
    int sounding_ = -1;
    int warmLeft_ = 0;
    double xf_ = 0.0;
    double incOut_ = 0, incIn_ = 0;
    double kC_ = 1.0;

    // return guard (§06.1)
    EnvFollower eb_, er_;
    double energyF_ = 1.0, efAtt_ = 0, efRel_ = 0;
    // silent tail (§06.1)
    double silentT_ = 0.0;      // seconds since input last exceeded 1e-7
    double holdT_ = 0.0, holdF_ = 0.0;
    int tailPhase_ = 0;         // 0 normal, 1 feedback fading, 2 waiting, 3 wet fading
    double tailGainFb_ = 1.0, tailGainWet_ = 1.0, tailWait_ = 0.0;
    // natural quiet (§12.1)
    int64_t quietCount_ = 0;
    bool quiet_ = false;
    // quarantine / restart fades
    double wetGate_ = 1.0, wetGateInc_ = 0.0;
    double inputGate_ = 1.0;

    Diagnostics diag_{};
    Telemetry tele_{};
    bool lastBlockSilent_ = false;
    bool freshReset_ = true;
    std::array<double, kNumParams> snap_{};
    int snapPhase_ = 0;          // 0 idle, 1 fading down
    double snapGain_ = 1.0; // first block after reset initializes time at target (no glide)
    double lastTargetMsL_ = 0, lastTargetMsR_ = 0;
};

} // namespace nnv
