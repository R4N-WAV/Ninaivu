// nnv_bench --case fixtures/loop_pitch.json --seconds 600 --instances 1 --out evidence/loop_pitch.json
// nnv_bench --matrix --out evidence/bench_matrix.json  (rates x block sizes x configurations)
#include "harness.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <memory>
#include <numeric>
#include <sstream>
#include <thread>
using namespace nnvtool;
using namespace nnv;

struct Stats { double mean, median, p95, p99, p999, max, sd, worstFrac; long misses; size_t calls; };

static Stats stats(std::vector<double> us, const std::vector<double>& deadlineUs) {
    Stats s{};
    s.calls = us.size();
    if (us.empty()) return s;
    long misses = 0; double worst = 0;
    for (size_t i = 0; i < us.size(); ++i) if (deadlineUs[i] > 0) { const double f = us[i] / deadlineUs[i]; worst = std::max(worst, f); if (f > 1.0) ++misses; }
    std::vector<double> v = us; std::sort(v.begin(), v.end());
    auto pct = [&](double p) { return v[std::min(v.size() - 1, static_cast<size_t>(p * (v.size() - 1) + 0.5))]; };
    s.mean = std::accumulate(v.begin(), v.end(), 0.0) / v.size();
    s.median = pct(0.5); s.p95 = pct(0.95); s.p99 = pct(0.99); s.p999 = pct(0.999); s.max = v.back();
    double var = 0; for (double x : v) var += (x - s.mean) * (x - s.mean); s.sd = std::sqrt(var / v.size());
    s.worstFrac = worst; s.misses = misses;
    return s;
}

static Fixture configFixture(const std::string& cfg, double rate, double seconds, std::vector<int> blocks) {
    Fixture fx; fx.rate = rate; fx.frames = static_cast<int64_t>(seconds * rate); fx.blocks = std::move(blocks);
    fx.tempo = {{0, 140.0, true}};
    fx.input.rate = rate; fx.input.L.assign(static_cast<size_t>(fx.frames), 0.f); fx.input.R.assign(static_cast<size_t>(fx.frames), 0.f);
    if (cfg != "silence") { genVoice(fx.input, 180, 0, fx.frames, 3); genDrums(fx.input, 140, 0, fx.frames, 5); }
    auto set = [&](uint32_t id, const char* label_or_num) { Json v; std::string e; if (std::isdigit(static_cast<unsigned char>(label_or_num[0])) || label_or_num[0] == '-') { v.type = Json::Number; v.num = std::atof(label_or_num); } else { v.type = Json::String; v.str = label_or_num; } double u; if (toNorm(id, v, u, e)) fx.params.emplace_back(id, u); };
    set(kMix, "35"); set(kFeedback, "45"); set(kSaturation, "40");
    if (cfg == "base" || cfg == "silence") { set(kProcessorOn, "0"); }
    else if (cfg == "fulldrive") { set(kProcessorOn, "0"); set(kSaturation, "100"); set(kFeedback, "90"); }
    else if (cfg == "dualwide") { set(kProcessorOn, "0"); set(kMode, "Dual"); set(kWidth, "100"); set(kDucking, "60"); }
    else {
        set(kProcessorOn, "1"); set(kAmount, "100");
        std::string c = cfg; bool loop = false;
        if (c.size() > 5 && c.substr(c.size() - 5) == "_loop") { loop = true; c = c.substr(0, c.size() - 5); }
        set(kRoute, loop ? "LOOP" : "POST");
        set(kCartridge, c.c_str());
        set(kTimeSource, "Free"); set(kTimeL, "250");
    }
    return fx;
}

