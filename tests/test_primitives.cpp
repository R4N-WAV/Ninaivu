// Phase 2 primitive tests: registry mapping, sinc table, history, oversampling FIR, PRNG, FFT,
// smoothers, transport law, state chunk.
#include "analysis.hpp"
#include "test.hpp"
#include <ninaivu/simd.hpp>
#include <ninaivu/state.hpp>
#include <ninaivu/tape.hpp>
#include <cstring>

using namespace nnv;

std::vector<double> na::firPairResponse() {
    const auto& fir = OversamplingFir::instance();
    std::vector<double> pair(fir.h.size() * 2 - 1, 0.0);
    for (size_t i = 0; i < fir.h.size(); ++i)
        for (size_t j = 0; j < fir.h.size(); ++j) pair[i + j] += fir.h[i] * fir.h[j];
    std::vector<double> base;
    for (size_t i = 0; i < pair.size(); i += 4) base.push_back(4.0 * pair[i]);
    return base;
}

TEST_CASE("P01_registry", "Parameter registry mappings, ties upward, divisions and sync arithmetic (§03.1)") {
    // unique IDs
    for (int i = 0; i < kNumParams; ++i)
        for (int j = i + 1; j < kNumParams; ++j) t.expect(desc(i).id != desc(j).id, "duplicate id");
    t.expect(kDivisions.size() == 21 && desc(paramIndex(kDivisionL)).steps == 20, "division step count 20");
    t.expect(kDivisions[4].label == "1/32" && kDivisions[7].label == "1/16", "straight 1/32 index 4, 1/16 index 7");
    t.expect(stepIndex(desc(paramIndex(kDivisionL)), 4.0 / 20.0) == 4, "division default index");
    // ties upward: u*steps exactly .5 above an integer rounds up
    const auto& sh = desc(paramIndex(kPitchShift));
    t.expect(stepIndex(sh, 12.5 / 24.0) == 13, "tie rounds upward");
    t.expect(toPhysical(sh, 0.0) == -12 && toPhysical(sh, 1.0) == 12, "integer range");
    // geometric mapping and inverse
    const auto& tl = desc(paramIndex(kTimeL));
    double worst = 0;
    for (double u = 0; u <= 1.0; u += 0.01) worst = std::max(worst, std::fabs(toNormalized(tl, toPhysical(tl, u)) - u));
    t.expectRange("geometric_roundtrip_max_err", worst, 0, 1e-12);
    t.expectRange("time_u0", toPhysical(tl, 0), 5, 5);
    t.expectRange("time_u1", toPhysical(tl, 1), 4000 - 1e-9, 4000 + 1e-9);
    // sync arithmetic §01.2
    t.expectRange("ms_140_1_32", syncTimeMs(4, 140, 0), 53.571428, 53.571429);
    t.expectRange("ms_120_1_32", syncTimeMs(4, 120, 0), 62.5, 62.5);
    t.expectRange("ms_140_1_32_nudge5", syncTimeMs(4, 140, 5), 58.5714, 58.5715);
    bool lim = false;
    t.expectRange("clamp_low", syncTimeMs(0, 999, -25, &lim), 5, 5);
    t.expect(lim, "limit indicator at 5 ms");
    syncTimeMs(20, 20, 25, &lim);
    t.expect(lim, "limit indicator at 4000 ms");
    // defaults equal §03.1
    t.expectRange("default_mix", toPhysical(desc(paramIndex(kMix)), defaultNormalized(desc(paramIndex(kMix)))), 16 - 1e-9, 16 + 1e-9);
    t.expectRange("default_shift", toPhysical(sh, defaultNormalized(sh)), -2, -2);
    t.expectRange("default_lowcut", toPhysical(desc(paramIndex(kLowCut)), defaultNormalized(desc(paramIndex(kLowCut)))), 85 - 1e-9, 85 + 1e-9);
    // NaN / overrange clamp
    t.expectRange("nan_to_lo", toPhysical(tl, std::nan("")), 5, 5);
    t.expectRange("overrange", toPhysical(tl, 7.0), 4000 - 1e-9, 4000 + 1e-9);
}

