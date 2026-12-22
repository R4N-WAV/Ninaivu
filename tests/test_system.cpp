// T15-T16 and system behaviour: partitions, stress, modes, recall, exchange, tempo, timing ledger, memory.
#include "analysis.hpp"
#include "test.hpp"
#include <ninaivu/state.hpp>
#include <random>

using namespace nnv;
using namespace nnvtool;

namespace {
Fixture automationFixture(int cart, double seconds, bool silent) {
    const double F = 48000;
    Fixture fx = na::baseFixture(F, static_cast<int64_t>(F * seconds));
    if (!silent) { genVoice(fx.input, 175, 0, fx.frames, 11); genDrums(fx.input, 140, 0, fx.frames, 3); }
    na::setPhys(fx, kMix, 40);
    na::setPhys(fx, kFeedback, 55);
    na::setIdx(fx, kProcessorOn, 1);
    na::setIdx(fx, kCartridge, cart);
    na::setPhys(fx, kAmount, 70);
    na::setIdx(fx, kRoute, 1);
    na::setPhys(fx, kWidth, 60);
    na::setPhys(fx, kDucking, 40);
    auto N = [&](uint32_t id, double v) { return toNormalized(desc(paramIndex(id)), v); };
    // continuous ramps (normalized-linear), discrete steps, a cartridge exchange and a mode change
    fx.events.push_back({static_cast<int64_t>(0.3 * F), kMix, N(kMix, 40), false});
    fx.events.push_back({static_cast<int64_t>(0.9 * F), kMix, N(kMix, 85), true});
    fx.events.push_back({static_cast<int64_t>(0.5 * F), kNudge, N(kNudge, 0), false});
    fx.events.push_back({static_cast<int64_t>(1.4 * F), kNudge, N(kNudge, 7.5), true});
    fx.events.push_back({static_cast<int64_t>(0.7 * F), kSaturation, N(kSaturation, 12), false});
    fx.events.push_back({static_cast<int64_t>(1.6 * F), kSaturation, N(kSaturation, 80), true});
    fx.events.push_back({static_cast<int64_t>(1.0 * F), kMode, 0.5, false});
    fx.events.push_back({static_cast<int64_t>(1.7 * F), kCartridge, ((cart + 2) % 5) / 4.0, false});
    fx.events.push_back({static_cast<int64_t>(2.1 * F), kRoute, 0.0, false});
    fx.events.push_back({static_cast<int64_t>(2.2 * F), kDivisionR, 10 / 20.0, false});
    fx.events.push_back({static_cast<int64_t>(2.3 * F), kAmount, N(kAmount, 100), true});
    std::stable_sort(fx.events.begin(), fx.events.end(), [](const Event& a, const Event& b) { return a.sample < b.sample; });
    return fx;
}
} // namespace

TEST_CASE("T15_partitions", "Identical output across host partitions 1,7,32,127,512,1024,random (peak residual <= 1e-5)") {
    std::mt19937 g(1234);
    std::vector<int> rnd;
    for (int i = 0; i < 4000; ++i) rnd.push_back(static_cast<int>(g() % 700) - (g() % 9 == 0 ? 699 : 0)); // includes zero-frame flushes
    for (auto& v : rnd) v = std::max(0, v);
    // A: curves delivered bit-identically (exact per-sample points): the engine itself must be block-independent.
    // B: curves re-encoded per block with interpolated boundary values (as hosts do): equal up to ~1e-16 in the
    //    normalized values; gated for the base path and time-domain cartridges, reported for Pitch.
    for (int cart : {4, 3, 0}) {
        for (bool silent : {false, true})
        for (bool dense : {true, false}) {
            Fixture base = automationFixture(cart, 2.6, silent);
            base.densePoints = dense;
            base.blocks = {512};
            auto ref = render(base);
            double worst = 0;
            int pi = 0;
            for (auto part : std::vector<std::vector<int>>{{1}, {7}, {32}, {127}, {1024}, {1, 7, 31, 127, 3, 511, 0}, rnd}) {
                Fixture f = base;
                f.blocks = part;
                auto r = render(f);
                double pk = 0;
                int64_t first = -1;
                for (size_t i = 0; i < r.out.L.size(); ++i) {
                    const double d = std::max(std::fabs(static_cast<double>(r.out.L[i]) - ref.out.L[i]), std::fabs(static_cast<double>(r.out.R[i]) - ref.out.R[i]));
                    if (d > 1e-5 && first < 0) first = static_cast<int64_t>(i);
                    pk = std::max(pk, d);
                }
                if (first >= 0) t.metric("cart" + std::to_string(cart) + (silent ? "_silent" : "_voice") + (dense ? "_A" : "_B") + "_partition" + std::to_string(pi) + "_first_diverging_sample", static_cast<double>(first));
                worst = std::max(worst, pk);
                ++pi;
            }
            const std::string key = "cart" + std::to_string(cart) + (silent ? "_silent" : "_voice") + (dense ? "_A_exact_curves" : "_B_reencoded_curves") + "_peak_residual";
            if (dense || cart != 4) t.expectRange(key, worst, 0, 1e-5);
            else t.metric(key, worst); // known limitation L-03: Pitch amplifies ulp-level curve differences
        }
    }
}

