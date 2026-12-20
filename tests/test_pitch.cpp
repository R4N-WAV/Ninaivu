// T12-T14: Pitch analysis/resynthesis, Formant qualification, POST/LOOP stacking (§09, §10).
#include "analysis.hpp"
#include "test.hpp"
#include <random>

using namespace nnv;
using namespace nnvtool;

namespace {
std::vector<double> runPitch(const std::vector<double>& x, double st, double formant, double F = 48000, bool identity = false,
                             PitchDiagnostics* dg = nullptr, bool transient = true) {
    PitchShifter p;
    p.prepare(F);
    p.setIdentity(identity);
    p.setTransientBlend(transient);
    std::vector<double> y(x.size());
    for (size_t i = 0; i < x.size(); ++i) { double l, r; p.tick(x[i], x[i], st, formant, l, r); y[i] = l; }
    if (dg) *dg = p.diag();
    return y;
}
} // namespace

TEST_CASE("T12_pitch", "Steady monophonic target <= 3 cents; identity OLA residual < -100 dBr; no deadline miss") {
    const double F = 48000;
    const int n = static_cast<int>(F * 2);
    double worst = 0;
    for (double f : {110.0, 220.0, 440.0, 930.5})
        for (double st : {-12.0, -2.0, 7.0, 12.0}) {
            std::vector<double> x(static_cast<size_t>(n));
            for (int i = 0; i < n; ++i) x[static_cast<size_t>(i)] = 0.3 * std::cos(kTwoPi * f * i / F);
            PitchDiagnostics dg;
            auto y = runPitch(x, st, 0.5, F, false, &dg);
            const double target = f * std::pow(2.0, st / 12);
            const double fo = na::toneFrequency(y, static_cast<size_t>(F / 2), static_cast<size_t>(1.5 * F), F);
            const double c = na::cents(fo, target);
            worst = std::max(worst, std::fabs(c));
            const std::string k = "f" + std::to_string(static_cast<int>(f)) + "_st" + std::to_string(static_cast<int>(st));
            t.expectRange(k + "_cents", c, -3, 3);
            const double lvl = na::db(na::rms(y, static_cast<size_t>(F / 2), static_cast<size_t>(1.5 * F)) / na::rms(x, static_cast<size_t>(F / 2), static_cast<size_t>(1.5 * F)));
            t.metric(k + "_level_db", lvl);
            t.expect(dg.overruns == 0, k + " no deadline overrun");
        }
    t.metric("worst_abs_cents", worst);
    // identity: unmodified spectrum reconstructs the P-delayed input including the first nonzero sample
    for (double rate : {44100.0, 48000.0, 96000.0, 192000.0}) {
        const int m = static_cast<int>(rate * 0.5);
        std::vector<double> x(static_cast<size_t>(m), 0.0);
        std::mt19937 g(5);
        std::normal_distribution<double> nd(0, 0.1);
        for (int i = 1000; i < m; ++i) x[static_cast<size_t>(i)] = nd(g);
        PitchShifter p;
        p.prepare(rate);
        const int P = p.P();
        auto y = runPitch(x, 0, 0, rate, true);
        double er = 0, ex = 0;
        for (int i = P; i < m; ++i) { const double d = y[static_cast<size_t>(i)] - x[static_cast<size_t>(i - P)]; er += d * d; ex += x[static_cast<size_t>(i - P)] * x[static_cast<size_t>(i - P)]; }
        const std::string k = "identity_F" + std::to_string(static_cast<int>(rate));
        t.expectRange(k + "_residual_dbr", 10 * std::log10(er / ex), -300, -100);
        const double pre = na::peakAbs(y, 0, static_cast<size_t>(1000 + P));
        t.metric(k + "_max_abs_before_first_sample", pre);
        t.metric(k + "_first_sample_err", y[static_cast<size_t>(1000 + P)] - x[1000]);
        t.expect(std::fabs(y[static_cast<size_t>(1000 + P)] - x[1000]) < 1e-4 * std::fabs(x[1000]) && pre < 1e-5 * std::fabs(x[1000]), k + " first nonzero sample aligned at P (float FFT noise floor before it)");
        t.metric(k + "_P", P);
    }
    // report-only material: chord, synthetic vowel, drums (deviations listed, judged by listening)
    std::vector<double> chord(static_cast<size_t>(n));
    for (int i = 0; i < n; ++i) chord[static_cast<size_t>(i)] = 0.2 * (std::sin(kTwoPi * 220 * i / F) + std::sin(kTwoPi * 277.18 * i / F) + std::sin(kTwoPi * 329.63 * i / F));
    PitchDiagnostics dg;
    auto yc = runPitch(chord, -2, 0.5, F, false, &dg);
    t.metric("chord_-2_peak_hz", na::peakFrequency(yc, static_cast<size_t>(F / 2), static_cast<size_t>(1.5 * F), F, 150, 400));
    t.metric("chord_frames", static_cast<double>(dg.frames));
    t.metric("chord_worst_slack_samples", static_cast<double>(dg.worstSlackSamples));
    Audio v; v.rate = F; v.L.assign(static_cast<size_t>(n), 0.f); v.R = v.L;
    genVoice(v, 180, 0, n, 4);
    genDrums(v, 120, 0, n, 9);
    auto vx = na::chan(v.L);
    auto yv = runPitch(vx, 7, 0.5, F, false, &dg);
    bool fin = true;
    for (double s : yv) if (!std::isfinite(s)) fin = false;
    t.expect(fin, "finite on voice+drums");
    t.metric("voice_drums_transients", static_cast<double>(dg.transients));
    t.metric("voice_drums_phase_resets", static_cast<double>(dg.phaseResets));
    t.metric("voice_drums_formant_clamp_hits", static_cast<double>(dg.clampHits));
    t.metric("voice_drums_level_db", na::db(na::rms(yv, 0, yv.size()) / na::rms(vx, 0, vx.size())));
    t.expect(dg.overruns == 0, "no overrun on voice+drums");
}

