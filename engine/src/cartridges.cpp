#include "ninaivu/cartridges.hpp"

namespace nnv {

// =========================== Ripple §07.1 ===========================
void Ripple::targets(const CartControls& c, std::array<double, kTaps>& lag, std::array<double, kTaps>& w,
                     std::array<double, kTaps>& k) const {
    const double radiusS = c.p0 * F_ / 1000.0;
    const double density = clampd(c.p1 / 100.0, 0.0, 1.0);
    const double damping = clampd(c.p2 / 100.0, 0.0, 1.0);
    const double d = 3.0 + 9.0 * density;
    const double lam = 0.6 + 3.4 * damping;
    double sum = 0.0;
    std::array<double, kTaps> raw{};
    for (int j = 1; j <= kTaps; ++j) {
        const double rho = j / d;
        const double a = clampd(d - j + 1.0, 0.0, 1.0);
        const double rm = std::min(rho, 1.0);
        lag[j - 1] = std::max(3.0, radiusS * (lagLin_ * rm + lagRest_ * std::pow(rm, lagExp_)));
        raw[j - 1] = a * std::exp(-lam * rho);
        sum += raw[j - 1];
        const double fc = std::min(0.43 * F_, 16500.0 * std::exp(-1.8 * damping * rho));
        k[j - 1] = FirstOrder::kFor(fc, F_);
    }
    for (int j = 0; j < kTaps; ++j) w[j] = 0.80 * raw[j] / sum;
}

void Ripple::reset(const CartControls& c) {
    targets(c, lagT_, w1_, k1_);
    lag_ = lagT_;
    w_ = w0_ = w1_;
    k_ = k0_ = k1_;
    count_ = 0;
    for (auto& f : lpL_) f.reset();
    for (auto& f : lpR_) f.reset();
}

void Ripple::tick(const SlotHistory& h, double bL, double bR, const CartControls& c, double& oL, double& oR) {
    if (count_ == 0) {
        w0_ = w1_;
        k0_ = k1_;
        targets(c, lagT_, w1_, k1_);
    }
    const double t = static_cast<double>(count_ + 1) / kUpdate;
    if (++count_ == kUpdate) count_ = 0;
    const int64_t n = h.now();
    double sL = 0.2 * bL, sR = 0.2 * bR;
    for (int j = 0; j < kTaps; ++j) {
        // weights and filter k interpolate linearly; endpoints both sum to .8 so the sum is constant
        w_[j] = w0_[j] + t * (w1_[j] - w0_[j]);
        k_[j] = k0_[j] + t * (k1_[j] - k0_[j]);
        // bounded §04 law for each lag (no drift)
        const double err = lagT_[j] - lag_[j];
        if (err != 0.0) {
            lag_[j] += 0.5 * std::tanh(err / gap_);
            if (std::fabs(lagT_[j] - lag_[j]) < 1e-6) lag_[j] = lagT_[j];
        }
        const ReadPos rp = splitPosition(n, lag_[j]);
        const double xl = h.L.cubic(rp.i, rp.mu);
        const double xr = h.R.cubic(rp.i, rp.mu);
        sL += w_[j] * lpL_[j].lowpass(xl, k_[j]);
        sR += w_[j] * lpR_[j].lowpass(xr, k_[j]);
    }
    oL = sL;
    oR = sR;
}

// =========================== Resonance §07.2 ===========================
Resonance::Coefs Resonance::compute(const CartControls& c) const {
    Coefs k{};
    const double tune = c.p0, decay = c.p1, m = clampd(c.p2 / 100.0, 0.0, 1.0);
    const double f0 = 440.0 * std::pow(2.0, (tune - 69.0) / 12.0);
    double vsum2 = 0.0;
    for (int j = 1; j <= kModes; ++j) {
        const int i = j - 1;
        const double fj = f0 * j * std::sqrt((1.0 + 0.014 * m * m * j * j) / (1.0 + 0.014 * m * m));
        const double Tj = decay / (1.0 + (0.035 + 0.12 * m) * (j - 1));
        const double rel = fj / F_;
        k.f[i] = fj;
        k.T[i] = Tj;
        k.active[i] = (j == 1) || rel < 0.45;
        if (!k.active[i]) continue;
        const double r = std::exp(-std::log(1000.0) / (F_ * Tj));
        k.p[i] = std::polar(r, kTwoPi * rel);
        k.g[i] = std::sqrt(1.0 - r * r);
        double taper = 1.0;
        if (rel > 0.38) taper = (rel >= 0.45) ? 0.0 : 0.5 + 0.5 * std::cos(kPi * (rel - 0.38) / 0.07);
        k.v[i] = std::pow(static_cast<double>(j), -1.15 + 0.45 * m) * taper;
        vsum2 += k.v[i] * k.v[i];
    }
    if (vsum2 <= 0.0) { k.v[0] = 1.0; vsum2 = 1.0; }
    const double norm = 1.4 / std::sqrt(vsum2);
    for (int i = 0; i < kModes; ++i) k.v[i] *= norm;
    return k;
}

void Resonance::reset(const CartControls& c) {
    a_ = b_ = compute(c);
    zL_.fill({0.0, 0.0});
    zR_.fill({0.0, 0.0});
    count_ = 0;
    env_ = 0.0;
    ref_ = 0.0;
    capGain_ = 1.0;
    refRelA_ = refRelB_ = refRelease(c);
}

void Resonance::tick(double bL, double bR, const CartControls& c, double& oL, double& oR) {
    if (count_ == 0) {
        a_ = b_;
        b_ = compute(c);
        if (cap_ > 0.0) { refRelA_ = refRelB_; refRelB_ = refRelease(c); }
    }
    const double t = static_cast<double>(count_ + 1) / kUpdate;
    if (++count_ == kUpdate) count_ = 0;
    double sL = 0.0, sR = 0.0;
    for (int i = 0; i < kModes; ++i) {
        if (!b_.active[i]) {
            zL_[i] = zR_[i] = {0.0, 0.0};
            continue;
        }
        // ramp complex components linearly between endpoint poles (both inside the unit circle)
        const std::complex<double> p = a_.active[i] ? a_.p[i] + t * (b_.p[i] - a_.p[i]) : b_.p[i];
        const double g = a_.active[i] ? a_.g[i] + t * (b_.g[i] - a_.g[i]) : b_.g[i];
        const double v = a_.active[i] ? a_.v[i] + t * (b_.v[i] - a_.v[i]) : b_.v[i];
        zL_[i] = p * zL_[i] + g * bL;
        zR_[i] = p * zR_[i] + g * bR;
        sL += v * zL_[i].real();
        sR += v * zR_[i].real();
    }
    if (knee_) {
        // Linked soft knee (threshold .65, asymptote 1.25) evaluated on an instant-attack, 80 ms release
        // peak envelope: output peak stays below 1.25 without squaring sustained resonances.
        const double pk = std::max(std::fabs(sL), std::fabs(sR));
        env_ = std::max(pk, env_ * envRel_);
        double s = kneeScale(env_, 0.65, 0.60);
        if (s < 1.0) kneeCount_ += 1;
        if (cap_ > 0.0) {
            // the ring follows what drives it: falls at once, reopens over 2 ms so a retrigger cannot click
            ref_ = std::max(std::max(std::fabs(bL), std::fabs(bR)), ref_ * (refRelA_ + t * (refRelB_ - refRelA_)));
            const double g = std::min(1.0, cap_ * ref_ / std::max(env_, 1e-14));
            capGain_ = g < capGain_ ? g : std::min(g, capGain_ + capRise_);
            if (capGain_ < 1.0) ++capCount_;
            s = std::min(s, capGain_);
        }
        if (s < 1.0) { sL *= s; sR *= s; }
    }
    oL = sL;
    oR = sR;
}

// =========================== Fold §08.1 ===========================
double Fold::shape(double u, double A, double h) {
    if (u < h) {
        const double s = std::sin(kPi * u / (2.0 * h));
        return A * s * s;
    }
    const double s = std::sin(kPi * (1.0 - u) / (2.0 * (1.0 - h)));
    return A * s * s;
}
double Fold::speed(double u, double A, double h) {
    if (u < h) return 1.0 - A * (kPi / (2.0 * h)) * std::sin(kPi * u / h);
    return 1.0 + A * (kPi / (2.0 * (1.0 - h))) * std::sin(kPi * (1.0 - u) / (1.0 - h));
}

void Fold::reset() {
    L_ = 0;
    age_ = 0;
    a_ = s_ = 0;
    pending_ = false;
    lastSpeed_ = 1.0;
}

void Fold::tick(const SlotHistory& hist, double bL, double bR, const CartControls& c, double& oL, double& oR) {
    double depth = clampd(c.p0 / 100.0, 0.0, 1.0);
    if (depthCurve_ != 0.0) depth += depthCurve_ * depth * (1.0 - depth);
    const int64_t Lt = std::max<int64_t>(1, std::llround(F_ * c.p1 / 1000.0));
    const double sym = clampd(c.p2 / 100.0, 0.0, 1.0);
    if (L_ == 0 || age_ >= L_) { // cycle start: latch
        L_ = Lt;
        a_ = depth;
        s_ = sym;
        age_ = 0;
    }
    pending_ = (Lt != L_) || std::fabs(depth - a_) > 1e-9 || std::fabs(sym - s_) > 1e-9;
    const double h = 0.30 + 0.20 * s_;
    const double A = 0.92 * a_ * h;
    const double u = static_cast<double>(age_) / static_cast<double>(L_);
    const double lag = 32.0 + static_cast<double>(L_) * shape(u, A, h);
    const double v = speed(u, A, h);
    lastSpeed_ = v;
    ++age_;
    const double blend = smoothstep01(depth / 0.05); // continuous b -> C over depth 0..0.05
    if (blend <= 0.0) { oL = bL; oR = bR; return; }
    const auto& T = SincTable::instance();
    float k[SincTable::kTaps];
    const ReadPos rp = splitPosition(hist.now(), lag);
    T.kernel(rp.mu, SincTable::cutoffForSpeed(v), k);
    const double cL = T.read(hist.L, rp.i, rp.mu, k);
    const double cR = T.read(hist.R, rp.i, rp.mu, k);
    if (blend >= 1.0) { oL = cL; oR = cR; return; }
    oL = bL + blend * (cL - bL);
    oR = bR + blend * (cR - bR);
}

// =========================== Grain §08.2 ===========================
int Grain::roundedLength(double ms) const {
    const int L = static_cast<int>(std::ceil(F_ * ms / 1000.0));
    return std::max(4, (L + 3) / 4 * 4);
}

double Grain::unityWeight(const CartControls& c) const {
    const double s = clampd(c.p1 / 100.0, 0.0, 1.0);
    const double amt = std::max(s, std::fabs(c.p2) / 12.0);
    return 1.0 - clampd(amt / 0.01, 0.0, 1.0);
}

void Grain::launch(Cohort& co, int64_t birth, double pitchSt, double scatter) {
    G& g = co.g[static_cast<size_t>(co.next)];
    co.next = (co.next + 1) % kPerCohort;
    const double r = std::pow(2.0, pitchSt / 12.0);
    const double S = clampd(scatter, 0.0, 1.0);
    const double u = co.rng.uniform01();      // two draws per launch, always
    const double sg = co.rng.signedUnit();
    g.alive = true;
    g.birth = birth;
    g.rate = r;
    g.L = co.L;
    const double S2 = scatterNew_ ? S * (scatterLin_ + (1.0 - scatterLin_) * S) : S * S;
    g.lag0 = 32.0 + std::ceil(std::max(0.0, r - 1.0) * co.L) + std::nearbyint(0.175 * F_ * S2 * u);
    const double pan = 0.55 * S * sg;
    g.gl = std::sqrt(1.0 - pan);
    g.gr = std::sqrt(1.0 + pan);
    ++launches_;
}

void Grain::startCohort(Cohort& co, int L, int64_t now, double pitchSt, double scatter, bool) {
    co.L = L;
    co.on = true;
    co.next = 0;
    for (auto& g : co.g) g.alive = false;
    // pre-roll four grains at ages 3L/4, L/2, L/4, 0 (births in the past; invalid history reads as zero)
    for (int q = 3; q >= 0; --q) launch(co, now - static_cast<int64_t>(q) * (L / 4), pitchSt, scatter);
    co.nextLaunch = now + L / 4;
}

void Grain::reset(const CartControls& c) {
    for (auto& co : co_) { co = Cohort{}; }
    co_[0].rng.s = 0x4E494E41u;
    co_[1].rng.s = 0x4E494E41u ^ 0x9E3779B9u;
    active_ = 0;
    xfLen_ = 0;
    pendingL_ = 0;
    launches_ = 0;
    stableSince_ = 0;
    // pre-roll happens on the first tick, when the history clock is known
    co_[0].L = roundedLength(c.p0);
    co_[0].on = false;
}

double Grain::cohortOut(Cohort& co, const SlotHistory& h, int64_t now, double& oL, double& oR) {
    const auto& T = SincTable::instance();
    float k[SincTable::kTaps];
    double sL = 0, sR = 0, ws = 0;
    for (auto& g : co.g) {
        if (!g.alive) continue;
        const int64_t age = now - g.birth;
        if (age >= g.L) { g.alive = false; continue; }
        const double w = 0.5 - 0.5 * std::cos(kTwoPi * static_cast<double>(age) / g.L);
        // position = birth - lag0 + age*r ; distance from now = lag0 + (1-r)*age >= 32
        const double dist = g.lag0 + (1.0 - g.rate) * static_cast<double>(age);
        maxLag_ = std::max(maxLag_, dist);
        const ReadPos rp = splitPosition(now, dist);
        T.kernel(rp.mu, SincTable::cutoffForSpeed(g.rate), k);
        const double xl = T.read(h.L, rp.i, rp.mu, k);
        const double xr = T.read(h.R, rp.i, rp.mu, k);
        sL += w * g.gl * xl;
        sR += w * g.gr * xr;
        ws += w;
    }
    if (ws <= 1e-12) { oL = oR = 0.0; return 0.0; }
    oL = sL / ws;
    oR = sR / ws;
    return ws;
}

void Grain::tick(const SlotHistory& h, double bL, double bR, const CartControls& c, double& oL, double& oR) {
    const int64_t now = h.now();
    const double scatter = clampd(c.p1 / 100.0, 0.0, 1.0);
    const double pitch = c.p2;
    const int Lt = roundedLength(c.p0);
    Cohort& A = co_[static_cast<size_t>(active_)];
    if (!A.on) startCohort(A, A.L > 0 ? A.L : Lt, now, pitch, scatter, true);

    // Size change policy: relaunch on >=2% change, or once a smaller change has settled (50 ms).
    if (Lt != pendingL_) { pendingL_ = Lt; stableSince_ = now; }
    const int curL = (xfLen_ > 0) ? co_[static_cast<size_t>(1 - active_)].L : A.L;
    const bool big = std::fabs(static_cast<double>(Lt - curL)) >= 0.02 * curL;
    const bool settled = (Lt != curL) && (now - stableSince_ >= static_cast<int64_t>(0.05 * F_));
    if (xfLen_ == 0 && (big || settled) && Lt != A.L) {
        Cohort& B = co_[static_cast<size_t>(1 - active_)];
        uint32_t seed = A.rng.s ^ 0x9E3779B9u;
        if (seed == 0) seed = 1;
        B.rng.s = seed;
        startCohort(B, Lt, now, pitch, scatter, false);
        xfStart_ = now;
        xfLen_ = std::max(A.L, Lt);
    }

    // scheduled launches (every L/4, frozen duration and rate)
    for (auto* co : {&co_[0], &co_[1]}) {
        if (!co->on) continue;
        while (now >= co->nextLaunch) {
            launch(*co, co->nextLaunch, pitch, scatter);
            co->nextLaunch += co->L / 4;
        }
    }

    double aL, aR;
    lastWsum_ = cohortOut(co_[static_cast<size_t>(active_)], h, now, aL, aR);
    if (xfLen_ > 0) {
        double nL, nR;
        const double wsB = cohortOut(co_[static_cast<size_t>(1 - active_)], h, now, nL, nR);
        const double x = raisedCos(static_cast<double>(now - xfStart_ + 1) / static_cast<double>(xfLen_));
        aL += x * (nL - aL);
        aR += x * (nR - aR);
        if (now - xfStart_ + 1 >= xfLen_) {
            co_[static_cast<size_t>(active_)].on = false;
            active_ = 1 - active_;
            xfLen_ = 0;
            lastWsum_ = wsB;
        }
    }
    const double wb = unityWeight(c);
    if (wb >= 1.0) { oL = bL; oR = bR; return; } // exact unison null
    oL = aL + wb * (bL - aL);
    oR = aR + wb * (bR - aR);
}

} // namespace nnv