TEST_CASE("P02_sinc_table", "48-tap Kaiser table vs double reference, unity DC, exact integral read, cutoff law (§04.2)") {
    const auto& T = SincTable::instance();
    float k[48];
    double ref[48];
    double worst1 = 0, worstGrid = 0, dcWorst = 0, respWorst = 0;
    for (double c : {1.0, 0.7, 0.4088, 0.28})
        for (double mu = 0; mu < 1.0; mu += 0.0371) {
            T.kernel(mu, c, k);
            SincTable::referenceKernel(mu, c, ref);
            double s = 0;
            for (int j = 0; j < 48; ++j) { (c == 1.0 ? worst1 : worstGrid) = std::max(c == 1.0 ? worst1 : worstGrid, std::fabs(k[j] - ref[j])); s += k[j]; }
            dcWorst = std::max(dcWorst, std::fabs(s - 1.0));
            // magnitude response difference over the kernel passband (0 .. .8c of Nyquist)
            for (double w = 0.02; w <= 0.8 * c; w += 0.02) {
                na::cd a = 0, b = 0;
                for (int j = 0; j < 48; ++j) { a += static_cast<double>(k[j]) * std::polar(1.0, -kPi * w * j); b += ref[j] * std::polar(1.0, -kPi * w * j); }
                respWorst = std::max(respWorst, std::fabs(na::db(std::abs(a)) - na::db(std::abs(b))));
            }
        }
    t.expectRange("phase_interp_max_abs_c1", worst1, 0, 1e-5);
    t.metric("cutoff_grid_interp_max_abs", worstGrid);
    t.expectRange("passband_response_dev_db", respWorst, 0, 0.01);
    t.expectRange("dc_gain_err", dcWorst, 0, 2e-6);
    T.kernel(0.0, 1.0, k);
    bool exact = k[23] == 1.0f;
    for (int j = 0; j < 48; ++j) if (j != 23 && k[j] != 0.0f) exact = false;
    t.expect(exact, "mu=0, c=1 kernel is an exact delta (fixed integral delay reads centre sample)");
    t.expectRange("cut_1.0", SincTable::cutoffForSpeed(1.0), 1, 1);
    t.expectRange("cut_1.001", SincTable::cutoffForSpeed(1.001), 1, 1);
    t.expectRange("cut_1.04", SincTable::cutoffForSpeed(1.04), 1 / 1.04 - 5.0 / 48 - 1e-12, 1 / 1.04 - 5.0 / 48 + 1e-12);
    t.expectRange("cut_2.446", SincTable::cutoffForSpeed(2.446), 0.28, 0.31);
    t.expectRange("cut_reverse_0.4451", SincTable::cutoffForSpeed(-0.4451), 1, 1);
    // monotone non-increasing
    double prev = 1;
    bool mono = true;
    for (double v = 1.0; v < 2.5; v += 0.001) { const double c = SincTable::cutoffForSpeed(v); if (c > prev + 1e-12) mono = false; prev = c; }
    t.expect(mono, "cutoff law monotone");
    t.metric("shared_table_bytes", static_cast<double>(T.bytes()));
    t.expect(T.bytes() == 12792000, "table size 65x1025x48x4 = 12,792,000 bytes");
}