TEST_CASE("T16_stress", "10,000 selector transitions, 1,000 presets, nonfinite/invalid input, zero frames: no alloc, finite") {
    const double F = 48000;
    Engine e;
    e.setParamNormalized(kProcessorOn, 1);
    e.setParamNormalized(kMix, 0.5);
    e.setParamNormalized(kFeedback, toNormalized(desc(paramIndex(kFeedback)), 80));
    e.prepare({F, 512});
    std::mt19937 g(77);
    std::vector<float> in(1024), outL(1024), outR(1024);
    std::normal_distribution<double> nd(0, 0.2);
    std::vector<ParamPoint> pts;
    pts.reserve(64);
    std::array<double, kNumParams> snap{};
    Snapshot def = Snapshot::defaults();
    Clock clk;
    clk.tempoValid = true;
    clk.bpm = 140;
    long long allocs = 0;
    int transitions = 0, presets = 0;
    bool finiteAll = true;
    for (int blk = 0; blk < 12000; ++blk) {
        const int n = (blk % 13 == 0) ? 0 : static_cast<int>(g() % 256) + 1;
        for (int i = 0; i < n; ++i) in[static_cast<size_t>(i)] = static_cast<float>(nd(g));
        if (blk % 97 == 0) in[0] = std::numeric_limits<float>::quiet_NaN();
        if (blk % 89 == 0) in[0] = std::numeric_limits<float>::infinity();
        if (blk % 83 == 0) in[0] = 1e-41f; // denormal
        pts.clear();
        // selector transitions: cartridge changes (several per block), invalid IDs, NaN values, overrange
        const int k = 1 + static_cast<int>(g() % 2);
        for (int q = 0; q < k && transitions < 10000; ++q, ++transitions) pts.push_back({n ? static_cast<int32_t>(g() % static_cast<unsigned>(n)) : 0, kCartridge, (g() % 5) / 4.0});
        if (blk % 5 == 0) pts.push_back({0, 99999, 0.5});
        if (blk % 7 == 0) pts.push_back({0, kMix, std::nan("")});
        if (blk % 11 == 0) pts.push_back({0, kRoute, 3.0});
        if (blk % 17 == 0) pts.push_back({0, kProcessorOn, (g() % 2) * 1.0});
        std::stable_sort(pts.begin(), pts.end(), [](const ParamPoint& a, const ParamPoint& b) { return a.offset < b.offset; });
        if (blk % 12 == 0 && presets < 1000) {
            for (int i = 0; i < kNumParams; ++i) snap[static_cast<size_t>(i)] = (g() % 3 == 0) ? (g() % 1000) / 999.0 : def.norm[static_cast<size_t>(i)];
            snap[static_cast<size_t>(paramIndex(kFeedback))] = 0.5;
            snap[static_cast<size_t>(paramIndex(kTimeL))] = 0.3;
            nt::armAllocations(true);
            e.requestSnapshot(snap);
            nt::armAllocations(false);
            allocs += nt::allocationsWhileArmed();
            ++presets;
        }
        nt::armAllocations(true);
        e.process(in.data(), blk % 3 ? in.data() : nullptr, outL.data(), outR.data(), n, pts.data(), static_cast<int>(pts.size()), clk);
        nt::armAllocations(false);
        allocs += nt::allocationsWhileArmed();
        for (int i = 0; i < n; ++i) if (!std::isfinite(outL[static_cast<size_t>(i)]) || !std::isfinite(outR[static_cast<size_t>(i)])) finiteAll = false;
    }
    t.expectRange("transitions", transitions, 10000, 10000);
    t.expectRange("presets", presets, 1000, 1000);
    t.expectRange("allocations_in_process", static_cast<double>(allocs), 0, 0);
    t.expect(finiteAll, "outputs finite throughout");
    t.metric("nonfinite_inputs_sanitized", static_cast<double>(e.diagnostics().nonfiniteInput));
    t.metric("exchanges", static_cast<double>(e.diagnostics().exchanges));
    t.expect(e.diagnostics().quarantines == 0, "no quarantine (no nonfinite state reached)");
    t.expect(e.diagnostics().pitchOverruns == 0, "no pitch overruns");
    // no stale label: after settling, the sounding cartridge equals the selection
    std::fill(in.begin(), in.end(), 0.1f);
    ParamPoint sel{0, kCartridge, 0.5};
    ParamPoint on{0, kProcessorOn, 1.0};
    ParamPoint both[2] = {sel, on};
    e.process(in.data(), in.data(), outL.data(), outR.data(), 16, both, 2, clk);
    for (int i = 0; i < 200; ++i) e.process(in.data(), in.data(), outL.data(), outR.data(), 512, nullptr, 0, clk);
    t.expectRange("sounding_after_settle", e.telemetry().soundingCartridge, 2, 2);
    // null buffers and parameter-only calls do not crash
    e.process(nullptr, nullptr, nullptr, nullptr, 64, nullptr, 0, clk);
    e.process(nullptr, nullptr, nullptr, nullptr, 0, both, 2, clk);
    t.expect(true, "null buffers accepted");
}

