// The Studio sound (v0.3.0). Pack numbers refer to the v0.3.0 engineering data pack.
#include "analysis.hpp"
#include "test.hpp"
#include <ninaivu/engine.hpp>
#include <ninaivu/simd.hpp>
#include <algorithm>
#include <complex>
#include <random>

using namespace nnv;

namespace {
constexpr double F = 48000;
double N(uint32_t id, double v) { return toNormalized(desc(paramIndex(id)), v); }
using Set = std::vector<std::pair<uint32_t, double>>;
const Set kSlap{{kMix, 100}, {kTimeSource, 0}, {kTimeL, 100}, {kFeedback, 0}, {kWidth, 0}, {kProcessorOn, 0}, {kLowCut, 20}, {kHighCut, 20000}, {kSaturation, 50}};
struct Out { std::vector<float> l, r; Diagnostics d; };
Out run(const std::vector<float>& x, const std::vector<float>& xr, Set set, SoundMode m = SoundMode::Studio, const StudioVoice* v = nullptr, double rate = F, double drift = 0) {
    Engine e(m);
    if (v) e.setStudioVoice(*v);
    DiagnosticConfig dc;
    dc.driftScale = drift;
    e.setDiagnostics(dc);
    for (auto& [id, p] : kSlap) e.setParamNormalized(id, N(id, p));
    for (auto& [id, p] : set) e.setParamNormalized(id, N(id, p));
    e.prepare({rate, 512});
    Out o;
    o.l.resize(x.size());
    o.r.resize(x.size());
    for (size_t i = 0; i < x.size(); i += 512)
        e.process(&x[i], &xr[i], &o.l[i], &o.r[i], static_cast<int>(std::min<size_t>(512, x.size() - i)), nullptr, 0, {120, true, true});
    o.d = e.diagnostics();
    return o;
}
double energyDb(const std::vector<float>& x, size_t a, size_t n) {
    double s = 0;
    for (size_t i = a; i < a + n; ++i) s += static_cast<double>(x[i]) * x[i];
    return 10 * std::log10(s + 1e-300);
}
// Independent reference of the record path: staged 4x (pack section 5 formula), then the two 2x stages as full double
// convolutions, the curve from its definition, no shared code with RecordStudio.
struct Direct {
    std::vector<double> h4, h8, h16;
    static std::vector<double> kaiser(int m, double cut, double beta) {
        std::vector<double> h;
        double s = 0;
        for (int n = -m; n <= m; ++n) {
            const double q = cut * n * kPi;
            h.push_back((n ? std::sin(q) / q : 1.0) * besselI0(beta * std::sqrt(1.0 - double(n) * n / (double(m) * m))));
            s += h.back();
        }
        for (auto& v : h) v /= s;
        return h;
    }
    static std::vector<double> up(const std::vector<double>& x, const std::vector<double>& h, int L) {
        std::vector<double> y(x.size() * static_cast<size_t>(L));
        for (size_t i = 0; i < y.size(); ++i)
            for (size_t j = i % static_cast<size_t>(L); j < h.size() && j <= i; j += static_cast<size_t>(L)) y[i] += L * h[j] * x[(i - j) / static_cast<size_t>(L)];
        return y;
    }
    static std::vector<double> down(const std::vector<double>& x, const std::vector<double>& h, int L) {
        std::vector<double> y(x.size() / static_cast<size_t>(L));
        for (size_t i = 0; i < y.size(); ++i)
            for (size_t j = 0; j < h.size() && j <= i * static_cast<size_t>(L); ++j) y[i] += h[j] * x[i * static_cast<size_t>(L) - j];
        return y;
    }
    static double S(double x, const StudioLaw& k) {
        const double r = std::fabs(x), q = std::min(r, k.join);
        auto K = [&](double d) { double s = 0; const int n = 400; for (int i = 0; i < n; ++i) { const double e = std::max(d + k.w * (2.0 * (i + .5) / n - 1.0), 0.0); s += e * e / n; } return s; };
        double v = q - k.a * q * q - k.c * K(q - k.t) - k.c2 * K(q - k.t2);
        const double m = 1 - 2 * k.a * k.join - 2 * k.c * (k.join - k.t) - 2 * k.c2 * (k.join - k.t2);
        if (r > k.join) v += m * k.span * std::tanh((r - k.join) / k.span);
        return std::copysign(v, x);
    }
    static std::vector<double> process(const std::vector<double>& x, double g) {
        const StudioLaw k;
        auto h4 = kaiser(120, .235, 9), h8 = kaiser(12, .5, 14.25), h16 = kaiser(8, .5, 9.75);
        // exact halfbands: centre .5, the odd taps share the other half
        for (auto* h : {&h8, &h16}) {
            const size_t c = h->size() / 2;
            double odd = 0;
            for (size_t i = 0; i < h->size(); ++i) if ((i + c) % 2) odd += (*h)[i];
            for (size_t i = 0; i < h->size(); ++i) (*h)[i] = i == c ? .5 : ((i + c) % 2 ? (*h)[i] * .5 / odd : 0.0);
        }
        auto z = up(up(up(x, h4, 4), h8, 2), h16, 2);
        const double R = 16 * F, p = std::exp(-kTwoPi * k.b / R);
        double l = 0, yp = 0, op = 0;
        for (auto& u : z) {
            l = p * l + (1 - p) * u;
            const double y = S(g * (u + k.h * (u - l)), k) / g;
            u = op = (y - p * yp + (1 + k.h) * p * op) / (1 + k.h * p);
            yp = y;
        }
        return down(down(down(z, h16, 2), h8, 2), h4, 4);
    }
};
} // namespace

