// One pseudo-random session: every parameter, automation, exchanges, irregular blocks, five sample rates. Compiled
// against the v0.1.0 engine it wrote tests/fixtures/legacy/v0.1.0_sessions.txt; the Legacy voice must reproduce the
// same bytes (same C library and compiler family; elsewhere libm differs in the last bit and the case only reports).
#pragma once
#include <ninaivu/engine.hpp>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <random>
#include <vector>

inline uint64_t legacySessionHash(nnv::Engine& e, int seed) {
    using namespace nnv;
    std::mt19937 g(static_cast<unsigned>(seed));
    auto U = [&] { return std::uniform_real_distribution<>(0, 1)(g); };
    const double rates[] = {44100, 48000, 88200, 96000, 192000};
    const double F = rates[seed % 5];
    for (int i = 0; i < kNumParams; i++) e.setParamNormalized(desc(i).id, desc(i).id == kBypass ? 0 : U());
    e.setParamNormalized(kProcessorOn, seed % 6 ? 1 : 0);
    e.setParamNormalized(kCartridge, (seed % 5) / 4.);
    if (seed % 3 == 0) e.setParamNormalized(kMix, 1);
    e.prepare({F, 512});
    const int N = int(F * 1.5);
    uint64_t h = 1469598103934665603ull;
    int pos = 0;
    double ph = 0;
    std::vector<float> x(2048), y(2048), o(2048), q(2048);
    while (pos < N) {
        const int n = 1 + static_cast<int>(g() % 1024);
        std::vector<ParamPoint> p;
        if (U() < .25)
            for (int k = 0; k < 3; k++) p.push_back({int(U() * n), desc(int(U() * kNumParams * .999)).id, U()});
        std::stable_sort(p.begin(), p.end(), [](auto& a, auto& b) { return a.offset < b.offset; });
        const bool on = (pos / int(F * .25)) % 3 != 2;
        for (int i = 0; i < n; i++) {
            ph += .03 + .02 * std::sin(pos * 1e-4);
            const size_t k = static_cast<size_t>(i);
            x[k] = static_cast<float>(on ? .4 * std::sin(ph) + .1 * (U() - .5) : 0);
            y[k] = static_cast<float>(on ? .3 * std::sin(ph * 1.5) : 0);
        }
        U();   // one unused draw per block, kept so the sequence matches the reference
        e.process(x.data(), y.data(), o.data(), q.data(), n, p.data(), static_cast<int>(p.size()), {90. + seed % 80, true, true});
        for (int i = 0; i < n; i++)
            for (float f : {o[static_cast<size_t>(i)], q[static_cast<size_t>(i)]}) {
                uint32_t u;
                std::memcpy(&u, &f, 4);
                h = (h ^ u) * 1099511628211ull;
            }
        pos += n;
    }
    return h;
}