TEST_CASE("S01_modes", "Single preserves stereo; Ping Pong mono starts left and alternates; Dual independent; antiphase") {
    const double F = 48000;
    auto run = [&](int mode, bool leftOnly, bool antiphase) {
        Fixture fx = na::baseFixture(F, static_cast<int64_t>(F * 1.2));
        na::setIdx(fx, kTimeSource, 0);
        na::setPhys(fx, kTimeL, 100);
        na::setPhys(fx, kTimeR, 150);
        na::setIdx(fx, kMode, mode);
        na::setPhys(fx, kMix, 100);
        na::setPhys(fx, kFeedback, 60);
        na::setIdx(fx, kProcessorOn, 0);
        genImpulse(fx.input, 1000, 0.5);
        if (leftOnly) fx.input.R[1000] = 0;
        if (antiphase) fx.input.R[1000] = -0.5f;
        return render(fx);
    };
    {
        auto r = run(0, true, false);
        auto L = na::chan(r.out.L), R = na::chan(r.out.R);
        t.expect(na::peakAbs(R, 0, R.size()) < 1e-6 && na::peakAbs(L, 5800 - 100, 5800 + 100) > 0.1, "Single: left-only input stays left");
    }
    {
        auto r = run(2, false, false);
        auto L = na::chan(r.out.L), R = na::chan(r.out.R);
        const size_t d = 4800;
        double pl[4], pr[4];
        for (int k = 1; k <= 4; ++k) { pl[k - 1] = na::peakAbs(L, 1000 + k * d - 150, 1000 + k * d + 150); pr[k - 1] = na::peakAbs(R, 1000 + k * d - 150, 1000 + k * d + 150); }
        t.expect(pl[0] > 10 * pr[0] && pr[1] > 10 * pl[1] && pl[2] > 10 * pr[2] && pr[3] > 10 * pl[3], "Ping Pong: L, R, L, R");
        t.metric("pingpong_first_L", pl[0]);
        t.metric("pingpong_second_R", pr[1]);
    }
    {
        auto r = run(1, false, false);
        auto L = na::chan(r.out.L), R = na::chan(r.out.R);
        size_t il = 0, ir = 0;
        for (size_t i = 1100; i < 12000; ++i) { if (std::fabs(L[i]) > std::fabs(L[il])) il = i; if (std::fabs(R[i]) > std::fabs(R[ir])) ir = i; }
        t.expectRange("dual_L_echo_ms", (il - 1000) * 1000.0 / F, 99, 101.5);
        t.expectRange("dual_R_echo_ms", (ir - 1000) * 1000.0 / F, 149, 151.5);
    }
    {
        auto r = run(2, false, true);
        t.expectRange("pingpong_antiphase_peak", na::peakAbs(na::chan(r.out.L), 0, r.out.L.size()), 0, 1e-6);
        t.note("pingpong_antiphase", "documented: injected mid of an antiphase stereo source vanishes");
    }
    // mode switch mid-signal: matrix interpolation keeps output bounded and smooth
    Fixture fx = na::baseFixture(F, static_cast<int64_t>(F * 2));
    na::setPhys(fx, kMix, 100);
    na::setPhys(fx, kFeedback, 70);
    na::setIdx(fx, kProcessorOn, 0);
    genSine(fx.input, 300, 0.3, 0, fx.frames, 5);
    for (int k = 0; k < 6; ++k) fx.events.push_back({static_cast<int64_t>(0.3 * F + k * 0.2 * F), kMode, (k % 3) / 2.0, false});
    auto r = render(fx);
    double maxStep = 0;
    for (size_t i = 1; i < r.out.L.size(); ++i) maxStep = std::max(maxStep, std::fabs(static_cast<double>(r.out.L[i]) - r.out.L[i - 1]));
    t.metric("mode_switch_max_step", maxStep);
    t.expectRange("mode_switch_max_step_gate", maxStep, 0, 0.15);
}