TEST_CASE("V08_studio_law", "Studio curve: pack golden vectors, odd, monotonic, bounded, smooth joins; the weighting pair cancels exactly") {
    StudioLaw pack;   // data pack section 4, one knee
    pack.t = .12208; pack.c = .21061; pack.c2 = 0; pack.join = 1.2; pack.h = .49728; pack.b = 2251.42;
    const double in[] = {0, .1, .12208, .25, .5, 1, 1.2, 2, 16}, want[] = {0, .09999380, .12207072, .24651486, .46976487, .83705364, .95439694, 1.20530763, 1.22663221};
    for (int i = 0; i < 9; ++i) t.expect(std::fabs(studioShape(in[i], pack) - want[i]) < 1e-7 && std::fabs(studioShape(-in[i], pack) + want[i]) < 1e-7, "pack vector " + std::to_string(in[i]));
    const StudioLaw k;
    double last = 0, worst = 0;
    for (int i = 1; i <= 640000; ++i) {
        const double x = i * 1e-4, y = studioShape(x, k), d = (y - last) / 1e-4;
        if (!(d >= 0 && d <= 1.0 + 1e-9) || studioShape(-x, k) != -y) worst = 1;
        last = y;
    }
    t.expect(worst == 0, "slope between 0 and 1 and odd over +-64");
    t.expectRange("bound", studioShape(1e6, k), 1.0, 1.25);
    t.metric("slope_at_join", k.slopeAtJoin());
    for (double x : {k.t - k.w, k.t + k.w, k.t2 - k.w, k.t2 + k.w, k.join}) {
        const double e = 1e-6, a = (studioShape(x, k) - studioShape(x - e, k)) / e, b = (studioShape(x + e, k) - studioShape(x, k)) / e;
        t.expectRange("slope_step_at_" + std::to_string(x), std::fabs(a - b), 0, 2e-6);
    }
    t.expect(studioShape(0, k) == 0 && std::isfinite(studioShape(1e30, k)), "zero and huge inputs");
    std::mt19937 g(1);
    std::uniform_real_distribution<double> u(-1, 1);
    for (double R : {705600., 768000.}) {
        StudioCore c;
        c.prepare(R, k);
        double e = 0;
        for (int i = 0; i < 200000; ++i) { const double x = i < 100000 ? u(g) : std::sin(i * .001); e = std::max(e, std::fabs(c.tick(x, 1, 1, k, false) - x)); }
        t.expectRange("identity_error_" + std::to_string(int(R)), e, 0, 1e-10);
    }
    last = -1e9;
    for (int s = 0; s <= 1000; ++s) for (double top : {12., 15.}) { const double d = studioDriveDb(s / 1000., top); if (top == 12) { t.expect(d > last, "drive rises"); last = d; } }
    t.expect(studioDriveDb(0, 12) == -12 && studioDriveDb(.5, 12) == 0 && studioDriveDb(1, 12) == 12 && std::fabs(studioDriveDb(1, 15) - 15) < 1e-12, "drive end points");
}