namespace {
// Harmonic pulse train through three parallel resonators (700/1220/2600 Hz, BW 90/110/180 Hz).
std::vector<double> vowel(double f0, double F, int n) {
    std::vector<double> x(static_cast<size_t>(n), 0.0);
    const double fr[3] = {700, 1220, 2600}, bw[3] = {90, 110, 180};
    double y1[3] = {0}, y2[3] = {0}, ph = 0;
    for (int i = 0; i < n; ++i) {
        ph += f0 / F;
        double pulse = 0;
        if (ph >= 1) { ph -= 1; pulse = 1; }
        double s = 0;
        for (int k = 0; k < 3; ++k) {
            const double r = std::exp(-kPi * bw[k] / F), c = 2 * r * std::cos(kTwoPi * fr[k] / F);
            const double y = (1 - r) * pulse + c * y1[k] - r * r * y2[k];
            y2[k] = y1[k];
            y1[k] = y;
            s += y;
        }
        x[static_cast<size_t>(i)] = 0.5 * s;
    }
    return x;
}
// 1/6-octave smoothed log power spectrum on a log grid 300-3500 Hz.
std::vector<double> smoothedLogSpectrum(const std::vector<double>& x, size_t a, size_t len, double F) {
    const int n = na::nextPow2(len);
    std::vector<na::cd> s(static_cast<size_t>(n));
    for (size_t i = 0; i < len; ++i) s[i] = x[a + i] * (0.5 - 0.5 * std::cos(kTwoPi * i / len));
    na::fft(s);
    std::vector<double> out;
    for (int g = 0; g < 120; ++g) {
        const double f = 300 * std::pow(3500.0 / 300.0, g / 119.0);
        const double lo = f * std::pow(2.0, -1.0 / 12), hi = f * std::pow(2.0, 1.0 / 12);
        double p = 0;
        int c = 0;
        for (int k = static_cast<int>(lo * n / F); k <= static_cast<int>(hi * n / F); ++k) { p += std::norm(s[static_cast<size_t>(k)]); ++c; }
        out.push_back(10 * std::log10(p / std::max(c, 1) + 1e-30));
    }
    return out;
}
double envelopeError(const std::vector<double>& ref, const std::vector<double>& y) {
    double off = 0;
    for (size_t i = 0; i < ref.size(); ++i) off += y[i] - ref[i];
    off /= static_cast<double>(ref.size());
    std::vector<double> d;
    for (size_t i = 0; i < ref.size(); ++i) d.push_back(std::fabs(y[i] - off - ref[i]));
    std::nth_element(d.begin(), d.begin() + static_cast<long>(d.size() / 2), d.end());
    return d[d.size() / 2];
}
} // namespace