TEST_CASE("S02_bank_recall", "§03.1 bank example: Grain Pitch +7 survives Pitch edit and save/restore; 132 never edits 140") {
    Engine e;
    e.setParamNormalized(kCartridge, 3 / 4.0);
    e.setParamNormalized(kGrainPitch, toNormalized(desc(paramIndex(kGrainPitch)), 7));
    e.setParamNormalized(kCartridge, 4 / 4.0);
    e.setParamNormalized(kPitchShift, toNormalized(desc(paramIndex(kPitchShift)), -2));
    e.setParamNormalized(kRoute, 0);
    Snapshot s = Snapshot::defaults();
    for (int i = 0; i < kNumParams; ++i) s.norm[static_cast<size_t>(i)] = e.paramNormalized(desc(i).id);
    auto bytes = encodeState(s);
    Snapshot r;
    t.expect(decodeState(bytes.data(), bytes.size(), r), "decode");
    Engine e2;
    for (int i = 0; i < kNumParams; ++i) e2.setParamNormalized(desc(i).id, r.norm[static_cast<size_t>(i)]);
    e2.setParamNormalized(kCartridge, 3 / 4.0); // switch back to Grain
    t.expectRange("grain_pitch_after_recall", toPhysical(desc(paramIndex(kGrainPitch)), e2.paramNormalized(kGrainPitch)), 7 - 1e-9, 7 + 1e-9);
    t.expectRange("pitch_shift_after_recall", toPhysical(desc(paramIndex(kPitchShift)), e2.paramNormalized(kPitchShift)), -2, -2);
    // automation to 132 never touches 140
    e2.prepare({48000, 512});
    const double before = e2.paramNormalized(kPitchShift);
    ParamPoint p{0, kGrainPitch, 0.1};
    std::vector<float> z(64, 0.f);
    e2.process(z.data(), z.data(), z.data(), z.data(), 64, &p, 1, Clock{});
    t.expect(e2.paramNormalized(kPitchShift) == before && e2.paramNormalized(kGrainPitch) == 0.1, "id 132 addresses only Grain Pitch");
}