TEST_CASE("P03_history", "Mirrored ring: wrap seams, invalid history zero, O(1) invalidation, cubic exactness") {
    History h;
    h.allocate(1000);
    for (int i = 0; i < 2500; ++i) h.write(static_cast<float>(i));
    bool ok = true;
    for (int64_t s = 2500 - 1000; s + 48 <= 2500; s += 7) {
        const float* p = h.span(s, 48);
        if (!p) { ok = false; break; }
        for (int j = 0; j < 48; ++j) if (p[j] != static_cast<float>(s + j)) ok = false;
    }
    t.expect(ok, "contiguous spans across wrap seams");
    t.expect(h.at(1499) == 0.0f && h.at(1500) == 1500.0f, "older than capacity reads zero");
    h.invalidate();
    t.expect(h.at(2499) == 0.0f && h.span(2400, 48) == nullptr, "invalidated history reads zero");
    h.write(7.0f);
    t.expect(h.at(2500) == 7.0f, "new writes valid after invalidation");
    // cubic Lagrange reproduces a cubic polynomial exactly
    History c;
    c.allocate(256);
    auto poly = [](double x) { return 0.001 * x * x * x - 0.05 * x * x + 0.3 * x + 1.0; };
    for (int i = 0; i < 64; ++i) c.write(static_cast<float>(poly(i)));
    double worst = 0;
    for (double mu = 0; mu < 1; mu += 0.1) worst = std::max(worst, std::fabs(c.cubic(30, mu) - poly(30 + mu)) / std::fabs(poly(30 + mu)));
    t.expectRange("cubic_rel_err", worst, 0, 1e-5);
    // cold history: reads before time zero are zero
    History z;
    z.allocate(512);
    z.write(1.0f);
    float buf[48];
    z.gather(-23, 48, buf);
    t.expect(buf[23] == 1.0f && buf[0] == 0.0f && buf[47] == 0.0f, "negative and unwritten indices are zero");
}

TEST_CASE("P04_oversampling_fir", "257-tap Kaiser(9) FIR equals scipy.signal.firwin(257,.94/4) (§05.2)") {
    const auto& f = OversamplingFir::instance();
    t.expectRange("h128_err", std::fabs(f.h[128] - 0.2350012321027902), 0, 1e-15);
    t.expectRange("h0_err", std::fabs(f.h[0] - 5.655183260158539e-07), 0, 1e-18);
    t.expectRange("h100_err", std::fabs(f.h[100] - 0.008967302284650272), 0, 1e-16);
    t.expectRange("h127_err", std::fabs(f.h[127] - 0.21417219885597355), 0, 1e-15);
    double s = 0, asym = 0;
    for (int i = 0; i < 257; ++i) { s += f.h[static_cast<size_t>(i)]; asym = std::max(asym, std::fabs(f.h[static_cast<size_t>(i)] - f.h[static_cast<size_t>(256 - i)])); }
    t.expectRange("dc_sum_err", std::fabs(s - 1), 0, 1e-14);
    t.expectRange("symmetry_err", asym, 0, 1e-17);
    // base-rate pair response centred at 64 with unit DC
    auto pr = na::firPairResponse();
    size_t im = 0;
    for (size_t i = 0; i < pr.size(); ++i) if (std::fabs(pr[i]) > std::fabs(pr[im])) im = i;
    t.expectRange("pair_centre", static_cast<double>(im), 64, 64);
    // run RecordChannel in FirPairOnly mode: impulse appears at 64
    RecordChannel rc;
    rc.prepare(48000);
    rc.setModel(RecordModel::FirPairOnly);
    std::vector<double> y;
    for (int i = 0; i < 200; ++i) y.push_back(rc.tick(i == 0 ? 1.0f : 0.0f, 0.0));
    double err = 0;
    for (size_t i = 0; i < 129; ++i) err = std::max(err, std::fabs(y[i] - pr[i]));
    t.expectRange("runtime_pair_vs_double_max_abs", err, 0, 2e-6);
}

TEST_CASE("P05_prng", "xorshift32 <<13 >>17 <<5 from 0x4E494E41 matches the reference sequence (§08.2)") {
    XorShift32 r;
    const uint32_t expect[5] = {0x97aaeda1u, 0x89cbbd6eu, 0x32a649fdu, 0x88ab1211u, 0xb7c1abc5u};
    bool ok = true;
    for (unsigned e : expect) ok = ok && (r.next() == e);
    t.expect(ok, "sequence equals Python reference");
    XorShift32 a, b;
    for (int i = 0; i < 1000; ++i) { a.next(); b.next(); }
    t.expect(a.s == b.s, "deterministic");
    XorShift32 u;
    double mn = 1, mx = 0;
    for (int i = 0; i < 100000; ++i) { const double v = u.uniform01(); mn = std::min(mn, v); mx = std::max(mx, v); }
    t.expect(mn >= 0 && mx < 1, "uniform01 in [0,1)");
}