TEST_CASE("V09_studio_record", "Studio record path: equals an independent double model, 64 samples at every rate, vector loop equals the scalar one") {
    std::vector<double> x(3000);
    std::mt19937 g(2);
    std::uniform_real_distribution<double> u(-1, 1);
    for (size_t i = 0; i < x.size(); ++i) x[i] = static_cast<float>(.55 * std::sin(i * .13) + .5 * std::sin(i * .71) + .25 * u(g) * (i > 1500));
    for (double s : {0., .5, 1.}) {
        const auto ref = Direct::process(x, std::pow(10, studioDriveDb(s, 12) / 20));
        for (bool scalar : {false, true}) {
            setScalarReference(scalar);
            RecordStudio r;
            r.prepare(F, StudioVoice{});
            r.reset(s);
            double e = 0, p = 0;
            for (size_t i = 0; i < x.size(); ++i) {
                float a, b;
                r.tick(static_cast<float>(x[i]), static_cast<float>(-x[i]), s, a, b);
                e = std::max(e, std::fabs(a - ref[i]));
                p = std::max(p, std::fabs(ref[i]));
                if (a != -b) t.fail("channels differ in more than sign");
            }
            setScalarReference(false);
            t.expectRange("error_dbr_sat" + std::to_string(int(s * 100)) + (scalar ? "_scalar" : "_vector"), 20 * std::log10(e / p), -300, -118);
        }
    }
    for (double rate : {44100., 48000., 88200., 96000., 176400., 192000.}) {
        RecordStudio r;
        r.prepare(rate, StudioVoice{});
        r.reset(.5);
        t.expect(rate * r.factor() >= 705600 && rate * r.factor() <= 768000, "internal rate");
        double sum = 0;
        std::vector<float> y(160);
        for (int i = 0; i < 160; ++i) { float a, b; r.tick(i == 0 ? .01f : 0.f, 0.f, .5, a, b); y[static_cast<size_t>(i)] = a; sum += a; if (b != 0.f) t.fail("left leaks into right"); }
        const auto pk = std::max_element(y.begin(), y.end()) - y.begin();
        double asym = 0;
        r.setModel(RecordModel::FirPairOnly);
        r.reset(.5);
        for (int i = 0; i < 160; ++i) { float a, b; r.tick(i == 0 ? .01f : 0.f, 0.f, .5, a, b); y[static_cast<size_t>(i)] = a; }
        for (int i = 1; i < 64; ++i) asym = std::max(asym, std::fabs(static_cast<double>(y[static_cast<size_t>(64 + i)]) - y[static_cast<size_t>(64 - i)]));
        t.expectRange("peak_at_" + std::to_string(int(rate)), static_cast<double>(pk), 64, 64);
        t.expectRange("dc_gain_" + std::to_string(int(rate)), sum / .01, .9999, 1.0001);
        t.expectRange("asymmetry_" + std::to_string(int(rate)), asym / .01, 0, 1e-6);
    }
    // a moving drive meets the input it belongs to: a step in Saturation is heard 32 samples later, half the round trip
    RecordStudio a, b;
    a.prepare(F, StudioVoice{});
    b.prepare(F, StudioVoice{});
    a.reset(.2);
    b.reset(.2);
    int first = -1;
    for (int i = 0; i < 1200; ++i) {
        const float v = static_cast<float>(.8 * std::sin(i * .05));
        float p, q, z;
        a.tick(v, v, .2, p, z);
        b.tick(v, v, i < 600 ? .2 : .9, q, z);
        if (first < 0 && std::fabs(p - q) > 1e-3) first = i;
    }
    t.expectRange("drive_step_first_heard_after", first - 600, 32, 72);
    // silence, overload, recovery
    b.reset(1);
    float z, w;
    double peak = 0;
    for (int i = 0; i < 4000; ++i) { b.tick(i < 2000 ? ((i / 7) % 2 ? 16.f : -16.f) : 0.f, 16.f, 1, z, w); peak = std::max({peak, std::fabs(double(z)), std::fabs(double(w))}); }
    t.expect(std::isfinite(peak) && z == z && std::fabs(z) < 1e-9, "returns to silence after +-16");
    t.expectRange("peak_at_plus_minus_16", peak, 0, 1.5);
}

