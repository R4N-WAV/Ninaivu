#include "ninaivu/studio.hpp"
#include "ninaivu/simd.hpp"
#include <cstring>
#if defined(__SSE2__) || defined(_M_X64)
#include <emmintrin.h>
#define NNV_STUDIO_SSE2 1
#endif

namespace nnv {

// ---- curve ------------------------------------------------------------------------------------------------------
namespace {
inline double corner(double d, double w) {
    if (d <= -w) return 0.0;
    if (d >= w) return d * d + w * w / 3.0;
    const double e = d + w;
    return e * e * e / (6.0 * w);
}
} // namespace

double studioShape(double x, const StudioLaw& k) {
    const double r = std::fabs(x), q = std::min(r, k.join);
    double v = q - k.a * q * q - k.c * corner(q - k.t, k.w) - k.c2 * corner(q - k.t2, k.w);
    if (r > k.join) v += k.slopeAtJoin() * k.span * std::tanh((r - k.join) / k.span);
    return x < 0.0 ? -v : v;
}

double studioDriveDb(double s, double topDb) {
    const double d = 24.0 * (s - 0.5);
    return s <= 0.5 ? d : d + (topDb - 12.0) * smoothstep01(2.0 * s - 1.0);
}

void StudioCore::prepare(double R, const StudioLaw& law) {
    p = std::exp(-kTwoPi * law.b / R);
    h = law.h;
    k2 = (1.0 + h) * p;
    inv = 1.0 / (1.0 + h * p);
    reset();
}

// ---- filters ----------------------------------------------------------------------------------------------------
// Halfband of +-(m-1) taps: every second tap is zero and the centre is .5 exactly, so one output phase is a pure delay.
struct Halfband {
    int m = 0;                              // delay in samples of the higher rate; 0 = stage not used
    std::array<float, 8> h{};               // odd taps n = 1, 3, ... (symmetric), sum of both sides .5
    static Halfband design(int m, double beta) {
        Halfband f;
        f.m = m;
        std::array<double, 8> d{};
        double sum = 0.0;
        for (int i = 0; i < m / 2; ++i) {
            const int n = 2 * i + 1;
            const double r = static_cast<double>(n) / m;
            d[static_cast<size_t>(i)] = sinc(0.5 * n) * besselI0(beta * std::sqrt(1.0 - r * r)) / besselI0(beta);
            sum += 2.0 * d[static_cast<size_t>(i)];
        }
        for (int i = 0; i < m / 2; ++i) f.h[static_cast<size_t>(i)] = static_cast<float>(d[static_cast<size_t>(i)] * 0.5 / sum);
        return f;
    }
};

struct StudioFir {
    int half = 0, poly = 0, taps = 0;       // first stage (4x): +-half taps at 4 F, cutoff .235 of its output Nyquist
    alignas(16) std::array<std::array<float, 65>, 4> up{};
    alignas(16) std::array<float, 257> dn{};
    Halfband a, b;                          // 4F <-> 8F and 8F <-> 16F
    // first stage + a + b = 32 base samples each way
    StudioFir(int m, Halfband fa, Halfband fb) : half(m), poly(m / 2 + 1), taps(2 * m + 1), a(fa), b(fb) {
        std::array<double, 257> d{};
        double sum = 0.0;
        for (int i = 0; i < taps; ++i) {
            const int n = i - m;
            const double r = static_cast<double>(n) / m;
            d[static_cast<size_t>(i)] = sinc(0.235 * n) * besselI0(9.0 * std::sqrt(1.0 - r * r)) / besselI0(9.0);
            sum += d[static_cast<size_t>(i)];
        }
        for (int i = 0; i < taps; ++i) d[static_cast<size_t>(i)] /= sum;
        for (int k = 0; k < 4; ++k)
            for (int i = 0; i < poly; ++i) {
                const int t = k + 4 * i;
                up[static_cast<size_t>(k)][static_cast<size_t>(poly - 1 - i)] = t < taps ? static_cast<float>(4.0 * d[static_cast<size_t>(t)]) : 0.0f;
            }
        for (int i = 0; i < taps; ++i) dn[static_cast<size_t>(taps - 1 - i)] = static_cast<float>(d[static_cast<size_t>(i)]);
    }
    static const StudioFir& get(int q) {
        static const StudioFir x16(120, Halfband::design(12, 14.25), Halfband::design(8, 9.75));
        static const StudioFir x8(120, Halfband::design(16, 14.75), Halfband{});
        static const StudioFir x4(128, Halfband{}, Halfband{});
        return q == 16 ? x16 : (q == 8 ? x8 : x4);
    }
};

size_t RecordStudio::tableBytes() { return 3 * sizeof(StudioFir); }

namespace {
// planar L, R -> pairs at z[0], z[2 step], ... Stored 64 bits at a time, the way the core reads them back.
inline void toPairs(const float* l, const float* r, int n, float* z, int step) {
#if NNV_STUDIO_SSE2
    for (int i = 0; i < n; i += 4) {
        const __m128 a = _mm_loadu_ps(l + i), b = _mm_loadu_ps(r + i);
        const __m128 lo = _mm_unpacklo_ps(a, b), hi = _mm_unpackhi_ps(a, b);
        float* q = z + 2 * step * i;
        _mm_storel_pi(reinterpret_cast<__m64*>(q), lo);
        _mm_storeh_pi(reinterpret_cast<__m64*>(q + 2 * step), lo);
        _mm_storel_pi(reinterpret_cast<__m64*>(q + 4 * step), hi);
        _mm_storeh_pi(reinterpret_cast<__m64*>(q + 6 * step), hi);
    }
#else
    for (int i = 0; i < n; ++i) { z[2 * step * i] = l[i]; z[2 * step * i + 1] = r[i]; }
#endif
}
// N input samples -> even outputs (delay) and odd outputs. hist: kHalf old samples + room for N new ones.
template <int N, size_t H>
void halfUp(const Halfband& f, std::array<float, H>& hist, const float* x, float* even, float* odd) {
    constexpr int kH = static_cast<int>(H) - N;
    std::memcpy(hist.data() + kH, x, N * sizeof(float));
    const float* c = hist.data() + kH - f.m / 2;     // the sample both phases are centred on
    for (int i = 0; i < N; ++i) { even[i] = c[i]; odd[i] = 0.0f; }
    for (int p = 0; p < f.m / 2; ++p) {
        const float g = 2.0f * f.h[static_cast<size_t>(p)];
        const float *lo = c - p, *hi = c + p + 1;
        for (int i = 0; i < N; ++i) odd[i] += g * (lo[i] + hi[i]);
    }
    std::memmove(hist.data(), hist.data() + N, static_cast<size_t>(kH) * sizeof(float));
}
// 2N samples (even and odd phases) -> N, phase zero.
template <int N, size_t H>
void halfDown(const Halfband& f, std::array<float, H>& he, std::array<float, H>& ho, const float* even, const float* odd, float* y) {
    constexpr int kH = static_cast<int>(H) - N;
    std::memcpy(he.data() + kH, even, N * sizeof(float));
    std::memcpy(ho.data() + kH, odd, N * sizeof(float));
    const float* c = he.data() + kH - f.m / 2;
    const float* o = ho.data() + kH - f.m / 2;       // o[i] is one step after c[i], o[i-1] one before
    for (int i = 0; i < N; ++i) y[i] = 0.5f * c[i];
    for (int p = 0; p < f.m / 2; ++p) {
        const float g = f.h[static_cast<size_t>(p)];
        const float *lo = o - p - 1, *hi = o + p;
        for (int i = 0; i < N; ++i) y[i] += g * (lo[i] + hi[i]);
    }
    std::memmove(he.data(), he.data() + N, static_cast<size_t>(kH) * sizeof(float));
    std::memmove(ho.data(), ho.data() + N, static_cast<size_t>(kH) * sizeof(float));
}
} // namespace

#if NNV_STUDIO_SSE2
namespace {
// tanh for x >= 0, two lanes: 1 - 2/(e^2x + 1), e^y = 2^n e^f with |f| <= ln2/2. Within 1e-11 of std::tanh (V08).
inline __m128d tanhPos(__m128d x) {
    const auto S = [](double v) { return _mm_set1_pd(v); };
    const __m128d y = _mm_min_pd(_mm_add_pd(x, x), S(80.0));
    const __m128i n = _mm_cvtpd_epi32(_mm_mul_pd(y, S(1.4426950408889634)));
    const __m128d f = _mm_sub_pd(y, _mm_mul_pd(_mm_cvtepi32_pd(n), S(0.6931471805599453)));
    __m128d e = S(1.0 / 3628800.0);
    for (double c : {1.0 / 362880.0, 1.0 / 40320.0, 1.0 / 5040.0, 1.0 / 720.0, 1.0 / 120.0, 1.0 / 24.0, 1.0 / 6.0, 0.5, 1.0, 1.0})
        e = _mm_add_pd(_mm_mul_pd(e, f), S(c));
    const __m128i b = _mm_slli_epi64(_mm_unpacklo_epi32(_mm_add_epi32(n, _mm_set1_epi32(1023)), _mm_setzero_si128()), 52);
    e = _mm_mul_pd(e, _mm_castsi128_pd(b));
    return _mm_sub_pd(S(1.0), _mm_div_pd(S(2.0), _mm_add_pd(e, S(1.0))));
}
} // namespace
#endif

// ---- record path --------------------------------------------------------------------------------------------------
void RecordStudio::prepare(double F, const StudioVoice& v) {
    v_ = v;
    for (int q : {4, 8, 16}) (void)StudioFir::get(q);
    q_ = v.factor == 4 || v.factor == 8 || v.factor == 16 ? v.factor : factorFor(F);
    fir_ = &StudioFir::get(q_);
    coef_.prepare(F * q_, v_.law);
    m_ = v_.law.slopeAtJoin();
    vJ_ = studioShape(v_.law.join, v_.law);
    reset(0.0);
}

void RecordStudio::reset(double s) {
    for (auto& c : ch_) c = Channel{};
    inPos_ = outPos_ = drivePos_ = 0;
    l_[0] = l_[1] = y1_[0] = y1_[1] = o1_[0] = o1_[1] = 0.0;
    lastS_ = s;
    db_ = lastDb_ = studioDriveDb(s, v_.driveTopDb);
    drive_.fill(db_);
    g_ = dbToGain(db_);
    invG_ = 1.0 / g_;
}

void RecordStudio::core(float* z, int n, double g, double invG, double ratio) {
    const bool shaped = model_ == RecordModel::Full || model_ == RecordModel::Memoryless;
    const double invRatio = 1.0 / ratio;
#if NNV_STUDIO_SSE2
    if (!detail::g_scalarReference && shaped) {
        const StudioLaw& k = v_.law;
        const auto S = [](double x) { return _mm_set1_pd(x); };
        const __m128d p = S(coef_.p), op = S(1.0 - coef_.p), h = S(coef_.h), k2 = S(coef_.k2), inv = S(coef_.inv);
        const __m128d sign = S(-0.0), J = S(k.join), t = S(k.t), t2 = S(k.t2), c = S(k.c), c2 = S(k.c2), a = S(k.a);
        const __m128d w = S(k.w), ww = S(2.0 * k.w), cube = S(1.0 / (6.0 * k.w)), w3 = S(k.w * k.w / 3.0), zero = _mm_setzero_pd();
        const __m128d top = S(m_ * k.span), is = S(1.0 / k.span);
        const auto K = [&](__m128d d) {
            const __m128d hi = _mm_add_pd(_mm_mul_pd(d, d), w3);
            const __m128d e = _mm_min_pd(_mm_max_pd(_mm_add_pd(d, w), zero), ww);
            const __m128d lo = _mm_mul_pd(_mm_mul_pd(e, e), _mm_mul_pd(e, cube));
            const __m128d m = _mm_cmpge_pd(d, w);
            return _mm_or_pd(_mm_and_pd(m, hi), _mm_andnot_pd(m, lo));
        };
        __m128d l = _mm_load_pd(l_), y1 = _mm_load_pd(y1_), o1 = _mm_load_pd(o1_), G = S(g), IG = S(invG);
        const __m128d R = S(ratio), IR = S(invRatio);
        for (int i = 0; i < n; ++i) {
            G = _mm_mul_pd(G, R);
            IG = _mm_mul_pd(IG, IR);
            const __m128d u = _mm_cvtps_pd(_mm_loadl_pi(_mm_setzero_ps(), reinterpret_cast<const __m64*>(z + 2 * i)));
            l = _mm_add_pd(_mm_mul_pd(p, l), _mm_mul_pd(op, u));
            const __m128d x = _mm_mul_pd(G, _mm_add_pd(u, _mm_mul_pd(h, _mm_sub_pd(u, l))));
            const __m128d r = _mm_andnot_pd(sign, x), q = _mm_min_pd(r, J);
            __m128d y = _mm_sub_pd(q, _mm_mul_pd(a, _mm_mul_pd(q, q)));
            y = _mm_sub_pd(y, _mm_mul_pd(c, K(_mm_sub_pd(q, t))));
            y = _mm_sub_pd(y, _mm_mul_pd(c2, K(_mm_sub_pd(q, t2))));
            const __m128d over = _mm_cmpgt_pd(r, J);
            if (_mm_movemask_pd(over)) y = _mm_add_pd(y, _mm_and_pd(over, _mm_mul_pd(top, tanhPos(_mm_mul_pd(_mm_sub_pd(r, J), is)))));
            y = _mm_mul_pd(_mm_or_pd(y, _mm_and_pd(sign, x)), IG);
            const __m128d o = _mm_mul_pd(_mm_add_pd(_mm_sub_pd(y, _mm_mul_pd(p, y1)), _mm_mul_pd(k2, o1)), inv);
            y1 = y;
            o1 = o;
            _mm_storel_pi(reinterpret_cast<__m64*>(z + 2 * i), _mm_cvtpd_ps(o));
        }
        _mm_store_pd(l_, l);
        _mm_store_pd(y1_, y1);
        _mm_store_pd(o1_, o1);
        return;
    }
#endif
    StudioCore s = coef_;
    for (int c = 0; c < 2; ++c) {
        s.l = l_[c]; s.y1 = y1_[c]; s.o1 = o1_[c];
        double gg = g, ig = invG;
        for (int i = 0; i < n; ++i) {
            gg *= ratio;
            ig *= invRatio;
            z[2 * i + c] = static_cast<float>(s.tick(z[2 * i + c], gg, ig, v_.law, shaped));
        }
        l_[c] = s.l; y1_[c] = s.y1; o1_[c] = s.o1;
    }
}

void RecordStudio::tick(float uL, float uR, double s, float& yL, float& yR) {
    const StudioFir& f = *fir_;
    // drive: exact at every base sample, geometric in between while it moves
    if (s != lastS_) { lastS_ = s; lastDb_ = studioDriveDb(s, v_.driveTopDb); }
    const double next = drive_[static_cast<size_t>(drivePos_)];
    drive_[static_cast<size_t>(drivePos_)] = lastDb_;
    drivePos_ = (drivePos_ + 1) & 31;
    const double g0 = g_, ig0 = invG_;
    double ratio = 1.0;
    if (next != db_) {
        ratio = std::exp((next - db_) * (std::log(10.0) / 20.0) / q_);
        db_ = next;
        g_ = dbToGain(db_);
        invG_ = 1.0 / g_;
    }

    alignas(16) float a4[2][4], a8e[2][4], a8o[2][4], a8[2][8], b16e[2][8], b16o[2][8], z[2 * kMaxFactor];
    const float in[2] = {uL, uR};
    for (int c = 0; c < 2; ++c) {
        Channel& h = ch_[static_cast<size_t>(c)];
        h.in[static_cast<size_t>(inPos_)] = h.in[static_cast<size_t>(inPos_ + f.poly)] = in[c];
        const float* x = h.in.data() + (inPos_ + 1 == f.poly ? 0 : inPos_ + 1);
        for (int k = 0; k < 4; ++k) a4[c][k] = dot(f.up[static_cast<size_t>(k)].data(), x, f.poly);
        if (q_ == 4) continue;
        halfUp<4>(f.a, h.upA, a4[c], a8e[c], a8o[c]);
        if (q_ == 8) continue;
        for (int i = 0; i < 4; ++i) { a8[c][2 * i] = a8e[c][i]; a8[c][2 * i + 1] = a8o[c][i]; }
        halfUp<8>(f.b, h.upB, a8[c], b16e[c], b16o[c]);
    }
    if (q_ == 4) {
        toPairs(a4[0], a4[1], 4, z, 1);
    } else if (q_ == 8) {
        toPairs(a8e[0], a8e[1], 4, z, 2);
        toPairs(a8o[0], a8o[1], 4, z + 2, 2);
    } else {
        toPairs(b16e[0], b16e[1], 8, z, 2);
        toPairs(b16o[0], b16o[1], 8, z + 2, 2);
    }
    inPos_ = inPos_ + 1 == f.poly ? 0 : inPos_ + 1;

    if (model_ != RecordModel::FirPairOnly) core(z, q_, g0, ig0, ratio);

    float* out[2] = {&yL, &yR};
    const int len = f.taps + 3;              // ring of whole blocks: 260 at 4x, 244 otherwise
    for (int c = 0; c < 2; ++c) {
        Channel& h = ch_[static_cast<size_t>(c)];
        if (q_ == 16) {
            for (int i = 0; i < 8; ++i) { b16e[c][i] = z[4 * i + c]; b16o[c][i] = z[4 * i + 2 + c]; }
            halfDown<8>(f.b, h.dnBe, h.dnBo, b16e[c], b16o[c], a8[c]);
        } else if (q_ == 8) {
            for (int i = 0; i < 8; ++i) a8[c][i] = z[2 * i + c];
        }
        if (q_ >= 8) {
            for (int i = 0; i < 4; ++i) { a8e[c][i] = a8[c][2 * i]; a8o[c][i] = a8[c][2 * i + 1]; }
            halfDown<4>(f.a, h.dnAe, h.dnAo, a8e[c], a8o[c], a4[c]);
        } else {
            for (int i = 0; i < 4; ++i) a4[c][i] = z[2 * i + c];
        }
        for (int i = 0; i < 4; ++i) h.out[static_cast<size_t>(outPos_ + i)] = h.out[static_cast<size_t>(outPos_ + i + len)] = a4[c][i];
        // phase zero: the newest sample used is the first of this block
        *out[c] = dot(f.dn.data(), h.out.data() + outPos_ + len - (f.taps - 1), f.taps);
    }
    outPos_ = outPos_ + 4 == len ? 0 : outPos_ + 4;
}

// ---- return -------------------------------------------------------------------------------------------------------
void StudioReturn::prepare(double F, const StudioLoop& l, double playbackLpHz) {
    on_ = l.enabled;
    gain_ = l.gain;
    const double kOld = FirstOrder::kFor(playbackLpHz, F), kNew = FirstOrder::kFor(std::min(l.lpHz, 0.43 * F), F);
    const double s = kNew / kOld / (1.0 + kNew);
    c0_ = s * (1.0 + kOld);
    c1_ = s * (kOld - 1.0);
    d1_ = (kNew - 1.0) / (1.0 + kNew);
    const double k = std::tan(kPi * std::min(l.bellHz, 0.43 * F) / F), A = std::pow(10.0, l.bellDb / 40.0);
    const double up = k * A / l.bellQ, dn = k / (l.bellQ * A), n = 1.0 / (1.0 + dn + k * k);
    b0_ = (1.0 + up + k * k) * n;
    b1_ = 2.0 * (k * k - 1.0) * n;
    b2_ = (1.0 - up + k * k) * n;
    a1_ = b1_;
    a2_ = (1.0 - dn + k * k) * n;
    reset();
}

} // namespace nnv