TEST_CASE("S03_exchange", "Exchange: 12 ms out, warm-up, 18 ms in; coalescing; reversal; smooth; editor-free") {
    const double F = 48000;
    Engine e;
    e.setParamNormalized(kProcessorOn, 1);
    e.setParamNormalized(kCartridge, 0);
    e.setParamNormalized(kMix, 1);
    e.setParamNormalized(kAmount, 1);
    e.prepare({F, 512});
    std::vector<float> in(48000), oL(48000), oR(48000);
    for (size_t i = 0; i < in.size(); ++i) in[i] = static_cast<float>(0.3 * std::sin(kTwoPi * 220 * i / F));
    Clock clk;
    e.process(in.data(), in.data(), oL.data(), oR.data(), 4800, nullptr, 0, clk);
    // request Resonance then quickly Fold (coalesce to Fold)
    ParamPoint a[2] = {{0, kCartridge, 0.25}, {100, kCartridge, 0.5}};
    e.process(in.data(), in.data(), oL.data(), oR.data(), 2000, a, 2, clk);
    t.expectRange("sounding_after_coalesce", e.telemetry().soundingCartridge, 2, 2);
    t.expectRange("exchanges_count", static_cast<double>(e.diagnostics().exchanges), 1, 1);
    // reversal: select Grain, then back to Fold within the fade-out: no exchange happens
    ParamPoint b[2] = {{0, kCartridge, 0.75}, {200, kCartridge, 0.5}};
    e.process(in.data(), in.data(), oL.data(), oR.data(), 4000, b, 2, clk);
    t.expectRange("exchanges_after_reversal", static_cast<double>(e.diagnostics().exchanges), 1, 1);
    t.expectRange("sounding_after_reversal", e.telemetry().soundingCartridge, 2, 2);
    // Pitch warm-up: P+N samples at zero amount before the 18 ms fade-in
    ParamPoint c{0, kCartridge, 1.0};
    e.process(in.data(), in.data(), oL.data(), oR.data(), 1, &c, 1, clk);
    int samples = 1;
    while (e.telemetry().exchangeFactor < 1.0 && samples < 48000) { e.process(in.data(), in.data(), oL.data(), oR.data(), 1, nullptr, 0, clk); ++samples; }
    const double expect = 0.012 * F + e.pitchP() + 1536 + 0.018 * F;
    t.expectRange("pitch_exchange_total_samples", samples, expect - 4, expect + 4);
    // smoothness during repeated exchanges (no clicks): max sample step bounded
    Fixture fx = na::baseFixture(F, static_cast<int64_t>(F * 3));
    genSine(fx.input, 220, 0.3, 0, fx.frames, 5);
    na::setIdx(fx, kProcessorOn, 1);
    na::setPhys(fx, kMix, 100);
    na::setPhys(fx, kAmount, 100);
    for (int k = 0; k < 25; ++k) fx.events.push_back({static_cast<int64_t>(0.2 * F + k * 0.1 * F), kCartridge, (k % 5) / 4.0, false});
    auto r = render(fx);
    double mx = 0;
    for (size_t i = 1; i < r.out.L.size(); ++i) mx = std::max(mx, std::fabs(static_cast<double>(r.out.L[i]) - r.out.L[i - 1]));
    t.metric("exchange_max_step", mx);
    t.expectRange("exchange_max_step_gate", mx, 0, 0.2);
}

TEST_CASE("S04_tempo", "Tempo fallback (last valid, then 120), Free ignores Nudge, limit indicator, host tempo change bends") {
    const double F = 48000;
    Engine e;
    e.setParamNormalized(kNudge, toNormalized(desc(paramIndex(kNudge)), 10));
    e.prepare({F, 512});
    std::vector<float> z(512, 0.f);
    Clock c;
    c.tempoValid = false;
    e.process(z.data(), z.data(), z.data(), z.data(), 512, nullptr, 0, c);
    t.expectRange("first_use_fallback_ms", e.telemetry().targetMsL, 62.5 + 10 - 1e-9, 62.5 + 10 + 1e-9);
    t.expect(e.telemetry().tempoFallback, "fallback flag shown");
    c.tempoValid = true;
    c.bpm = 140;
    e.process(z.data(), z.data(), z.data(), z.data(), 512, nullptr, 0, c);
    t.expectRange("valid_140_nudge10_ms", e.telemetry().targetMsL, 63.5714, 63.5715);
    c.tempoValid = false;
    c.bpm = std::nan("");
    e.process(z.data(), z.data(), z.data(), z.data(), 512, nullptr, 0, c);
    t.expectRange("last_valid_after_invalid_ms", e.telemetry().targetMsL, 63.5714, 63.5715);
    // Free ignores the stored Nudge
    ParamPoint fr[2] = {{0, kTimeSource, 0.0}, {0, kTimeL, toNormalized(desc(paramIndex(kTimeL)), 80)}};
    e.process(z.data(), z.data(), z.data(), z.data(), 512, fr, 2, c);
    t.expectRange("free_ignores_nudge_ms", e.telemetry().targetMsL, 80 - 1e-9, 80 + 1e-9);
    // limit indicator
    ParamPoint lim[3] = {{0, kTimeSource, 1.0}, {0, kDivisionL, 0.0}, {0, kNudge, 0.0}};
    c.tempoValid = true;
    c.bpm = 999;
    e.process(z.data(), z.data(), z.data(), z.data(), 512, lim, 3, c);
    t.expect(e.telemetry().limitL && e.telemetry().targetMsL == 5.0, "limit indicator at the 5 ms floor");
}

