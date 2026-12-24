// The v0.4.0 sound (SoundMode::Space): audible split, Mix law, Grain continuity and movement, and what must not change.
// T and F numbers refer to the v0.4.0 engineering data pack.
#include "analysis.hpp"
#include "legacy_session.hpp"
#include "test.hpp"
#include <ninaivu/presets.hpp>
#include <ninaivu/state.hpp>
#include <algorithm>
#include <cstring>
#include <fstream>
#include <functional>
#include <limits>
#include <random>
#include <sstream>

using namespace nnv;

namespace {
constexpr double F = 48000;
using Set = std::vector<std::pair<uint32_t, double>>;   // physical units
double N(uint32_t id, double v) { return toNormalized(desc(paramIndex(id)), v); }
struct Out { std::vector<float> l, r; Diagnostics d; Telemetry t; };
struct Opt { SpaceSettings sp{}; SoundMode sound = SoundMode::Space; double bpm = 120, rate = F; int block = 128; bool align = true; TraceSink* trace = nullptr; };
Out run(const std::vector<float>& xl, const std::vector<float>& xr, const Set& set, const Opt& o = {}) {
    Engine e(o.sound);
    DiagnosticConfig dc;
    dc.grainAlign = o.align;
    e.setDiagnostics(dc);
    for (auto& [id, p] : set) e.setParamNormalized(id, N(id, p));
    e.setSpace(o.sp);
    e.prepare({o.rate, o.block});
    e.setTrace(o.trace);
    Out y;
    y.l.resize(xl.size());
    y.r.resize(xl.size());
    Clock c{o.bpm, true, true};
    for (size_t i = 0; i < xl.size(); i += static_cast<size_t>(o.block))
        e.process(&xl[i], &xr[i], &y.l[i], &y.r[i], static_cast<int>(std::min<size_t>(static_cast<size_t>(o.block), xl.size() - i)), nullptr, 0, c);
    y.d = e.diagnostics();
    y.t = e.telemetry();
    return y;
}
// the campaign's clean eighth (H_ebd / H_ebw): cuts off, no drive
Set eighth(double mix, Set extra = {}) {
    Set s{{kDivisionL, 10}, {kDivisionR, 10}, {kSaturation, 0}, {kLowCut, 20}, {kHighCut, 20000}, {kMix, mix}};
    s.insert(s.end(), extra.begin(), extra.end());
    return s;
}
Set grain(double amount, Set extra = {}) {
    Set s = eighth(100, {{kProcessorOn, 1}, {kCartridge, 3}, {kAmount, amount}});
    s.insert(s.end(), extra.begin(), extra.end());
    return s;
}
std::vector<float> noise(double sec, double rms = .06, uint32_t seed = 7) {
    std::mt19937 g(seed);
    std::normal_distribution<> n(0, rms);
    std::vector<float> x(static_cast<size_t>(sec * F));
    double b[3] = {0, 0, 0};   // about -3 dB an octave (Kellet's economy filter), as the campaign's pink probe
    for (auto& v : x) {
        const double w = n(g);
        b[0] = .99765 * b[0] + w * .0990460;
        b[1] = .96300 * b[1] + w * .2965164;
        b[2] = .57000 * b[2] + w * 1.0526913;
        v = static_cast<float>(.5 * (b[0] + b[1] + b[2] + w * .1848));
    }
    return x;
}
std::vector<float> tone(double hz, double sec, double rate = F) {
    std::vector<float> x(static_cast<size_t>(sec * rate));
    for (size_t i = 0; i < x.size(); ++i) x[i] = static_cast<float>(.125 * std::sin(kTwoPi * hz * static_cast<double>(i) / rate) * std::min(1.0, static_cast<double>(i) / 960));
    return x;
}
std::vector<float> clicks(double sec, double at, double rate = F) {
    std::vector<float> x(static_cast<size_t>(sec * rate));
    const int c = static_cast<int>(at * rate);
    for (int n = -64; n <= 64; ++n) {
        const double w = .42 + .5 * std::cos(kPi * n / 64) + .08 * std::cos(kTwoPi * n / 64);
        x[static_cast<size_t>(c + n)] = static_cast<float>(.25 * sinc(.9 * n) * w);
    }
    return x;
}
// centre of energy of the pulse in a gate, in samples: exact for equal pulses, so its difference is the split
double centre(const std::vector<float>& y, double at, double half) {
    double s = 0, e = 0;
    for (int i = static_cast<int>(at - half); i <= static_cast<int>(at + half); ++i) { const double p = static_cast<double>(y[static_cast<size_t>(i)]) * y[static_cast<size_t>(i)]; s += p * i; e += p; }
    return s / e;
}
struct Stereo { double rms, B, bias, sd; };
Stereo stereo(const Out& y, size_t a) {
    double m = 0, s = 0, l = 0, r = 0, si = 0, si2 = 0;
    int k = 0;
    for (size_t i = a; i + 2400 <= y.l.size(); i += 2400, ++k) {
        double fl = 0, fr = 0;
        for (size_t j = i; j < i + 2400; ++j) {
            const double L = y.l[j], R = y.r[j];
            fl += L * L; fr += R * R; m += (L + R) * (L + R) / 4; s += (L - R) * (L - R) / 4;
        }
        l += fl; r += fr;
        const double d = 10 * std::log10(fl / fr);
        si += d; si2 += d * d;
    }
    return {10 * std::log10((l + r) / 2 / (k * 2400.0)), 10 * std::log10(s / m + 1e-30), 10 * std::log10(l / r), std::sqrt(std::max(0.0, si2 / k - si * si / k / k))};
}
// fifth percentile minus median of 20 ms frame levels; worst of L, R and mono
double p05(const Out& y, size_t a, double rate = F) {
    double worst = 0;
    const size_t n = static_cast<size_t>(.02 * rate);
    for (int c = 0; c < 3; ++c) {
        std::vector<double> e;
        for (size_t i = a; i + n <= y.l.size(); i += n) {
            double s = 0;
            for (size_t j = i; j < i + n; ++j) { const double v = c == 0 ? y.l[j] : c == 1 ? y.r[j] : .5 * (static_cast<double>(y.l[j]) + y.r[j]); s += v * v; }
            e.push_back(10 * std::log10(s / static_cast<double>(n) + 1e-30));
        }
        std::sort(e.begin(), e.end());
        worst = std::min(worst, e[e.size() / 20] - e[e.size() / 2]);
    }
    return worst;
}
struct Centred : TraceSink {   // the read that feeds the return
    std::vector<double> l, r;
    void row(const TraceRow& t) override { l.push_back(t.bL); r.push_back(t.bR); }
};
} // namespace

