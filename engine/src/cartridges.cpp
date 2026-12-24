#include "ninaivu/cartridges.hpp"
#include "ninaivu/simd.hpp"
#include <algorithm>
#include <cstdlib>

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
    offT_.fill(0.0);
    if (spread_ != 0.0) offsetTargets(c);
    off_ = offT_;
    for (auto& f : lpL_) f.reset();
    for (auto& f : lpR_) f.reset();
}

void Ripple::offsetTargets(const CartControls& c) {
    offT_.fill(0.0);
    if (spread_ == 0.0) return;
    const double d = 3.0 + 9.0 * clampd(c.p1 / 100.0, 0.0, 1.0);
    const int n = std::min(kTaps, static_cast<int>(std::ceil(d)));   // sounding taps
    const double want = spread_ * c.p0 * F_ / 1000.0;
    const double room = 0.55 * F_;                                    // slot history
    for (int j = (n + 1) / 2; j + 1 < n; j += 2) {                    // pairs in the later half, by age
        double lim = want;
        for (int i : {j, j + 1}) {
            lim = std::min(lim, 0.5 * (lagT_[static_cast<size_t>(i)] - lagT_[static_cast<size_t>(i - 1)]));
            lim = std::min({lim, lagT_[static_cast<size_t>(i)] - 3.0, room - lagT_[static_cast<size_t>(i)]});
        }
        lim = std::max(0.0, lim);
        offT_[static_cast<size_t>(j)] = lim;
        offT_[static_cast<size_t>(j + 1)] = -lim;
    }
}

void Ripple::tick(const SlotHistory& h, double bL, double bR, const CartControls& c, double& oL, double& oR) {
    if (count_ == 0) {
        w0_ = w1_;
        k0_ = k1_;
        targets(c, lagT_, w1_, k1_);
        offsetTargets(c);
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
        if (offT_[j] != off_[j]) {   // the same bounded law, so a changing offset is a glide and never a jump
            off_[j] += 0.25 * std::tanh((offT_[j] - off_[j]) / gap_);
            if (std::fabs(offT_[j] - off_[j]) < 1e-6) off_[j] = offT_[j];
        }
        double xl, xr;
        if (off_[j] == 0.0) {
            const ReadPos rp = splitPosition(n, lag_[j]);
            xl = h.L.cubic(rp.i, rp.mu);
            xr = h.R.cubic(rp.i, rp.mu);
        } else {
            const ReadPos pl = splitPosition(n, std::max(3.0, lag_[j] - off_[j]));
            const ReadPos pr = splitPosition(n, std::max(3.0, lag_[j] + off_[j]));
            xl = h.L.cubic(pl.i, pl.mu);
            xr = h.R.cubic(pr.i, pr.mu);
        }
        sL += w_[j] * lpL_[j].lowpass(xl, k_[j]);
        sR += w_[j] * lpR_[j].lowpass(xr, k_[j]);
    }
    oL = sL;
    oR = sR;
}

