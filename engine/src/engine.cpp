#include "ninaivu/engine.hpp"
#include <algorithm>
#include <cmath>

namespace nnv {

namespace {
constexpr int kMaxPoints = 4096;
inline bool finite(double x) { return std::isfinite(x); }
const int iBypass = paramIndex(kBypass), iMode = paramIndex(kMode), iSource = paramIndex(kTimeSource),
          iTimeL = paramIndex(kTimeL), iTimeR = paramIndex(kTimeR), iDivL = paramIndex(kDivisionL),
          iDivR = paramIndex(kDivisionR), iNudge = paramIndex(kNudge), iFb = paramIndex(kFeedback),
          iSat = paramIndex(kSaturation), iLc = paramIndex(kLowCut), iHc = paramIndex(kHighCut),
          iWidth = paramIndex(kWidth), iDuck = paramIndex(kDucking), iMix = paramIndex(kMix),
          iProc = paramIndex(kProcessorOn), iCart = paramIndex(kCartridge), iAmt = paramIndex(kAmount),
          iRoute = paramIndex(kRoute);
} // namespace

SoundMode& Engine::defaultSound() {
    static SoundMode m = kCurrentSound;
    return m;
}

Engine::Engine(SoundMode sound) : sound_(sound), snapSound_(sound) {
    ga_.mode = GrainAlign::Long;
    for (int i = 0; i < kNumParams; ++i) {
        const auto& d = desc(i);
        norm_[static_cast<size_t>(i)] = defaultNormalized(d);
        logDomain_[static_cast<size_t>(i)] = d.domain == Domain::Geometric && d.tauSeconds > 0.0;
    }
}

size_t Engine::sharedBytes() { return SincTable::instance().bytes() + sizeof(OversamplingFir) + RecordStudio::tableBytes(); }

size_t Engine::privateBytes() const {
    return tapeL_.bytes() + tapeR_.bytes() + slotHist_.L.bytes() + slotHist_.R.bytes() + pitch_.bytes() + sizeof(*this);
}

bool Engine::prepare(const PrepareSpec& spec) {
    if (!(spec.rate >= 44100.0 && spec.rate <= 192000.0)) return false;
    F_ = spec.rate;
    (void)SincTable::instance();
    (void)OversamplingFir::instance();
    const int C = static_cast<int>(std::ceil(4.01 * F_)) + 128;
    tapeL_.allocate(C);
    tapeR_.allocate(C);
    slotHist_.allocate(static_cast<int>(std::ceil(0.55 * F_)) + 128);
    transport_.prepare(F_);
    split_.prepare(F_, std::min(4.0 * F_, static_cast<double>(C) - 64.0));
    kTrim_ = std::exp(-1.0 / (0.010 * F_));
    transport_.setDriftScale(dc_.driftScale);
    recL_.prepare(F_);
    recR_.prepare(F_);
    recL_.setModel(dc_.record);
    recR_.setModel(dc_.record);
    recStudio_.prepare(F_, sv_);
    recStudio_.setModel(dc_.record);
    retStudio_.prepare(F_, sv_.loop, std::min(vc_.playbackLpHz, 0.43 * F_));
    kShelf_ = FirstOrder::kFor(sv_.shelfHz, F_);
    shelfG_ = dbToGain(sv_.shelfDb) - 1.0;
    kHpFix_ = FirstOrder::kFor(25.0, F_);
    width_.prepare(F_);
    ducker_.prepare(F_);
    ripple_.prepare(F_);
    resonance_.prepare(F_);
    fold_.prepare(F_);
    grain_.prepare(F_);
    pitch_.prepare(F_);
    pitch_.setIdentity(dc_.pitchIdentity);
    pitch_.setTransientBlend(dc_.pitchTransientBlend);
    resonance_.setKnee(dc_.resonanceKnee);
    eb_.setTimes(0.005, 0.180, F_);
    er_.setTimes(0.005, 0.180, F_);
    efAtt_ = std::exp(-1.0 / (F_ * 0.002));
    efRel_ = std::exp(-1.0 / (F_ * 0.200));
    inc15_ = 1.0 / (0.015 * F_);
    inc8_ = 1.0 / (0.008 * F_);
    incOut_ = 1.0 / (0.012 * F_);
    incIn_ = 1.0 / (0.018 * F_);
    for (int i = 0; i < kNumParams; ++i) {
        const auto& d = desc(i);
        auto& s = sm_[static_cast<size_t>(i)];
        s.setTau(d.tauSeconds, F_);
        const double range = logDomain_[static_cast<size_t>(i)] ? std::log(d.hi / d.lo) : (d.hi - d.lo);
        s.snap = 1e-7 * range;
    }
    applySound();
    prepared_ = true;
    reset(ResetReason::Prepare);
    return true;
}

void Engine::applySound() noexcept {
    const bool up = updatedCartridges(sound_);
    recL_.setVoice(up ? &vc_.record : nullptr);
    recR_.setVoice(up ? &vc_.record : nullptr);
    if (up) ripple_.setLagLaw(vc_.rippleLagLin, vc_.rippleLagExp);
    else ripple_.setLegacyLagLaw();
    resonance_.setCap(up ? vc_.resonanceCap : 0.0, vc_.resonanceRefMin);
    fold_.setDepthCurve(up ? vc_.foldDepthCurve : 0.0);
    grain_.setScatterLaw(up, vc_.grainScatterLin);
    kLpFix_ = FirstOrder::kFor(up ? std::min(vc_.playbackLpHz, 0.43 * F_) : 15200.0, F_);
}

void Engine::setDiagnostics(const DiagnosticConfig& d) {
    dc_ = d;
    transport_.setDriftScale(d.driftScale);
    recL_.setModel(d.record);
    recR_.setModel(d.record);
    recStudio_.setModel(d.record);
    pitch_.setIdentity(d.pitchIdentity);
    pitch_.setTransientBlend(d.pitchTransientBlend);
    resonance_.setKnee(d.resonanceKnee);
    applyPost(true);
}

void Engine::setParamNormalized(uint32_t id, double value) {
    const int i = paramIndex(id);
    if (i < 0 || !finite(value)) return;
    norm_[static_cast<size_t>(i)] = clampd(value, 0.0, 1.0);
    dirty_ = true;
}

double Engine::paramNormalized(uint32_t id) const {
    const int i = paramIndex(id);
    return i < 0 ? 0.0 : norm_[static_cast<size_t>(i)];
}

static double physOrLog(const ParamDesc& d, double u, bool logDomain) {
    const double v = toPhysical(d, u);
    return logDomain ? std::log(v) : v;
}

void Engine::snapControls() {
    for (int i = 0; i < kNumParams; ++i) {
        const auto& d = desc(i);
        sm_[static_cast<size_t>(i)].reset(physOrLog(d, norm_[static_cast<size_t>(i)], logDomain_[static_cast<size_t>(i)]));
    }
    // discrete states directly at restored values
    mode_ = static_cast<Mode>(stepIndex(desc(iMode), norm_[static_cast<size_t>(iMode)]));
    auto setMat = [](Mode m, std::array<double, 4>& inj, std::array<double, 4>& ret) {
        if (m == Mode::PingPong) { inj = {0.5, 0.5, 0.0, 0.0}; ret = {0.0, 1.0, 1.0, 0.0}; }
        else { inj = {1, 0, 0, 1}; ret = {1, 0, 0, 1}; }
    };
    setMat(mode_, inj1_, ret1_);
    inj_ = inj0_ = inj1_;
    ret_ = ret0_ = ret1_;
    modeProg_ = 1.0;
    routeW_ = routeFrom_ = routeTo_ = static_cast<double>(stepIndex(desc(iRoute), norm_[static_cast<size_t>(iRoute)]));
    routeProg_ = 1.0;
    bypassW_ = bypassFrom_ = bypassTo_ = static_cast<double>(stepIndex(desc(iBypass), norm_[static_cast<size_t>(iBypass)]));
    bypassProg_ = 1.0;
    lcW_ = lcFrom_ = lcTo_ = (norm_[static_cast<size_t>(iLc)] <= 0.0) ? 0.0 : 1.0;
    hcW_ = hcFrom_ = hcTo_ = (norm_[static_cast<size_t>(iHc)] >= 1.0) ? 0.0 : 1.0;
    lcProg_ = hcProg_ = 1.0;
    lcHz_ = hcHz_ = -1.0;
    retire_ = false;
    dirty_ = true;
}

// ---- v0.4.0: Output Only treatments and the audible split ----------------------------------------------------------
double Engine::splitWish() const {
    if (sound_ != SoundMode::Space || !dc_.split || retire_ || mode_ != Mode::Single || !postRoute()) return 0.0;
    // whole samples either side, so both ears can use the centred read's kernel: at most .023 ms off, at 44.1 kHz
    return 2.0 * std::nearbyint(space_.splitMs * F_ / 2000.0);
}

bool Engine::postExtras() const {
    return split_.on() || (sounding_ >= 0 && postOn_ && (moveW_ > 0.0 || (sounding_ == static_cast<int>(Cartridge::Grain) && dc_.grainAlign && ga_.mode != GrainAlign::Off)));
}

void Engine::applyPost(bool force) noexcept {
    const bool post = sound_ == SoundMode::Space && postRoute();
    if (!force && post == postOn_ && moveW_ == moveGiven_) return;
    postOn_ = post;
    moveGiven_ = moveW_;
    const double mw = post ? moveW_ : 0.0;
    GrainAlign a = ga_;
    if (!post || !dc_.grainAlign) a.mode = GrainAlign::Off;
    grain_.setAlign(a);
    GrainMotion g;
    if (mw > 0.0) { g.pan = mw * mv_.grainPan; g.paired = mv_.grainPaired; g.rightLength = mv_.grainRight; }
    grain_.setMotion(g);
    ripple_.setSpread(mw * mv_.rippleQ);
    resonance_.setSpread(mw * mv_.resCents);
    fold_.setSpread(mw * mv_.foldQ);
}

void Engine::setSpace(const SpaceSettings& s) noexcept {
    if (!s.valid()) return;
    if (snapPhase_ != 0 && snapSound_ == SoundMode::Space) snapSpace_ = s;   // newer than the pending preset
    if (sound_ == SoundMode::Space) space_ = s;
}

// Histories are empty: the settings hold from the first sample, no glide.
void Engine::hardSpace() noexcept {
    const bool on = sound_ == SoundMode::Space;
    moveW_ = on && dc_.movement && space_.movement ? 1.0 : 0.0;
    applyPost(true);
    lawW_ = on && dc_.mixLaw && space_.calibrated ? 1.0 : 0.0;
    trimG_ = trimTo_ = on && dc_.mixLaw ? dbToGain(space_.trimDb) : 1.0;
    split_.hard(splitWish(), splitGuard());
    splitL_.reset();
    splitR_.reset();
}

// One branch of the split pair, before the playback EQ. cL, cR: the centred read at the same instant, used as it is
// when the branch has no offset.
void Engine::readSplit(SplitPath::Branch& b, double cL, double cR, const ReadPos& centre, const float* kernel, double& l, double& r) const {
    const HeadState* h[2] = {&transport_.head(0), &transport_.head(1)};
    const double span = split_.span(b.req, b.guard, h[0]->D, h[1]->D);
    const auto& T = SincTable::instance();
    float k[SincTable::kTaps];
    // the usual case: the full offset, both heads together, no other motion than the tape's own
    const double half = 0.5 * span;
    if (span == b.req && span > 0.0 && kernel && b.lastSpan == span && half == std::floor(half)) {
        const auto d = static_cast<int64_t>(half);
        l = T.read(tapeL_, centre.i + d, centre.mu, kernel);
        r = T.read(tapeR_, centre.i - d, centre.mu, kernel);
        b.prev[0] = h[0]->D - 64.0 - half;
        b.prev[1] = h[1]->D - 64.0 + half;
        return;
    }
    b.lastSpan = b.fresh ? span : (span == b.req ? span : -1.0);
    for (int e = 0; e < 2; ++e) {
        const double side = (e == 0 ? -0.5 : 0.5) * span, age = h[e]->D - 64.0 + side;
        const double v = b.fresh ? h[e]->speed : 1.0 - (age - b.prev[e]);
        b.prev[e] = age;
        double& out = e == 0 ? l : r;
        if (span <= 0.0) { out = e == 0 ? cL : cR; continue; }
        const ReadPos p = splitPosition(tapeL_.writeIndex(), age);
        T.kernel(p.mu, SincTable::cutoffForSpeed(v), k);
        out = T.read(e == 0 ? tapeL_ : tapeR_, p.i, p.mu, k);
    }
    b.fresh = false;
}

// The same pair for Pitch, which reads P samples ahead. eL, eR come in as the centred early reads.
void Engine::readEarlySplit(int P, double& eL, double& eR) {
    const HeadState* h[2] = {&transport_.head(0), &transport_.head(1)};
    const auto& T = SincTable::instance();
    float k[SincTable::kTaps];
    double out[2] = {eL, eR};
    const int branches = split_.fading() ? 2 : 1;
    for (int n = 0; n < branches; ++n) {
        SplitPath::Branch& b = n == 0 ? split_.current() : split_.next();
        const double span = split_.span(b.req, 96.0 + P, h[0]->D, h[1]->D);
        for (int e = 0; e < 2; ++e) {
            const double age = std::max(h[e]->D - 64.0 - P, 32.0) + (e == 0 ? -0.5 : 0.5) * span;
            const double v = b.freshEarly ? 1.0 : 1.0 - (age - b.prevEarly[e]);
            b.prevEarly[e] = age;
            double x = e == 0 ? eL : eR;
            if (span > 0.0) {
                const ReadPos p = splitPosition(tapeL_.writeIndex(), age);
                T.kernel(p.mu, SincTable::cutoffForSpeed(v), k);
                x = T.read(e == 0 ? tapeL_ : tapeR_, p.i, p.mu, k);
            }
            if (n == 0) out[e] = x;
            else out[e] += split_.weight() * (x - out[e]);
        }
        b.freshEarly = false;
    }
    eL = out[0];
    eR = out[1];
}

double Engine::timeTargetMs(int ch, bool& limited) const {
    limited = false;
    const bool dual = mode_ == Mode::Dual;
    const int src = stepIndex(desc(iSource), norm_[static_cast<size_t>(iSource)]);
    const bool right = ch == 1 && dual;
    if (src == static_cast<int>(TimeSource::Free)) {
        return toPhysical(desc(right ? iTimeR : iTimeL), norm_[static_cast<size_t>(right ? iTimeR : iTimeL)]);
    }
    const int div = stepIndex(desc(right ? iDivR : iDivL), norm_[static_cast<size_t>(right ? iDivR : iDivL)]);
    const double nudge = toPhysical(desc(iNudge), norm_[static_cast<size_t>(iNudge)]);
    return syncTimeMs(div, bpm_, nudge, &limited);
}

void Engine::reset(ResetReason why) noexcept {
    if (!prepared_) return;
    (void)why;
    snapControls();
    tapeL_.hardReset();
    tapeR_.hardReset();
    slotHist_.hardReset();
    recL_.reset();
    recR_.reset();
    recStudio_.reset(sm_[static_cast<size_t>(iSat)].value / 100.0);
    retStudio_.reset();
    shelfL_.reset();
    shelfR_.reset();
    playL_.reset();
    playR_.reset();
    earlyL_.reset();
    earlyR_.reset();
    width_.reset();
    ducker_.reset();
    bool lim;
    const double tl = timeTargetMs(0, lim) * F_ / 1000.0;
    const double tr = timeTargetMs(1, lim) * F_ / 1000.0;
    transport_.reset(tl, tr);
    eb_.e = er_.e = 0.0;
    energyF_ = 1.0;
    silentT_ = holdT_ = holdF_ = 0.0;
    tailPhase_ = 0;
    tailGainFb_ = tailGainWet_ = 1.0;
    quietCount_ = 0;
    quiet_ = false;
    wetGate_ = 1.0;
    wetGateInc_ = 0.0;
    unitySmooth_ = 0.0;
    prevEarlyL_ = prevEarlyR_ = 0.0;
    // slot: cold start with the selected cartridge already sounding (no warm-up, zero history)
    pitch_.reset();
    sounding_ = -1;
    xs_ = XState::Idle;
    xf_ = 0.0;
    hardSpace();
    const int d = desiredCartridge();
    if (d >= 0) startCartridge(d, true);
    diag_ = Diagnostics{};
    freshReset_ = true;
}

int Engine::desiredCartridge() const {
    if (retire_) return -1;   // the slot fades to the echo itself and restarts centred
    const bool on = stepIndex(desc(iProc), norm_[static_cast<size_t>(iProc)]) != 0;
    if (!on) return -1;
    return stepIndex(desc(iCart), norm_[static_cast<size_t>(iCart)]);
}

CartControls Engine::cartControls(int c) const {
    CartControls k;
    const auto& ids = kCartridgeParams[static_cast<size_t>(c)];
    auto val = [&](ParamId id) {
        const int i = paramIndex(id);
        const double v = sm_[static_cast<size_t>(i)].value;
        return logDomain_[static_cast<size_t>(i)] ? std::exp(v) : v;
    };
    k.p0 = val(ids[0]);
    k.p1 = val(ids[1]);
    k.p2 = val(ids[2]);
    return k;
}

void Engine::startCartridge(int c, bool cold) {
    sounding_ = c;
    slotHist_.invalidate();
    earlyL_.reset();
    earlyR_.reset();
    const CartControls k = cartControls(c);
    switch (static_cast<Cartridge>(c)) {
    case Cartridge::Ripple: ripple_.reset(k); break;
    case Cartridge::Resonance: resonance_.reset(k); break;
    case Cartridge::Fold: fold_.reset(); break;
    case Cartridge::Grain: grain_.reset(k); break;
    case Cartridge::Pitch: pitch_.reset(); break;
    }
    kC_ = kLoopTrim[static_cast<size_t>(c)];
    unitySmooth_ = unityWeight(c) >= 1.0 ? 1.0 : 0.0;
    if (cold) {
        xs_ = XState::Steady;
        xf_ = 1.0;
        warmLeft_ = 0;
        return;
    }
    warmLeft_ = (static_cast<Cartridge>(c) == Cartridge::Pitch) ? pitch_.P() + pitch_.N() : 0;
    xs_ = warmLeft_ > 0 ? XState::Warm : XState::FadeIn;
}

double Engine::unityWeight(int c) const {
    const CartControls k = cartControls(c);
    switch (static_cast<Cartridge>(c)) {
    case Cartridge::Fold: return fold_.unityWeight(k);
    case Cartridge::Grain: return grain_.unityWeight(k);
    case Cartridge::Pitch: return (k.p0 == 0.0 && k.p1 == 0.0) ? 1.0 : 0.0;
    default: return 0.0;
    }
}

void Engine::tickSlot() {
    const int d = desiredCartridge();
    switch (xs_) {
    case XState::Idle:
        if (d >= 0) startCartridge(d, false);
        break;
    case XState::Steady:
    case XState::FadeIn:
        if (sounding_ != d) xs_ = XState::FadeOut;
        break;
    case XState::FadeOut:
        if (sounding_ == d) xs_ = XState::FadeIn; // reverse from the current factor
        break;
    case XState::Warm:
        if (d != sounding_) {
            if (d < 0) { sounding_ = -1; xs_ = XState::Idle; slotHist_.invalidate(); }
            else startCartridge(d, false);
        }
        break;
    }
    switch (xs_) {
    case XState::FadeOut:
        xf_ -= incOut_;
        if (xf_ <= 0.0) {
            xf_ = 0.0;
            sounding_ = -1;
            ++diag_.exchanges;
            slotHist_.invalidate();
            if (d >= 0) startCartridge(d, false);
            else xs_ = XState::Idle;
        }
        break;
    case XState::Warm:
        if (--warmLeft_ <= 0) xs_ = XState::FadeIn;
        break;
    case XState::FadeIn:
        xf_ += incIn_;
        if (xf_ >= 1.0) { xf_ = 1.0; xs_ = XState::Steady; }
        break;
    default: break;
    }
}

// ----------------------------------------------------------------------------------------------
void Engine::beginBlock(const ParamPoint* pts, int n, int frames) {
    pts_ = pts;
    npts_ = std::min(n, kMaxPoints);
    nActive_ = 0;
    if (npts_ <= 0) return;
    std::array<int, kNumParams> tail{};
    headIdx_.fill(-1);
    tail.fill(-1);
    for (int k = 0; k < npts_; ++k) {
        nextIdx_[static_cast<size_t>(k)] = -1;
        const int p = paramIndex(pts[k].id);
        if (p < 0 || !finite(pts[k].value)) continue; // skip invalid IDs, reject NaN
        if (headIdx_[static_cast<size_t>(p)] < 0) headIdx_[static_cast<size_t>(p)] = k;
        else nextIdx_[static_cast<size_t>(tail[static_cast<size_t>(p)])] = k;
        tail[static_cast<size_t>(p)] = k;
    }
    for (int p = 0; p < kNumParams; ++p) {
        if (headIdx_[static_cast<size_t>(p)] < 0) continue;
        if (frames <= 0) { // zero-sample flush: update state without advancing time
            norm_[static_cast<size_t>(p)] = clampd(pts[tail[static_cast<size_t>(p)]].value, 0.0, 1.0);
            dirty_ = true;
            continue;
        }
        ramp_[static_cast<size_t>(p)] = Ramp{norm_[static_cast<size_t>(p)], -1, headIdx_[static_cast<size_t>(p)], true};
        activeList_[static_cast<size_t>(nActive_++)] = p;
    }
}

void Engine::advanceEvents(int i) {
    int w = 0;
    for (int a = 0; a < nActive_; ++a) {
        const int p = activeList_[static_cast<size_t>(a)];
        Ramp& r = ramp_[static_cast<size_t>(p)];
        // coalesce duplicate offsets: last valid wins
        int k = r.cursor;
        auto offOf = [&](int idx) { return std::max(0, pts_[idx].offset); };
        while (nextIdx_[static_cast<size_t>(k)] >= 0 && offOf(nextIdx_[static_cast<size_t>(k)]) == offOf(k)) k = nextIdx_[static_cast<size_t>(k)];
        r.cursor = k;
        const int o = offOf(k);
        const double v = clampd(pts_[k].value, 0.0, 1.0);
        const bool discrete = isDiscrete(desc(p));
        if (i >= o) {
            norm_[static_cast<size_t>(p)] = v;
            r.prevVal = v;
            r.prevOff = o;
            r.cursor = nextIdx_[static_cast<size_t>(k)];
            dirty_ = true;
        } else if (!discrete) {
            norm_[static_cast<size_t>(p)] = r.prevVal + (v - r.prevVal) * static_cast<double>(i - r.prevOff) / static_cast<double>(o - r.prevOff);
            dirty_ = true;
        }
        if (r.cursor >= 0) activeList_[static_cast<size_t>(w++)] = p;
    }
    nActive_ = w;
}

void Engine::updateTargets() {
    dirty_ = false;
    for (int i = 0; i < kNumParams; ++i) {
        const auto& d = desc(i);
        if (d.tauSeconds <= 0.0) continue;
        sm_[static_cast<size_t>(i)].target = physOrLog(d, norm_[static_cast<size_t>(i)], logDomain_[static_cast<size_t>(i)]);
    }
    Mode m = static_cast<Mode>(stepIndex(desc(iMode), norm_[static_cast<size_t>(iMode)]));
    double route = static_cast<double>(stepIndex(desc(iRoute), norm_[static_cast<size_t>(iRoute)]));
    // Another mode, or IN FEEDBACK, is let in only after everything Output Only has been faded out and forgotten
    // (about 30 ms); the values themselves are taken at once.
    retire_ = ((m != Mode::Single && m != mode_ && split_.on()) || (route != 0.0 && routeTo_ == 0.0 && postExtras()));
    if (retire_) { m = mode_; route = routeTo_; }
    if (m != mode_) {
        mode_ = m;
        inj0_ = inj_;
        ret0_ = ret_;
        if (m == Mode::PingPong) { inj1_ = {0.5, 0.5, 0.0, 0.0}; ret1_ = {0.0, 1.0, 1.0, 0.0}; }
        else { inj1_ = {1, 0, 0, 1}; ret1_ = {1, 0, 0, 1}; }
        modeProg_ = 0.0;
    }
    auto retarget = [](double cur, double to, double& from, double& tgt, double& prog) {
        if (to != tgt) { from = cur; tgt = to; prog = 0.0; }
    };
    retarget(routeW_, route, routeFrom_, routeTo_, routeProg_);
    retarget(bypassW_, static_cast<double>(stepIndex(desc(iBypass), norm_[static_cast<size_t>(iBypass)])), bypassFrom_, bypassTo_, bypassProg_);
    retarget(lcW_, norm_[static_cast<size_t>(iLc)] <= 0.0 ? 0.0 : 1.0, lcFrom_, lcTo_, lcProg_);
    retarget(hcW_, norm_[static_cast<size_t>(iHc)] >= 1.0 ? 0.0 : 1.0, hcFrom_, hcTo_, hcProg_);
}

void Engine::tickSmoothers() {
    for (auto& s : sm_) s.tick();
    if (modeProg_ < 1.0) {
        modeProg_ = std::min(1.0, modeProg_ + inc15_);
        const double w = raisedCos(modeProg_);
        for (int k = 0; k < 4; ++k) {
            inj_[static_cast<size_t>(k)] = inj0_[static_cast<size_t>(k)] + w * (inj1_[static_cast<size_t>(k)] - inj0_[static_cast<size_t>(k)]);
            ret_[static_cast<size_t>(k)] = ret0_[static_cast<size_t>(k)] + w * (ret1_[static_cast<size_t>(k)] - ret0_[static_cast<size_t>(k)]);
        }
    }
    auto fade = [](double& w, double from, double to, double& prog, double inc) {
        if (prog < 1.0) {
            prog = std::min(1.0, prog + inc);
            w = (prog >= 1.0) ? to : from + raisedCos(prog) * (to - from);
        }
    };
    fade(routeW_, routeFrom_, routeTo_, routeProg_, inc15_);
    fade(bypassW_, bypassFrom_, bypassTo_, bypassProg_, inc8_);
    fade(lcW_, lcFrom_, lcTo_, lcProg_, inc8_);
    fade(hcW_, hcFrom_, hcTo_, hcProg_, inc8_);
}

void Engine::clearWet() {
    tapeL_.invalidate();
    tapeR_.invalidate();
    slotHist_.invalidate();
    recL_.reset();
    recR_.reset();
    recStudio_.reset(sm_[static_cast<size_t>(iSat)].value / 100.0);
    retStudio_.reset();
    shelfL_.reset();
    shelfR_.reset();
    playL_.reset();
    playR_.reset();
    earlyL_.reset();
    earlyR_.reset();
    width_.reset();
    split_.hard(splitWish(), splitGuard());
    splitL_.reset();
    splitR_.reset();
    eb_.e = er_.e = 0.0;
    energyF_ = 1.0;
    pitch_.reset();
    if (sounding_ >= 0) {
        const CartControls k = cartControls(sounding_);
        switch (static_cast<Cartridge>(sounding_)) {
        case Cartridge::Ripple: ripple_.reset(k); break;
        case Cartridge::Resonance: resonance_.reset(k); break;
        case Cartridge::Fold: fold_.reset(); break;
        case Cartridge::Grain: grain_.reset(k); break;
        case Cartridge::Pitch: break;
        }
    }
}

void Engine::requestSnapshot(const std::array<double, kNumParams>& norm, SoundMode sound, const SpaceSettings& space) noexcept {
    snapSound_ = sound;
    snapSpace_ = (sound == SoundMode::Space && space.valid()) ? space : SpaceSettings{};
    for (int i = 0; i < kNumParams; ++i) {
        const double v = norm[static_cast<size_t>(i)];
        snap_[static_cast<size_t>(i)] = std::isfinite(v) ? clampd(v, 0.0, 1.0) : norm_[static_cast<size_t>(i)];
    }
    snapPhase_ = 1; // coalesces: a newer request replaces the pending one
}

void Engine::quarantine(uint32_t code) {
    ++diag_.quarantines;
    diag_.lastError = code;
    clearWet();
    wetGate_ = 0.0;
    wetGateInc_ = 1.0 / (0.020 * F_); // ramp back after clean reinitialization
}

// ----------------------------------------------------------------------------------------------
void Engine::processSample(double xL, double xR, double& oL, double& oR) {
    if (snapPhase_ == 1) {
        snapGain_ -= 1.0 / (0.010 * F_);
        if (snapGain_ <= 0.0) {
            // apply the validated snapshot, logically invalidate histories, restart the slot cold
            snapGain_ = 0.0;
            norm_ = snap_;
            if (snapSound_ != sound_) { sound_ = snapSound_; applySound(); }
            space_ = snapSpace_;
            snapControls();
            clearWet();
            bool lim;
            transport_.reset(timeTargetMs(0, lim) * F_ / 1000.0, timeTargetMs(1, lim) * F_ / 1000.0);
            sounding_ = -1;
            xs_ = XState::Idle;
            xf_ = 0.0;
            hardSpace();
            const int d = desiredCartridge();
            if (d >= 0) startCartridge(d, true);
            snapPhase_ = 0;
            wetGate_ = 0.0;
            wetGateInc_ = 1.0 / (0.020 * F_);
        }
    }
    tickSmoothers();
    auto phys = [&](int i) {
        const double v = sm_[static_cast<size_t>(i)].value;
        return logDomain_[static_cast<size_t>(i)] ? std::exp(v) : v;
    };
    const double fbk = sm_[static_cast<size_t>(iFb)].value / 100.0;
    const double sat = sm_[static_cast<size_t>(iSat)].value / 100.0;
    const double widthAmt = sm_[static_cast<size_t>(iWidth)].value / 100.0;
    const double duck = sm_[static_cast<size_t>(iDuck)].value / 100.0;
    const double mix = sm_[static_cast<size_t>(iMix)].value / 100.0;
    const double amount = sm_[static_cast<size_t>(iAmt)].value / 100.0;

    // transport targets (per sample, per-block tempo)
    bool limL, limR;
    const double msL = timeTargetMs(0, limL);
    const double msR = timeTargetMs(1, limR);
    lastTargetMsL_ = msL;
    lastTargetMsR_ = msR;
    diag_.syncLimitedL = limL;
    diag_.syncLimitedR = limR;
    transport_.tick(msL * F_ / 1000.0, msR * F_ / 1000.0);

    const bool inputActive = std::fabs(xL) > 1e-7 || std::fabs(xR) > 1e-7;
    const double duckG = ducker_.tick(xL, xR, duck);
    if (retire_ && !split_.on() && sounding_ < 0) { retire_ = false; updateTargets(); }   // the way is clear
    tickSlot();
    const bool spaceSound = sound_ == SoundMode::Space;
    if (spaceSound || postOn_) {
        const double mt = spaceSound && dc_.movement && space_.movement ? 1.0 : 0.0, inc = 1.0 / (0.020 * F_);
        moveW_ = mt > moveW_ ? std::min(mt, moveW_ + inc) : std::max(mt, moveW_ - inc);
        applyPost(false);
    }
    // dry and wet gains: linear on every older sound
    double dryG = 1.0 - mix, wetG = mix;
    if (spaceSound) {
        const double lt = dc_.mixLaw && space_.calibrated ? 1.0 : 0.0, inc = 1.0 / (0.020 * F_);
        lawW_ = lt > lawW_ ? std::min(lt, lawW_ + inc) : std::max(lt, lawW_ - inc);
        trimTo_ = dc_.mixLaw && space_.trimDb != 0.0 ? (space_.trimDb == trimDbAt_ ? trimLinAt_ : (trimDbAt_ = space_.trimDb, trimLinAt_ = dbToGain(space_.trimDb))) : 1.0;
        if (trimG_ != trimTo_) {
            trimG_ = trimTo_ + kTrim_ * (trimG_ - trimTo_);
            if (std::fabs(trimG_ - trimTo_) < 1e-7) trimG_ = trimTo_;
        }
        if (lawW_ > 0.0) {
            if (mix != mixAt_ || lawW_ != lawAt_) {
                mixAt_ = mix;
                lawAt_ = lawW_;
                mg_ = mixGains(mix, true);
                if (lawW_ < 1.0) {
                    const double b = raisedCos(lawW_);
                    mg_ = {dryG + b * (mg_.dry - dryG), wetG + b * (mg_.wet - wetG)};
                }
            }
            dryG = mg_.dry;
            wetG = mg_.wet;
        }
        wetG *= trimG_;
    }

    // gate new input into the wet graph during host bypass
    const double gin = 1.0 - bypassW_;

    if (quiet_) {
        if (inputActive && gin > 0.0) {
            quiet_ = false;
            quietCount_ = 0;
        } else {
            // natural quiet: wet graph is logically empty, dry stays exact
            double outL = xL, outR = xR;
            if (mix > 0.0) { outL = dryG * xL; outR = dryG * xR; }
            if (bypassW_ >= 1.0) { outL = xL; outR = xR; }
            else if (bypassW_ > 0.0) { outL += bypassW_ * (xL - outL); outR += bypassW_ * (xR - outR); }
            oL = outL;
            oR = outR;
            // nothing is on the tape: the split follows without a transition
            if (spaceSound) { split_.hard(splitWish(), splitGuard()); splitL_.reset(); splitR_.reset(); }
            if (xs_ == XState::Warm && warmLeft_ > 0) {}
            return;
        }
    }

    const int64_t n = tapeL_.writeIndex();
    const HeadState& hL = transport_.head(0);
    const HeadState& hR = transport_.head(1);
    const auto& T = SincTable::instance();
    float kl[SincTable::kTaps], kr[SincTable::kTaps];

    // ---- normal read (committed history) and playback EQ
    const ReadPos pl = splitPosition(n, hL.D - 64.0);
    T.kernel(pl.mu, SincTable::cutoffForSpeed(hL.speed), kl);
    double bL = T.read(tapeL_, pl.i, pl.mu, kl);
    double bR;
    if (hR.D == hL.D && hR.speed == hL.speed) {
        bR = T.read(tapeR_, pl.i, pl.mu, kl);
    } else {
        const ReadPos pr = splitPosition(n, hR.D - 64.0);
        T.kernel(pr.mu, SincTable::cutoffForSpeed(hR.speed), kr);
        bR = T.read(tapeR_, pr.i, pr.mu, kr);
    }
    const double rawL = bL, rawR = bR;
    const bool together = hR.D == hL.D && hR.speed == hL.speed;
    if (spaceSound && split_.tick(splitWish(), splitGuard())) { splitL_ = playL_; splitR_ = playR_; }   // starts as an exact copy
    // user cut coefficients (log-smoothed), recomputed only while moving
    const double lcHz = phys(iLc), hcHz = phys(iHc);
    if (lcHz != lcHz_) { lcHz_ = lcHz; kLc_ = FirstOrder::kFor(lcHz, F_); }
    if (hcHz != hcHz_) { hcHz_ = hcHz; kHc_ = FirstOrder::kFor(hcHz, F_); }
    const double wLc = dc_.userFiltersEnabled ? lcW_ : 0.0;
    const double wHc = dc_.userFiltersEnabled ? hcW_ : 0.0;
    bL = playL_.tick(bL, kLpFix_, kHpFix_, kLc_, wLc, kHc_, wHc, dc_.playbackFixedFilters);
    bR = playR_.tick(bR, kLpFix_, kHpFix_, kLc_, wLc, kHc_, wHc, dc_.playbackFixedFilters);

    // ---- the echo for the ear: b itself, or its split pair
    double hearL = bL, hearR = bR;
    const bool apart = split_.on();
    if (apart) {
        double sL, sR;
        const float* shared = together ? kl : nullptr;
        readSplit(split_.current(), rawL, rawR, pl, shared, sL, sR);
        if (split_.fading()) {
            double nL, nR;
            readSplit(split_.next(), rawL, rawR, pl, shared, nL, nR);
            sL += split_.weight() * (nL - sL);
            sR += split_.weight() * (nR - sR);
        }
        hearL = splitL_.tick(sL, kLpFix_, kHpFix_, kLc_, wLc, kHc_, wHc, dc_.playbackFixedFilters);
        hearR = splitR_.tick(sR, kLpFix_, kHpFix_, kLc_, wLc, kHc_, wHc, dc_.playbackFixedFilters);
        const double home = split_.out();
        if (home > 0.0) { hearL += home * (bL - hearL); hearR += home * (bR - hearR); }
    }

    // ---- cartridge slot (from the audible echo; the same thing unless split)
    double cL = hearL, cR = hearR;
    double effAmt = 0.0;
    double unityW = 0.0;
    double pitchFloorMs = 0.0;
    const bool updated = updatedCartridges(sound_);
    const bool studio = studioFamily(sound_);
    const bool studioTone = studio && dc_.record != RecordModel::FirPairOnly;   // the timing diagnostic has no tone stages
    double trim = 1.0, blendGain = 1.0;
    if (sounding_ >= 0) {
        slotHist_.write(static_cast<float>(hearL), static_cast<float>(hearR));
        const CartControls k = cartControls(sounding_);
        switch (static_cast<Cartridge>(sounding_)) {
        case Cartridge::Ripple: ripple_.tick(slotHist_, hearL, hearR, k, cL, cR); break;
        case Cartridge::Resonance: resonance_.tick(hearL, hearR, k, cL, cR); break;
        case Cartridge::Fold: fold_.tick(slotHist_, hearL, hearR, k, cL, cR); unityW = fold_.unityWeight(k); break;
        case Cartridge::Grain: grain_.tick(slotHist_, hearL, hearR, k, cL, cR); unityW = grain_.unityWeight(k); break;
        case Cartridge::Pitch: {
            const int P = pitch_.P();
            const double dEL = std::max(hL.D - 64.0 - P, 32.0);
            const double dER = std::max(hR.D - 64.0 - P, 32.0);
            const double vEL = 1.0 - (dEL - prevEarlyL_), vER = 1.0 - (dER - prevEarlyR_);
            prevEarlyL_ = dEL;
            prevEarlyR_ = dER;
            const ReadPos el = splitPosition(n, dEL);
            T.kernel(el.mu, SincTable::cutoffForSpeed(vEL), kl);
            double eL = T.read(tapeL_, el.i, el.mu, kl);
            const ReadPos er = splitPosition(n, dER);
            T.kernel(er.mu, SincTable::cutoffForSpeed(vER), kr);
            double eR = T.read(tapeR_, er.i, er.mu, kr);
            if (apart) readEarlySplit(P, eL, eR);
            eL = earlyL_.tick(eL, kLpFix_, kHpFix_, kLc_, wLc, kHc_, wHc, dc_.playbackFixedFilters);
            eR = earlyR_.tick(eR, kLpFix_, kHpFix_, kLc_, wLc, kHc_, wHc, dc_.playbackFixedFilters);
            const double st = k.p0 + k.p1 / 100.0;
            if (updated) trim = smoothstep01(std::fabs(st) / 0.5);   // no level step near unison
            double pL, pR;
            pitch_.tick(eL, eR, st, k.p2 / 100.0, pL, pR);
            // exact unison: crossfade to the matched b path over 12 ms
            const double ut = (k.p0 == 0.0 && k.p1 == 0.0) ? 1.0 : 0.0;
            const double inc = 1.0 / (0.012 * F_);
            unitySmooth_ = ut > unitySmooth_ ? std::min(ut, unitySmooth_ + inc) : std::max(ut, unitySmooth_ - inc);
            if (unitySmooth_ >= 1.0) { cL = hearL; cR = hearR; }
            else { cL = pL + unitySmooth_ * (hearL - pL); cR = pR + unitySmooth_ * (hearR - pR); }
            unityW = unitySmooth_;
            const double floorS = P + 96.0;
            pitchFloorMs = std::max(std::max(hL.D, hR.D), floorS) * 1000.0 / F_;
            const bool minTime = hL.D < floorS || hR.D < floorS;
            diag_.pitchMinTime = minTime;
            if (minTime && xs_ != XState::Warm) ++diag_.pitchMinTimeSamples;
            break;
        }
        }
        if (updated) {
            // Updated: Amount opens earlier, f(t) = t + k t(1-t); each cartridge has a loudness trim that fades out
            // towards its exact unity setting.
            if (xs_ != XState::Warm) effAmt = raisedCos(xf_) * (amount + vc_.amountCurve * amount * (1.0 - amount));
            const double away = trim * (1.0 - unityW);   // 0 at the exact unity setting
            const bool grain = sounding_ == static_cast<int>(Cartridge::Grain);
            const double level = vc_.trim[static_cast<size_t>(sounding_)];
            // matched grains (v0.4.0) add up instead of thinning out: they need neither the trim nor the blend make-up
            trim = 1.0 + (level - 1.0) * away * (grain ? 1.0 - grain_.coherence() : 1.0);
            if (effAmt > 0.0 && effAmt < 1.0) {
                const double u = effAmt * (1.0 - effAmt);
                const double p = 1.0 - 2.0 * u * (1.0 - vc_.blendCorr[static_cast<size_t>(sounding_)]) * away * (grain ? 1.0 - grain_.coherenceWithEcho() : 1.0);
                blendGain = 1.0 / std::sqrt(p);
            }
        } else if (xs_ != XState::Warm) {
            effAmt = amount * raisedCos(xf_);
        }
    }
    double aL, aR, rL, rR;
    if (updated) {
        // The trim is for the ear only: the recirculating path takes the untrimmed cartridge, so a loudness correction
        // cannot accumulate from pass to pass.
        aL = blendGain * (hearL + effAmt * (trim * cL - hearL));
        aR = blendGain * (hearR + effAmt * (trim * cR - hearR));
        const double w = routeW_ * effAmt, tr = vc_.separatedReturn ? 1.0 : trim;
        rL = bL + w * (tr * cL - bL);
        rR = bR + w * (tr * cR - bR);
        if (apart) { rL = bL; rR = bR; }   // Output Only: the return is the centred echo, whatever the ear hears
    } else {
        aL = bL + effAmt * (cL - bL);
        aR = bR + effAmt * (cR - bR);
        rL = bL + routeW_ * (aL - bL);
        rR = bR + routeW_ * (aR - bR);
    }

    // ---- return guard and matrix
    if (studioTone) {
        if (retStudio_.enabled()) { rL = retStudio_.tick(0, rL); rR = retStudio_.tick(1, rR); }
        aL += shelfG_ * shelfL_.highpass(aL, kShelf_);   // audible branch only
        aR += shelfG_ * shelfR_.highpass(aR, kShelf_);
    }
    const double w = routeW_ * effAmt;
    const double kCeff = kC_ + unityW * (1.0 - kC_);
    const double gR = (studioTone ? fbk * retStudio_.gain() : fbk) * (1.0 - w + w * kCeff);
    const double Eb = eb_.tick(std::max(bL * bL, bR * bR));
    const double Er = er_.tick(std::max(rL * rL, rR * rR));
    if (dc_.returnProtection) {
        // D-009: the ratio is applied un-interpolated (pack: interpolated from 1 by w). It equals 1 whenever the
        // return carries no more energy than b, so it only engages when a cartridge adds loop energy; the
        // interpolated form leaves a (1-w) floor that lets resonant LOOP gain exceed 1 (stuck notes).
        const double ratio = std::min(1.0, std::sqrt((Eb + 1e-20) / (Er + 1e-20))); // D-010: eps 1e-8 -> 1e-20
        const double tgt = (w > 0.0) ? ratio : 1.0;
        const double c = (tgt < energyF_) ? efAtt_ : efRel_;
        energyF_ = c * energyF_ + (1.0 - c) * tgt;
        if (energyF_ < diag_.minEnergyFactor) diag_.minEnergyFactor = energyF_;
    } else {
        energyF_ = 1.0;
    }
    double fL = ret_[0] * rL + ret_[1] * rR;
    double fR = ret_[2] * rL + ret_[3] * rR;
    const double g = gR * energyF_ * tailGainFb_;
    fL *= g;
    fR *= g;
    double retPeak = std::max(std::fabs(fL), std::fabs(fR));
    if (dc_.returnProtection) {
        const double s = kneeScale(retPeak, 0.9, 0.6);
        if (s < 1.0) { fL *= s; fR *= s; ++diag_.feedbackKnee; }
    }

    // ---- inject, sanitize, record, write
    double uL = (inj_[0] * xL + inj_[1] * xR) * gin * inputGate_ + fL;
    double uR = (inj_[2] * xL + inj_[3] * xR) * gin * inputGate_ + fR;
    auto sanitize = [&](double& u) {
        if (!finite(u)) { u = 0.0; ++diag_.sanitizeClamps; }
        else if (u > 16.0) { u = 16.0; ++diag_.sanitizeClamps; }
        else if (u < -16.0) { u = -16.0; ++diag_.sanitizeClamps; }
    };
    sanitize(uL);
    sanitize(uR);
    float yL, yR;
    if (studio) {
        recStudio_.tick(static_cast<float>(uL), static_cast<float>(uR), sat, yL, yR);
    } else {
        yL = recL_.tick(static_cast<float>(uL), sat);
        yR = recR_.tick(static_cast<float>(uR), sat);
    }
    if (!finite(yL) || !finite(yR) || !finite(aL) || !finite(aR)) {
        quarantine(1);
        oL = xL;
        oR = xR;
        return;
    }
    tapeL_.write(yL);
    tapeR_.write(yR);
    const double ay = std::max(std::fabs(yL), std::fabs(yR));
    if (ay > diag_.maxTapeAbs) diag_.maxTapeAbs = ay;

    // ---- audible wet: emergency knee (dormant on nominal material), width, duck
    double wL = aL, wR = aR;
    {
        const double pk = std::max(std::fabs(wL), std::fabs(wR));
        const double s = kneeScale(pk, 2.0, 1.0);
        if (s < 1.0) { wL *= s; wR *= s; ++diag_.emergencyWetKnee; }
    }
    width_.tick(wL, wR, widthAmt);
    const double wg = duckG * wetGate_ * tailGainWet_ * (snapPhase_ ? snapGain_ : 1.0);
    if (wg != 1.0) { wL *= wg; wR *= wg; }
    if (wetGate_ < 1.0) wetGate_ = std::min(1.0, wetGate_ + wetGateInc_);
    if (snapPhase_ == 0) snapGain_ = 1.0;

    double outL = xL, outR = xR;
    if (mix > 0.0) {
        outL = dryG * xL + wetG * wL;
        outR = dryG * xR + wetG * wR;
    }
    if (bypassW_ >= 1.0) { outL = xL; outR = xR; }
    else if (bypassW_ > 0.0) { outL += bypassW_ * (xL - outL); outR += bypassW_ * (xR - outR); }
    oL = outL;
    oR = outR;

    // ---- silent-tail fault containment (§06.1)
    const double invF = 1.0 / F_;
    if (inputActive && gin > 0.0) {
        silentT_ = 0.0;
        holdT_ = holdF_ = 0.0;
        if (tailPhase_ != 0) tailPhase_ = 0;
    } else {
        silentT_ += invF;
    }
    if (tailPhase_ == 0) {
        tailGainFb_ = std::min(1.0, tailGainFb_ + 1.0 / (0.010 * F_));
        tailGainWet_ = std::min(1.0, tailGainWet_ + 1.0 / (0.010 * F_));
        if (silentT_ > 0.0) {
            const double Dmax = std::max({hL.D, hR.D, msL * F_ / 1000.0, msR * F_ / 1000.0}) * invF;
            const double T = std::max(0.005, Dmax) + ((w > 0.0) ? 0.55 : 0.0);
            holdT_ = std::max(holdT_, T);
            holdF_ = std::max(holdF_, fbk);
            const double B = std::min(900.0, 12.0 + holdT_ * (2.0 + std::ceil(std::log(1e-5) / std::log(std::max(0.01, holdF_)))));
            if (silentT_ > B) { tailPhase_ = 1; ++diag_.tailTerminations; }
        }
    } else if (tailPhase_ == 1) {
        tailGainFb_ -= 1.0 / (0.250 * F_);
        if (tailGainFb_ <= 0.0) { tailGainFb_ = 0.0; tailPhase_ = 2; tailWait_ = holdT_ + 12.0; }
    } else if (tailPhase_ == 2) {
        tailWait_ -= invF;
        if (tailWait_ <= 0.0) tailPhase_ = 3;
    } else if (tailPhase_ == 3) {
        tailGainWet_ -= 1.0 / (0.100 * F_);
        if (tailGainWet_ <= 0.0) { tailGainWet_ = 0.0; clearWet(); tailPhase_ = 4; }
    }
    if (tailPhase_ == 4) { tailGainFb_ = 1.0; tailGainWet_ = 1.0; quiet_ = true; tailPhase_ = 0; }

    // ---- natural quiet detection (CPU saving after settled decay, §12.1)
    const double act = std::max({ay, std::fabs(aL), std::fabs(aR), std::fabs(bL), std::fabs(bR)});
    if (inputActive || act > 1e-7 || xs_ == XState::Warm || xs_ == XState::FadeIn || xs_ == XState::FadeOut) {
        quietCount_ = 0;
    } else if (++quietCount_ > static_cast<int64_t>(std::max(hL.D, hR.D)) + slotHist_.L.capacity() + pitch_.P() + pitch_.N() + 4096) {
        clearWet();
        quiet_ = true;
        ++diag_.quietClears;
        quietCount_ = 0;
    }

    if (trace_) {
        TraceRow row{};
        row.n = static_cast<int64_t>(diag_.samples);
        row.targetL = msL;
        row.targetR = msR;
        row.actualL = hL.D * 1000.0 / F_;
        row.actualR = hR.D * 1000.0 / F_;
        row.speedL = hL.speed;
        row.speedR = hR.speed;
        row.bL = bL; row.bR = bR; row.aL = aL; row.aR = aR;
        row.retPeak = retPeak;
        row.energyFactor = energyF_;
        row.wetL = wL; row.wetR = wR;
        row.pitchFloorMs = pitchFloorMs;
        row.sounding = sounding_;
        row.xf = xf_;
        row.tempoValid = !tempoFallback_;
        trace_->row(row);
    }
}

void Engine::process(const float* inL, const float* inR, float* outL, float* outR, int frames,
                     const ParamPoint* points, int numPoints, const Clock& clock) noexcept {
    if (!prepared_) return;
    ScopedDenormals fpGuard;
    // tempo: last valid finite positive tempo, then 120 on first use
    if (clock.tempoValid && std::isfinite(clock.bpm) && clock.bpm > 0.0 && clock.bpm < 10000.0) {
        bpm_ = lastValidBpm_ = clock.bpm;
        tempoFallback_ = false;
    } else {
        bpm_ = lastValidBpm_;
        tempoFallback_ = true;
    }
    diag_.tempoFallback = tempoFallback_;
    if (freshReset_) {
        // session restore / hard reset: start at the target delay for the first delivered tempo
        freshReset_ = false;
        bool lim;
        transport_.reset(timeTargetMs(0, lim) * F_ / 1000.0, timeTargetMs(1, lim) * F_ / 1000.0);
    }
    if (clock.discontinuity) {
        // genuine seek: invalidate history, snap transport, short wet restart fade
        clearWet();
        bool lim;
        transport_.reset(timeTargetMs(0, lim) * F_ / 1000.0, timeTargetMs(1, lim) * F_ / 1000.0);
        wetGate_ = 0.0;
        wetGateInc_ = 1.0 / (0.010 * F_);
        quiet_ = false;
    }
    beginBlock(points, numPoints, frames);
    if (frames <= 0) {
        if (dirty_) updateTargets();
        return;
    }
    bool silent = true;
    for (int i = 0; i < frames; ++i) {
        if (nActive_ > 0) advanceEvents(i);
        if (dirty_) updateTargets();
        double xL = inL ? static_cast<double>(inL[i]) : 0.0;
        double xR = inR ? static_cast<double>(inR[i]) : 0.0;
        if (!finite(xL)) { xL = 0.0; ++diag_.nonfiniteInput; }
        if (!finite(xR)) { xR = 0.0; ++diag_.nonfiniteInput; }
        double oL, oR;
        processSample(xL, xR, oL, oR);
        if (outL) outL[i] = static_cast<float>(oL);
        if (outR) outR[i] = static_cast<float>(oR);
        if (oL != 0.0 || oR != 0.0) silent = false;
        ++diag_.samples;
    }
    lastBlockSilent_ = silent;
    diag_.quiet = quiet_;
    diag_.pitchOverruns = pitch_.diag().overruns;
    diag_.pitchWorstSlack = pitch_.diag().worstSlackSamples;
}

Telemetry Engine::telemetry() const {
    Telemetry t;
    t.targetMsL = lastTargetMsL_;
    t.targetMsR = lastTargetMsR_;
    t.actualMsL = transport_.head(0).base * 1000.0 / F_;
    t.actualMsR = transport_.head(1).base * 1000.0 / F_;
    t.soundingCartridge = sounding_;
    t.exchangeFactor = xf_;
    t.duckDb = ducker_.reductionDb();
    t.tempoFallback = tempoFallback_;
    t.limitL = diag_.syncLimitedL;
    t.limitR = diag_.syncLimitedR;
    t.pitchMinTime = diag_.pitchMinTime;
    if (sound_ == SoundMode::Space && space_.splitMs > 0.0) {
        const double hearing = split_.on() ? split_.span(splitWish(), splitGuard(), transport_.head(0).D, transport_.head(1).D) : 0.0;
        t.splitMs = hearing * 1000.0 / F_;
        t.splitNote = static_cast<uint8_t>(mode_ != Mode::Single || (retire_ && stepIndex(desc(iMode), norm_[static_cast<size_t>(iMode)]) != 0) ? SplitNote::NeedsSingle
                                           : routeTo_ != 0.0 || retire_ ? SplitNote::NeedsOutputOnly
                                           : t.splitMs <= 0.0 ? SplitNote::TooShort
                                           : t.splitMs < space_.splitMs - 0.01 ? SplitNote::Limited : SplitNote::Active);
    }
    t.pitchNominalMs = std::max(transport_.head(0).D, static_cast<double>(pitch_.P() + 96)) * 1000.0 / F_;
    return t;
}

} // namespace nnv
