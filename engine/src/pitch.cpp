#include "ninaivu/pitch.hpp"
#include "ninaivu/dsp.hpp"
#include <algorithm>

namespace nnv {

namespace {
int nextPow2(int x) { int p = 1; while (p < x) p <<= 1; return p; }
inline cf cmul(cf a, cf b) { return cf(a.real() * b.real() - a.imag() * b.imag(), a.real() * b.imag() + a.imag() * b.real()); }
constexpr int64_t kTrackWeight = 4096;  // per q
constexpr int64_t kEnvWeight = 10;      // per bin
} // namespace

void PitchShifter::prepare(double F) {
    F_ = F;
    q_ = (F <= 48000.5) ? 1 : (F <= 96000.5 ? 2 : 4);
    N_ = 1536 * q_;
    H_ = N_ / 8;
    M_ = 4096 * q_;
    half_ = M_ / 2;
    skirtBin_ = (0.5 * F_ - 0.02 * F_) * M_ / F_;
    plan_.prepare(M_);
    win_.resize(static_cast<size_t>(N_));
    for (int j = 0; j < N_; ++j) win_[static_cast<size_t>(j)] = static_cast<float>(0.5 - 0.5 * std::cos(kTwoPi * j / N_));
    const int inLen = nextPow2(N_ + 2 * H_);
    const int olaLen = nextPow2(P() + N_ + 2 * H_);
    inL_.assign(static_cast<size_t>(inLen), 0.0f);
    inR_.assign(static_cast<size_t>(inLen), 0.0f);
    olaL_.assign(static_cast<size_t>(olaLen), 0.0f);
    olaR_.assign(static_cast<size_t>(olaLen), 0.0f);
    inMask_ = inLen - 1;
    olaMask_ = olaLen - 1;
    wRe_.assign(static_cast<size_t>(M_), 0.0f);
    wIm_.assign(static_cast<size_t>(M_), 0.0f);
    for (auto* v : {&XL_, &XR_, &PL_, &PR_, &YL_, &YR_}) v->assign(static_cast<size_t>(half_ + 1), cf{});
    A_.assign(static_cast<size_t>(half_ + 1), 0.0f);
    Ap_.assign(static_cast<size_t>(half_ + 1), 0.0f);
    for (auto* v : {&envL_, &envE_, &envS_, &envTmp_}) v->assign(static_cast<size_t>(half_ + 1), 0.0);
    prefix_.assign(static_cast<size_t>(half_ + 1 + 2 * 64 * q_ + 8), 0.0);
    region_.assign(static_cast<size_t>(half_ + 1), 0);
    totalUnits_ = 0;
    for (int st = kWindow; st < kDone; ++st) totalUnits_ += stageUnits(st);
    const int usable = H_ - 8; // finish at least 8 samples before the first contribution is needed
    quota_ = static_cast<int>((totalUnits_ + usable - 1) / usable);
    reset();
}

size_t PitchShifter::bytes() const {
    size_t b = 0;
    b += (inL_.size() + inR_.size() + olaL_.size() + olaR_.size() + win_.size() + A_.size() + Ap_.size()) * sizeof(float);
    b += (wRe_.size() + wIm_.size()) * sizeof(float) + XL_.size() * 6 * sizeof(cf);
    b += (envL_.size() * 4 + prefix_.size()) * sizeof(double);
    b += region_.size() * sizeof(int16_t);
    return b;
}

void PitchShifter::reset() {
    std::fill(inL_.begin(), inL_.end(), 0.0f);
    std::fill(inR_.begin(), inR_.end(), 0.0f);
    std::fill(olaL_.begin(), olaL_.end(), 0.0f);
    std::fill(olaR_.begin(), olaR_.end(), 0.0f);
    std::fill(PL_.begin(), PL_.end(), cf{});
    std::fill(PR_.begin(), PR_.end(), cf{});
    std::fill(Ap_.begin(), Ap_.end(), 0.0f);
    t_ = 0;
    stage_ = kDone;
    cursor_ = 0;
    havePrev_ = false;
    envValid_ = false;
    nprev_ = ncur_ = 0;
    transientHop_ = 0;
    refractory_ = 0;
    diag_ = PitchDiagnostics{};
}

int64_t PitchShifter::stageUnits(int st) const {
    switch (st) {
    case kWindow: return M_;
    case kPermF: return plan_.swapCount();
    case kFftF: return plan_.butterflies();
    case kUnpack: return half_ + 1;
    case kPeaks: return half_ + 1;
    case kTracks: return kTrackWeight * q_;
    case kEnv: return kEnvWeight * (half_ + 1);
    case kClear: return half_ + 1;
    case kScatter: return half_ + 1;
    case kPack: return M_;
    case kPermI: return plan_.swapCount();
    case kFftI: return plan_.butterflies();
    case kOla: return N_;
    default: return 0;
    }
}

void PitchShifter::launch(int64_t s) {
    frameStart_ = s;
    launchedAt_ = t_;
    stage_ = kWindow;
    cursor_ = 0;
    frameEnergy_ = 0.0;
    maxA_ = sumA_ = flux_ = sumA2_ = sumAp2_ = 0.0;
    npk_ = 0;
}

void PitchShifter::advance(int64_t units) {
    while (units > 0 && stage_ != kDone) {
        const int64_t total = stageUnits(stage_);
        const int64_t take = std::min(units, total - cursor_);
        runStage(stage_, cursor_, cursor_ + take);
        cursor_ += take;
        units -= take;
        if (cursor_ >= total) {
            ++stage_;
            cursor_ = 0;
            if (stage_ == kDone) finishFrame();
        }
    }
}

void PitchShifter::finishFrame() {
    std::swap(XL_, PL_);
    std::swap(XR_, PR_);
    std::swap(A_, Ap_);
    prev_ = cur_;
    nprev_ = ncur_;
    havePrev_ = true;
    ++diag_.frames;
    diag_.lastPeaks = ncur_;
    const int64_t slack = (launchedAt_ + H_) - t_;
    if (slack < diag_.worstSlackSamples) diag_.worstSlackSamples = slack;
}

double PitchShifter::envAt(double t) const {
    const int k0 = static_cast<int>(t);
    const int k1 = std::min(k0 + 1, half_);
    const double f = t - k0;
    return envS_[static_cast<size_t>(k0)] + f * (envS_[static_cast<size_t>(k1)] - envS_[static_cast<size_t>(k0)]);
}

void PitchShifter::runStage(int st, int64_t from, int64_t to) {
    const int n2 = N_ / 2;
    switch (st) {
    case kWindow:
        for (int64_t idx = from; idx < to; ++idx) {
            int j;
            if (idx < n2) j = static_cast<int>(idx) + n2;
            else if (idx >= M_ - n2) j = static_cast<int>(idx - (M_ - n2));
            else { wRe_[static_cast<size_t>(idx)] = 0.0f; wIm_[static_cast<size_t>(idx)] = 0.0f; continue; }
            const int64_t si = frameStart_ + j;
            float l = 0.0f, r = 0.0f;
            if (si >= 0) { l = inL_[static_cast<size_t>(si & inMask_)]; r = inR_[static_cast<size_t>(si & inMask_)]; }
            frameEnergy_ += static_cast<double>(l) * l + static_cast<double>(r) * r;
            const float w = win_[static_cast<size_t>(j)];
            wRe_[static_cast<size_t>(idx)] = w * l;
            wIm_[static_cast<size_t>(idx)] = w * r;
        }
        break;
    case kPermF:
    case kPermI:
        plan_.permute(wRe_.data(), wIm_.data(), static_cast<int>(from), static_cast<int>(to));
        break;
    case kFftF:
    case kFftI:
        plan_.butterfly(wRe_.data(), wIm_.data(), from, to);
        break;
    case kUnpack:
        for (int64_t k = from; k < to; ++k) {
            const size_t km = static_cast<size_t>((M_ - k) & (M_ - 1));
            const cf a(wRe_[static_cast<size_t>(k)], wIm_[static_cast<size_t>(k)]);
            const cf bc(wRe_[km], -wIm_[km]);
            const cf xl(0.5f * (a.real() + bc.real()), 0.5f * (a.imag() + bc.imag()));
            const cf d(a.real() - bc.real(), a.imag() - bc.imag());
            const cf xr(0.5f * d.imag(), -0.5f * d.real());
            XL_[static_cast<size_t>(k)] = xl;
            XR_[static_cast<size_t>(k)] = xr;
            const double m2 = 0.5 * (std::norm(xl) + std::norm(xr));
            const float A = static_cast<float>(std::sqrt(m2));
            A_[static_cast<size_t>(k)] = A;
            const double Ap = Ap_[static_cast<size_t>(k)];
            maxA_ = std::max(maxA_, static_cast<double>(A));
            sumA_ += A;
            sumA2_ += m2;
            sumAp2_ += Ap * Ap;
            if (A > Ap) flux_ += A - Ap;
        }
        break;
    case kPeaks: {
        const double thr = std::max(1e-8 * N_, 0.0003 * maxA_);
        const int mergeDist = (M_ + N_ - 1) / N_;
        for (int64_t kk = from; kk < to; ++kk) {
            const int k = static_cast<int>(kk);
            if (k < 1 || k >= half_) continue;
            const float a = A_[static_cast<size_t>(k)];
            if (!(a > thr && a > A_[static_cast<size_t>(k - 1)] && a >= A_[static_cast<size_t>(k + 1)])) continue;
            // merge peaks closer than ceil(M/N) bins by magnitude (candidate list kept in region_ scratch)
            if (npk_ > 0 && k - region_[static_cast<size_t>(npk_ - 1)] < mergeDist) {
                if (a > A_[static_cast<size_t>(region_[static_cast<size_t>(npk_ - 1)])]) region_[static_cast<size_t>(npk_ - 1)] = static_cast<int16_t>(k);
                continue;
            }
            region_[static_cast<size_t>(npk_++)] = static_cast<int16_t>(k);
        }
        break;
    }
    case kTracks:
        if (from == 0) tracksStage();
        break;
    case kEnv:
        if (from == 0 && formant_ > 0.0 && !identity_) envelopeAll();
        break;
    case kClear:
        for (int64_t k = from; k < to; ++k) { YL_[static_cast<size_t>(k)] = cf{}; YR_[static_cast<size_t>(k)] = cf{}; }
        break;
    case kScatter:
        for (int64_t kk = from; kk < to; ++kk) {
            const int k = static_cast<int>(kk);
            const cf xl = XL_[static_cast<size_t>(k)], xr = XR_[static_cast<size_t>(k)];
            if (identity_ || ncur_ == 0) {
                YL_[static_cast<size_t>(k)] += xl;
                YR_[static_cast<size_t>(k)] += xr;
                continue;
            }
            const Track& tr = cur_[static_cast<size_t>(region_[static_cast<size_t>(k)])];
            const double t = k + tr.shiftBins;
            if (!(t > 0.0) || t >= half_) continue;
            double g = 1.0;
            if (formant_ > 0.0) {
                double d = envAt(t) - envS_[static_cast<size_t>(k)];
                const double ln2 = 0.6931471805599453;
                if (d > ln2) { d = ln2; ++diag_.clampHits; }
                else if (d < -ln2) { d = -ln2; ++diag_.clampHits; }
                g = std::exp(formant_ * tr.conf * d);
            }
            if (t > skirtBin_) g *= 0.5 + 0.5 * std::cos(kPi * (t * F_ / M_ - (0.5 * F_ - 0.02 * F_)) / (0.02 * F_));
            const cf ph(static_cast<float>(g) * tr.phRe, static_cast<float>(g) * tr.phIm);
            const cf sl = cmul(xl, ph), sr = cmul(xr, ph);
            const int t0 = static_cast<int>(t);
            const float fr = static_cast<float>(t - t0);
            YL_[static_cast<size_t>(t0)] += (1.0f - fr) * sl;
            YR_[static_cast<size_t>(t0)] += (1.0f - fr) * sr;
            if (t0 + 1 < half_) {
                YL_[static_cast<size_t>(t0 + 1)] += fr * sl;
                YR_[static_cast<size_t>(t0 + 1)] += fr * sr;
            }
        }
        break;
    case kPack: {
        const double blend = (transientBlend_ && !identity_) ? (transientHop_ == 1 ? 0.65 : (transientHop_ == 2 ? 0.325 : 0.0)) : 0.0;
        for (int64_t kk = from; kk < to; ++kk) {
            const int k = static_cast<int>(kk);
            cf a, b;
            const int src = (k <= half_) ? k : M_ - k;
            a = YL_[static_cast<size_t>(src)];
            b = YR_[static_cast<size_t>(src)];
            if (blend > 0.0) {
                const double fHz = static_cast<double>(src) * F_ / M_;
                const float al = static_cast<float>(blend * clampd((fHz - 2000.0) / 1000.0, 0.0, 1.0));
                if (al > 0.0f) {
                    a = (1.0f - al) * a + al * XL_[static_cast<size_t>(src)];
                    b = (1.0f - al) * b + al * XR_[static_cast<size_t>(src)];
                }
            }
            if (src == 0 || src == half_) { a = cf(a.real(), 0.0f); b = cf(b.real(), 0.0f); }
            if (k > half_) { a = std::conj(a); b = std::conj(b); }
            // Z = a + i b ; store conj(Z) so a forward FFT yields conj(M * ifft(Z))
            wRe_[static_cast<size_t>(k)] = a.real() - b.imag();
            wIm_[static_cast<size_t>(k)] = -(a.imag() + b.real());
        }
        break;
    }
    case kOla: {
        const float scale = 1.0f / (3.0f * static_cast<float>(M_));
        const int64_t base = frameStart_ + P();
        for (int64_t jj = from; jj < to; ++jj) {
            const int j = static_cast<int>(jj);
            const int idx = (j - n2) & (M_ - 1);
            const float g = win_[static_cast<size_t>(j)] * scale;
            const size_t o = static_cast<size_t>((base + j) & olaMask_);
            olaL_[o] += g * wRe_[static_cast<size_t>(idx)];
            olaR_[o] -= g * wIm_[static_cast<size_t>(idx)];
        }
        break;
    }
    default: break;
    }
}

void PitchShifter::tracksStage() {
    // 1. select at most 128 strongest candidates, then ascending bins
    int nc = npk_;
    std::array<int, 4096> tmp{};
    (void)tmp;
    if (nc > kMaxPeaks) {
        // partial selection by magnitude on the candidate list stored in region_ (no allocation)
        auto* b = region_.data();
        std::nth_element(b, b + kMaxPeaks, b + nc, [&](int16_t x, int16_t y) {
            const float ax = A_[static_cast<size_t>(x)], ay = A_[static_cast<size_t>(y)];
            return ax > ay || (ax == ay && x < y);
        });
        nc = kMaxPeaks;
    }
    for (int i = 0; i < nc; ++i) pk_[static_cast<size_t>(i)] = region_[static_cast<size_t>(i)];
    std::sort(pk_.begin(), pk_.begin() + nc);
    ncur_ = nc;

    // 2. onset analysis (linked magnitude)
    const double rms2 = frameEnergy_ / (2.0 * N_);
    const double frameDb = 10.0 * std::log10(std::max(rms2, 1e-30));
    const double fluxN = flux_ / (sumA_ + 1e-12);
    const double riseDb = 10.0 * std::log10((sumA2_ + 1e-30) / (sumAp2_ + 1e-30));
    bool phaseReset = false;
    if (refractory_ > 0) --refractory_;
    if (transientHop_ == 1) transientHop_ = 2;
    else if (transientHop_ == 2) transientHop_ = 0;
    bool attack = false;
    if (havePrev_ && refractory_ == 0 && fluxN > 0.48 && frameDb > -65.0) {
        transientHop_ = 1;
        refractory_ = 3;
        ++diag_.transients;
        attack = true;
        if (riseDb > 12.0) { phaseReset = true; ++diag_.phaseResets; }
    }

    // 3. regions: nearest retained peak by midpoint, tie toward lower k
    if (nc > 0) {
        int i = 0;
        for (int k = 0; k <= half_; ++k) {
            while (i + 1 < nc && k > (pk_[static_cast<size_t>(i)] + pk_[static_cast<size_t>(i + 1)]) / 2) ++i;
            region_[static_cast<size_t>(k)] = static_cast<int16_t>(i);
        }
    }

    // 4. frequency estimates
    const double thrPrev = 1e-8 * N_;
    for (int i = 0; i < nc; ++i) {
        const int p = pk_[static_cast<size_t>(i)];
        const double wp = kTwoPi * p / M_;
        double w;
        const double ap = Ap_[static_cast<size_t>(p)];
        if (havePrev_ && ap > thrPrev && ap > 1e-3 * A_[static_cast<size_t>(p)]) {
            const std::complex<double> zl = std::complex<double>(XL_[static_cast<size_t>(p)]) * std::conj(std::complex<double>(PL_[static_cast<size_t>(p)]));
            const std::complex<double> zr = std::complex<double>(XR_[static_cast<size_t>(p)]) * std::conj(std::complex<double>(PR_[static_cast<size_t>(p)]));
            const std::complex<double> Z = zl + zr;
            w = wp + wrapPi(std::arg(Z) - wp * H_) / H_;
        } else {
            const double a = std::log(std::max(1e-30, static_cast<double>(A_[static_cast<size_t>(p - 1)])));
            const double b = std::log(std::max(1e-30, static_cast<double>(A_[static_cast<size_t>(p)])));
            const double c = std::log(std::max(1e-30, static_cast<double>(A_[static_cast<size_t>(p + 1)])));
            const double den = a - 2.0 * b + c;
            const double off = (den != 0.0) ? clampd(0.5 * (a - c) / den, -0.5, 0.5) : 0.0;
            w = kTwoPi * (p + off) / M_;
        }
        w = clampd(w, 0.0, kPi);
        Track& t = cur_[static_cast<size_t>(i)];
        t.bin = p;
        t.omega = w;
        t.mag = A_[static_cast<size_t>(p)];
        t.delta = (ratio_ - 1.0) * w;
        t.psi = 0.0;
        t.age = 0;
    }

    // 5. one-to-one matching, strongest first. Distance is measured between peak *locations*
    // (previous track bin advanced by nothing; current bin), with the frequency tolerance
    // max(2F/N, .04 f) converted to bins. Matching on the instantaneous frequency estimate alone is
    // ambiguous: Hann sidelobe peaks of one sinusoid all report the same frequency (decision D-007).
    if (nprev_ > 0 && !phaseReset) {
        std::array<int, kMaxPeaks> order{};
        std::array<bool, kMaxPeaks> claimed{};
        for (int i = 0; i < nc; ++i) order[static_cast<size_t>(i)] = i;
        std::sort(order.begin(), order.begin() + nc, [&](int a, int b) {
            const auto& ta = cur_[static_cast<size_t>(a)];
            const auto& tb = cur_[static_cast<size_t>(b)];
            return ta.mag > tb.mag || (ta.mag == tb.mag && ta.bin < tb.bin);
        });
        // prev_ is stored in ascending bin order
        for (int oi = 0; oi < nc; ++oi) {
            Track& t = cur_[static_cast<size_t>(order[static_cast<size_t>(oi)])];
            const double fHz = t.omega * F_ / kTwoPi;
            const double tolBins = std::max(2.0 * F_ / N_, 0.04 * fHz) * M_ / F_;
            int lo = 0, hi = nprev_;
            while (lo < hi) {
                const int mid = (lo + hi) / 2;
                if (prev_[static_cast<size_t>(mid)].bin < t.bin) lo = mid + 1; else hi = mid;
            }
            int best = -1;
            double bestD = tolBins;
            for (int dir = -1; dir <= 1; dir += 2) {
                for (int q = (dir < 0 ? lo - 1 : lo); q >= 0 && q < nprev_; q += dir) {
                    const double d = std::fabs(static_cast<double>(prev_[static_cast<size_t>(q)].bin - t.bin));
                    if (d > tolBins) break;
                    if (claimed[static_cast<size_t>(q)]) continue;
                    if (d < bestD || (d == bestD && best >= 0 && q < best)) { bestD = d; best = q; }
                }
            }
            if (best >= 0) {
                claimed[static_cast<size_t>(best)] = true;
                const Track& p = prev_[static_cast<size_t>(best)];
                t.psi = wrapPi(p.psi + H_ * 0.5 * (p.delta + t.delta));
                t.age = p.age + 1;
            }
        }
    }
    for (int i = 0; i < nc; ++i) {
        Track& t = cur_[static_cast<size_t>(i)];
        t.phRe = static_cast<float>(std::cos(t.psi));
        t.phIm = static_cast<float>(std::sin(t.psi));
        t.conf = static_cast<float>(std::min(1.0, (t.age + 1) / 3.0));
        t.shiftBins = t.delta * M_ / kTwoPi;
    }
    (void)attack;
}

void PitchShifter::envelopeAll() {
    const int n = half_ + 1;
    const int hw = static_cast<int>(std::lround(110.0 * M_ / F_));
    const double floorA = std::max(maxA_ * 1e-5, 1e-12);
    for (int k = 0; k < n; ++k) envL_[static_cast<size_t>(k)] = std::log(std::max(static_cast<double>(A_[static_cast<size_t>(k)]), floorA));
    auto box = [&](const std::vector<double>& in, std::vector<double>& out) {
        // reflection padding, double prefix sums
        prefix_[0] = 0.0;
        const int len = n + 2 * hw;
        for (int i = 0; i < len; ++i) {
            int s = i - hw;
            if (s < 0) s = -s;
            if (s > n - 1) s = 2 * (n - 1) - s;
            prefix_[static_cast<size_t>(i + 1)] = prefix_[static_cast<size_t>(i)] + in[static_cast<size_t>(s)];
        }
        const double inv = 1.0 / (2 * hw + 1);
        for (int k = 0; k < n; ++k) out[static_cast<size_t>(k)] = (prefix_[static_cast<size_t>(k + 2 * hw + 1)] - prefix_[static_cast<size_t>(k)]) * inv;
    };
    box(envL_, envTmp_);
    box(envTmp_, envE_);                 // first (triangular) result
    for (int k = 0; k < n; ++k) envTmp_[static_cast<size_t>(k)] = std::max(envL_[static_cast<size_t>(k)], envE_[static_cast<size_t>(k)]);
    box(envTmp_, envL_);
    box(envL_, envE_);                   // valley-lifted envelope E
    const bool attack = transientHop_ == 1;
    if (!envValid_ || attack) {
        envS_ = envE_;
        envValid_ = true;
    } else {
        const double beta = 1.0 - std::exp(-H_ / (F_ * 0.020));
        for (int k = 0; k < n; ++k) envS_[static_cast<size_t>(k)] += beta * (envE_[static_cast<size_t>(k)] - envS_[static_cast<size_t>(k)]);
    }
}

void PitchShifter::tick(double eL, double eR, double shiftSt, double formant, double& oL, double& oR) {
    if (t_ >= H_ && (t_ % H_) == 0) {
        if (stage_ != kDone) {
            ++diag_.overruns; // must never happen with the computed quota; protect the session
            advance(totalUnits_);
        }
        ratio_ = std::pow(2.0, shiftSt / 12.0);
        formant_ = clampd(formant, 0.0, 1.0);
        launch(t_ - N_);
    }
    if (stage_ != kDone) advance(quota_);
    inL_[static_cast<size_t>(t_ & inMask_)] = static_cast<float>(eL);
    inR_[static_cast<size_t>(t_ & inMask_)] = static_cast<float>(eR);
    const size_t o = static_cast<size_t>(t_ & olaMask_);
    oL = olaL_[o];
    oR = olaR_[o];
    olaL_[o] = 0.0f;
    olaR_[o] = 0.0f;
    ++t_;
}

} // namespace nnv