TEST_CASE("V14_studio_golden", "Studio sound: byte-identical to the v0.3.0 engine on 24 random sessions; the new sound with neutral settings too") {
    std::ifstream in(std::string(NNV_FIXTURE_DIR) + "/legacy/v0.3.0_studio_sessions.txt");
    int same = 0, neutral = 0, total = 0;
    for (std::string line; std::getline(in, line);) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream is(line);
        int seed;
        std::string hash;
        is >> seed >> hash;
        const auto want = std::stoull(hash, nullptr, 16);
        ++total;
        Engine e(SoundMode::Studio);
        if (legacySessionHash(e, seed) == want) ++same;
        Engine s(SoundMode::Space);
        DiagnosticConfig d;
        d.grainAlign = false;   // the one thing that is on without a setting
        s.setDiagnostics(d);
        if (legacySessionHash(s, seed) == want) ++neutral;
    }
    t.metric("identical", same);
    t.metric("neutral_identical", neutral);
    t.expect(total == 24, "fixture complete");
#if defined(__GLIBC__) && defined(__GNUC__) && !defined(__clang__) && !defined(__SANITIZE_ADDRESS__)
    t.expect(same == total && neutral == total, "byte-identical to v0.3.0");
#else
    t.note("gate", "reported only: the reference was written with glibc and g++");
#endif
}