TEST_CASE("V10_studio_repeats", "Studio repeats: decay per tap, both channels, Feedback 0, correction never touches the first repeat, the audible shelf never the tape") {
    std::vector<float> x(static_cast<size_t>(F));
    x[0] = static_cast<float>(std::pow(10, -24 / 20.));
    const auto y = run(x, x, {{kFeedback, 60.5}});
    auto tap = [&](const Out& o, int n) { return energyDb(o.l, static_cast<size_t>(4800 * n - 240), 3840); };
    // archive targets of the data pack (table B03, noon, -24 dBFS): -5.99, -19.07, -43.73 dB
    t.expectRange("R2_db", tap(y, 2) - tap(y, 1), -6.49, -5.49);
    t.expectRange("R4_db", tap(y, 4) - tap(y, 1), -20.07, -18.07);
    t.expectRange("R8_db", tap(y, 8) - tap(y, 1), -45.73, -41.73);
    t.expect(y.l == y.r, "identical channels stay identical");
    StudioVoice off;
    off.loop.enabled = false;
    const auto z = run(x, x, {{kFeedback, 60.5}}, SoundMode::Studio, &off);
    double e = 0;
    for (size_t i = 0; i < 9000; ++i) e = std::max(e, std::fabs(double(y.l[i]) - z.l[i]));
    t.expect(e == 0, "first repeat is untouched by the return correction");
    t.expect(run(x, x, {}).l == run(x, x, {}, SoundMode::Studio, &off).l, "Feedback 0: the correction does nothing");
    // the shelf is audible only: with and without it, every tap differs by the same factor
    StudioVoice flat;
    flat.shelfDb = 0;
    const auto w = run(x, x, {{kFeedback, 60.5}}, SoundMode::Studio, &flat);
    t.expect(w.d.maxTapeAbs == y.d.maxTapeAbs, "tape peak identical with and without the shelf");
    t.expectRange("shelf_change_R8_minus_R2", (tap(y, 8) - tap(w, 8)) - (tap(y, 2) - tap(w, 2)), -.5, .5);   // later repeats have less treble for it to act on
    // dry stays exact, off is off
    const auto dry = run(x, x, {{kMix, 0}});
    t.expect(dry.l == x && dry.r == x, "Mix 0 is the input");
}

TEST_CASE("V11_studio_folds", "Studio aliasing: folded lines at most -90 dBc at Saturation 50, -6 dBFS peak, every rate") {
    const int n = 16384;
    for (double rate : {44100., 48000., 96000., 192000.})
        for (int k : {1707, 2389, 3073, 3755, 4097}) {
            std::vector<float> x(static_cast<size_t>(n * 3));
            const double f = k * rate / n;
            if (f > 20000) continue;   // carrier above the audible range
            for (size_t i = 0; i < x.size(); ++i) x[i] = static_cast<float>(.501187 * std::sin(kTwoPi * k * static_cast<double>(i % n) / n));
            const auto y = run(x, x, {}, SoundMode::Studio, nullptr, rate);
            std::vector<double> re(n), im(n);
            double c = 0, worst = 0;
            // coherent: one period of n samples, direct bins through a radix-2 FFT on doubles
            std::vector<std::complex<double>> a(n);
            for (int i = 0; i < n; ++i) a[static_cast<size_t>(i)] = y.l[static_cast<size_t>(2 * n + i)];
            for (int i = 1, j = 0; i < n; ++i) { int b = n >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) std::swap(a[static_cast<size_t>(i)], a[static_cast<size_t>(j)]); }
            for (int len = 2; len <= n; len <<= 1)
                for (int i = 0; i < n; i += len)
                    for (int j = 0; j < len / 2; ++j) {
                        const auto q = a[static_cast<size_t>(i + j)], v = a[static_cast<size_t>(i + j + len / 2)] * std::polar(1.0, -kTwoPi * j / len);
                        a[static_cast<size_t>(i + j)] = q + v;
                        a[static_cast<size_t>(i + j + len / 2)] = q - v;
                    }
            c = std::abs(a[static_cast<size_t>(k)]);
            for (int b = 1; b < n / 2; ++b) if (b % k && b * rate / n < 24000) worst = std::max(worst, std::abs(a[static_cast<size_t>(b)]));
            t.expectRange("fold_" + std::to_string(int(rate)) + "_" + std::to_string(int(f)), 20 * std::log10(worst / c), -400, -90);
        }
}

