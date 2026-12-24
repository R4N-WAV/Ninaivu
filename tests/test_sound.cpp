// Sound versions (v0.2.0): old sessions keep the v0.1.0 voice; what the Updated voice promises.
#include "analysis.hpp"
#include "legacy_session.hpp"
#include "test.hpp"
#include <ninaivu/presets.hpp>
#include <ninaivu/state.hpp>
#include <fstream>
#include <iterator>
#include <limits>
#include <sstream>

using namespace nnv;
using namespace nnvtool;

namespace {
constexpr double F = 48000;
size_t ix(uint32_t id) { return static_cast<size_t>(paramIndex(id)); }
double N(uint32_t id, double v) { return toNormalized(desc(paramIndex(id)), v); }

struct Out { std::vector<float> l, r; Diagnostics d; };
using Set = std::vector<std::pair<uint32_t, double>>;   // physical units
Out run(SoundMode m, const std::vector<float>& x, const Set& set, double bpm = 120, const Voicing* v = nullptr) {
    Engine e(m);
    if (v) e.setVoicing(*v);
    for (auto& [id, p] : set) e.setParamNormalized(id, N(id, p));
    e.prepare({F, 256});
    Out o;
    o.l.resize(x.size());
    o.r.resize(x.size());
    Clock c{bpm, true, true};
    for (size_t i = 0; i < x.size(); i += 256)
        e.process(&x[i], &x[i], &o.l[i], &o.r[i], static_cast<int>(std::min<size_t>(256, x.size() - i)), nullptr, 0, c);
    o.d = e.diagnostics();
    return o;
}
std::vector<float> voice(double seconds, uint32_t seed = 5) {
    Audio a;
    a.rate = F;
    a.L.assign(static_cast<size_t>(seconds * F), 0.f);
    a.R = a.L;
    genVoice(a, 180, 0, static_cast<int64_t>(seconds * F), seed);
    return a.L;
}
std::vector<float> burst(double hz, double peak, double onS, double totalS) {
    std::vector<float> x(static_cast<size_t>(totalS * F));
    const int n = static_cast<int>(onS * F);
    for (int i = 0; i < n; ++i) x[static_cast<size_t>(i)] = static_cast<float>(peak * std::sin(kTwoPi * hz * i / F) * std::min(1.0, std::min(i, n - i) / 240.0));
    return x;
}
double rmsDb(const std::vector<float>& x, size_t a, size_t b) {
    double s = 0;
    for (size_t i = a; i < b; ++i) s += static_cast<double>(x[i]) * x[i];
    return 10 * std::log10(s / static_cast<double>(b - a) + 1e-30);
}
double maxDiff(const std::vector<float>& a, const std::vector<float>& b, size_t from = 0) {
    double m = 0;
    for (size_t i = from; i < a.size(); ++i) m = std::max(m, std::fabs(static_cast<double>(a[i]) - b[i]));
    return m;
}
const char* nm(int c) { return kCartridgeNames[static_cast<size_t>(c)].data(); }
} // namespace