TEST_CASE("P06_fft", "In-house radix-2 FFT: impulse, scale, DFT agreement, sliced execution equals monolithic") {
    for (int M : {64, 4096, 16384}) {
        FftPlan p;
        p.prepare(M);
        std::vector<cf> x(static_cast<size_t>(M));
        x[0] = 1.0f;
        p.forward(x.data());
        double e = 0;
        for (auto& v : x) e = std::max(e, std::abs(std::complex<double>(v) - 1.0));
        t.expectRange("impulse_flat_err_M" + std::to_string(M), e, 0, 1e-6);
    }
    FftPlan p;
    p.prepare(256);
    std::vector<cf> x(256), y;
    std::vector<na::cd> d(256);
    for (int i = 0; i < 256; ++i) { const double v = std::sin(0.3 * i) + 0.2 * std::cos(1.7 * ((i * i) % 13)); x[static_cast<size_t>(i)] = cf(static_cast<float>(v), static_cast<float>(-v * 0.5)); d[static_cast<size_t>(i)] = na::cd(v, -v * 0.5); }
    y = x;
    p.forward(y.data());
    na::fft(d);
    double err = 0, mag = 0;
    for (int k = 0; k < 256; ++k) { err = std::max(err, std::abs(std::complex<double>(y[static_cast<size_t>(k)]) - d[static_cast<size_t>(k)])); mag = std::max(mag, std::abs(d[static_cast<size_t>(k)])); }
    t.expectRange("float_fft_rel_err", err / mag, 0, 2e-6);
    // sliced execution
    std::vector<float> zr(256), zi(256);
    for (int i = 0; i < 256; ++i) { zr[static_cast<size_t>(i)] = x[static_cast<size_t>(i)].real(); zi[static_cast<size_t>(i)] = x[static_cast<size_t>(i)].imag(); }
    for (int s = 0; s < p.swapCount(); s += 3) p.permute(zr.data(), zi.data(), s, std::min(s + 3, p.swapCount()));
    for (int64_t b = 0; b < p.butterflies(); b += 37) p.butterfly(zr.data(), zi.data(), b, std::min<int64_t>(b + 37, p.butterflies()));
    bool same = true;
    for (int k = 0; k < 256; ++k) if (zr[static_cast<size_t>(k)] != y[static_cast<size_t>(k)].real() || zi[static_cast<size_t>(k)] != y[static_cast<size_t>(k)].imag()) same = false;
    t.expect(same, "sliced FFT bit-identical to monolithic");
}

TEST_CASE("P07_smoother", "One-pole smoother time constant and exact endpoint snap (§03.2)") {
    Smoother s;
    s.setTau(0.005, 48000);
    s.snap = 1e-7;
    s.reset(0);
    s.target = 1;
    for (int i = 0; i < 240; ++i) s.tick();
    t.expectRange("after_tau", s.value, 1 - std::exp(-1.0) - 1e-3, 1 - std::exp(-1.0) + 1e-3);
    int n = 0;
    while (!s.settled() && n < 100000) { s.tick(); ++n; }
    t.expect(s.value == 1.0, "snaps exactly to target");
    t.metric("samples_to_exact", n + 240);
}

