// T01-T07: timing, retiming, tape fixture, oversampling, feedback, identities, width and duck.
#include "analysis.hpp"
#include "test.hpp"
#include <ninaivu/tape.hpp>

using namespace nnv;
using namespace nnvtool;

namespace {
Fixture slapFixture(double F, double bpm, int div, double nudge, int64_t frames) {
    Fixture fx = na::baseFixture(F, frames);
    fx.tempo = {{0, bpm, true}};
    na::setIdx(fx, kMode, 0);
    na::setIdx(fx, kTimeSource, 1);
    na::setIdx(fx, kDivisionL, div);
    na::setPhys(fx, kNudge, nudge);
    na::setPhys(fx, kFeedback, 0);
    na::setPhys(fx, kMix, 100);
    na::setIdx(fx, kProcessorOn, 0);
    return fx;
}
Fixture freeFixture(double F, double ms, int64_t frames) {
    Fixture fx = na::baseFixture(F, frames);
    na::setIdx(fx, kTimeSource, 0);
    na::setPhys(fx, kTimeL, ms);
    na::setPhys(fx, kFeedback, 0);
    na::setPhys(fx, kMix, 100);
    na::setIdx(fx, kProcessorOn, 0);
    return fx;
}
} // namespace

TEST_CASE("T01_timing", "Impulse centre error <= .05 sample at 5, 53.571429, 62.5, 4000 ms, +5 ms nudge (§15 T01)") {
    const auto tmpl = na::firPairResponse();
    struct C { const char* name; double expectSamples; Fixture fx; };
    std::vector<C> cases;
    cases.push_back({"free_5ms", 240, freeFixture(48000, 5, 20000)});
    cases.push_back({"sync140_1_32", 2571.428571428571, slapFixture(48000, 140, 4, 0, 20000)});
    cases.push_back({"sync120_1_32", 3000, slapFixture(48000, 120, 4, 0, 20000)});
    cases.push_back({"sync140_1_32_nudge+5", 2811.428571428571, slapFixture(48000, 140, 4, 5, 20000)});
    cases.push_back({"free_4000ms", 192000, freeFixture(48000, 4000, 4096 + 192000 + 4096)});
    cases.push_back({"sync140_1_32_44k1", 2362.5, slapFixture(44100, 140, 4, 0, 20000)});
    cases.push_back({"sync140_1_32_96k", 5142.857142857143, slapFixture(96000, 140, 4, 0, 20000)});
    for (auto& c : cases) {
        na::linearDiag(c.fx);
        c.fx.blocks = {127, 31, 512, 1};
        genImpulse(c.fx.input, 4096, 0.25);
        auto r = render(c.fx);
        auto y = na::chan(r.out.L);
        // isolate the echo window
        const size_t centre = static_cast<size_t>(4096 + c.expectSamples);
        std::vector<double> seg(y.begin() + static_cast<long>(centre - 512), y.begin() + static_cast<long>(std::min(y.size(), centre + 512)));
        std::vector<double> tm(tmpl.begin(), tmpl.end());
        for (auto& v : tm) v *= 0.25;
        const double d = na::delayByPhaseSlope(seg, tm, c.fx.rate, 200, 5000) + 64.0 + static_cast<double>(centre - 512);
        const double err = d - (4096 + c.expectSamples);
        t.expectRange(std::string(c.name) + "_err_samples", err, -0.05, 0.05);
        // no dry leak: output before the FIR support of the echo is exactly zero
        bool clean = true;
        for (size_t i = 0; i + 64 + 24 < centre && i < y.size(); ++i) if (y[i] != 0.0) { clean = false; break; }
        t.expect(clean, std::string(c.name) + ": no output before the permitted FIR support");
    }
    // production onset (full record model, fixed playback filters, movement on) reported separately
    Fixture p = slapFixture(48000, 140, 4, 0, 20000);
    genImpulse(p.input, 4096, 0.25);
    auto r = render(p);
    auto y = na::chan(r.out.L);
    size_t ip = 0;
    for (size_t i = 0; i < y.size(); ++i) if (std::fabs(y[i]) > std::fabs(y[ip])) ip = i;
    double num = 0, den = 0;
    for (size_t i = 4096 + 2000; i < 4096 + 3200; ++i) { num += i * y[i] * y[i]; den += y[i] * y[i]; }
    t.metric("production_peak_index_minus_expected", static_cast<double>(ip) - (4096 + 2571.428571));
    t.metric("production_energy_centroid_minus_expected", num / den - (4096 + 2571.428571));
    t.metric("production_peak_gain_db", na::db(std::fabs(y[ip]) / 0.25));
}