// =========================== Resonance §07.2 ===========================
Resonance::Coefs Resonance::compute(const CartControls& c, double cents) const {
    Coefs k{};
    const double tune = c.p0, decay = c.p1, m = clampd(c.p2 / 100.0, 0.0, 1.0);
    const double f0 = 440.0 * std::pow(2.0, (tune - 69.0 + cents / 100.0) / 12.0);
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
    split_ = ramp2_ = spread_ != 0.0;
    if (split_) { a_ = b_ = compute(c, -spread_); aR_ = bR_ = compute(c, spread_); }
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
        if (spread_ == 0.0 && !split_) b_ = compute(c);
        else {
            aR_ = split_ ? bR_ : a_;
            b_ = compute(c, -spread_);
            bR_ = compute(c, spread_);
            split_ = spread_ != 0.0;   // this ramp still runs apart; the next one starts from equal modes
            ramp2_ = true;
        }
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
        if (ramp2_) {
            // each ear its own pole; level and excitation from its own (equal) decay
            const bool on = aR_.active[i] && bR_.active[i];
            const std::complex<double> pr = on ? aR_.p[i] + t * (bR_.p[i] - aR_.p[i]) : p;
            const double gr = on ? aR_.g[i] + t * (bR_.g[i] - aR_.g[i]) : g;
            zR_[i] = pr * zR_[i] + gr * bR;
        } else zR_[i] = p * zR_[i] + g * bR;
        sL += v * zL_[i].real();
        sR += v * zR_[i].real();
    }
    if (ramp2_ && count_ == 0 && !split_ && spread_ == 0.0) ramp2_ = false;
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
    havePrev_ = false;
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
    double cL, cR;
    if (spread_ == 0.0) {
        const ReadPos rp = splitPosition(hist.now(), lag);
        T.kernel(rp.mu, SincTable::cutoffForSpeed(v), k);
        cL = T.read(hist.L, rp.i, rp.mu, k);
        cR = T.read(hist.R, rp.i, rp.mu, k);
        havePrev_ = false;
    } else {
        // the offset opens and closes over 5 ms at the turn-round and never reaches past the newest sample:
        // m x / sqrt(x^2 + m^2) is the smooth minimum of the wish x and the room m
        const double age = static_cast<double>(age_ - 1), edge = 0.005 * F_;
        const double wish = spread_ * static_cast<double>(L_) * raisedCos(age / edge) * raisedCos((static_cast<double>(L_) - age) / edge);
        const double room = std::max(0.0, std::min(lag - 32.0, 0.55 * F_ - lag));
        const double off = (wish > 0.0 && room > 0.0) ? wish * room / std::sqrt(wish * wish + room * room) : 0.0;
        double out[2];
        for (int e = 0; e < 2; ++e) {
            const double l = lag + (e == 0 ? -off : off);
            const double sp = havePrev_ ? 1.0 - (l - prevLag_[e]) : v;
            prevLag_[e] = l;
            const ReadPos rp = splitPosition(hist.now(), l);
            T.kernel(rp.mu, SincTable::cutoffForSpeed(sp), k);
            out[e] = T.read(e == 0 ? hist.L : hist.R, rp.i, rp.mu, k);
        }
        havePrev_ = true;
        cL = out[0];
        cR = out[1];
    }
    if (blend >= 1.0) { oL = cL; oR = cR; return; }
    oL = bL + blend * (cL - bL);
    oR = bR + blend * (cR - bR);
}

// =========================== Grain §08.2 ===========================
void Grain::prepare(double F) {
    F_ = F;
    const size_t L = static_cast<size_t>(std::lround(0.008 * F)), R = static_cast<size_t>(std::lround(0.007 * F));
    ref_.assign(L + 64, 0.0f);
    cand_.assign(2 * R + L + static_cast<size_t>(0.010 * F) + 64, 0.0f);
    refD_.assign(L + 64, 0.0f);
    candD_.assign(2 * R + L + 64, 0.0f);
    sq_.assign(cand_.size() + 1, 0.0);
}

namespace {
// n contiguous samples of one or both channels: which 0 mid, 1 left, 2 right. False if any is missing.
bool copyGuide(const SlotHistory& h, int64_t start, int n, int which, float* out) {
    for (int i = 0; i < n;) {
        const int m = std::min(History::kGuard, n - i);
        const float* l = h.L.span(start + i, m);
        const float* r = h.R.span(start + i, m);
        if (!l || !r) return false;
        if (which == 0) for (int j = 0; j < m; ++j) out[i + j] = 0.5f * (l[j] + r[j]);
        else std::copy(which == 1 ? l : r, (which == 1 ? l : r) + m, out + i);
        i += m;
    }
    return true;
}
double energy(const float* x, int n) { return static_cast<double>(dot(x, x, n)); }
} // namespace