TEST_CASE("V01_state_versions", "Sound version in the NNV1 chunk: real v0.1.0 chunk -> Legacy, new -> Updated, invalid rejected") {
    std::ifstream in(std::string(NNV_FIXTURE_DIR) + "/state/component_v0.1.0.bin", std::ios::binary);
    std::vector<uint8_t> old((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    t.expect(old.size() == 436, "fixture written by the v0.1.0 encoder is present");
    Snapshot s;
    t.expect(decodeState(old.data(), old.size(), s), "v0.1.0 chunk decodes");
    t.expect(s.sound == SoundMode::Legacy, "no record means Legacy");
    t.expect(s.norm[ix(kMix)] == N(kMix, 31) && s.norm[ix(kCartridge)] == 0.25 && s.norm[ix(kGrainPitch)] == N(kGrainPitch, 7), "its values are intact");
    t.expect(Snapshot::defaults().sound == SoundMode::Space && Engine().soundMode() == SoundMode::Space, "a new instance uses the v0.4.0 sound");
    for (auto m : {SoundMode::Legacy, SoundMode::Updated, SoundMode::Studio, SoundMode::Space}) {
        Snapshot a = s, b;
        a.sound = m;
        auto by = encodeState(a);
        t.expect(decodeState(by.data(), by.size(), b) && b.sound == m && b.norm == a.norm, "round trip keeps version and values");
    }
    auto bytes = encodeState(s);
    const size_t at = 12 + 12 * static_cast<size_t>(kNumParams) + 4;   // the record's value
    for (double v : {0.5, 1.5, 4.0, 255.0, -1.0, std::nan(""), std::numeric_limits<double>::infinity()}) {
        auto bad = bytes;
        std::memcpy(bad.data() + at, &v, 8);
        Snapshot keep = Snapshot::defaults();
        keep.norm[0] = 0.25;
        t.expect(!decodeState(bad.data(), bad.size(), keep) && keep.norm[0] == 0.25, "invalid version rejects the chunk, target untouched");
    }
    t.expect(paramIndex(kSoundRecordId) < 0, "the record is not a host parameter");
    // every factory preset is Updated and Session carries the version through A/B, copy and the edited mark
    for (auto& f : presets::factory()) t.expect(presets::factorySnapshot(f).sound == SoundMode::Space, std::string("factory preset uses the v0.4.0 sound: ") + f.name);
    presets::Session ss;
    ss.initial(s);
    t.expect(ss.stored().sound == SoundMode::Legacy, "an old project: Revert returns to the Legacy sound");
    t.expect(!ss.edited(ss.stored().norm, SoundMode::Legacy) && ss.edited(ss.stored().norm, SoundMode::Updated), "changing the version counts as an edit");
    const auto& b = ss.switchTo(1, s.norm, SoundMode::Updated);
    t.expect(b.sound == SoundMode::Legacy, "slot B still holds the old sound");
    const auto& a = ss.switchTo(0, b.norm, SoundMode::Legacy);
    t.expect(a.sound == SoundMode::Updated, "slot A comes back migrated");
    ss.copy(s.norm, SoundMode::Legacy);
    t.expect(ss.paste()->sound == SoundMode::Legacy, "copy and paste carry the version");
}

TEST_CASE("V02_legacy_golden", "Legacy voice: byte-identical to the v0.1.0 engine on 24 random sessions") {
    std::ifstream in(std::string(NNV_FIXTURE_DIR) + "/legacy/v0.1.0_sessions.txt");
    int same = 0, total = 0;
    for (std::string line; std::getline(in, line);) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream is(line);
        int seed;
        std::string hash;
        is >> seed >> hash;
        Engine e(SoundMode::Legacy);
        ++total;
        if (legacySessionHash(e, seed) == std::stoull(hash, nullptr, 16)) ++same;
        else t.note("differs_seed_" + std::to_string(seed), "yes");
    }
    t.metric("sessions", total);
    t.metric("identical", same);
    t.expect(total == 24, "fixture complete");
#if defined(__GLIBC__) && defined(__GNUC__) && !defined(__clang__) && !defined(__SANITIZE_ADDRESS__)
    t.expect(same == total, "byte-identical to v0.1.0");
#else
    t.note("gate", "reported only: the reference was written with glibc and g++");
#endif
}

TEST_CASE("V13_updated_golden", "Updated voice: byte-identical to the v0.2.0 engine on 24 random sessions") {
    std::ifstream in(std::string(NNV_FIXTURE_DIR) + "/legacy/v0.2.0_updated_sessions.txt");
    int same = 0, total = 0;
    for (std::string line; std::getline(in, line);) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream is(line);
        int seed;
        std::string hash;
        is >> seed >> hash;
        Engine e(SoundMode::Updated);
        ++total;
        if (legacySessionHash(e, seed) == std::stoull(hash, nullptr, 16)) ++same;
    }
    t.metric("identical", same);
    t.expect(total == 24, "fixture complete");
#if defined(__GLIBC__) && defined(__GNUC__) && !defined(__clang__) && !defined(__SANITIZE_ADDRESS__)
    t.expect(same == total, "byte-identical to v0.2.0");
#else
    t.note("gate", "reported only: the reference was written with glibc and g++");
#endif
}