TEST_CASE("P08_transport_law", "Bounded retiming law: settle times vs §17, speed bound, drift bounds (§04.1)") {
    const double F = 48000;
    const double expectMs[4] = {162.312, 257.708, 1157.708, 4157.708};
    const double jumps[4] = {5, 50, 500, 2000};
    for (int k = 0; k < 4; ++k)
        for (int sgn : {-1, 1}) {
            Transport tr;
            tr.prepare(F);
            tr.setDriftScale(0);
            const double start = 2100 * F / 1000, target = start + sgn * jumps[k] * F / 1000;
            tr.reset(start, start);
            int i = 0;
            double vmin = 9, vmax = -9;
            while (std::fabs(target - tr.head(0).base) > 0.01) { tr.tick(target, target); ++i; vmin = std::min(vmin, tr.head(0).speed); vmax = std::max(vmax, tr.head(0).speed); }
            t.expectRange("settle_ms_" + std::to_string(sgn * static_cast<int>(jumps[k])), i * 1000.0 / F, expectMs[k] - 0.05, expectMs[k] + 0.05);
            t.expect(vmin >= 0.5 - 1e-12 && vmax <= 1.5 + 1e-12, "speed within [0.5,1.5] without drift");
        }
    // drift: max 42 us, derivative < 0.000295
    Transport tr;
    tr.prepare(F);
    tr.reset(4800, 4800);
    double dmax = 0, vdev = 0;
    for (int i = 0; i < static_cast<int>(F * 4); ++i) { tr.tick(4800, 4800); dmax = std::max(dmax, std::fabs(tr.head(0).D - 4800)); vdev = std::max(vdev, std::fabs(tr.head(0).speed - 1)); }
    t.expectRange("drift_max_us", dmax / F * 1e6, 0, 42.0 + 1e-6);
    t.expectRange("drift_speed_dev", vdev, 0, 0.000295);
    t.metric("drift_speed_dev_cents", 1200 * std::log2(1 + vdev));
    // constant target converges without overshoot
    Transport c;
    c.prepare(F);
    c.setDriftScale(0);
    c.reset(1000, 1000);
    bool over = false;
    for (int i = 0; i < 100000; ++i) { c.tick(1500.3, 1500.3); if (c.head(0).base > 1500.3) over = true; }
    t.expect(!over && c.head(0).base == 1500.3, "no overshoot, exact convergence");
}