TEST_CASE("V15_space_state", "Space settings in the chunk: round trip, neutral when missing, never in an older sound, malformed refused whole; presets, A/B, paste") {
    const SpaceSettings v{8, -2.85, true, true};
    Snapshot s = Snapshot::defaults(), b;
    t.expect(s.sound == SoundMode::Space && s.space.neutral(), "a new instance is neutral");
    s.space = v;
    auto by = encodeState(s);
    t.expect(decodeState(by.data(), by.size(), b) && b.sound == SoundMode::Space && b.space == v && b.norm == s.norm, "round trip");
    // older sounds: no new record, same size as v0.3.0 wrote, settings dropped
    for (auto m : {SoundMode::Legacy, SoundMode::Updated, SoundMode::Studio}) {
        Snapshot o = s;
        o.sound = m;
        const auto ob = encodeState(o);
        t.expect(ob.size() == 12 + 12 * static_cast<size_t>(kNumParams + 1) + 16, "chunk of an older sound keeps its size");
        t.expect(decodeState(ob.data(), ob.size(), b) && b.sound == m && b.space.neutral(), "and has no settings");
    }
    const size_t at = 12 + 12 * static_cast<size_t>(kNumParams);   // sound record, then split, trim, law, movement
    auto with = [&](int rec, double x) { auto q = by; std::memcpy(q.data() + at + 12 * static_cast<size_t>(rec) + 4, &x, 8); return q; };
    const double nan = std::nan(""), inf = std::numeric_limits<double>::infinity();
    for (auto [rec, x] : std::vector<std::pair<int, double>>{{0, 4}, {0, nan}, {1, -1}, {1, 25.01}, {1, nan}, {1, inf}, {2, .5}, {2, -6.1}, {2, nan}, {3, .5}, {3, 2}, {4, -1}, {4, inf}}) {
        auto q = with(rec, x);
        Snapshot keep = Snapshot::defaults();
        keep.norm[0] = .25;
        t.expect(!decodeState(q.data(), q.size(), keep) && keep.norm[0] == .25 && keep.space.neutral(), "malformed record " + std::to_string(rec) + " refused, target untouched");
    }
    {   // the same records under an older version are not looked at; a new version without them is neutral; the last duplicate wins
        auto q = with(0, 2);
        t.expect(decodeState(q.data(), q.size(), b) && b.sound == SoundMode::Studio && b.space.neutral(), "settings under an older version ignored");
        q = by;
        const uint32_t unknown = 0x4E4E5699u, split = kSpaceSplitId;
        for (int r = 1; r < 5; ++r) std::memcpy(q.data() + at + 12 * static_cast<size_t>(r), &unknown, 4);
        t.expect(decodeState(q.data(), q.size(), b) && b.sound == SoundMode::Space && b.space.neutral(), "missing settings are neutral");
        q = with(2, 3.5);
        std::memcpy(q.data() + at + 24, &split, 4);
        t.expect(decodeState(q.data(), q.size(), b) && b.space.splitMs == 3.5 && b.space.trimDb == 0, "last duplicate wins");
        for (size_t n = 0; n < by.size(); n += 7) t.expect(!decodeState(by.data(), n, b) || n == by.size() - 16, "truncated at " + std::to_string(n));
    }
    // presets carry the settings; the old ones stay neutral; A/B, copy and the edited mark follow
    int spaced = 0;
    for (auto& f : presets::factory()) {
        const auto p = presets::factorySnapshot(f);
        if (std::string(f.category) == "Vocal Space") { ++spaced; t.expect(p.space.valid() && !p.space.neutral(), f.name); }
        else t.expect(p.space.neutral(), std::string("unchanged preset: ") + f.name);
    }
    t.expectRange("audition_presets", spaced, 7, 7);
    presets::Session ss;
    ss.loaded("x", s);
    t.expect(!ss.edited(s.norm, s.sound, v) && ss.edited(s.norm, s.sound, {}), "a changed setting marks the preset edited");
    ss.switchTo(1, s.norm, s.sound, v);
    t.expect(ss.switchTo(0, s.norm, s.sound, {}).space == v, "slot A comes back with its settings");
    ss.copy(s.norm, s.sound, v);
    t.expect(ss.paste()->space == v, "copy and paste carry them");
}