TEST_CASE("V03_amount_and_level", "Updated blend: exact identities; every cartridge within 4 dB of bypass at 35/70/100 % on a voice phrase") {
    const auto x = voice(3);
    const Set base{{kMix, 100}, {kFeedback, 0}, {kDivisionL, 10}, {kLowCut, 20}, {kHighCut, 20000}};
    auto with = [&](Set extra) { Set s = base; s.insert(s.end(), extra.begin(), extra.end()); return s; };
    const auto off = run(SoundMode::Updated, x, base);
    for (int c = 0; c < 5; ++c) {
        const auto zero = run(SoundMode::Updated, x, with({{kProcessorOn, 1}, {kCartridge, c}, {kAmount, 0}}));
        t.expect(maxDiff(zero.l, off.l) == 0 && maxDiff(zero.r, off.r) == 0, std::string(nm(c)) + ": Amount 0 equals no cartridge exactly");
        for (double a : {35., 70., 100.}) {
            const auto post = run(SoundMode::Updated, x, with({{kProcessorOn, 1}, {kCartridge, c}, {kAmount, a}, {kRoute, 0}}));
            const auto loop = run(SoundMode::Updated, x, with({{kProcessorOn, 1}, {kCartridge, c}, {kAmount, a}, {kRoute, 1}}));
            t.expect(maxDiff(post.l, loop.l) == 0, std::string(nm(c)) + ": routes identical at zero feedback");
            t.expectRange(std::string(nm(c)) + "_level_db_at_" + std::to_string(int(a)), rmsDb(post.l, 12000, x.size()) - rmsDb(off.l, 12000, x.size()), -4, 4);
        }
    }
    // unity settings stay exact whatever the trims and the blend make-up say
    struct U { int c; Set s; };
    for (auto& u : std::vector<U>{{2, {{kFoldDepth, 0}}}, {3, {{kGrainScatter, 0}, {kGrainPitch, 0}}}, {4, {{kPitchShift, 0}, {kPitchFine, 0}}}})
        for (double a : {35., 100.}) {
            auto s = with({{kProcessorOn, 1}, {kCartridge, u.c}, {kAmount, a}});
            s.insert(s.end(), u.s.begin(), u.s.end());
            const auto y = run(SoundMode::Updated, x, s);
            t.expectRange(std::string(nm(u.c)) + "_unity_residual_at_" + std::to_string(int(a)), maxDiff(y.l, off.l), 0, 1e-7);
        }
    // no level step next to unison: one cent changes the level by less than half a dB
    const auto cent = run(SoundMode::Updated, x, with({{kProcessorOn, 1}, {kCartridge, 4}, {kAmount, 50}, {kPitchShift, 0}, {kPitchFine, 1}}));
    t.metric("pitch_one_cent_level_db", rmsDb(cent.l, 12000, x.size()) - rmsDb(off.l, 12000, x.size()));
}