TEST_CASE("P09_state_chunk", "NNV1 chunk: round trip, fixtures, transactional rejection (§12.2)") {
    Snapshot s = Snapshot::defaults();
    s.norm[static_cast<size_t>(paramIndex(kGrainPitch))] = toNormalized(desc(paramIndex(kGrainPitch)), 7.0);
    s.ui.scale = 1.25;
    s.ui.bankFocus = 3;
    auto bytes = encodeState(s);
    t.metric("chunk_bytes", static_cast<double>(bytes.size()));
    t.expect(bytes.size() == 12 + 12 * (kNumParams + 5) + 16, "chunk layout size (version 3: sound record and four settings)");
    {   // the versions before 0.4.0 keep the layout they had
        Snapshot o = s;
        o.sound = SoundMode::Studio;
        t.expect(encodeState(o).size() == 12 + 12 * (kNumParams + 1) + 16, "chunk layout size (older sound)");
    }
    t.expect(bytes[0] == 'N' && bytes[1] == 'N' && bytes[2] == 'V' && bytes[3] == '1', "magic NNV1 little-endian");
    Snapshot r;
    t.expect(decodeState(bytes.data(), bytes.size(), r), "round trip decodes");
    bool same = true;
    for (int i = 0; i < kNumParams; ++i) if (r.norm[static_cast<size_t>(i)] != s.norm[static_cast<size_t>(i)]) same = false;
    t.expect(same && r.ui.scale == 1.25 && r.ui.bankFocus == 3, "values and UI section restored exactly");
    // truncated at every length must reject and leave the target untouched
    int rejected = 0;
    for (size_t n = 0; n < bytes.size(); ++n) {
        Snapshot keep = Snapshot::defaults();
        keep.norm[0] = 0.123;
        if (!decodeState(bytes.data(), n, keep) && keep.norm[0] == 0.123) ++rejected;
        else if (n >= 12 + 12 * static_cast<size_t>(kNumParams + 1)) ++rejected; // without UI section is valid
    }
    t.expectRange("truncations_rejected_or_valid_prefix", rejected, static_cast<double>(bytes.size()), static_cast<double>(bytes.size()));
    // nonfinite rejects transactionally
    auto bad = bytes;
    const double nanv = std::nan("");
    std::memcpy(bad.data() + 12 + 4, &nanv, 8);
    Snapshot keep = Snapshot::defaults();
    t.expect(!decodeState(bad.data(), bad.size(), keep), "NaN rejected");
    // unknown ids ignored, duplicates last wins, missing default
    std::vector<uint8_t> m = {'N', 'N', 'V', '1', 1, 0, 0, 0, 3, 0, 0, 0};
    auto push = [&](uint32_t id, double v) { for (int i = 0; i < 4; ++i) m.push_back(static_cast<uint8_t>(id >> (8 * i))); uint64_t u; std::memcpy(&u, &v, 8); for (int i = 0; i < 8; ++i) m.push_back(static_cast<uint8_t>(u >> (8 * i))); };
    push(9999, 0.5);
    push(kMix, 0.2);
    push(kMix, 0.9);
    Snapshot q;
    t.expect(decodeState(m.data(), m.size(), q), "partial chunk decodes");
    t.expect(q.norm[static_cast<size_t>(paramIndex(kMix))] == 0.9, "last duplicate wins");
    t.expect(q.norm[static_cast<size_t>(paramIndex(kFeedback))] == defaultNormalized(desc(paramIndex(kFeedback))), "missing defaults");
    // oversized count
    std::vector<uint8_t> o = {'N', 'N', 'V', '1', 1, 0, 0, 0, 0, 1, 0, 0};
    t.expect(!decodeState(o.data(), o.size(), q), "count > 256 rejected");
    // wrong schema
    auto ws = bytes;
    ws[4] = 2;
    t.expect(!decodeState(ws.data(), ws.size(), q), "unknown schema rejected");
    // golden byte fixture of the default snapshot (first 40 bytes)
    Snapshot old = Snapshot::defaults();
    old.sound = SoundMode::Studio;   // as 0.3.0 wrote it
    auto d = encodeState(old);
    uint8_t golden[] = {'N', 'N', 'V', '1', 1, 0, 0, 0, 35, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 10, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 11, 0, 0, 0};
    t.expect(std::memcmp(d.data(), golden, sizeof golden) == 0, "default chunk prefix matches golden bytes");
    d = encodeState(Snapshot::defaults());
    golden[8] = 39;                  // the four settings of 0.4.0
    t.expect(std::memcmp(d.data(), golden, sizeof golden) == 0, "and that of the new sound");
}

TEST_CASE("P10_scalar_regression", "Optimised (8-lane) dot products vs strict scalar reference on full renders (§14.2)") {
    for (int cart : {-1, 0, 1, 2, 3, 4}) {
        nnvtool::Fixture fx = na::baseFixture(48000, 48000);
        nnvtool::genVoice(fx.input, 180, 0, fx.frames, 2);
        na::setPhys(fx, kMix, 60);
        na::setPhys(fx, kFeedback, 60);
        na::setPhys(fx, kSaturation, 50);
        na::setIdx(fx, kProcessorOn, cart >= 0 ? 1 : 0);
        if (cart >= 0) na::setIdx(fx, kCartridge, cart);
        setScalarReference(true);
        auto ref = nnvtool::render(fx);
        setScalarReference(false);
        auto opt = nnvtool::render(fx);
        double pk = 0, er = 0, ey = 0;
        for (size_t i = 0; i < ref.out.L.size(); ++i) {
            const double d = static_cast<double>(opt.out.L[i]) - ref.out.L[i];
            pk = std::max(pk, std::fabs(d));
            er += d * d;
            ey += static_cast<double>(ref.out.L[i]) * ref.out.L[i];
        }
        const std::string k = cart < 0 ? "base" : std::string(kCartridgeNames[static_cast<size_t>(cart)]);
        const double dbr = 10 * std::log10(er / ey + 1e-300);
        // Pitch's discrete peak/track decisions can amplify float rounding differences (see L-03): reported only
        if (cart == 4) t.metric(k + "_residual_dbr", dbr);
        else t.expectRange(k + "_residual_dbr", dbr, -400, -100);
        t.metric(k + "_peak_abs_diff", pk);
    }
}