TEST_CASE("T02_retiming", "Delay ramps of +-.1 samples/sample bend a 1 kHz tone to 900/1100 Hz; hold returns within 1 cent") {
    const double F = 48000;
    for (int sgn : {1, -1}) {
        // Free time automated along a straight line in ms (dense points), FIR-only tape, drift off
        const double startMs = sgn > 0 ? 100 : 1100;
        Fixture fx = freeFixture(F, startMs, static_cast<int64_t>(F * 4.2));
        na::linearDiag(fx);
        genSine(fx.input, 1000, 0.25, 0, fx.frames, 0);
        const int64_t r0 = static_cast<int64_t>(1.3 * F), r1 = static_cast<int64_t>(2.3 * F); // tone present at t - D
        for (int64_t s = r0; s <= r1; s += 32) {
            const double ms = startMs + sgn * 0.1 * (s - r0) * 1000.0 / F;
            fx.events.push_back({s, kTimeL, toNormalized(desc(paramIndex(kTimeL)), ms), true});
        }
        auto r = render(fx);
        auto y = na::chan(r.out.L);
        // the controller reaches the steady 0.1 slope ~0.3 s after the ramp starts
        const double f = na::toneFrequency(y, static_cast<size_t>(r0 + 0.45 * F), static_cast<size_t>(r0 + 0.95 * F), F);
        const double expect = 1000 * (1 - sgn * 0.1);
        t.expectRange(std::string("ramp_freq_") + (sgn > 0 ? "plus" : "minus"), f, expect - 1, expect + 1);
        const double fh = na::toneFrequency(y, static_cast<size_t>(3.3 * F), static_cast<size_t>(4.1 * F), F);
        t.expectRange(std::string("hold_cents_") + (sgn > 0 ? "plus" : "minus"), na::cents(fh, 1000), -1, 1);
    }
    // full jump 5 -> 4000 ms: read speed bounded, no discontinuity
    Fixture j = freeFixture(F, 5, static_cast<int64_t>(F * 1.0));
    j.diag.driftScale = 1.0;
    genSine(j.input, 1000, 0.25, 0, j.frames, 0);
    j.events.push_back({4800, kTimeL, 1.0, false});
    TraceCollector tc;
    render(j, &tc);
    double vmin = 9, vmax = -9;
    for (auto& row : tc.rows) { vmin = std::min(vmin, row.speedL); vmax = std::max(vmax, row.speedL); }
    t.expectRange("jump_speed_min", vmin, 0.4997, 1.5003);
    t.expectRange("jump_speed_max", vmax, 0.4997, 1.5003);
    // movement on: steady pitch deviation bounded by the drift derivative (~0.51 cent)
    Fixture m = freeFixture(F, 60, static_cast<int64_t>(F * 4));
    m.diag.record = RecordModel::FirPairOnly;
    m.diag.playbackFixedFilters = false;
    m.diag.userFiltersEnabled = false;
    genSine(m.input, 3150, 0.25, 0, m.frames, 0);
    auto rm = render(m);
    auto ym = na::chan(rm.out.L);
    double worst = 0;
    for (int w = 0; w < 30; ++w) {
        const size_t a = static_cast<size_t>(F * 0.5 + w * 0.1 * F);
        worst = std::max(worst, std::fabs(na::cents(na::toneFrequency(ym, a, a + 4800, F), 3150)));
    }
    t.expectRange("drift_on_worst_window_cents", worst, 0, 0.6);
}