TEST_CASE("V12_studio_switching", "Changing between all sounds while playing: faded, no allocation, ends identical to a fresh start; 94 % feedback dies away") {
    std::vector<float> x(static_cast<size_t>(4 * F));
    for (size_t i = 0; i < x.size(); ++i) x[i] = static_cast<float>(.3 * std::sin(i * .031) * (.6 + .4 * std::sin(i * 2e-4)));
    std::array<double, kNumParams> norm{};
    for (int i = 0; i < kNumParams; ++i) norm[static_cast<size_t>(i)] = defaultNormalized(desc(i));
    norm[static_cast<size_t>(paramIndex(kMix))] = 1;
    norm[static_cast<size_t>(paramIndex(kFeedback))] = N(kFeedback, 40);
    const SoundMode all[] = {SoundMode::Legacy, SoundMode::Updated, SoundMode::Studio, SoundMode::Space};
    for (auto from : all)
        for (auto to : all) {
            Engine e(from);
            for (int i = 0; i < kNumParams; ++i) e.setParamNormalized(desc(i).id, norm[static_cast<size_t>(i)]);
            e.prepare({F, 256});
            std::vector<float> l(x.size()), r(x.size());
            long long allocs = 0;
            for (size_t i = 0; i < x.size(); i += 256) {
                nt::armAllocations(true);
                // the last request wins, also when it arrives during the fade of an earlier one
                if (i == 256 * 200) e.requestSnapshot(norm, from == SoundMode::Studio ? SoundMode::Legacy : SoundMode::Studio);
                if (i == 256 * 201) e.requestSnapshot(norm, to);
                e.process(&x[i], &x[i], &l[i], &r[i], static_cast<int>(std::min<size_t>(256, x.size() - i)), nullptr, 0, {120, true, true});
                nt::armAllocations(false);
                allocs += nt::allocationsWhileArmed();
            }
            const std::string k = std::to_string(int(from)) + "_to_" + std::to_string(int(to));
            t.expect(allocs == 0 && e.soundMode() == to && !e.snapshotPending() && e.diagnostics().quarantines == 0, k + ": arrives, no allocation");
            double step = 0, before = 0;
            for (size_t i = 1; i < l.size(); ++i) { const double d = std::fabs(double(l[i]) - l[i - 1]); if (i < 51000) before = std::max(before, d); else if (i < 56000) step = std::max(step, d); }
            t.expectRange(k + "_step_vs_programme", step / before, 0, 1.2);
        }
    // stability: loudest legal setting, then silence
    for (double hz : {60., 220., 3000.})
        for (double sat : {0., 50., 100.}) {
            std::vector<float> b(static_cast<size_t>(24 * F));
            for (size_t i = 0; i < static_cast<size_t>(3 * F); ++i) b[i] = static_cast<float>(3.98 * std::sin(kTwoPi * hz * static_cast<double>(i) / F));
            const auto y = run(b, b, {{kFeedback, 94}, {kSaturation, sat}}, SoundMode::Studio, nullptr, F, 1);
            const std::string k = std::to_string(int(hz)) + "Hz_sat" + std::to_string(int(sat));
            double pk = 0;
            for (float v : y.l) pk = std::max(pk, std::fabs(double(v)));
            t.expectRange(k + "_peak", pk, 0, 3.2);
            t.expectRange(k + "_decay_db_12s", energyDb(y.l, static_cast<size_t>(16 * F), 48000) - energyDb(y.l, static_cast<size_t>(4 * F), 48000), -4000, -20);   // digital silence counts
            t.expect(y.d.quarantines == 0 && y.d.tailTerminations == 0 && y.d.sanitizeClamps == 0, k + ": no emergency path");
        }
}