// Best start for a grain that would read from n - d, so that it continues the sound ending at n - dRef. j is
// the extra distance. Candidates within `apart` samples of the reference's own place are left out.
bool Grain::searchOffset(const SlotHistory& h, int64_t n, int64_t dRef, int64_t d, double rate, int life, int apart, int64_t& jOut) {
    const bool lng = al_.mode != GrainAlign::Short;
    const int q = al_.mode == GrainAlign::LongFull ? 1 : std::max(1, static_cast<int>(std::lround(F_ / 48000.0)));
    // window, reach and coarse step in whole decimated samples, so every rate searches the same milliseconds
    const double Fd = F_ / q;
    const int Ld = static_cast<int>(std::lround((lng ? 0.008 : 0.002) * Fd)), Rd = static_cast<int>(std::lround((lng ? 0.007 : 0.0015) * Fd));
    const int step = std::max(1, static_cast<int>(std::lround((lng ? 0.0005 : 0.00025) * Fd)));
    const int L = Ld * q, R = Rd * q;
    // every read of the grain's life must stay inside the history
    const double travel = (1.0 - rate) * life, lo = 32.0 - std::min(0.0, travel), hi = h.L.capacity() - 64.0 - std::max(0.0, travel);
    const int jLo = static_cast<int>(std::max<double>(-R, std::ceil(lo - static_cast<double>(d))));
    const int jHi = static_cast<int>(std::min<double>(R, std::floor(hi - static_cast<double>(d))));
    if (jLo > 0 || jHi < 0) return false;
    // candidate j covers [n-d-j-L, n-d-j): one block holds them all, plus the 10 ms the onset check looks at
    const int t2 = static_cast<int>(std::lround(0.002 * F_)), t8 = static_cast<int>(std::lround(0.008 * F_));
    const int back = std::max(R + L, t2 + t8), len = back + R;
    const int64_t c0 = n - d - back;
    if (dRef < 0 || n - dRef - L < h.L.validFrom()) return false;
    if (!copyGuide(h, n - dRef - L, L, 0, ref_.data())) return false;
    int which = 0;
    {
        // mid, unless the sides cancel in it: then the louder ear, for the whole search
        double pm = energy(ref_.data(), L);
        double p[2];
        for (int e = 0; e < 2; ++e) {
            if (!copyGuide(h, n - dRef - L, L, e + 1, cand_.data())) return false;
            p[e] = energy(cand_.data(), L);
        }
        if (pm < 0.1 * 0.5 * (p[0] + p[1])) {
            which = p[1] > p[0] ? 2 : 1;
            if (!copyGuide(h, n - dRef - L, L, which, ref_.data())) return false;
        }
    }
    // the newest candidate samples may lie right behind the present; anything newer than n is never touched
    const int avail = static_cast<int>(std::min<int64_t>(len, h.L.writeIndex() - c0));
    if (avail < back || !copyGuide(h, c0, avail, which, cand_.data())) return false;
    const int jMin = std::max(jLo, back - avail);
    const double floorP = std::pow(10.0, al_.floorDb / 10.0), on = std::pow(10.0, al_.onsetDb / 10.0);
    const float* at0 = cand_.data() + back;   // sample n - d
    if (energy(ref_.data(), L) < floorP * L || energy(at0 - L, L) < floorP * L) return false;
    // an attack keeps its place
    const double pr = energy(at0 - t2, t2) / t2, pb = std::max(floorP, energy(at0 - t2 - t8, t8) / t8);
    if (pr > on * pb) return false;
    if (L > t2) {
        const double ra = energy(ref_.data() + L - t2, t2) / t2, rb = std::max(floorP, energy(ref_.data(), L - t2) / (L - t2));
        if (ra > on * rb) return false;
    }
    // energies of the reference and, through running sums, of every candidate window: the search itself is one dot product each
    auto sums = [this](const float* x, int m) { double s = 0; sq_[0] = 0; for (int i = 0; i < m; ++i) { s += static_cast<double>(x[i]) * x[i]; sq_[static_cast<size_t>(i + 1)] = s; } };
    auto corr = [&](const float* a, const float* b, int m) {
        return static_cast<double>(dot(a, b, m)) / std::sqrt(energy(a, m) * energy(b, m) + 1e-20);
    };
    auto taken = [&](int64_t jj) { return apart > 0 && std::llabs(d + jj - dRef) < apart; };
    struct Best { double s; int j; };
    auto better = [](double s, int j, const Best& b) {
        if (s != b.s) return s > b.s;
        return std::abs(j) != std::abs(b.j) ? std::abs(j) < std::abs(b.j) : j < b.j;
    };
    int j = 0;
    {
        const float* a = ref_.data();
        const float* b = cand_.data();
        int m = L, bk = back, held = avail;
        if (q > 1) {
            // average of q neighbours, then every q-th: enough low-pass for choosing a coarse place
            const float iq = 1.0f / static_cast<float>(q);
            for (int i = 0; i < Ld; ++i) { float s = 0; for (int k = 0; k < q; ++k) s += ref_[static_cast<size_t>(i * q + k)]; refD_[static_cast<size_t>(i)] = s * iq; }
            bk = Ld + Rd;
            const float* from = at0 - bk * q;
            const int nd = std::min(bk + Rd, (avail - (back - bk * q)) / q);
            for (int i = 0; i < nd; ++i) { float s = 0; for (int k = 0; k < q; ++k) s += from[i * q + k]; candD_[static_cast<size_t>(i)] = s * iq; }
            a = refD_.data();
            b = candD_.data();
            m = Ld;
            held = nd;
        }
        sums(b, held);
        const double ea = energy(a, m);
        auto down = [&](int v) { return v >= 0 ? v / q : -((-v) / q); };   // toward zero: stays inside the limits
        const int lo_ = std::max(down(jMin), -Rd), hi_ = std::min(down(jHi), Rd);
        Best best{-1e9, 0};
        auto score = [&](int jj) {
            const double r = static_cast<double>(jj) / Rd;
            const int at = bk - jj - m;
            const double eb = std::max(0.0, sq_[static_cast<size_t>(at + m)] - sq_[static_cast<size_t>(at)]);
            return static_cast<double>(dot(a, b + at, m)) / std::sqrt(ea * eb + 1e-20) - al_.penalty * r * r;
        };
        auto tryJ = [&](int jj) { if (taken(jj * q)) return; const double s = score(jj); if (better(s, jj, best)) best = {s, jj}; };
        for (int jj = 0; jj <= hi_; jj += step) tryJ(jj);
        for (int jj = -step; jj >= lo_; jj -= step) tryJ(jj);
        tryJ(lo_);
        tryJ(hi_);
        const int c = best.j;
        for (int jj = std::max(lo_, c - step); jj <= std::min(hi_, c + step); ++jj) if (jj != c) tryJ(jj);
        j = best.j * q;
        if (q > 1) {
            Best f{-1e9, 0};
            for (int jj = std::max(jMin, j - q); jj <= std::min(jHi, j + q); ++jj) {
                if (taken(jj)) continue;
                const double r = static_cast<double>(jj) / R, s = corr(ref_.data(), at0 - jj - L, L) - al_.penalty * r * r;
                if (better(s, jj, f)) f = {s, jj};
            }
            j = f.j;
        }
    }
    const double r0 = corr(ref_.data(), at0 - L, L);
    double rj = corr(ref_.data(), at0 - j - L, L);
    // the drawn place is kept unless another is clearly better; either way it must fit
    if (!(rj - r0 > al_.minGain)) { j = 0; rj = r0; }
    if (!(rj > al_.minCorr) || taken(j)) return false;
    if (lng) {
        // both halves must agree: a long window can score well on one loud half alone
        const int hw = L / 2;
        if (corr(ref_.data(), at0 - j - L, hw) < al_.halfCorr || corr(ref_.data() + hw, at0 - j - L + hw, L - hw) < al_.halfCorr) return false;
    }
    jOut = j;
    return true;
}

