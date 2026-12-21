#include "harness.hpp"
#include <ninaivu/params.hpp>
#include <ninaivu/version.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>
#include <map>
#include <random>

namespace nnvtool {
using namespace nnv;

bool toNorm(uint32_t id, const Json& v, double& out, std::string& err) {
    const int i = paramIndex(id);
    if (i < 0) { err = "unknown id " + std::to_string(id); return false; }
    const auto& d = desc(i);
    if (v.type == Json::Bool) { out = v.b ? 1.0 : 0.0; return true; }
    if (v.type == Json::String) {
        std::string s = v.str;
        std::string l; for (char c : s) l += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        static const std::map<std::string, std::pair<uint32_t, int>> labels = {
            {"single", {kMode, 0}}, {"dual", {kMode, 1}}, {"ping pong", {kMode, 2}}, {"pingpong", {kMode, 2}},
            {"free", {kTimeSource, 0}}, {"sync", {kTimeSource, 1}},
            {"post", {kRoute, 0}}, {"loop", {kRoute, 1}},
            {"ripple", {kCartridge, 0}}, {"resonance", {kCartridge, 1}}, {"fold", {kCartridge, 2}},
            {"grain", {kCartridge, 3}}, {"pitch", {kCartridge, 4}}};
        if (id == kDivisionL || id == kDivisionR) {
            for (size_t k = 0; k < kDivisions.size(); ++k)
                if (kDivisions[k].label == s) { out = static_cast<double>(k) / 20.0; return true; }
            err = "bad division " + s; return false;
        }
        auto it = labels.find(l);
        if (it == labels.end() || it->second.first != id) { err = "bad label " + s + " for " + std::to_string(id); return false; }
        out = static_cast<double>(it->second.second) / d.steps;
        return true;
    }
    if (v.type == Json::Number) {
        if (d.domain == Domain::Enumerated || d.domain == Domain::Binary) { out = v.num / d.steps; return true; }
        out = toNormalized(d, v.num);
        return true;
    }
    err = "bad value type"; return false;
}

void genImpulse(Audio& a, int64_t at, double peak) {
    if (at >= 0 && at < static_cast<int64_t>(a.frames())) { a.L[static_cast<size_t>(at)] += static_cast<float>(peak); a.R[static_cast<size_t>(at)] += static_cast<float>(peak); }
}
void genSine(Audio& a, double f, double peak, int64_t start, int64_t len, double fadeMs) {
    const int64_t fade = static_cast<int64_t>(fadeMs * a.rate / 1000.0);
    for (int64_t i = 0; i < len && start + i < static_cast<int64_t>(a.frames()); ++i) {
        double e = 1.0;
        if (fade > 0) { if (i < fade) e = 0.5 - 0.5 * std::cos(kPi * i / fade); if (len - 1 - i < fade) e = std::min(e, 0.5 - 0.5 * std::cos(kPi * (len - 1 - i) / fade)); }
        const float v = static_cast<float>(peak * e * std::sin(kTwoPi * f * i / a.rate));
        a.L[static_cast<size_t>(start + i)] += v; a.R[static_cast<size_t>(start + i)] += v;
    }
}
void genNoise(Audio& a, double rms, uint32_t seed, int64_t start, int64_t len) {
    std::mt19937 g(seed); std::normal_distribution<double> n(0.0, rms);
    for (int64_t i = 0; i < len && start + i < static_cast<int64_t>(a.frames()); ++i) { a.L[static_cast<size_t>(start + i)] += static_cast<float>(n(g)); a.R[static_cast<size_t>(start + i)] += static_cast<float>(n(g)); }
}
// Synthetic phrase: glottal pulse train with a gliding f0 through three formant resonators,
// syllable envelopes, fricative noise bursts and breaths. A stand-in only, NOT a real vocal.
void genVoice(Audio& a, double f0, int64_t start, int64_t len, uint32_t seed) {
    std::mt19937 g(seed); std::uniform_real_distribution<double> u(-1, 1);
    const double F = a.rate;
    const double vowels[5][3] = {{700, 1220, 2600}, {300, 2300, 3000}, {500, 900, 2400}, {400, 2000, 2550}, {600, 1000, 2450}};
    struct Res { double y1 = 0, y2 = 0; } res[3];
    double phase = 0; const double syl = 0.22 * F;
    for (int64_t i = 0; i < len && start + i < static_cast<int64_t>(a.frames()); ++i) {
        const int s = static_cast<int>(i / syl); const double ts = std::fmod(static_cast<double>(i), syl) / syl;
        const auto& v = vowels[(s + seed) % 5];
        const double f = f0 * (1.0 + 0.06 * std::sin(kTwoPi * 0.9 * i / F) + 0.12 * ((s % 3) - 1) / 2.0);
        phase += f / F; double pulse = 0; if (phase >= 1.0) { phase -= 1.0; pulse = 1.0; }
        double env = ts < 0.08 ? ts / 0.08 : (ts > 0.75 ? std::max(0.0, (1.0 - ts) / 0.25) : 1.0);
        if (s % 4 == 3) env *= 0.0;            // gap / breath slot
        double x = 0;
        for (int k = 0; k < 3; ++k) {
            const double bw = 80 + 40 * k; const double r = std::exp(-kPi * bw / F);
            const double c = 2 * r * std::cos(kTwoPi * v[k] / F);
            const double y = (1 - r) * pulse * env + c * res[k].y1 - r * r * res[k].y2;
            res[k].y2 = res[k].y1; res[k].y1 = y; x += y / (k + 1);
        }
        double fric = 0; if (ts < 0.06 && (s % 2 == 0)) fric = 0.05 * u(g) * (1 - ts / 0.06);
        if (s % 4 == 3 && ts > 0.3 && ts < 0.7) fric += 0.01 * u(g);   // breath
        const float o = static_cast<float>(0.9 * x + fric);
        a.L[static_cast<size_t>(start + i)] += o; a.R[static_cast<size_t>(start + i)] += o;
    }
}
void genDrums(Audio& a, double bpm, int64_t start, int64_t len, uint32_t seed) {
    std::mt19937 g(seed); std::uniform_real_distribution<double> u(-1, 1);
    const double F = a.rate; const int64_t step = static_cast<int64_t>(F * 60.0 / bpm / 4.0);
    for (int64_t i = 0; i < len && start + i < static_cast<int64_t>(a.frames()); ++i) {
        const int64_t s = i / step; const double t = static_cast<double>(i % step) / F; double x = 0;
        if (s % 8 == 0) x += 0.8 * std::exp(-t * 25) * std::sin(kTwoPi * (50 + 80 * std::exp(-t * 40)) * t);
        if (s % 8 == 4) x += 0.5 * std::exp(-t * 30) * (0.6 * u(g) + 0.4 * std::sin(kTwoPi * 190 * t));
        if (s % 2 == 1) x += 0.12 * std::exp(-t * 120) * u(g);
        a.L[static_cast<size_t>(start + i)] += static_cast<float>(x); a.R[static_cast<size_t>(start + i)] += static_cast<float>(x);
    }
}

static bool parseStimulus(const Json& s, Fixture& fx, std::string& err, const std::string& baseDir) {
    Audio& a = fx.input;
    a.rate = fx.rate; a.L.assign(static_cast<size_t>(fx.frames), 0.f); a.R.assign(static_cast<size_t>(fx.frames), 0.f);
    auto items = [&](auto&& f) -> bool { if (s.type == Json::Array) { for (auto& x : s.arr) if (!f(x)) return false; return true; } return f(s); };
    return items([&](const Json& x) -> bool {
        const std::string k = x.strOr("kind", "silence");
        // render each item into a scratch buffer so "gainDb" applies to that item only
        Audio item; item.rate = a.rate; item.L.assign(a.L.size(), 0.f); item.R.assign(a.R.size(), 0.f);
        Audio& dst = a;
        Audio& a = item;
        const double ms = fx.rate / 1000.0;
        const int64_t at = static_cast<int64_t>(x.numOr("sample", 0));
        const int64_t len = x.get("lengthMs") ? static_cast<int64_t>(x.numOr("lengthMs", 0) * ms) : static_cast<int64_t>(x.numOr("length", static_cast<double>(fx.frames - at)));
        double peak = x.numOr("peak", 0.25); if (x.get("peakDb")) peak = std::pow(10.0, x.numOr("peakDb", -18) / 20.0);
        if (k == "impulse") genImpulse(a, at, peak);
        else if (k == "sine" || k == "burst") genSine(a, x.numOr("freq", 1000), peak, at, len, x.numOr("fadeMs", k == "burst" ? 5.0 : 0.0));
        else if (k == "noise") genNoise(a, x.numOr("rms", 0.1), static_cast<uint32_t>(x.numOr("seed", 42)), at, len);
        else if (k == "voice") genVoice(a, x.numOr("f0", 180), at, len, static_cast<uint32_t>(x.numOr("seed", 1)));
        else if (k == "drums") genDrums(a, x.numOr("bpm", 140), at, len, static_cast<uint32_t>(x.numOr("seed", 7)));
        else if (k == "wav") {
            Audio w; std::string p = x.strOr("path", ""); if (!p.empty() && p[0] != '/') p = baseDir + "/" + p;
            if (!readWav(p, w, err)) return false;
            if (std::fabs(w.rate - fx.rate) > 0.5) { err = "wav rate mismatch"; return false; }
            const double gain = std::pow(10.0, x.numOr("trimDb", 0) / 20.0);
            for (size_t i = 0; i < w.frames() && at + static_cast<int64_t>(i) < fx.frames; ++i) { a.L[static_cast<size_t>(at) + i] += static_cast<float>(gain * w.L[i]); a.R[static_cast<size_t>(at) + i] += static_cast<float>(gain * w.R[i]); }
        } else if (k != "silence") { err = "unknown stimulus " + k; return false; }
        if (x.boolOr("monoLeft", false)) std::fill(a.R.begin(), a.R.end(), 0.f);
        if (x.boolOr("antiphase", false)) for (auto& v : a.R) v = -v;
        const float g = static_cast<float>(std::pow(10.0, x.numOr("gainDb", 0.0) / 20.0));
        for (size_t i = 0; i < a.L.size(); ++i) { dst.L[i] += g * a.L[i]; dst.R[i] += g * a.R[i]; }
        return true;
    });
}

bool parseFixture(const Json& j, Fixture& fx, std::string& err, const std::string& baseDir) {
    if (j.numOr("schema", 0) != 1) { err = "schema must be 1"; return false; }
    fx.rate = j.numOr("rate", 48000);
    fx.frames = static_cast<int64_t>(j.numOr("frames", 48000));
    fx.description = j.strOr("description", "");
    if (auto* b = j.get("blocks")) { fx.blocks.clear(); for (auto& v : b->arr) fx.blocks.push_back(static_cast<int>(v.num)); }
    if (auto* t = j.get("tempo")) { fx.tempo.clear(); for (auto& v : t->arr) fx.tempo.push_back({static_cast<int64_t>(v.numOr("sample", 0)), v.numOr("bpm", 120), v.boolOr("valid", true)}); }
    if (auto* p = j.get("parameters")) for (auto& kv : p->obj) {
        double u; const uint32_t id = static_cast<uint32_t>(std::stoul(kv.first)); if (!toNorm(id, kv.second, u, err)) return false; fx.params.emplace_back(id, u);
    }
    if (auto* e = j.get("events")) for (auto& v : e->arr) {
        double u; const uint32_t id = static_cast<uint32_t>(v.numOr("id", 0));
        if (auto* nv = v.get("norm")) u = nv->num; else if (!toNorm(id, *v.get("value"), u, err)) return false;
        fx.events.push_back({static_cast<int64_t>(v.numOr("sample", 0)), id, u, v.boolOr("ramp", false)});
    }
    std::stable_sort(fx.events.begin(), fx.events.end(), [](const Event& a, const Event& b) { return a.sample < b.sample; });
    if (auto* d = j.get("diagnostic")) {
        if (d->boolOr("linearFirPairOnly", false)) { fx.diag.record = RecordModel::FirPairOnly; fx.diag.playbackFixedFilters = false; fx.diag.userFiltersEnabled = false; }
        const std::string rm = d->strOr("record", "");
        if (rm == "linear") fx.diag.record = RecordModel::Linear; else if (rm == "memoryless") fx.diag.record = RecordModel::Memoryless; else if (rm == "fir") fx.diag.record = RecordModel::FirPairOnly;
        if (d->get("movement")) fx.diag.driftScale = d->boolOr("movement", true) ? 1.0 : 0.0;
        fx.diag.driftScale = d->numOr("driftScale", fx.diag.driftScale);
        fx.diag.playbackFixedFilters = d->boolOr("playbackFixedFilters", fx.diag.playbackFixedFilters);
        fx.diag.userFiltersEnabled = d->boolOr("userFilters", fx.diag.userFiltersEnabled);
        fx.diag.returnProtection = d->boolOr("returnProtection", true);
        fx.diag.pitchTransientBlend = d->boolOr("pitchTransientBlend", true);
    }
    const Json* stim = j.get("stimulus");
    Json none; none.type = Json::Object;
    return parseStimulus(stim ? *stim : none, fx, err, baseDir);
}

bool TraceCollector::writeCsv(const std::string& path) const {
    std::ofstream f(path); if (!f) return false;
    f << "n,tempo_valid,target_ms_l,target_ms_r,actual_ms_l,actual_ms_r,speed_l,speed_r,b_l,b_r,a_l,a_r,return_peak,energy_factor,wet_l,wet_r,pitch_floor_ms,sounding,exchange\n";
    f.precision(10);
    for (auto& r : rows) f << r.n << ',' << r.tempoValid << ',' << r.targetL << ',' << r.targetR << ',' << r.actualL << ',' << r.actualR << ',' << r.speedL << ',' << r.speedR << ',' << r.bL << ',' << r.bR << ',' << r.aL << ',' << r.aR << ',' << r.retPeak << ',' << r.energyFactor << ',' << r.wetL << ',' << r.wetR << ',' << r.pitchFloorMs << ',' << r.sounding << ',' << r.xf << '\n';
    return true;
}

static std::vector<Event> densify(const Fixture& fx, const Engine& e) {
    std::vector<Event> out;
    std::map<uint32_t, std::pair<int64_t, double>> last;
    for (int i = 0; i < kNumParams; ++i) last[desc(i).id] = {-1, e.paramNormalized(desc(i).id)};
    for (const auto& ev : fx.events) {
        auto [s0, v0] = last[ev.id];
        if (ev.ramp && ev.sample > s0 + 1)
            for (int64_t t = s0 + 1; t < ev.sample; ++t)
                out.push_back({t, ev.id, v0 + (ev.norm - v0) * static_cast<double>(t - s0) / static_cast<double>(ev.sample - s0), false});
        out.push_back({ev.sample, ev.id, ev.norm, false});
        last[ev.id] = {ev.sample, ev.norm};
    }
    std::stable_sort(out.begin(), out.end(), [](const Event& a, const Event& b) { return a.sample < b.sample; });
    return out;
}

RenderResult render(const Fixture& fxIn, TraceSink* trace, bool timeCallbacks, Engine* reuse) {
    Fixture dense;
    const Fixture* fp = &fxIn;
    if (fxIn.densePoints) {
        dense = fxIn;
        Engine probe;
        for (auto& p : fxIn.params) probe.setParamNormalized(p.first, p.second);
        dense.events = densify(fxIn, probe);
        fp = &dense;
    }
    const Fixture& fx = *fp;
    RenderResult rr;
    Engine local;
    Engine& e = reuse ? *reuse : local;
    e.setDiagnostics(fx.diag);
    for (auto& p : fx.params) e.setParamNormalized(p.first, p.second);
    if (!reuse) e.prepare({fx.rate, 4096});
    else e.reset(ResetReason::HostReset);
    e.setTrace(trace);
    rr.out.rate = fx.rate;
    rr.out.L.assign(static_cast<size_t>(fx.frames), 0.f);
    rr.out.R.assign(static_cast<size_t>(fx.frames), 0.f);
    std::vector<double> dummy;
    driveBlocks(fx, [&](uint32_t id) { return e.paramNormalized(id); },
                [&](int64_t pos, int n, const std::vector<ParamPoint>& pts, const Clock& clk) {
        const float* iL = fx.input.L.data() + pos; const float* iR = fx.input.R.data() + pos;
        float* oL = rr.out.L.data() + pos; float* oR = rr.out.R.data() + pos;
        if (timeCallbacks) {
            const auto t0 = std::chrono::steady_clock::now();
            e.process(iL, iR, oL, oR, n, pts.data(), static_cast<int>(pts.size()), clk);
            const auto t1 = std::chrono::steady_clock::now();
            rr.callbackSeconds.push_back(std::chrono::duration<double>(t1 - t0).count());
            rr.callbackFrames.push_back(n);
        } else {
            e.process(iL, iR, oL, oR, n, pts.data(), static_cast<int>(pts.size()), clk);
        }
    });
    rr.diag = e.diagnostics();
    e.setTrace(nullptr);
    return rr;
}

void driveBlocks(const Fixture& fx, const std::function<double(uint32_t)>& initial, const BlockFn& fn) {
    // current normalized value per id (for ramp boundary values)
    std::map<uint32_t, std::pair<int64_t, double>> last; // id -> (sample, value) of last delivered point
    for (int i = 0; i < kNumParams; ++i) last[desc(i).id] = {-1, initial(desc(i).id)};
    std::vector<ParamPoint> pts; pts.reserve(8192);
    size_t evi = 0; int64_t pos = 0; size_t bi = 0;
    const auto& blocks = fx.blocks.empty() ? std::vector<int>{512} : fx.blocks;
    while (pos < fx.frames) {
        int n = blocks[bi++ % blocks.size()];
        if (n > fx.frames - pos) n = static_cast<int>(fx.frames - pos);
        pts.clear();
        // events inside [pos, pos+n) (or at pos for zero-frame flush)
        const int64_t end = pos + std::max(n, 0);
        // zero-frame calls are pure flushes here: timeline points stay with the block that contains their sample
        while (n > 0 && evi < fx.events.size() && fx.events[evi].sample < end) {
            const auto& ev = fx.events[evi];
            pts.push_back({static_cast<int32_t>(n > 0 ? ev.sample - pos : 0), ev.id, ev.norm});
            last[ev.id] = {ev.sample, ev.norm};
            ++evi;
        }
        // ramps in progress across the block end: insert boundary value at the last sample
        if (n > 0) {
            for (size_t k = evi; k < fx.events.size(); ++k) {
                const auto& ev = fx.events[k];
                if (!ev.ramp) continue;
                bool firstForId = true;
                for (size_t q = evi; q < k; ++q) if (fx.events[q].id == ev.id) { firstForId = false; break; }
                if (!firstForId) continue;
                const auto [s0, v0] = last[ev.id];
                const int64_t s0c = std::max<int64_t>(s0, pos - 1);
                const double v0c = (s0 >= pos - 1) ? v0 : v0; // last delivered value already on the line
                const int64_t b = end - 1;
                if (b <= s0c) continue;
                const double vb = v0c + (ev.norm - v0c) * static_cast<double>(b - s0c) / static_cast<double>(ev.sample - s0c);
                pts.push_back({static_cast<int32_t>(b - pos), ev.id, vb});
                last[ev.id] = {b, vb};
            }
            std::stable_sort(pts.begin(), pts.end(), [](const ParamPoint& a, const ParamPoint& b) { return a.offset < b.offset; });
        }
        Clock clk; clk.playing = true; clk.projectSample = pos;
        for (auto& t : fx.tempo) if (t.sample <= pos) { clk.bpm = t.bpm; clk.tempoValid = t.valid; }
        fn(pos, n, pts, clk);
        pos += n;
    }
}

std::string buildFingerprint() {
    std::string s = std::string("NINAIVU ") + NNV_VERSION_STRING + " rev " + NNV_GIT_REV;
#if defined(__clang__)
    s += " clang " __clang_version__;
#elif defined(__GNUC__)
    s += " gcc " __VERSION__;
#elif defined(_MSC_VER)
    s += " msvc " + std::to_string(_MSC_VER);
#endif
#ifdef NDEBUG
    s += " NDEBUG";
#endif
    return s;
}

} // namespace nnvtool