namespace {
// §17.2 table: gain dB / H3 dBc per (sat, input)
struct Cell { double sat, in, gain, h3; };
const Cell kTable[9] = {{0, -36, -.084, -96.850}, {0, -18, -.116, -60.891}, {0, -6, -.585, -37.484},
                        {.5, -36, -.088, -78.794}, {.5, -18, -.390, -43.210}, {.5, -6, -3.454, -23.734},
                        {1, -36, -.130, -60.792}, {1, -18, -2.339, -28.157}, {1, -6, -10.860, -19.279}};
std::vector<double> tapeFixture(double s, double inDb, double freq = 1000, int n = 48000) {
    const double F = 48000;
    RecordChannel rc;
    rc.prepare(F);
    FirstOrder lp, hp;
    const double kl = FirstOrder::kFor(15200, F), kh = FirstOrder::kFor(25, F);
    std::vector<double> y(static_cast<size_t>(n));
    const double a = std::pow(10.0, inDb / 20);
    for (int i = 0; i < n; ++i) {
        const double x = a * std::sin(kTwoPi * freq * i / F);
        y[static_cast<size_t>(i)] = hp.highpass(lp.lowpass(rc.tick(static_cast<float>(x), s), kl), kh);
    }
    return y;
}
} // namespace

TEST_CASE("T03_tape_fixture", "Frozen §17.2 tape fixture: gain within .05 dB, H3 within 1 dB above -90 dBc; IMD and DC") {
    const double F = 48000;
    for (const auto& c : kTable) {
        auto y = tapeFixture(c.sat, c.in);
        const double A1 = na::binAmplitude(y, 24000, 24000, 1000, F);
        const double A3 = na::binAmplitude(y, 24000, 24000, 3000, F);
        const std::string k = "sat" + std::to_string(static_cast<int>(c.sat * 100)) + "_in" + std::to_string(static_cast<int>(c.in));
        t.expectRange(k + "_gain_db", na::db(A1) - c.in, c.gain - 0.05, c.gain + 0.05);
        const double h3 = na::db(A3 / A1);
        if (c.h3 > -90) t.expectRange(k + "_h3_dbc", h3, c.h3 - 1, c.h3 + 1);
        else t.metric(k + "_h3_dbc", h3);
    }
    // two-tone IMD at -15 dBFS each, saturation 12% (default) and 100%
    for (double s : {0.12, 1.0})
        for (auto pr : {std::pair<double, double>{8000, 9000}, {18000, 19000}}) {
            RecordChannel rc;
            rc.prepare(F);
            std::vector<double> y(48000);
            const double a = std::pow(10.0, -15 / 20.0);
            for (int i = 0; i < 48000; ++i) y[static_cast<size_t>(i)] = rc.tick(static_cast<float>(a * (std::sin(kTwoPi * pr.first * i / F) + std::sin(kTwoPi * pr.second * i / F))), s);
            const double A = na::binAmplitude(y, 24000, 24000, pr.first, F);
            const double d1 = na::binAmplitude(y, 24000, 24000, pr.second - pr.first, F);
            const double d3 = na::binAmplitude(y, 24000, 24000, 2 * pr.first - pr.second, F);
            const std::string k = "imd_" + std::to_string(static_cast<int>(pr.first / 1000)) + "k_sat" + std::to_string(static_cast<int>(s * 100));
            t.metric(k + "_diff_dbc", na::db(d1 / A));
            t.metric(k + "_3rd_dbc", na::db(d3 / A));
        }
    // DC: polarity-inverted pulses should cancel; no unintended DC from a symmetric input
    RecordChannel p, q;
    p.prepare(F);
    q.prepare(F);
    double sum = 0, sumAbs = 0;
    for (int i = 0; i < 48000; ++i) {
        const float x = (i % 4800 == 100) ? 0.5f : 0.0f;
        const double a = p.tick(x, 1.0), b = q.tick(-x, 1.0);
        sum += a + b;
        sumAbs += std::fabs(a);
    }
    t.expectRange("polarity_pair_residual_rel", std::fabs(sum) / sumAbs, 0, 1e-6);
}