TEST_CASE("S05_pitch_timing", "Pitch timing ledger: P per rate (§10.1), 10 ms fully wet -> 38 ms, dry never acquires P") {
    const double rates[5] = {44100, 48000, 88200, 96000, 192000};
    const int Pexp[5] = {1728, 1728, 3456, 3456, 6912};
    const double minMs[5] = {41.361, 38.000, 40.272, 37.000, 36.500};
    for (int i = 0; i < 5; ++i) {
        Engine e;
        e.prepare({rates[i], 512});
        t.expectRange("P_" + std::to_string(static_cast<int>(rates[i])), e.pitchP(), Pexp[i], Pexp[i]);
        t.expectRange("min_ms_" + std::to_string(static_cast<int>(rates[i])), (e.pitchP() + 96) * 1000.0 / rates[i], minMs[i] - 0.0005, minMs[i] + 0.0005);
    }
    // 10 ms fully wet Pitch at a tiny shift (+.01 st): processed centre at 38 ms, min-time badge on
    const double F = 48000;
    auto run = [&](double amount, double mix) {
        Fixture fx = na::baseFixture(F, 12000);
        na::setIdx(fx, kTimeSource, 0);
        na::setPhys(fx, kTimeL, 10);
        na::setPhys(fx, kMix, mix);
        na::setIdx(fx, kProcessorOn, 1);
        na::setIdx(fx, kCartridge, 4);
        na::setPhys(fx, kAmount, amount);
        na::setPhys(fx, kPitchShift, 0);
        na::setPhys(fx, kPitchFine, 1);
        na::setPhys(fx, kPitchFormant, 0);
        fx.diag.pitchTransientBlend = false;
        genImpulse(fx.input, 2000, 0.5);
        return render(fx);
    };
    auto full = run(100, 100);
    auto y = na::chan(full.out.L);
    double num = 0, den = 0;
    for (size_t i = 2000; i < y.size(); ++i) { num += static_cast<double>(i) * y[i] * y[i]; den += y[i] * y[i]; }
    t.expectRange("full_wet_centroid_ms", (num / den - 2000) * 1000 / F, 37.5, 38.5);
    t.expect(full.diag.pitchMinTimeSamples > 0, "min-time badge active below the floor");
    auto half = run(50, 100);
    auto yh = na::chan(half.out.L);
    // the normal branch keeps weight 1 - f(Amount): .5 on the Legacy voice (limit .1), .3125 on the Updated one
    const double kA = Engine::defaultSound() == SoundMode::Updated ? Voicing{}.amountCurve : 0.0;
    const double weight = 1.0 - (0.5 + kA * 0.25);
    t.expect(na::peakAbs(yh, 2000 + 480 - 70, 2000 + 480 + 70) > 0.2 * weight, "partial Amount: normal branch remains at 10 ms");
    // dry never acquires P: Mix 30, the dry impulse is at its original sample
    auto dry = run(100, 30);
    t.expectRange("dry_at_original_sample", dry.out.L[2000], 0.35 - 1e-6, 0.35 + 1e-6);
}

TEST_CASE("S06_memory_lifecycle", "Private memory <= 8 MiB @48k, shared table counted once, 0/1-frame and cold start") {
    Engine e;
    e.prepare({48000, 512});
    t.expectRange("private_bytes_48k", static_cast<double>(e.privateBytes()), 0, 8.0 * 1024 * 1024);
    t.metric("shared_bytes", static_cast<double>(Engine::sharedBytes()));
    Engine e192;
    e192.prepare({192000, 512});
    t.metric("private_bytes_192k", static_cast<double>(e192.privateBytes()));
    t.expect(!Engine().prepare({8000, 512}), "unsupported rate rejected before playback");
    // 1-frame calls equal one 512 block
    Fixture a = na::baseFixture(48000, 9000);
    genNoise(a.input, 0.1, 4, 0, a.frames);
    na::setPhys(a, kMix, 50);
    Fixture b = a;
    b.blocks = {1};
    auto ra = render(a), rb = render(b);
    t.expect(ra.out.L == rb.out.L, "1-frame calls bit-identical to 512-frame calls");
    t.expectRange("tail_samples_48k", static_cast<double>(e.tailSamples()), 921 * 48000, 921 * 48000);
}
