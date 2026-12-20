// T08-T11: Ripple, Resonance, Fold, Grain (§07, §08).
#include "analysis.hpp"
#include "test.hpp"

using namespace nnv;
using namespace nnvtool;

namespace {
SlotHistory makeHist(int frames) { SlotHistory h; h.allocate(frames); return h; }
}

TEST_CASE("T08_ripple", "Ripple anchor .2, weights .8 +-1e-5, sorted lags, smooth last-tap birth (§07.1)") {
    const double F = 48000;
    Ripple rp;
    rp.prepare(F);
    for (double dens : {0.0, 2.25 / 9.0, 1.0}) { // d = 3, 5.25, 12
        CartControls c{110, dens * 100, (2.0 - 0.6) / 3.4 * 100}; // lambda = 2
        std::array<double, 12> lag{}, w{}, k{};
        rp.targets(c, lag, w, k);
        double s = 0;
        bool sorted = true;
        for (int j = 0; j < 12; ++j) { s += w[static_cast<size_t>(j)]; if (j && w[static_cast<size_t>(j)] > 0 && lag[static_cast<size_t>(j)] < lag[static_cast<size_t>(j - 1)]) sorted = false; }
        const std::string key = "d" + std::to_string(3 + 9 * dens).substr(0, 4);
        t.expectRange(key + "_weight_sum", s, 0.8 - 1e-5, 0.8 + 1e-5);
        t.expect(sorted, key + " time centres sorted");
        t.metric(key + "_first_lag_ms", lag[0] * 1000 / F);
        t.metric(key + "_last_active_lag_ms", lag[static_cast<size_t>(std::min(11, static_cast<int>(3 + 9 * dens)))] * 1000 / F);
    }
    // smooth birth: tap weights are continuous in Density (no jumps when a new tap appears)
    double prevW[12] = {0}, worstJump = 0;
    for (int i = 0; i <= 1000; ++i) {
        CartControls c{110, i / 10.0, 55};
        std::array<double, 12> lag{}, w{}, k{};
        rp.targets(c, lag, w, k);
        if (i) for (int j = 0; j < 12; ++j) worstJump = std::max(worstJump, std::fabs(w[static_cast<size_t>(j)] - prevW[j]));
        for (int j = 0; j < 12; ++j) prevW[j] = w[static_cast<size_t>(j)];
    }
    t.expectRange("max_weight_step_per_0.1pct_density", worstJump, 0, 0.01);
    // impulse through the cartridge: anchor .2 at t=0 and taps at the computed lags (before LP)
    CartControls c{110, 42, 0};
    Ripple r2;
    r2.prepare(F);
    r2.reset(c);
    SlotHistory h = makeHist(static_cast<int>(0.55 * F) + 128);
    std::vector<double> y;
    for (int i = 0; i < 8000; ++i) {
        const double b = i == 0 ? 1.0 : 0.0;
        h.write(static_cast<float>(b), static_cast<float>(b));
        double l, rr;
        r2.tick(h, b, b, c, l, rr);
        y.push_back(l);
    }
    t.expectRange("anchor_at_zero", y[0], 0.2 - 1e-9, 0.2 + 1e-9);
    double tot = 0;
    for (size_t i = 1; i < y.size(); ++i) tot += y[i];
    t.expectRange("tap_dc_sum", tot, 0.8 - 2e-3, 0.8 + 2e-3);
    // shortest radius, max density: earliest tap lag >= 3 samples (cubic reader)
    CartControls cmin{12, 100, 50};
    std::array<double, 12> lag{}, w{}, k{};
    rp.targets(cmin, lag, w, k);
    t.expectRange("min_lag_samples", lag[0], 3, 1e9);
}