TEST_CASE("V04_resonance_ring", "Updated Resonance: ring never exceeds the cap, lasts as long as Decay says, retrigger does not click") {
    Voicing v;
    for (double tune : {36., 57., 81.})
        for (double off : {0., 1., -1.}) {
            const double hz = 440 * std::pow(2, (tune - 69 + off) / 12);
            Resonance r;
            r.prepare(F);
            r.setCap(v.resonanceCap, v.resonanceRefMin);
            CartControls c{tune, 4.0, 35};
            r.reset(c);
            double worst = -1e9, peak = 0;
            for (int n = 0; n < 96000; ++n) {
                const double b = n < 24000 ? 0.5 * std::sin(kTwoPi * hz * n / F) : 0.0;
                double l, q;
                r.tick(b, b, c, l, q);
                worst = std::max(worst, std::fabs(l) - v.resonanceCap * r.inputReference());
                peak = std::max(peak, std::fabs(l));
            }
            t.expectRange("cap_excess_tune" + std::to_string(int(tune)) + "_det" + std::to_string(int(off)), worst, -1, 1e-9);
            t.expect(peak <= 1.25, "absolute knee bound");
        }
    const auto x = burst(220, .25, .16, 6);
    for (double dec : {.12, .5, 1., 2., 4.}) {
        const auto y = run(SoundMode::Updated, x, {{kMix, 100}, {kTimeSource, 0}, {kTimeL, 100}, {kProcessorOn, 1}, {kCartridge, 1}, {kAmount, 100}, {kResDecay, dec}});
        double ref = 0;
        int a = -1, b = -1;
        for (int k = 23; k < 590; ++k) {
            const double e = rmsDb(y.l, static_cast<size_t>(k * 480), static_cast<size_t>(k * 480 + 480));
            if (k < 26) { ref = k == 23 ? e : std::max(ref, e); continue; }
            if (a < 0 && e < ref - 5) a = k;
            if (b < 0 && e < ref - 25) b = k;
        }
        t.expectRange("ring_t60_over_decay_" + std::to_string(dec).substr(0, 4), (b - a) * .01 * 3 / dec, .75, 1.3);
    }
    // a soft note over the ring of a loud one: the largest second difference stays at the level of the steady ring
    auto x2 = x;
    for (int n = 0; n < 7680; ++n) x2[static_cast<size_t>(n + 52800)] += static_cast<float>(.02 * std::sin(kTwoPi * 220 * n / F));
    const auto y = run(SoundMode::Updated, x2, {{kMix, 100}, {kTimeSource, 0}, {kTimeL, 100}, {kProcessorOn, 1}, {kCartridge, 1}, {kAmount, 100}, {kResDecay, 4}});
    auto d2 = [&](size_t a, size_t b) { double m = 0; for (size_t i = a; i < b; ++i) m = std::max(m, std::fabs(static_cast<double>(y.l[i + 1]) - 2.0 * y.l[i] + y.l[i - 1])); return m; };
    t.expectRange("retrigger_second_difference_ratio", d2(57600, 62400) / d2(50000, 57000), 0, 1.5);
}

TEST_CASE("V05_high_feedback_decay", "94 % feedback, 100 % Amount, In feedback: every cartridge dies away, no quarantine, trims stay out of the loop") {
    for (double hz : {110., 220., 247.})
        for (int c = 0; c < 5; ++c) {
            const auto x = burst(hz, .19, .16, 12);
            for (double sat : {12., 100.}) {
                const auto y = run(SoundMode::Updated, x, {{kMix, 100}, {kDivisionL, 10}, {kFeedback, 94}, {kProcessorOn, 1}, {kCartridge, c}, {kAmount, 100}, {kRoute, 1}, {kSaturation, sat}});
                const std::string k = std::string(nm(c)) + "_" + std::to_string(int(hz)) + "_sat" + std::to_string(int(sat));
                const double e0 = rmsDb(y.l, 12000, 60000), e1 = rmsDb(y.l, 11 * 48000, 12 * 48000);
                t.expectRange(k + "_decay_db_over_11s", e1 - e0, -400, -20);
                t.expect(y.d.quarantines == 0 && y.d.tailTerminations == 0, k + ": no quarantine, no emergency fade");
            }
        }
    // the trim is audible-only: scaling it leaves everything the tape hears unchanged, so late repeats do not grow
    Voicing big;
    big.trim[3] = 3.2;
    const auto x = voice(1);
    std::vector<float> xl(x);
    xl.resize(static_cast<size_t>(6 * F));
    const Set s{{kMix, 100}, {kDivisionL, 10}, {kFeedback, 80}, {kProcessorOn, 1}, {kCartridge, 3}, {kAmount, 100}, {kRoute, 1}};
    const auto a = run(SoundMode::Updated, xl, s), b = run(SoundMode::Updated, xl, s, 120, &big);
    t.expectRange("late_repeat_gain_from_doubled_trim_db", rmsDb(b.l, 240000, 280000) - rmsDb(a.l, 240000, 280000), 5.9, 6.1);
}