TEST_CASE("V16_split", "T01: split within .05 ms at every rate and tempo, constant over six repeats, no leakage, return untouched, Mix law, level and width of the audition eighth") {
    double worst = 0;
    for (double rate : {44100., 96000., 192000.})
        for (double bpm : {60., 140., 200.})
            for (double ms : {8., 4.}) {
                const double T = 30 / bpm;
                const auto x = clicks(T + .4, .2, rate);
                Opt o;
                o.sp.splitMs = ms; o.bpm = bpm; o.rate = rate;
                const auto y = run(x, x, eighth(100), o);
                const double c = (.2 + T) * rate;
                worst = std::max(worst, std::fabs((centre(y.r, c, .02 * rate) - centre(y.l, c, .02 * rate)) * 1000 / rate - ms));
            }
    t.expectRange("split_error_ms", worst, 0, .05);
    const auto x = clicks(2.2, .2);
    Centred with, without;
    Opt o;
    o.sp.splitMs = 8;
    o.trace = &with;
    const auto y = run(x, x, eighth(100, {{kFeedback, 47}}), o);
    double drift = 0;
    for (int k = 1; k <= 6; ++k) { const double c = (.2 + .25 * k) * F; drift = std::max(drift, std::fabs((centre(y.r, c, 2000) - centre(y.l, c, 2000)) / 48 - 8)); }
    t.expectRange("split_error_over_six_repeats_ms", drift, 0, .1);
    Opt z;
    z.trace = &without;
    const auto y0 = run(x, x, eighth(100, {{kFeedback, 47}}), z);
    t.expect(with.l == without.l && with.r == without.r, "the centred echo and everything recorded from it are bit-identical with and without the split");
    t.expect(y0.l == y0.r, "split 0 stays centred");
    o.trace = nullptr;
    const std::vector<float> none(x.size());
    const auto left = run(x, none, eighth(100, {{kFeedback, 47}}), o);
    t.expect(std::all_of(left.r.begin(), left.r.end(), [](float v) { return v == 0.f; }), "left only: nothing on the right");
    // the audition eighth on this filter's noise. The campaign's own pink probe gives -7.27 (gate -7.25 +-1): tools/space/t01.py
    const auto n = noise(8);
    o.sp = {8, -2.85, true, false};
    const auto e = stereo(run(n, n, eighth(50), o), 48000);
    t.expectRange("side_mid_db_this_noise", e.B, -8.8, -7.8);
    t.expectRange("bias_db", std::fabs(e.bias), 0, .1);
    // stems: cos and trimmed sin, exact ends
    const auto wet = run(x, x, eighth(100));
    double err = 0;
    for (double m : {0., 10., 50., 80., 100.}) {
        Opt q;
        q.sp = {0, -2.85, true, false};
        const auto out = run(x, x, eighth(m), q);
        const double d = m >= 100 ? 0 : std::cos(kPi * m / 200), w = std::pow(10, -2.85 / 20) * (m >= 100 ? 1 : std::sin(kPi * m / 200));
        for (size_t i = 0; i < x.size(); ++i) err = std::max(err, std::fabs(out.l[i] - (d * x[i] + w * wet.l[i])));
    }
    t.expectRange("mix_law_error", err, 0, 1e-6);
    const auto a = run(n, n, eighth(50, {{kFeedback, 60}}), o);
    for (int block : {1, 64, 127, 2048}) {
        Opt q = o;
        q.block = block;
        const auto c = run(n, n, eighth(50, {{kFeedback, 60}}), q);
        t.expect(a.l == c.l && a.r == c.r, "identical at block " + std::to_string(block));
    }
}