TEST_CASE("T09_resonance", "Modal fundamental within 1 cent, T60 within 1%, no mode above .45 Nyquist (§07.2)") {
    for (double F : {44100.0, 48000.0, 96000.0}) {
        Resonance r;
        r.prepare(F);
        for (double note : {36.0, 57.0, 81.0})
            for (double mat : {0.0, 50.0, 100.0})
                for (double decay : {0.12, 1.0, 4.0}) {
                    auto k = r.compute({note, decay, mat});
                    const double f0 = 440 * std::pow(2.0, (note - 69) / 12);
                    // simulate mode 1 from a -60 dBFS impulse, double precision
                    std::complex<double> z = 0;
                    const double imp = 1e-3;
                    const int n60 = static_cast<int>(std::lround(F * k.T[0]));
                    std::complex<double> z1 = 0;
                    for (int i = 0; i <= n60; ++i) {
                        z = k.p[0] * z + k.g[0] * (i == 0 ? imp : 0.0);
                        if (i == 1) z1 = z;
                    }
                    const double drop = 20 * std::log10(std::abs(z) / std::abs(k.g[0] * imp));
                    const double fEst = std::arg(z1 / (k.g[0] * imp)) * F / kTwoPi;
                    const std::string key = "F" + std::to_string(static_cast<int>(F)) + "_n" + std::to_string(static_cast<int>(note)) + "_m" + std::to_string(static_cast<int>(mat)) + "_T" + std::to_string(decay).substr(0, 4);
                    if (F == 48000.0) {
                        t.expectRange(key + "_cents", na::cents(fEst, f0), -1, 1);
                        t.expectRange(key + "_t60_drop_db", drop, -60.6, -59.4);
                    } else if (std::fabs(na::cents(fEst, f0)) > 1 || std::fabs(drop + 60) > 0.6) {
                        t.fail(key + " pitch/decay out of tolerance");
                    }
                    bool aboveOk = true;
                    for (int j = 1; j < 12; ++j) if (k.active[static_cast<size_t>(j)] && k.f[static_cast<size_t>(j)] / F >= 0.45) aboveOk = false;
                    t.expect(aboveOk, key + " no active mode at/above .45 F");
                }
    }
    // material stretches upper partials; at material 0 the partials are harmonic
    Resonance r;
    r.prepare(48000);
    auto k0 = r.compute({57, 1, 0}), k1 = r.compute({57, 1, 100});
    t.expectRange("m0_partial5_ratio", k0.f[4] / k0.f[0], 5 - 1e-9, 5 + 1e-9);
    t.metric("m100_partial5_ratio", k1.f[4] / k1.f[0]);
    t.expect(k1.f[4] / k1.f[0] > 5.1, "material stretches upper modes");
    // tuned ringing through the whole cartridge (knee on): dominant output frequency equals Tune
    Resonance rr;
    rr.prepare(48000);
    CartControls c{57, 1, 35};
    rr.reset(c);
    std::vector<double> y;
    for (int i = 0; i < 48000; ++i) { double l, rgt; rr.tick(i == 0 ? 0.1 : 0.0, i == 0 ? 0.1 : 0.0, c, l, rgt); y.push_back(l); }
    t.expectRange("ringing_peak_hz", na::peakFrequency(y, 4800, 48000, 48000, 100, 400), 220 * std::pow(2.0, -1 / 1200.0), 220 * std::pow(2.0, 1 / 1200.0));
    // sustained resonant input: knee bounds the output below its 1.25 asymptote
    Resonance rs;
    rs.prepare(48000);
    rs.reset(c);
    double mx = 0;
    std::vector<double> ys;
    for (int i = 0; i < 96000; ++i) { const double b = 0.5 * std::sin(kTwoPi * 220 * i / 48000.0); double l, rgt; rs.tick(b, b, c, l, rgt); mx = std::max(mx, std::fabs(l)); ys.push_back(l); }
    t.expectRange("sustained_peak", mx, 0, 1.25 + 1e-9);
    // long notes must not flatten: the settled sustained output stays sinusoidal (low H3)
    const double a1 = na::binAmplitude(ys, 48000, 48000, 220, 48000), a3 = na::binAmplitude(ys, 48000, 48000, 660, 48000);
    t.expectRange("sustained_h3_dbc", na::db(a3 / a1), -300, -40);
    t.metric("knee_samples_sustained", rs.kneeEngagements());
}

TEST_CASE("T10_fold", "Fold full depth reverses for h=.3,.4,.5; fractions match §17 within 2 samples; depth 0 identity") {
    const double F = 48000;
    const double expectFrac[3] = {0.1542, 0.2054, 0.2567};
    int idx = 0;
    for (double sym : {0.0, 50.0, 100.0}) {
        Fold f;
        f.prepare(F);
        f.reset();
        SlotHistory h = makeHist(static_cast<int>(0.55 * F) + 128);
        CartControls c{100, 100, sym};
        int neg = 0, total = 0;
        double vmin = 9, vmax = -9, prevLag = -1, maxJump = 0;
        const int L = 4800;
        for (int i = 0; i < 3 * L; ++i) {
            h.write(0.f, 0.f);
            double l, r;
            f.tick(h, 0, 0, c, l, r);
            if (i >= L && i < 2 * L) {
                const double v = f.lastSpeed();
                vmin = std::min(vmin, v);
                vmax = std::max(vmax, v);
                if (v < 0) ++neg;
                ++total;
            }
            const double hh = 0.30 + 0.20 * sym / 100;
            const double u = static_cast<double>(i % L) / L;
            const double lag = L * Fold::shape(u, 0.92 * hh, hh);
            if (prevLag >= 0) maxJump = std::max(maxJump, std::fabs(lag - prevLag));
            prevLag = lag;
        }
        const std::string k = "h" + std::to_string(30 + static_cast<int>(sym / 5));
        t.expectRange(k + "_reverse_fraction", static_cast<double>(neg) / total, expectFrac[idx] - 2.0 / L, expectFrac[idx] + 2.0 / L);
        t.expectRange(k + "_min_speed", vmin, -0.4452, -0.4450);
        t.metric(k + "_max_speed", vmax);
        t.expectRange(k + "_max_lag_step_samples", maxJump, 0, 1.0 + 0.46 * kPi * (0.3 + 0.2 * sym / 100) / (0.7 - 0.2 * sym / 100) + 1e-6);
        ++idx;
    }
    // depth 0: exact identity (c == b)
    Fold f;
    f.prepare(F);
    f.reset();
    SlotHistory h = makeHist(static_cast<int>(0.55 * F) + 128);
    bool same = true;
    for (int i = 0; i < 20000; ++i) {
        const double b = std::sin(i * 0.01);
        h.write(static_cast<float>(b), static_cast<float>(b));
        double l, r;
        f.tick(h, b, b, {0, 145, 50}, l, r);
        if (l != b || r != b) same = false;
    }
    t.expect(same, "depth zero is an exact identity");
    // reversal audibly present: a rising chirp read back contains falling sections at full depth
    Fold g;
    g.prepare(F);
    g.reset();
    SlotHistory hc = makeHist(static_cast<int>(0.55 * F) + 128);
    std::vector<double> y, v;
    for (int i = 0; i < 48000; ++i) {
        const double b = static_cast<double>(i);  // time-stamp ramp: output value = read position
        hc.write(static_cast<float>(b), static_cast<float>(b));
        double l, r;
        g.tick(hc, b, b, {100, 100, 50}, l, r);
        y.push_back(l);
        v.push_back(g.lastSpeed());
    }
    // the rendered read position moves in the direction of the analytic speed (float timestamps: skip |v| < .02)
    int agree = 0, checked = 0, back = 0;
    for (size_t i = 9600; i < 19200; ++i) { // exactly two 4800-sample cycles
        if (v[i + 1] < 0) ++back;
        if (std::fabs(v[i + 1]) < 0.02) continue;
        ++checked;
        if ((y[i + 1] - y[i] < 0) == (v[i + 1] < 0)) ++agree;
    }
    t.expectRange("timestamp_direction_agreement", static_cast<double>(agree) / checked, 0.995, 1.0);
    t.expectRange("timestamp_backward_fraction", back / 9600.0, 0.2054 - 0.002, 0.2054 + 0.002);
}