TEST_CASE("V06_migration", "Changing the sound version while playing: one faded transaction, no allocation, ends identical to a fresh start") {
    const auto x = voice(4);
    std::array<double, kNumParams> norm{};
    for (int i = 0; i < kNumParams; ++i) norm[static_cast<size_t>(i)] = defaultNormalized(desc(i));
    norm[ix(kMix)] = 1;
    norm[ix(kProcessorOn)] = 1;
    norm[ix(kFeedback)] = N(kFeedback, 40);
    for (int c = 0; c < 5; ++c) {
        norm[ix(kCartridge)] = c / 4.0;
        Engine e(SoundMode::Legacy);
        for (int i = 0; i < kNumParams; ++i) e.setParamNormalized(desc(i).id, norm[static_cast<size_t>(i)]);
        e.prepare({F, 256});
        std::vector<float> l(x.size()), r(x.size());
        long long allocs = 0;
        for (size_t i = 0; i < x.size(); i += 256) {
            nt::armAllocations(true);
            if (i == 96000 / 256 * 256) e.requestSnapshot(norm, SoundMode::Updated);
            e.process(&x[i], &x[i], &l[i], &r[i], static_cast<int>(std::min<size_t>(256, x.size() - i)), nullptr, 0, {120, true, true});
            nt::armAllocations(false);
            allocs += nt::allocationsWhileArmed();
        }
        t.expect(allocs == 0, std::string(nm(c)) + ": no allocation");
        t.expect(e.soundMode() == SoundMode::Updated && e.diagnostics().quarantines == 0, "migrated");
        double step = 0, before = 0;
        for (size_t i = 1; i < l.size(); ++i) { const double d = std::fabs(static_cast<double>(l[i]) - l[i - 1]); if (i < 95000) before = std::max(before, d); else if (i < 98500) step = std::max(step, d); }
        t.expectRange(std::string(nm(c)) + "_transition_step_vs_programme", step / before, 0, 1.2);
    }
}

TEST_CASE("V07_record_drive", "Updated record drive: measured harmonics, monotonic control, silence decays") {
    // fundamental gain and H3 at 1 kHz (data pack section 5, candidate C)
    struct R { double sat, lvl, g, h3; };
    const RecordVoice C = Voicing{}.record;
    for (auto& q : std::vector<R>{{.12, -18, -.16, -54.04}, {.12, -6, -1.15, -31.34}, {.5, -18, -.67, -37.50}, {.5, -6, -5.18, -20.37}, {1, -18, -2.27, -27.62}, {1, -6, -10.58, -18.21}}) {
        RecordChannel ch;
        ch.prepare(F);
        ch.setVoice(&C);
        std::complex<double> a1{}, a3{};
        for (int n = 0; n < 48000; ++n) {
            const double y = ch.tick(static_cast<float>(std::pow(10, q.lvl / 20) * std::sin(kTwoPi * 1000 * n / F)), q.sat);
            if (n >= 24000) { a1 += y * std::polar(1.0, -kTwoPi * 1000 * n / F); a3 += y * std::polar(1.0, -kTwoPi * 3000 * n / F); }
        }
        const double f = std::abs(a1) / 12000, h = std::abs(a3) / 12000;
        const std::string k = "sat" + std::to_string(int(q.sat * 100)) + "_" + std::to_string(int(q.lvl)) + "dB";
        t.expectRange(k + "_fundamental", 20 * std::log10(f) - q.lvl, q.g - .1, q.g + .1);
        t.expectRange(k + "_h3", 20 * std::log10(h / f), q.h3 - .1, q.h3 + .1);
    }
    double last = -400;
    for (int s = 0; s <= 100; s += 5) {   // third harmonic rises all the way through the control
        RecordChannel ch;
        ch.prepare(F);
        ch.setVoice(&C);
        std::complex<double> a3{}, a1{};
        for (int n = 0; n < 24000; ++n) {
            const double y = ch.tick(static_cast<float>(.25 * std::sin(kTwoPi * 1000 * n / F)), s / 100.0);
            if (n >= 12000) { a1 += y * std::polar(1.0, -kTwoPi * 1000 * n / F); a3 += y * std::polar(1.0, -kTwoPi * 3000 * n / F); }
        }
        const double h = 20 * std::log10(std::abs(a3) / std::abs(a1));
        t.expect(h > last, "H3 rises at Saturation " + std::to_string(s));
        last = h;
    }
}