TEST_CASE("V17_split_limits", "Shortest and longest times, Nudge and the Pitch floor: one limit for both ears, always symmetric, reported, finite") {
    const auto x = noise(1.5);
    struct Case { const char* name; Set set; double req, lo, hi; };
    for (auto& c : std::vector<Case>{
             {"5 ms", {{kTimeSource, 0}, {kTimeL, 5}, {kMix, 100}}, 25, 0, 3.51},
             {"20 ms", {{kTimeSource, 0}, {kTimeL, 20}, {kMix, 100}}, 25, 13.9, 14.01},
             {"4000 ms", {{kTimeSource, 0}, {kTimeL, 4000}, {kMix, 100}}, 25, 0, .8},
             {"3980 ms", {{kTimeSource, 0}, {kTimeL, 3980}, {kMix, 100}}, 25, 24.9, 25},
             {"1/64 nudged to the floor", {{kDivisionL, 1}, {kNudge, -25}, {kMix, 100}}, 8, 4.3, 4.4},
             {"Pitch below its floor", {{kTimeSource, 0}, {kTimeL, 30}, {kMix, 100}, {kProcessorOn, 1}, {kCartridge, 4}}, 8, 0, 0},
             {"Pitch just above it", {{kTimeSource, 0}, {kTimeL, 40}, {kMix, 100}, {kProcessorOn, 1}, {kCartridge, 4}}, 8, 3.9, 4.1}}) {
        Opt o;
        o.sp.splitMs = c.req;
        const auto y = run(x, x, c.set, o);
        t.expectRange(std::string(c.name) + "_ms", y.t.splitMs, c.lo, c.hi);
        t.expect(y.d.quarantines == 0, std::string(c.name) + ": finite");
        t.expect(y.t.splitNote == static_cast<uint8_t>(c.hi == 0 ? SplitNote::TooShort : y.t.splitMs < c.req - .01 ? SplitNote::Limited : SplitNote::Active), std::string(c.name) + ": says so");
    }
    for (double rate : {44100., 88200.}) {   // whole samples there are not whole tenths: still the full split
        Opt r;
        r.sp.splitMs = 8;
        r.rate = rate;
        t.expect(run(x, x, eighth(100), r).t.splitNote == static_cast<uint8_t>(SplitNote::Active), "8 ms at " + std::to_string(int(rate)) + " is not called limited");
    }
    Opt o;
    o.sp.splitMs = 8;
    t.expect(run(x, x, eighth(100, {{kMode, 1}}), o).t.splitNote == static_cast<uint8_t>(SplitNote::NeedsSingle), "Dual: needs Single");
    t.expect(run(x, x, eighth(100, {{kRoute, 1}}), o).t.splitNote == static_cast<uint8_t>(SplitNote::NeedsOutputOnly), "In feedback: needs Output only");
    for (double m : {1., 2.}) {   // Dual and Ping Pong are the ones of v0.3.0
        Opt s;
        s.sound = SoundMode::Studio;
        const auto a = run(x, noise(1.5, .06, 9), eighth(100, {{kMode, m}, {kFeedback, 50}}), o), b = run(x, noise(1.5, .06, 9), eighth(100, {{kMode, m}, {kFeedback, 50}}), s);
        t.expect(a.l == b.l && a.r == b.r, "mode " + std::to_string(int(m)) + " unchanged by the split");
    }
}