int main(int argc, char** argv) {
    std::string cas, out; double seconds = 10; int instances = 1; bool matrix = false; double warm = 2.0;
    for (int i = 1; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--case") && i + 1 < argc) cas = argv[++i];
        else if (!std::strcmp(argv[i], "--out") && i + 1 < argc) out = argv[++i];
        else if (!std::strcmp(argv[i], "--seconds") && i + 1 < argc) seconds = std::atof(argv[++i]);
        else if (!std::strcmp(argv[i], "--instances") && i + 1 < argc) instances = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "--warm") && i + 1 < argc) warm = std::atof(argv[++i]);
        else if (!std::strcmp(argv[i], "--matrix")) matrix = true;
    }
    std::ostringstream js;
    js << "{\"build\":\"" << jsonEscape(buildFingerprint()) << "\",\"hardwareThreads\":" << std::thread::hardware_concurrency() << ",\"runs\":[\n";
    bool first = true;
    auto run = [&](const std::string& name, Fixture fx, int inst) {
        // instances process the same block sequence back to back (aligned bursts); time the whole group
        std::vector<std::unique_ptr<Engine>> engines;
        for (int k = 0; k < inst; ++k) { engines.emplace_back(std::make_unique<Engine>()); engines.back()->setDiagnostics(fx.diag);
            for (auto& p : fx.params) engines.back()->setParamNormalized(p.first, p.second); engines.back()->prepare({fx.rate, 4096}); }
        std::vector<float> oL(fx.input.L.size()), oR(fx.input.R.size());
        std::vector<double> us, dl; us.reserve(1 << 20); dl.reserve(1 << 20);
        int64_t pos = 0; size_t bi = 0; const int64_t warmFrames = static_cast<int64_t>(warm * fx.rate);
        Clock clk; clk.bpm = 140; clk.tempoValid = true; clk.playing = true;
        while (pos < fx.frames) {
            int n = fx.blocks[bi++ % fx.blocks.size()]; if (n > fx.frames - pos) n = static_cast<int>(fx.frames - pos);
            const auto t0 = std::chrono::steady_clock::now();
            for (auto& e : engines) e->process(fx.input.L.data() + pos, fx.input.R.data() + pos, oL.data() + pos, oR.data() + pos, n, nullptr, 0, clk);
            const auto t1 = std::chrono::steady_clock::now();
            if (pos >= warmFrames && n > 0) { us.push_back(std::chrono::duration<double, std::micro>(t1 - t0).count()); dl.push_back(1e6 * n / fx.rate); }
            pos += n;
        }
        Stats s = stats(us, dl);
        double meanBlock = 0; for (double d : dl) meanBlock += d; meanBlock = dl.empty() ? 0 : meanBlock / dl.size();
        const auto& dg = engines[0]->diagnostics();
        char buf[1024];
        std::snprintf(buf, sizeof buf, "%s{\"name\":\"%s\",\"rate\":%.0f,\"instances\":%d,\"calls\":%zu,\"meanDeadlineUs\":%.3f,\"meanUs\":%.3f,\"medianUs\":%.3f,\"p95Us\":%.3f,\"p99Us\":%.3f,\"p999Us\":%.3f,\"maxUs\":%.3f,\"sdUs\":%.3f,\"p99Fraction\":%.5f,\"worstFraction\":%.5f,\"deadlineMisses\":%ld,\"pitchOverruns\":%llu,\"pitchWorstSlack\":%lld,\"privateBytes\":%zu,\"sharedBytes\":%zu}",
            first ? "" : ",\n", name.c_str(), fx.rate, inst, s.calls, meanBlock, s.mean, s.median, s.p95, s.p99, s.p999, s.max, s.sd, meanBlock > 0 ? s.p99 / meanBlock : 0, s.worstFrac, s.misses,
            (unsigned long long)dg.pitchOverruns, (long long)dg.pitchWorstSlack, engines[0]->privateBytes(), Engine::sharedBytes());
        js << buf; first = false;
        std::fprintf(stderr, "%-28s F=%6.0f inst=%d p99=%8.1fus (%.2f%% of %.0fus) max=%8.1fus misses=%ld\n", name.c_str(), fx.rate, inst, s.p99, 100 * (meanBlock > 0 ? s.p99 / meanBlock : 0), meanBlock, s.max, s.misses);
    };
    if (!cas.empty()) {
        Json j; std::string err; Fixture fx;
        if (!loadJson(cas, j, err) || !parseFixture(j, fx, err)) { std::fprintf(stderr, "%s\n", err.c_str()); return 2; }
        // loop the stimulus to the requested length
        const int64_t want = static_cast<int64_t>(seconds * fx.rate);
        Audio a = fx.input; a.L.resize(static_cast<size_t>(want)); a.R.resize(static_cast<size_t>(want));
        for (int64_t i = fx.frames; i < want; ++i) { a.L[static_cast<size_t>(i)] = fx.input.L[static_cast<size_t>(i % fx.frames)]; a.R[static_cast<size_t>(i)] = fx.input.R[static_cast<size_t>(i % fx.frames)]; }
        fx.input = a; fx.frames = want; fx.events.clear();
        run(cas, fx, instances);
    }
    if (matrix) {
        const std::vector<std::string> cfgs = {"silence", "base", "fulldrive", "dualwide", "Ripple", "Resonance", "Fold", "Grain", "Pitch", "Ripple_loop", "Resonance_loop", "Fold_loop", "Grain_loop", "Pitch_loop"};
        for (const auto& c : cfgs) for (int B : {32, 128, 512}) run(c + "/B" + std::to_string(B), configFixture(c, 48000, seconds, {B}), instances);
        for (double F : {44100.0, 88200.0, 96000.0, 176400.0, 192000.0}) for (const char* c : {"base", "Pitch"}) run(std::string(c) + "/B512", configFixture(c, F, seconds, {512}), instances);
        run("Pitch/irregular", configFixture("Pitch", 48000, seconds, {1, 7, 31, 127, 3, 511, 0}), instances);
        run("base/irregular", configFixture("base", 48000, seconds, {1, 7, 31, 127, 3, 511, 0}), instances);
    }
    js << "\n]}\n";
    if (!out.empty()) { std::ofstream f(out); f << js.str(); } else std::fputs(js.str().c_str(), stdout);
    return 0;
}