int Grain::roundedLength(double ms) const {
    const int L = static_cast<int>(std::ceil(F_ * ms / 1000.0));
    return std::max(4, (L + 3) / 4 * 4);
}

double Grain::unityWeight(const CartControls& c) const {
    const double s = clampd(c.p1 / 100.0, 0.0, 1.0);
    const double amt = std::max(s, std::fabs(c.p2) / 12.0);
    return 1.0 - clampd(amt / 0.01, 0.0, 1.0);
}

void Grain::launch(Cohort& co, int64_t birth, double pitchSt, double scatter, const SlotHistory* h) {
    const int slot = co.next;
    G& g = co.g[static_cast<size_t>(slot)];
    const G before = co.last >= 0 ? co.g[static_cast<size_t>(co.last)] : G{};
    co.next = (co.next + 1) % (mo_.rightLength > 1.0 ? 5 : 4);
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
    g.R = mo_.rightLength == 1.0 ? g.L : static_cast<int>(std::lround(co.L * mo_.rightLength));
    if (g.R > g.L) g.lag0 += std::ceil(std::max(0.0, r - 1.0) * (g.R - g.L));
    if (mo_.pan > 0.0) {
        // both draws are always taken, so switching movement on or off leaves the sequence of positions alone
        const double v = (mo_.paired && co.second) ? -co.pairV : sg;
        co.pairV = sg;
        co.second = !co.second;
        const double th = 0.25 * kPi * (1.0 + mo_.pan * std::min(1.0, S / 0.38) * v);
        g.gl = std::sqrt(2.0) * std::cos(th);
        g.gr = std::sqrt(2.0) * std::sin(th);
    } else co.second = false;
    // continuity: only a live launch, right now, after a preceding grain that runs at the same settled rate
    const bool same = co.last >= 0 && before.alive && before.rate == r;
    co.run = same ? co.run + 1 : 0;
    co.last = slot;
    g.match = 0;
    if (h && al_.mode != GrainAlign::Off && birth == h->now() && S > 0.0 && co.run >= 4 && (r == 1.0 || al_.pitched)) {
        const int life = std::max(g.L, g.R);
        const auto at = static_cast<int64_t>(g.lag0);
        int64_t j = 0;
        ++tried_;
        if (r == 1.0 && al_.ref != GrainAlign::Previous && searchOffset(*h, birth, 0, at, r, life, 0, j)) g.match = 2;
        else if (r != 1.0 || al_.ref != GrainAlign::Echo) {
            const double prev = before.lag0 + (1.0 - r) * static_cast<double>(birth - before.birth);
            if (searchOffset(*h, birth, std::llround(prev), at, r, life, static_cast<int>(al_.apartMs * F_ / 1000.0), j)) g.match = 1;
        }
        if (g.match) { g.lag0 += static_cast<double>(j); ++taken_; }
    }
}