TEST_CASE("V18_split_changes", "Changing split, trim, law, mode, route, cartridge, time and tempo while playing: no click, no allocation, the return stays centred, LOOP starts clean") {
    // a steady tone makes any jump visible against its own slope
    const auto x = tone(330, 6);
    auto drive = [&](const std::vector<std::pair<int, std::function<void(Engine&)>>>& at, const Set& set, SpaceSettings sp, Out& y, Centred* tr) {
        Engine e(SoundMode::Space);
        for (auto& [id, p] : set) e.setParamNormalized(id, N(id, p));
        e.setSpace(sp);
        e.prepare({F, 128});
        e.setTrace(tr);
        y.l.resize(x.size());
        y.r.resize(x.size());
        long long allocs = 0;
        for (size_t i = 0; i < x.size(); i += 128) {
            for (auto& [s, f] : at) if (s == static_cast<int>(i / 128)) f(e);
            if (!tr) nt::armAllocations(true);
            e.process(&x[i], &x[i], &y.l[i], &y.r[i], static_cast<int>(std::min<size_t>(128, x.size() - i)), nullptr, 0, {120, true, true});
            if (!tr) { nt::armAllocations(false); allocs += nt::allocationsWhileArmed(); }
        }
        y.d = e.diagnostics();
        y.t = e.telemetry();
        return allocs;
    };
    auto step = [&](const Out& y, int from, int to) {   // largest second difference in a range of blocks: a click detector
        double m = 0;
        for (auto* v : {&y.l, &y.r}) for (size_t i = static_cast<size_t>(from * 128); i < static_cast<size_t>(to * 128); ++i) m = std::max(m, std::fabs(static_cast<double>((*v)[i]) - 2.0 * (*v)[i - 1] + (*v)[i - 2]));
        return m;
    };
    const Set base = eighth(100);
    const double still = [&] { Out y; drive({}, base, {}, y, nullptr); return step(y, 700, 900); }();
    auto P = [](uint32_t id, double v) { return [=](Engine& e) { e.setParamNormalized(id, N(id, v)); }; };
    auto S = [](SpaceSettings s) { return [=](Engine& e) { e.setSpace(s); }; };
    struct Case { const char* name; Set set; SpaceSettings sp; std::function<void(Engine&)> change; double limit; };
    for (auto& c : std::vector<Case>{
             {"split on", base, {}, S({8, 0, false, false}), 1.3},
             {"split off", base, {8, 0, false, false}, S({}), 1.3},
             {"split 8 to 25", base, {8, 0, false, false}, S({25, 0, false, false}), 1.3},
             {"law and trim", eighth(50), {}, S({0, -2.85, true, false}), 1.3},
             {"to Dual", base, {8, 0, false, false}, P(kMode, 1), 1.5},
             {"to Ping Pong", base, {8, 0, false, false}, P(kMode, 2), 1.5},
             {"from Dual", eighth(100, {{kMode, 1}}), {8, 0, false, false}, P(kMode, 0), 1.5},
             {"to In feedback, slot empty", base, {8, 0, false, false}, P(kRoute, 1), 1.3},
             {"cartridge in (as rough as v0.3.0, whose slot starts from an empty history)", base, {8, 0, false, false}, P(kProcessorOn, 1), 60}}) {
        Out y;
        const auto allocs = drive({{1000, c.change}}, c.set, c.sp, y, nullptr);
        t.expect(allocs == 0 && y.d.quarantines == 0, std::string(c.name) + ": no allocation, finite");
        t.expectRange(std::string(c.name) + "_curvature_vs_steady", step(y, 998, 1100) / still, 0, c.limit);
    }
    // route change with a cartridge: every value on the way into the return is centred at all times (mono in, L == R)
    for (double cart = 0; cart < 5; ++cart) {
        Out y;
        Centred tr;
        const Set s = eighth(100, {{kProcessorOn, 1}, {kCartridge, cart}, {kAmount, 100}, {kFeedback, 60}});
        drive({{800, P(kRoute, 1)}, {1500, P(kRoute, 0)}, {1510, P(kRoute, 1)}, {1520, P(kMode, 1)}, {1530, P(kMode, 0)}, {1900, P(kRoute, 0)}}, s, {8, -2.85, true, false}, y, &tr);
        // Pitch computes both ears in one transform and Grain pans in the loop, both as in v0.3.0
        double apart = 0;
        for (size_t i = 0; i < (cart == 3 ? 806 * 128 : tr.l.size()); ++i) apart = std::max(apart, std::fabs(tr.l[i] - tr.r[i]));
        t.expectRange(std::string(kCartridgeNames[static_cast<size_t>(cart)]) + "_tape_l_minus_r", apart, 0, cart == 4 ? 1e-6 : 0);
        bool centred = true, open = false;
        for (size_t i = (800 + 40) * 128; i < 1500 * 128; ++i) if (std::fabs(y.l[i] - y.r[i]) > (cart == 4 ? 1e-6 : 0)) centred = false;   // 107 ms after the request
        for (size_t i = 2100 * 128; i < y.l.size(); ++i) if (y.l[i] != y.r[i]) open = true;
        if (cart != 3) t.expect(centred, "In feedback is centred");   // Grain has its own v0.3.0 pan
        t.expect(open, "and the split comes back with Output only");
        t.expect(y.d.quarantines == 0 && y.t.splitMs > 7.99, "back at 8 ms");
    }
    // everything at once, at random: finite, bounded, no allocation, block-independent
    std::mt19937 g(5);
    auto U = [&] { return std::uniform_real_distribution<>(0, 1)(g); };
    std::vector<std::pair<int, std::function<void(Engine&)>>> chaos;
    for (int b = 20; b < 2200; b += 3) {
        const int w = static_cast<int>(U() * 9);
        if (w < 3) chaos.push_back({b, S({U() < .3 ? 0 : 25 * U(), -6 * U(), U() < .5, U() < .5})});
        else {
            const uint32_t ids[] = {kMode, kRoute, kProcessorOn, kCartridge, kDivisionL, kTimeSource};
            const uint32_t id = ids[w - 3];
            const double v = U();
            chaos.push_back({b, [=](Engine& e) { e.setParamNormalized(id, v); }});
        }
    }
    Out y;
    t.expect(drive(chaos, eighth(100, {{kFeedback, 80}, {kAmount, 80}}), {8, 0, false, true}, y, nullptr) == 0, "random changes: no allocation");
    double pk = 0;
    for (auto* v : {&y.l, &y.r}) for (float q : *v) pk = std::max(pk, std::fabs(static_cast<double>(q)));
    t.expectRange("random_changes_peak", pk, 1e-3, 3.0);
    t.expect(y.d.quarantines == 0, "random changes: finite");
}