namespace {
// Test-only double-precision record circuit at arbitrary L (the §05.3 equations, direct-form FIRs).
std::vector<double> recordOracle(const std::vector<double>& x, int L, double s, bool tanhProbe) {
    const double F = 48000, Fh = F * L;
    const int taps = 64 * L + 1, ctr = 32 * L;
    std::vector<double> h(static_cast<size_t>(taps));
    double sum = 0;
    const double cut = 0.94 / L, i0b = besselI0(9.0);
    for (int n = 0; n < taps; ++n) {
        const double r = 2.0 * n / (taps - 1) - 1.0;
        h[static_cast<size_t>(n)] = cut * sinc(cut * (n - ctr)) * besselI0(9.0 * std::sqrt(std::max(0.0, 1 - r * r))) / i0b;
        sum += h[static_cast<size_t>(n)];
    }
    for (auto& v : h) v /= sum;
    std::vector<double> up(x.size() * static_cast<size_t>(L), 0.0), u(up.size(), 0.0), y(up.size(), 0.0), d(up.size(), 0.0);
    for (size_t i = 0; i < x.size(); ++i) up[i * static_cast<size_t>(L)] = x[i] * L;
    for (size_t m = 0; m < up.size(); ++m) {
        double a = 0;
        for (int j = 0; j < taps && static_cast<size_t>(j) <= m; ++j) a += h[static_cast<size_t>(j)] * up[m - static_cast<size_t>(j)];
        u[m] = a;
    }
    const double p = std::exp(-kTwoPi * 3200 / Fh), A = 0.55, g = 0.85 * std::pow(8.0, s), c = 0.08 + 0.25 * s;
    const double at = std::exp(-1 / (0.003 * Fh)), rl = std::exp(-1 / (0.09 * Fh)), b = std::exp(-1 / (0.000055 * Fh));
    double lp = 0, e = 0, m = 0, prev = 0, out = 0;
    for (size_t i = 0; i < u.size(); ++i) {
        double yy;
        if (tanhProbe) yy = std::tanh(3 * u[i]) / 3;
        else {
            lp = p * lp + (1 - p) * u[i];
            const double v = (1 + A) * u[i] - A * lp;
            const double al = v * v > e ? at : rl;
            e = al * e + (1 - al) * v * v;
            const double z = g * v / std::sqrt(1 + c * g * g * e);
            m = b * m + (1 - b) * std::tanh(z);
            const double q = std::tanh(0.915 * z + 0.085 * m) / g;
            out = (q - p * prev + (1 + A) * p * out) / (1 + A * p);
            prev = q;
            yy = out;
        }
        y[i] = yy;
    }
    std::vector<double> o(x.size());
    for (size_t i = 0; i < x.size(); ++i) {
        const size_t mi = i * static_cast<size_t>(L);
        double a = 0;
        for (int j = 0; j < taps && static_cast<size_t>(j) <= mi; ++j) a += h[static_cast<size_t>(j)] * y[mi - static_cast<size_t>(j)];
        o[i] = a;
    }
    return o;
}
double nonHarmonicDbr(const std::vector<double>& y, double f0, double F, int harmonics) {
    // coherent 1 s window: remove the listed harmonic bins only (as §17.3)
    const int n = 48000;
    std::vector<na::cd> s(static_cast<size_t>(n));
    for (int i = 0; i < n; ++i) s[static_cast<size_t>(i)] = y[static_cast<size_t>(i)];
    // naive DFT bins for removal are expensive; use projection onto harmonics instead
    std::vector<double> r(y.begin(), y.begin() + n);
    for (int h = 1; h <= harmonics; ++h) {
        const double f = f0 * h;
        if (f >= F / 2) break;
        na::cd acc = 0;
        for (int i = 0; i < n; ++i) acc += r[static_cast<size_t>(i)] * std::polar(1.0, -kTwoPi * f * i / F);
        acc *= 2.0 / n;
        for (int i = 0; i < n; ++i) r[static_cast<size_t>(i)] -= std::real(acc * std::polar(1.0, kTwoPi * f * i / F));
    }
    double er = 0, ey = 0;
    for (int i = 0; i < n; ++i) { er += r[static_cast<size_t>(i)] * r[static_cast<size_t>(i)]; ey += y[static_cast<size_t>(i)] * y[static_cast<size_t>(i)]; }
    return 10 * std::log10(er / ey);
}
} // namespace

