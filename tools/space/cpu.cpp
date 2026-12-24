// T08: callback time of the v0.4.0 sound against the v0.3.0 one at the same controls. Both engines get the same input,
// callback by callback in alternating order, so both see the same machine. Times are CPU time of the thread (a shared
// machine schedules callbacks out; that is not the engine), the wall-clock maximum is printed beside them.
// usage: cpu <case> <block> <seconds> [rate] [instances]
//   case: neutral | split | splitmove | grain | grain12 | grainsize | grainmove | ripple | fold | resonance | pitch | changes
#include <ninaivu/engine.hpp>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>
#include <time.h>
using namespace nnv;
static double cpuUs() { timespec t; clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t); return 1e6 * static_cast<double>(t.tv_sec) + 1e-3 * static_cast<double>(t.tv_nsec); }
int main(int argc, char** argv) {
    const std::string c = argv[1];
    const int B = std::atoi(argv[2]), inst = argc > 5 ? std::atoi(argv[5]) : 1;
    const double sec = std::atof(argv[3]), F = argc > 4 ? std::atof(argv[4]) : 48000;
    auto norm = [](uint32_t id, double v) { return toNormalized(desc(paramIndex(id)), v); };
    std::vector<std::unique_ptr<Engine>> e[2];
    for (int m = 0; m < 2; ++m)
        for (int k = 0; k < inst; ++k) {
            e[m].push_back(std::make_unique<Engine>(m ? SoundMode::Space : SoundMode::Studio));
            auto& x = *e[m].back();
            for (auto [id, v] : std::vector<std::pair<uint32_t, double>>{{kMix, 50}, {kSaturation, 20}, {kFeedback, 40}, {kDivisionL, 10}, {kAmount, 80}}) x.setParamNormalized(id, norm(id, v));
            const int cart = c.rfind("grain", 0) == 0 ? 3 : c == "ripple" ? 0 : c == "resonance" ? 1 : c == "fold" ? 2 : c == "pitch" ? 4 : -1;
            x.setParamNormalized(kProcessorOn, cart >= 0);
            if (cart >= 0) x.setParamNormalized(kCartridge, cart / 4.0);
            if (c == "grain12" || c == "grainsize") x.setParamNormalized(kGrainSize, norm(kGrainSize, 12));
            const bool centred = c == "neutral" || c.rfind("grain", 0) == 0;
            x.setSpace({centred ? 0.0 : 8.0, c == "neutral" ? 0.0 : -2.85, c != "neutral", c == "grainmove"});
            x.prepare({F, B});
        }
    std::vector<float> l(static_cast<size_t>(B)), o(l), q(l);
    const int N = static_cast<int>(sec * F / B), warm = static_cast<int>(3 * F / B);
    std::vector<double> t[2];
    double wall[2] = {0, 0}, ph = 0;
    for (auto& v : t) v.reserve(static_cast<size_t>(N));
    XorShift32 g;
    for (int k = 0; k < N + warm; ++k) {
        for (auto& s : l) { ph += kTwoPi * 220 / F; s = static_cast<float>(.2 * std::sin(ph) + .1 * std::sin(3 * ph) + .01 * g.signedUnit()); }
        const int phase = (k / std::max(1, static_cast<int>(.05 * F / B))) % 2;
        ParamPoint pt{0, kGrainSize, phase ? 1.0 : 0.0};
        for (int j = 0; j < 2; ++j) {
            const int m = (j + k) & 1;
            const auto a = std::chrono::steady_clock::now();
            const double c0 = cpuUs();
            for (auto& x : e[m]) {
                if (c == "changes") x->setSpace({phase ? 25.0 : 4.0, phase ? 0.0 : -3.0, phase != 0, false});
                x->process(l.data(), l.data(), o.data(), q.data(), B, &pt, c == "grainsize" ? 1 : 0, {140, true, true});
            }
            const double us = cpuUs() - c0, w = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - a).count();
            if (k >= warm) { t[m].push_back(us); wall[m] = std::max(wall[m], w); }
        }
    }
    double p99[2], p50[2];
    for (int m = 0; m < 2; ++m) {
        auto& v = t[m];
        std::sort(v.begin(), v.end());
        auto pc = [&](double p) { return v[static_cast<size_t>(p * static_cast<double>(v.size() - 1))]; };
        p99[m] = pc(.99); p50[m] = pc(.5);
        std::printf("%-10s F%-6.0f B%-5d x%-2d %-5s p50 %8.1f p95 %8.1f p99 %8.1f max %8.1f us (wall max %8.1f)  deadline %.0f\n", c.c_str(), F, B, inst, m ? "0.4" : "0.3", pc(.5), pc(.95), pc(.99), v.back(), wall[m], 1e6 * B / F);
    }
    std::printf("%-10s F%-6.0f B%-5d x%-2d added: p50 %+.1f %%  p99 %+.1f %%\n", c.c_str(), F, B, inst, 100 * (p50[1] / p50[0] - 1), 100 * (p99[1] / p99[0] - 1));
}