TEST_CASE("V19_grain_continuity", "T02: held notes keep their level through Grain (P05 >= -3 dB, both ears and mono); noise, zero settings and LOOP are the v0.3.0 ones") {
    Opt old;
    old.align = false;
    for (double hz : {80., 220., 997., 1000., 3000., 4000.}) {
        const auto x = tone(hz, 6);
        const auto a = run(x, x, grain(100), old), b = run(x, x, grain(100));
        const std::string k = std::to_string(int(hz)) + "Hz";
        t.expectRange(k + "_before", p05(a, 72000), -20, -5);
        t.expectRange(k + "_after", p05(b, 72000), -1.5, 0);
        const auto off = run(x, x, eighth(100));
        for (double amt : {20., 60.}) {   // and the level is that of the plain echo at every Amount
            const auto y = run(x, x, grain(amt));
            t.expectRange(k + "_level_at_" + std::to_string(int(amt)), stereo(y, 96000).rms - stereo(off, 96000).rms, -1, 1);
        }
    }
    const auto x = tone(1000, 5);
    for (double sz : {12., 160.}) t.expectRange("size_" + std::to_string(int(sz)), p05(run(x, x, grain(100, {{kGrainSize, sz}})), 72000), -3, 0);
    for (double st : {-12., 7., 12.}) t.expectRange("pitch_" + std::to_string(int(st)), p05(run(x, x, grain(100, {{kGrainPitch, st}})), 72000), -3, 0);
    for (double rate : {44100., 96000.}) {
        const auto h = tone(1000, 5, rate);
        Opt o;
        o.rate = rate;
        t.expectRange("rate_" + std::to_string(int(rate)), p05(run(h, h, grain(100), o), static_cast<size_t>(1.5 * rate), rate), -3, 0);
    }
    const auto n = noise(6);
    auto same = [](const Out& a, const Out& b) { return a.l == b.l && a.r == b.r; };
    t.expect(same(run(n, n, grain(100), old), run(n, n, grain(100))), "noise: not one grain is moved");
    t.expect(same(run(x, x, grain(100, {{kGrainScatter, 0}})), run(x, x, eighth(100))), "Scatter 0, Pitch 0: exactly the echo");
    t.expect(same(run(x, x, grain(0)), run(x, x, eighth(100))), "Amount 0: exactly the echo");
    t.expect(same(run(x, x, grain(80, {{kRoute, 1}, {kFeedback, 60}}), old), run(x, x, grain(80, {{kRoute, 1}, {kFeedback, 60}}))), "In feedback: exactly v0.3.0");
    // anti-phase and one-sided input keep their image
    std::vector<float> inv(x.size()), none(x.size());
    for (size_t i = 0; i < x.size(); ++i) inv[i] = -x[i];
    t.expectRange("antiphase", p05(run(x, inv, grain(100)), 72000), -400, 0);   // mono is silent by nature; the ears:
    const auto ap = run(x, inv, grain(100));
    Out ear{ap.l, ap.l, {}, {}};
    t.expectRange("antiphase_one_ear", p05(ear, 72000), -3, 0);
    const auto side = run(x, none, grain(100));
    t.expect(std::all_of(side.r.begin(), side.r.end(), [](float v) { return v == 0.f; }), "left only stays left");
}