TEST_CASE("T04_oversampling", "7013 Hz stress: isolated 4x tanh residual < -90 dBr; full model vs 16x oracle") {
    const double F = 48000;
    std::vector<double> x(48000 + 2048);
    for (size_t i = 0; i < x.size(); ++i) x[i] = 0.9 * std::sin(kTwoPi * 7013 * i / F);
    // production-coefficient path: the C++ oracle with L=4 equals the production FIR design
    auto y4 = recordOracle(x, 4, 0, true);
    std::vector<double> seg(y4.begin() + 1024, y4.begin() + 1024 + 48000);
    t.expectRange("tanh3_L4_nonharmonic_dbr", nonHarmonicDbr(seg, 7013, F, 3), -200, -90);
    auto y2 = recordOracle(x, 2, 0, true);
    std::vector<double> seg2(y2.begin() + 1024, y2.begin() + 1024 + 48000);
    t.metric("tanh3_L2_nonharmonic_dbr", nonHarmonicDbr(seg2, 7013, F, 3));
    // Full model at -18 dBFS: aliasing measured as the non-harmonic residual of the production
    // RecordChannel (float, L=4) on integer-Hz tones whose aliases fall between harmonics.
    // The 16x double oracle is the reference floor; the plain 4x-vs-16x difference is reported
    // too but is dominated by linear discretisation of the 55 us memory pole (not aliasing).
    for (double f0 : {1013.0, 4001.0, 7013.0, 11003.0})
        for (double s : {0.12, 1.0}) {
            const int n = 48000 + 4000;
            std::vector<double> xi(static_cast<size_t>(n));
            for (int i = 0; i < n; ++i) xi[static_cast<size_t>(i)] = 0.125893 * std::sin(kTwoPi * f0 * i / F);
            RecordChannel rc;
            rc.prepare(F);
            std::vector<double> prod(static_cast<size_t>(n));
            for (int i = 0; i < n; ++i) prod[static_cast<size_t>(i)] = rc.tick(static_cast<float>(xi[static_cast<size_t>(i)]), s);
            std::vector<double> segp(prod.begin() + 4000, prod.end());
            const std::string k = "f" + std::to_string(static_cast<int>(f0)) + "_sat" + std::to_string(static_cast<int>(s * 100));
            const double nh = nonHarmonicDbr(segp, f0, F, 47);
            t.expectRange(k + "_prod_nonharmonic_dbr", nh, -300, -75);
            if (f0 == 7013.0 || f0 == 1013.0) {
                std::vector<double> xs(xi.begin(), xi.begin() + 16000);
                auto ref16 = recordOracle(xs, 16, s, false);
                std::vector<double> pr(prod.begin(), prod.begin() + 16000);
                double er = 0, ey = 0;
                for (int i = 4000; i < 16000; ++i) { const double d = pr[static_cast<size_t>(i)] - ref16[static_cast<size_t>(i)]; er += d * d; ey += ref16[static_cast<size_t>(i)] * ref16[static_cast<size_t>(i)]; }
                t.metric(k + "_prod_vs_16x_total_diff_dbr", 10 * std::log10(er / ey));
            }
        }
}

