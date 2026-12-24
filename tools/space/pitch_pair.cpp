// T04 bench: Pitch with a synchronized auxiliary voice +-3 cents (.9 main + .1 auxiliary per ear). Never in the product.
#include <ninaivu/pitch.hpp>
#include <ninaivu/dsp.hpp>
#include <chrono>
#include <cstdio>
#include <vector>
using namespace nnv;
int main() {
    const double F = 48000, cents = 3; const int n = 48000 * 12;
    for (int pair = 0; pair < 2; ++pair) {
        PitchShifter m, a, b; for (auto* p : {&m, &a, &b}) p->prepare(F);
        std::vector<double> L(n), R(n);
        const auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < n; ++i) {
            const double x = .125 * std::sin(kTwoPi * 1000 * i / F);
            double l, r, l2, r2, d; m.tick(x, x, -2, .5, l, r);
            if (pair) { a.tick(x, x, -2 - cents / 100, .5, l2, d); b.tick(x, x, -2 + cents / 100, .5, d, r2); l = .9 * l + .1 * l2; r = .9 * r + .1 * r2; }
            L[i] = l; R[i] = r;
        }
        const double us = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() * 1e6 / (n / 128.0);
        // centre: phase slope of the demodulated tone over 10 s; ripple: extremes of its level
        const double f0 = 1000 * std::pow(2, -2 / 12.); double lo = 1e9, hi = 0, mlo = 1e9, mhi = 0, ph = 0, last = 0, first = 0; int k = 0;
        for (int s = 48000 * 2; s + 480 <= n; s += 480, ++k) {
            double re = 0, im = 0, e = 0, me = 0;
            for (int i = s; i < s + 480; ++i) { re += L[i] * std::cos(kTwoPi * f0 * i / F); im -= L[i] * std::sin(kTwoPi * f0 * i / F); e += L[i] * L[i]; me += .25 * (L[i] + R[i]) * (L[i] + R[i]); }
            const double p = std::atan2(im, re); if (k) ph += wrapPi(p - last); else first = p; last = p;
            lo = std::min(lo, e); hi = std::max(hi, e); mlo = std::min(mlo, me); mhi = std::max(mhi, me);
        }
        (void)first; const double f = f0 + ph / kTwoPi / ((k - 1) * .01);
        std::printf("%-22s centre %.3f Hz (%+.2f ct), level ripple one ear %.2f dB, mono %.2f dB, %.1f us per 128 frames\n", pair ? "main + auxiliary pair" : "main", f, 1200 * std::log2(f / f0), 10 * std::log10(hi / lo), 10 * std::log10(mhi / mlo), us);
    }
}