TEST_CASE("T13_formant", "Formant 100% reduces median envelope error vs 0% on >= 3 of 4 synthetic vowel clips") {
    const double F = 48000;
    const int n = static_cast<int>(F * 2);
    int improved = 0;
    for (double f0 : {100.0, 180.0})
        for (double st : {-5.0, 5.0}) {
            auto x = vowel(f0, F, n);
            const size_t a = static_cast<size_t>(0.6 * F), len = static_cast<size_t>(F);
            auto ref = smoothedLogSpectrum(x, a, len, F);
            PitchDiagnostics d0, d1;
            auto y0 = runPitch(x, st, 0.0, F, false, &d0);
            auto y1 = runPitch(x, st, 1.0, F, false, &d1);
            const double e0 = envelopeError(ref, smoothedLogSpectrum(y0, a, len, F));
            const double e1 = envelopeError(ref, smoothedLogSpectrum(y1, a, len, F));
            const std::string k = "f0_" + std::to_string(static_cast<int>(f0)) + "_st" + std::to_string(static_cast<int>(st));
            t.metric(k + "_err_formant0_db", e0);
            t.metric(k + "_err_formant100_db", e1);
            t.metric(k + "_clamp_hits", static_cast<double>(d1.clampHits));
            // no unstable boost: formant output level within 3 dB of formant 0
            const double lv = na::db(na::rms(y1, a, a + len) / na::rms(y0, a, a + len));
            t.metric(k + "_level_change_db", lv);
            if (e1 < e0 && lv < 3.0) ++improved; // "no unstable boost": a level drop is reported, not a failure
        }
    t.expectRange("clips_improved_of_4", improved, 3, 4);
}

TEST_CASE("T14_post_loop", "120 BPM 1/4, -2 st, f=.65: POST 392 Hz each; LOOP 392/349.23/311.13 within 8 cents") {
    const double F = 48000;
    auto run = [&](int route, double fb) {
        Fixture fx = na::baseFixture(F, static_cast<int64_t>(F * 2.2));
        fx.tempo = {{0, 120, true}};
        na::setIdx(fx, kTimeSource, 1);
        na::setIdx(fx, kDivisionL, 13); // 1/4
        na::setPhys(fx, kMix, 100);
        na::setPhys(fx, kFeedback, fb);
        na::setIdx(fx, kProcessorOn, 1);
        na::setIdx(fx, kCartridge, 4);
        na::setPhys(fx, kAmount, 100);
        na::setIdx(fx, kRoute, route);
        na::setPhys(fx, kPitchShift, -2);
        na::setPhys(fx, kPitchFine, 0);
        genSine(fx.input, 440, 0.3, 4800, static_cast<int64_t>(0.3 * F), 5);
        return render(fx);
    };
    auto post = run(0, 65), loop = run(1, 65);
    const double expectLoop[3] = {392.00, 349.23, 311.13};
    for (int k = 1; k <= 3; ++k) {
        const size_t a = static_cast<size_t>(4800 + k * 24000 + 0.06 * F), b = static_cast<size_t>(4800 + k * 24000 + 0.24 * F);
        const double fp = na::toneFrequency(na::chan(post.out.L), a, b, F);
        const double fl = na::toneFrequency(na::chan(loop.out.L), a, b, F);
        t.expectRange("post_echo" + std::to_string(k) + "_cents_vs_392", na::cents(fp, 392.0), -8, 8);
        t.expectRange("loop_echo" + std::to_string(k) + "_cents", na::cents(fl, expectLoop[k - 1]), -8, 8);
        t.metric("post_echo" + std::to_string(k) + "_hz", fp);
        t.metric("loop_echo" + std::to_string(k) + "_hz", fl);
    }
    t.expect(post.diag.pitchOverruns == 0 && loop.diag.pitchOverruns == 0, "no pitch deadline overruns");
    auto p0 = run(0, 0), l0 = run(1, 0);
    t.expect(p0.out.L == l0.out.L && p0.out.R == l0.out.R, "f=0: POST and LOOP null");
}