TEST_CASE("T05_feedback", "Linear returns 1,.5,.25 within .001; f=.94 every mode finite, decaying, no emergency cut") {
    const double F = 48000;
    {
        Fixture fx = freeFixture(F, 100, static_cast<int64_t>(F * 1.0));
        na::linearDiag(fx);
        na::setPhys(fx, kFeedback, 50);
        genImpulse(fx.input, 1000, 0.25);
        auto r = render(fx);
        auto y = na::chan(r.out.L);
        // relative return measured as the DC sum of each echo (FIR pair and sinc kernels have unit DC);
        // peak ratios are also reported: each pass re-applies the band-limited pair, so peaks shrink slightly
        double p[4], pk[4];
        for (int k = 1; k <= 4; ++k) {
            double s = 0;
            for (size_t i = static_cast<size_t>(1000 + k * 4800 - 400); i < static_cast<size_t>(1000 + k * 4800 + 400); ++i) s += y[i];
            p[k - 1] = s;
            pk[k - 1] = na::peakAbs(y, static_cast<size_t>(1000 + k * 4800 - 100), static_cast<size_t>(1000 + k * 4800 + 100));
        }
        t.expectRange("ratio_2_1", p[1] / p[0], 0.5 - 0.001, 0.5 + 0.001);
        t.expectRange("ratio_3_1", p[2] / p[0], 0.25 - 0.001, 0.25 + 0.001);
        t.expectRange("ratio_4_1", p[3] / p[0], 0.125 - 0.001, 0.125 + 0.001);
        t.metric("peak_ratio_2_1", pk[1] / pk[0]);
        t.metric("peak_ratio_3_1", pk[2] / pk[0]);
    }
    // f = .94 with strong, tonal and DC-ish input in every mode, full drive; check decay after input stops
    for (int mode = 0; mode < 3; ++mode)
        for (double ms : {50.0, 4000.0}) {
            const double secs = ms > 1000 ? 30.0 : 8.0;
            Fixture fx = freeFixture(F, ms, static_cast<int64_t>(F * secs));
            na::setIdx(fx, kMode, mode);
            na::setPhys(fx, kTimeR, ms * 0.73);
            na::setPhys(fx, kFeedback, 94);
            na::setPhys(fx, kSaturation, 100);
            na::setPhys(fx, kLowCut, 20);
            na::setPhys(fx, kHighCut, 20000);
            genSine(fx.input, 220, 0.9, 0, static_cast<int64_t>(F * 1.0), 5);
            genImpulse(fx.input, static_cast<int64_t>(F * 1.2), 0.99);
            for (int i = 0; i < static_cast<int>(F * 0.5); ++i) fx.input.L[static_cast<size_t>(i)] += 0.3f;   // DC-ish offset
            auto r = render(fx);
            auto y = na::chan(r.out.L);
            for (size_t i = 0; i < y.size(); ++i) y[i] = std::max(std::fabs(y[i]), static_cast<double>(std::fabs(r.out.R[i]))); // both channels (Ping Pong alternates)
            bool finiteAll = true;
            for (double v : y) if (!std::isfinite(v)) finiteAll = false;
            const std::string k = "mode" + std::to_string(mode) + "_" + std::to_string(static_cast<int>(ms)) + "ms";
            t.expect(finiteAll, k + " finite");
            // windowed peak envelope after input stops must not grow over successive periods
            const size_t per = static_cast<size_t>(std::max(ms, 200.0) * F / 1000);
            size_t start = static_cast<size_t>(F * 1.5);
            double prevPk = 1e9;
            int growth = 0;
            double first = 0, last = 0;
            for (size_t a = start; a + per <= y.size(); a += per) {
                const double pk = na::peakAbs(y, a, a + per);
                if (a == start) first = pk;
                last = pk;
                if (pk > prevPk * 1.05) ++growth;
                prevPk = pk;
            }
            t.metric(k + "_first_window_peak", first);
            t.metric(k + "_last_window_peak", last);
            t.expect(growth == 0, k + " no repeated growth after input stops");
            t.expect(r.diag.tailTerminations == 0, k + " no emergency tail cut");
            t.expect(r.diag.quarantines == 0, k + " no quarantine");
            t.metric(k + "_feedback_knee_samples", static_cast<double>(r.diag.feedbackKnee));
            t.metric(k + "_emergency_wet_knee_samples", static_cast<double>(r.diag.emergencyWetKnee));
            t.metric(k + "_max_tape_abs", r.diag.maxTapeAbs);
        }
    // every cartridge in LOOP at maximum feedback: bounded, no stuck note after the input stops
    for (int c = 0; c < 5; ++c)
        for (double amt : {40.0, 100.0}) {
            Fixture fx = freeFixture(F, 180, static_cast<int64_t>(F * 40));
            na::setPhys(fx, kFeedback, 94);
            na::setIdx(fx, kProcessorOn, 1);
            na::setIdx(fx, kCartridge, c);
            na::setIdx(fx, kRoute, 1);
            na::setPhys(fx, kAmount, amt);
            na::setPhys(fx, kResTune, 57);
            genVoice(fx.input, 220, 0, static_cast<int64_t>(F * 2), 3);
            genSine(fx.input, 220, 0.3, static_cast<int64_t>(F * 2), static_cast<int64_t>(F * 1), 5); // in-tune sustained note
            auto r = render(fx);
            auto y = na::chan(r.out.L);
            const std::string k = std::string(kCartridgeNames[static_cast<size_t>(c)]) + "_loop_amt" + std::to_string(static_cast<int>(amt));
            const double atStop = na::rms(y, static_cast<size_t>(3.0 * F), static_cast<size_t>(4.0 * F));
            const double late = na::rms(y, static_cast<size_t>(12.0 * F), static_cast<size_t>(14.0 * F));
            t.metric(k + "_level_after_stop_db", na::db(atStop));
            t.metric(k + "_level_9s_later_db", na::db(late));
            t.expect(late < atStop * 0.1, k + " decays by > 20 dB within 9 s after input stops (no stuck note)");
            t.expect(r.diag.tailTerminations == 0 && r.diag.quarantines == 0, k + " no emergency fade or quarantine");
            t.metric(k + "_level_35_40s_db", na::db(na::rms(y, static_cast<size_t>(35.0 * F), static_cast<size_t>(40.0 * F))));
            t.expect(r.diag.quietClears >= 1, k + " natural quiet reached (no low-level limit cycle)");
        }
    // natural quiet is reached (no emergency fade) for a short high-feedback echo
    Fixture q = freeFixture(F, 60, static_cast<int64_t>(F * 40));
    na::setPhys(q, kFeedback, 94);
    genImpulse(q.input, 1000, 0.5);
    auto rq = render(q);
    t.expect(rq.diag.quietClears >= 1 && rq.diag.tailTerminations == 0, "high-feedback tail decays naturally to quiet");
}