TEST_CASE("T11_grain", "Grain: no future reads, weight sum 2 +-1e-5, deterministic, exact unison null") {
    const double F = 48000;
    auto run = [&](CartControls c, int n, std::vector<double>* out, Grain& g, std::vector<CartControls>* sched = nullptr) {
        g.prepare(F);
        g.reset(c);
        SlotHistory h = makeHist(static_cast<int>(0.55 * F) + 128);
        double wmin = 9, wmax = -9;
        for (int i = 0; i < n; ++i) {
            if (sched && !sched->empty()) c = (*sched)[static_cast<size_t>(i) * sched->size() / static_cast<size_t>(n)];
            const double b = std::sin(kTwoPi * 330 * i / F) * (1 + 0.3 * std::sin(i * 0.0007));
            h.write(static_cast<float>(b), static_cast<float>(b * 0.9));
            double l, r;
            g.tick(h, b, b * 0.9, c, l, r);
            if (out) out->push_back(l);
            if (!g.exchanging() && i > 20000) { wmin = std::min(wmin, g.lastWeightSum()); wmax = std::max(wmax, g.lastWeightSum()); }
        }
        return std::pair<double, double>{wmin, wmax};
    };
    for (double pitch : {-12.0, 0.0, 12.0})
        for (double scatter : {0.0, 100.0}) {
            Grain g;
            auto w = run({64, scatter, pitch}, 96000, nullptr, g);
            const std::string k = "p" + std::to_string(static_cast<int>(pitch)) + "_s" + std::to_string(static_cast<int>(scatter));
            t.expectRange(k + "_wsum_min", w.first, 2 - 1e-5, 2 + 1e-5);
            t.expectRange(k + "_wsum_max", w.second, 2 - 1e-5, 2 + 1e-5);
            t.expectRange(k + "_min_lag_ok", g.maxReadLagFromNow(), 32, 0.55 * F);
        }
    // size automation: cohorts exchange, determinism across runs
    std::vector<CartControls> sched;
    for (int i = 0; i < 40; ++i) sched.push_back({12 + 148 * (0.5 + 0.5 * std::sin(i * 0.7)), 38, i % 2 ? 7.0 : -5.0});
    std::vector<double> a, b;
    Grain g1, g2;
    run({64, 38, 0}, 96000, &a, g1, &sched);
    run({64, 38, 0}, 96000, &b, g2, &sched);
    t.expect(a == b, "same seed and timeline repeat bit-exactly");
    t.metric("launches", static_cast<double>(g1.launches()));
    bool fin = true;
    for (double v : a) if (!std::isfinite(v)) fin = false;
    t.expect(fin, "finite under size automation");
    // exact unison null: S=0, pitch 0 -> c == b
    Grain u;
    u.prepare(F);
    CartControls cu{64, 0, 0};
    u.reset(cu);
    SlotHistory h = makeHist(static_cast<int>(0.55 * F) + 128);
    bool nullOk = true;
    for (int i = 0; i < 20000; ++i) {
        const double bv = std::sin(i * 0.013);
        h.write(static_cast<float>(bv), static_cast<float>(bv));
        double l, r;
        u.tick(h, bv, bv, cu, l, r);
        if (l != bv || r != bv) nullOk = false;
    }
    t.expect(nullOk, "unison with zero scatter returns b exactly");
}