TEST_CASE("V20_grain_movement", "Movement: Grain moves inside its limits and only Grain changes; off is neutral; In feedback ignores it") {
    const auto n = noise(12);
    Opt o;
    o.sp.movement = true;
    const auto s = stereo(run(n, n, grain(100), o), 48000);
    t.expectRange("side_mid_db", s.B, -11, -4);
    t.expectRange("bias_db", std::fabs(s.bias), 0, .5);
    t.expectRange("balance_sd_db", s.sd, 0, 4);
    const auto x = tone(1000, 9);
    t.expectRange("held_note_p05", p05(run(x, x, grain(100), o), 96000), -3, 0);
    const auto q = noise(2);
    for (int c : {0, 1, 2, 4}) {
        const Set k = eighth(100, {{kProcessorOn, 1}, {kCartridge, double(c)}, {kAmount, 100}});
        const auto a = run(q, q, k), b = run(q, q, k, o);
        t.expect(a.l == b.l && a.r == b.r, std::string(kCartridgeNames[static_cast<size_t>(c)]) + ": unchanged");
    }
    const Set loop = grain(80, {{kRoute, 1}, {kFeedback, 60}});
    const auto a = run(q, q, loop), b = run(q, q, loop, o);
    t.expect(a.l == b.l && a.r == b.r, "In feedback: unchanged");
}

TEST_CASE("V21_space_decay", "Pulse, then silence, at Feedback 0 to 94 %, also after a hot sustained input: energy only falls, nothing sticks, reset in the tail is silent") {
    for (double fb : {0., 47., 80., 94.})
        for (bool hot : {false, true}) {
            std::vector<float> x(static_cast<size_t>(30 * F));
            if (hot) for (size_t i = 0; i < static_cast<size_t>(3 * F); ++i) x[i] = static_cast<float>(2 * std::sin(kTwoPi * 220 * static_cast<double>(i) / F));
            else { const auto c = clicks(1, .2); std::copy(c.begin(), c.end(), x.begin()); }
            Opt o;
            o.sp = {8, 0, true, true};
            const auto y = run(x, x, grain(100, {{kFeedback, fb}, {kDivisionL, 7}}), o);
            const std::string k = "fb" + std::to_string(int(fb)) + (hot ? "_hot" : "_pulse");
            double last = 1e9, worst = -1e9;
            for (int s = 4; s < 30; s += 2) {
                double e = 0;
                for (size_t i = static_cast<size_t>(s * F); i < static_cast<size_t>((s + 2) * F); ++i) e += static_cast<double>(y.l[i]) * y.l[i] + static_cast<double>(y.r[i]) * y.r[i];
                const double d = 10 * std::log10(e + 1e-20);
                if (d > -150) worst = std::max(worst, d - last);
                last = d;
            }
            t.expect(worst < 0, k + ": two-second energy never rises");
            t.expect(y.d.quarantines == 0 && y.d.tailTerminations == 0, k + ": no emergency path");
        }
    Engine e;
    e.setParamNormalized(kFeedback, N(kFeedback, 80));
    e.setParamNormalized(kMix, 1);
    e.setSpace({8, 0, false, false});
    e.prepare({F, 512});
    const auto n = noise(1, .2);
    std::vector<float> z(n.size()), a(n.size()), b(n.size());
    e.process(n.data(), n.data(), a.data(), b.data(), static_cast<int>(n.size()), nullptr, 0, {});
    e.reset(ResetReason::HostReset);
    e.process(z.data(), z.data(), a.data(), b.data(), static_cast<int>(z.size()), nullptr, 0, {});
    t.expect(std::all_of(a.begin(), a.end(), [](float v) { return v == 0.f; }), "reset in the tail: silence");
}