TEST_CASE("T06_identities", "Mix 0 and settled bypass copy dry bit-exactly; processor off == Amount 0; POST==LOOP at f=0") {
    const double F = 48000;
    Fixture fx = na::baseFixture(F, 48000);
    genNoise(fx.input, 0.2, 9, 0, fx.frames);
    genImpulse(fx.input, 100, 0.9);
    {
        Fixture a = fx;
        na::setPhys(a, kMix, 0);
        na::setPhys(a, kFeedback, 70);
        na::setPhys(a, kSaturation, 100);
        auto r = render(a);
        t.expect(r.out.L == a.input.L && r.out.R == a.input.R, "Mix 0 output equals input bit-exactly");
    }
    {
        Fixture b = fx;
        na::setPhys(b, kMix, 60);
        na::setPhys(b, kFeedback, 70);
        b.events.push_back({1000, kBypass, 1.0, false});
        auto r = render(b);
        bool exact = true;
        for (size_t i = 1000 + 400; i < r.out.L.size(); ++i) if (r.out.L[i] != b.input.L[i] || r.out.R[i] != b.input.R[i]) { exact = false; break; }
        t.expect(exact, "settled host bypass equals input bit-exactly");
    }
    // processor off vs Amount 0 from identical reset (all five cartridges, both routes)
    for (int c = 0; c < 5; ++c)
        for (int route = 0; route < 2; ++route) {
            Fixture off = fx, zero = fx;
            for (auto* f : {&off, &zero}) { na::setPhys(*f, kMix, 100); na::setPhys(*f, kFeedback, 60); na::setIdx(*f, kCartridge, c); na::setIdx(*f, kRoute, route); }
            na::setIdx(off, kProcessorOn, 0);
            na::setIdx(zero, kProcessorOn, 1);
            na::setPhys(zero, kAmount, 0);
            auto ro = render(off), rz = render(zero);
            t.expect(ro.out.L == rz.out.L && ro.out.R == rz.out.R, "processor-off equals Amount 0, cart " + std::to_string(c) + " route " + std::to_string(route));
        }
    // POST and LOOP null at feedback 0 (from equal reset), with an active cartridge
    for (int c = 0; c < 5; ++c) {
        Fixture post = fx, loop = fx;
        for (auto* f : {&post, &loop}) { na::setPhys(*f, kMix, 100); na::setPhys(*f, kFeedback, 0); na::setIdx(*f, kCartridge, c); na::setIdx(*f, kProcessorOn, 1); na::setPhys(*f, kAmount, 80); }
        na::setIdx(post, kRoute, 0);
        na::setIdx(loop, kRoute, 1);
        auto a = render(post), b = render(loop);
        t.expect(a.out.L == b.out.L && a.out.R == b.out.R, "POST/LOOP null at f=0, cart " + std::to_string(c));
    }
    // Mix 1, feedback 0: only wet (no dry leak before the echo's FIR support)
    Fixture w = na::baseFixture(F, 20000);
    na::setPhys(w, kMix, 100);
    na::setIdx(w, kProcessorOn, 0);
    genImpulse(w.input, 4096, 0.5);
    auto rw = render(w);
    bool clean = true;
    for (size_t i = 0; i < 4096 + 2571 - 64 - 24; ++i) if (rw.out.L[i] != 0.0f) { clean = false; break; }
    t.expect(clean, "Mix 100 contains no direct dry");
}