void Grain::startCohort(Cohort& co, int L, int64_t now, double pitchSt, double scatter, bool) {
    co.L = L;
    co.on = true;
    co.next = 0;
    co.last = -1;
    co.run = 0;
    co.second = false;
    for (auto& g : co.g) g.alive = false;
    // pre-roll four grains at ages 3L/4, L/2, L/4, 0 (births in the past; invalid history reads as zero)
    for (int q = 3; q >= 0; --q) launch(co, now - static_cast<int64_t>(q) * (L / 4), pitchSt, scatter, nullptr);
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
    coherent_ = coherentEcho_ = 0.0;
    // pre-roll happens on the first tick, when the history clock is known
    co_[0].L = roundedLength(c.p0);
    co_[0].on = false;
}

double Grain::cohortOutSplice(Cohort& co, const SlotHistory& h, int64_t now, double& oL, double& oR) {
    const auto& T = SincTable::instance();
    float k[SincTable::kTaps];
    double s[2] = {0, 0}, ws[2] = {0, 0};
    for (auto& g : co.g) {
        if (!g.alive) continue;
        const int64_t age = now - g.birth;
        if (age >= std::max(g.L, g.R)) { g.alive = false; continue; }
        const double dist = g.lag0 + (1.0 - g.rate) * static_cast<double>(age);
        const ReadPos rp = splitPosition(now, dist);
        T.kernel(rp.mu, SincTable::cutoffForSpeed(g.rate), k);
        for (int e = 0; e < 2; ++e) {
            const int len = e == 0 ? g.L : g.R;
            if (age >= len) continue;
            const double w = 0.5 - 0.5 * std::cos(kTwoPi * static_cast<double>(age) / len);
            s[e] += w * (e == 0 ? g.gl : g.gr) * T.read(e == 0 ? h.L : h.R, rp.i, rp.mu, k);
            ws[e] += w;
        }
    }
    oL = ws[0] > 1e-12 ? s[0] / ws[0] : 0.0;
    oR = ws[1] > 1e-12 ? s[1] / ws[1] : 0.0;
    return ws[0];
}

double Grain::cohortOut(Cohort& co, const SlotHistory& h, int64_t now, double& oL, double& oR) {
    const auto& T = SincTable::instance();
    float k[SincTable::kTaps];
    double sL = 0, sR = 0, ws = 0;
    wMatch_ = wEcho_ = 0.0;
    if (mo_.rightLength != 1.0) return cohortOutSplice(co, h, now, oL, oR);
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
        if (g.match) { wMatch_ += w; if (g.match == 2) wEcho_ += w; }
        if (probeOn_) {
            const double v[3] = {w * g.gl * xl, w * g.gr * xr, 0.5 * w * (g.gl * xl + g.gr * xr)};
            for (int c = 0; c < 3; ++c) { probe_.net[c] += v[c]; probe_.sum[c] += std::fabs(v[c]); }
            probe_.weight += w;
        }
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
            launch(*co, co->nextLaunch, pitch, scatter, &h);
            co->nextLaunch += co->L / 4;
        }
    }

    if (probeOn_) probe_ = GrainProbe{};
    double aL, aR;
    lastWsum_ = cohortOut(co_[static_cast<size_t>(active_)], h, now, aL, aR);
    const double inv = lastWsum_ > 1e-12 ? 1.0 / lastWsum_ : 0.0;
    coherent_ = wMatch_ * inv;
    coherentEcho_ = wEcho_ * inv;
    if (xfLen_ > 0) {
        double nL, nR;
        const double wsB = cohortOut(co_[static_cast<size_t>(1 - active_)], h, now, nL, nR);
        const double x = raisedCos(static_cast<double>(now - xfStart_ + 1) / static_cast<double>(xfLen_));
        const double invB = wsB > 1e-12 ? 1.0 / wsB : 0.0;
        coherent_ += x * (wMatch_ * invB - coherent_);
        coherentEcho_ += x * (wEcho_ * invB - coherentEcho_);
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
