// T14: callback time per sound, engines interleaved callback by callback on the same input, so both see the same machine.
// usage: cpu <block> <callbacks> <case>   case: slap | loop | hot | auto | pitch | resonance | tail
#include <ninaivu/engine.hpp>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>
#ifdef __linux__
#include <time.h>
static double threadUs() { timespec t; clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t); return 1e6 * static_cast<double>(t.tv_sec) + 1e-3 * static_cast<double>(t.tv_nsec); }
#else
static double threadUs() { return 0; }
#endif
using namespace nnv;
int main(int argc, char** argv) {
    const int B = std::atoi(argv[1]), N = std::atoi(argv[2]);
    const char* c = argv[3];
    const double F = argc > 4 ? std::atof(argv[4]) : 48000.0;
    const bool hot = !std::strcmp(c, "hot"), aut = !std::strcmp(c, "auto"), tail = !std::strcmp(c, "tail");
    auto norm = [](uint32_t id, double v) { return toNormalized(desc(paramIndex(id)), v); };
    std::vector<std::unique_ptr<Engine>> e;
    const std::vector<SoundMode> modes = {SoundMode::Updated, SoundMode::Studio};
    for (auto m : modes) {
        e.push_back(std::make_unique<Engine>(m));
        auto& x = *e.back();
        x.setParamNormalized(kMix, norm(kMix, 35));
        x.setParamNormalized(kSaturation, norm(kSaturation, hot ? 100 : 50));
        x.setParamNormalized(kFeedback, norm(kFeedback, std::strcmp(c, "slap") ? 60 : 0));
        if (tail) x.setParamNormalized(kFeedback, 1.0);
        const int cart = !std::strcmp(c, "pitch") ? 4 : !std::strcmp(c, "resonance") ? 1 : -1;
        x.setParamNormalized(kProcessorOn, cart >= 0);
        if (cart >= 0) x.setParamNormalized(kCartridge, cart / 4.0);
        x.setParamNormalized(kRoute, 1.0);
        x.prepare({F, B});
    }
    std::vector<float> l(static_cast<size_t>(B)), r(l), o(l), q(l);
    std::vector<std::vector<double>> t(modes.size());
    double cpuMax[2] = {0, 0};          // longest callback in CPU time of this thread: without time spent scheduled out
    for (auto& v : t) v.reserve(static_cast<size_t>(N));
    double p1 = 0, p2 = 0;
    XorShift32 g;
    const int warm = static_cast<int>(10 * F / B);
    for (int k = 0; k < N + warm; ++k) {
        const double env = tail && k > warm / 2 ? 0.0 : (k * B / 9600) % 4 == 3 ? 0.02 : hot ? 1.0 : 0.35;
        for (int i = 0; i < B; ++i) {
            p1 += kTwoPi * 180 / F; p2 += kTwoPi * 2900 / F;
            const double x = env * (0.7 * std::sin(p1) + 0.2 * std::sin(p2) + 0.1 * g.signedUnit() * (env > 0));
            l[static_cast<size_t>(i)] = static_cast<float>(x); r[static_cast<size_t>(i)] = static_cast<float>(0.8 * x);
        }
        ParamPoint pt[2] = {{B - 1, kSaturation, (k % 100) / 99.0}, {B - 1, kTimeL, 0.4 + 0.1 * ((k / 50) % 2)}};
        for (size_t j = 0; j < modes.size(); ++j) {
            const size_t m = (j + static_cast<size_t>(k)) % modes.size();
            const double c0 = threadUs();
            const auto a = std::chrono::steady_clock::now();
            e[m]->process(l.data(), r.data(), o.data(), q.data(), B, pt, aut ? 2 : 0, {120, true, true});
            const double us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - a).count();
            const double cu = threadUs() - c0;
            if (k >= warm) { t[m].push_back(us); cpuMax[m] = std::max(cpuMax[m], cu); }
        }
    }
    const double dl = 1e6 * B / F;
    double med[2];
    for (size_t m = 0; m < modes.size(); ++m) {
        auto& v = t[m];
        std::sort(v.begin(), v.end());
        auto pc = [&](double p) { return v[static_cast<size_t>(p * static_cast<double>(v.size() - 1))]; };
        med[m] = pc(.5);
        std::printf("%-9s B%-4d F%-6.0f %-7s p50 %7.2f us  p95 %7.2f  p99 %7.2f  p99.9 %7.2f  max %8.2f  deadline %.0f  over %ld  longest CPU time %.0f  n %zu\n", c, B, F, m ? "studio" : "updated",
                    pc(.5), pc(.95), pc(.99), pc(.999), v.back(), dl, static_cast<long>(v.end() - std::upper_bound(v.begin(), v.end(), dl)), cpuMax[m], v.size());
    }
    std::printf("%-9s B%-4d median ratio %.3f\n", c, B, med[1] / med[0]);
}