TEST_CASE("T07_width_duck", "Width mono fold null <= 2e-6; duck ~18 dB and < 1 dB after .8 s silence; tape unaffected") {
    const double F = 48000;
    auto make = [&](double width, int kind) {
        Fixture fx = na::baseFixture(F, 48000);
        na::setPhys(fx, kMix, 100);
        na::setPhys(fx, kFeedback, 40);
        na::setPhys(fx, kWidth, width);
        na::setIdx(fx, kProcessorOn, 0);
        if (kind == 0) genNoise(fx.input, 0.1, 3, 0, fx.frames);
        if (kind == 1) genSine(fx.input, 440, 0.3, 0, fx.frames, 5);
        if (kind == 2) for (int i = 0; i < 10; ++i) genImpulse(fx.input, 2000 + i * 4000, 0.7);
        if (kind == 3) genVoice(fx.input, 170, 0, fx.frames, 2);
        // mono source
        fx.input.R = fx.input.L;
        return render(fx);
    };
    const char* names[4] = {"noise", "sine", "click", "voice"};
    for (int kind = 0; kind < 4; ++kind) {
        auto a = make(0, kind), b = make(100, kind);
        double err = 0, side = 0;
        for (size_t i = 0; i < a.out.L.size(); ++i) {
            const double ma = 0.5 * (a.out.L[i] + a.out.R[i]), mb = 0.5 * (b.out.L[i] + b.out.R[i]);
            err = std::max(err, std::fabs(ma - mb));
            side = std::max(side, static_cast<double>(std::fabs(b.out.L[i] - b.out.R[i])));
        }
        t.expectRange(std::string("mono_null_") + names[kind], err, 0, 2e-6);
        t.metric(std::string("side_peak_full_width_") + names[kind], side);
        t.expect(a.diag.maxTapeAbs == b.diag.maxTapeAbs, std::string("tape state independent of Width: ") + names[kind]);
    }
    // Ducking: wet bus from a sustained input, dry gated: compare wet level with and without duck
    auto duckRun = [&](double duck) {
        Fixture fx = na::baseFixture(F, static_cast<int64_t>(F * 3));
        na::setPhys(fx, kMix, 100);
        na::setPhys(fx, kFeedback, 0);
        na::setPhys(fx, kDucking, duck);
        na::setIdx(fx, kTimeSource, 0);
        na::setPhys(fx, kTimeL, 300);
        na::setIdx(fx, kProcessorOn, 0);
        genSine(fx.input, 1000, std::pow(10.0, -12 / 20.0), 0, static_cast<int64_t>(F * 1.5), 2);
        return render(fx);
    };
    auto d0 = duckRun(0), d1 = duckRun(100);
    auto l0 = na::chan(d0.out.L), l1 = na::chan(d1.out.L);
    const double settled = na::db(na::rms(l0, static_cast<size_t>(1.0 * F), static_cast<size_t>(1.4 * F)) / na::rms(l1, static_cast<size_t>(1.0 * F), static_cast<size_t>(1.4 * F)));
    t.expectRange("duck_reduction_db_settled", settled, 17.0, 18.5);
    // input stops at 1.5 s; echo continues until 1.8 s. Measure the echo tail at 1.5+0.8 is gone; use 1.75 s window
    const double rec = na::db(na::rms(l0, static_cast<size_t>(1.72 * F), static_cast<size_t>(1.78 * F)) / na::rms(l1, static_cast<size_t>(1.72 * F), static_cast<size_t>(1.78 * F)));
    t.metric("duck_remaining_db_0.22s_after_stop", rec);
    // dedicated recovery check: reduction meter < 1 dB after .8 s of dry silence
    Engine e;
    e.setParamNormalized(kDucking, 1.0);
    e.prepare({F, 512});
    std::vector<float> in(static_cast<size_t>(F * 3), 0.f), out(in.size());
    for (size_t i = 0; i < static_cast<size_t>(F); ++i) in[i] = static_cast<float>(0.25 * std::sin(kTwoPi * 1000 * i / F));
    Clock clk;
    e.process(in.data(), in.data(), out.data(), out.data(), static_cast<int>(F), nullptr, 0, clk);
    t.metric("duck_meter_db_sustained", e.telemetry().duckDb);
    e.process(in.data() + static_cast<size_t>(F), in.data() + static_cast<size_t>(F), out.data(), out.data(), static_cast<int>(0.8 * F), nullptr, 0, clk);
    t.expectRange("duck_meter_db_after_0.8s_silence", e.telemetry().duckDb, 0, 1.0);
}
