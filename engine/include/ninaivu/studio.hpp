// The Studio sound (v0.3.0): record curve with a later, frequency-weighted overload, and the tone of the repeats.
//
//   u -> weighting P -> g -> S -> 1/g -> inverse of P -> tape        (RecordStudio, oversampled)
//   tape -> playback EQ -> cartridge -> r -> C -> guard -> feedback  (StudioReturn, repeats only)
//                                    -> a -> shelf -> width, duck, mix
//
// P(z) = 1 + h (1 - onepole(b)): highs reach the curve first. S is odd, bounded, and exactly linear in slope at zero:
//   V(r) = r - a r^2 - c K(r-t) - c2 K(r-t2) up to the join J, then V(J) + m B tanh((r-J)/B) with the slope m of V at J.
//   K is a positive-part square whose corner is averaged over +-w (value, slope and curvature continuous).
// The first knee sets where overload starts; the second, later one keeps the fifth and seventh harmonics in proportion
// when driven hard. No memory, no level detector: the same input always gives the same output.
#pragma once
#include "dsp.hpp"
#include "tape.hpp"
#include <array>

namespace nnv {

struct StudioLaw {
    double t = 0.11914, c = 0.21081;       // first knee: threshold, weight
    double t2 = 0.36114, c2 = 0.09559;     // second knee
    double w = 0.001, a = 0.00062;         // corner width, weak low-level term
    double h = 0.52978, b = 2527.75;       // weighting: depth, corner in Hz
    double join = 1.3, span = 0.5;         // start and width of the bounded part
    double slopeAtJoin() const { return 1.0 - 2.0 * a * join - 2.0 * c * (join - t) - 2.0 * c2 * (join - t2); }
};

// Applied to the return only, before the return guard: the first repeat never passes it, every later one does.
struct StudioLoop {
    bool enabled = true;
    double gain = 0.9735;                  // times the Feedback setting
    double lpHz = 18700.0;                 // replaces the fixed 15.2 kHz playback pole inside the loop (ratio form)
    double bellHz = 5670.0, bellQ = 0.25, bellDb = -1.804;
};

struct StudioVoice {
    StudioLaw law{};
    // A fixed shelf on the audible repeat only (never recorded): the first repeat keeps the quiet tone of Updated,
    // whose memory term darkens it by about a decibel.
    double shelfDb = -0.9, shelfHz = 2400.0;
    double driveTopDb = 12.0;              // drive at Saturation 100; -12 dB at 0, 0 dB at 50
    StudioLoop loop{};
    int factor = 0;                        // record oversampling; 0 = by sample rate (705.6 to 768 kHz internally)
};

double studioShape(double x, const StudioLaw& law);
double studioDriveDb(double saturation01, double topDb);

// One channel of the record curve in double precision: the scalar reference of RecordStudio's vector loop.
struct StudioCore {
    double p = 0.0, h = 0.0, k2 = 0.0, inv = 1.0;
    double l = 0.0, y1 = 0.0, o1 = 0.0;
    void prepare(double internalRate, const StudioLaw& law);
    void reset() { l = y1 = o1 = 0.0; }
    double tick(double u, double g, double invG, const StudioLaw& law, bool shaped) {
        l = p * l + (1.0 - p) * u;
        const double v = u + h * (u - l);
        const double y = shaped ? studioShape(g * v, law) * invG : v;
        const double o = (y - p * y1 + k2 * o1) * inv;
        y1 = y;
        o1 = o;
        return o;
    }
};

struct StudioFir;   // shared filter tables (studio.cpp)

// Stereo record path. 64 base samples in to out at every factor and rate, like the other sounds.
class RecordStudio {
public:
    static constexpr int kMaxFactor = 16;
    void prepare(double baseRate, const StudioVoice& v);
    void reset(double saturation01);       // drive starts at this value, without a glide
    void setModel(RecordModel m) { model_ = m; }
    void tick(float uL, float uR, double saturation01, float& yL, float& yR);
    int factor() const { return q_; }
    static int factorFor(double baseRate) { return baseRate < 66150.0 ? 16 : (baseRate < 132300.0 ? 8 : 4); }
    static size_t tableBytes();

private:
    static constexpr int kPoly = 65, kDec = 257;     // longest first stage (4x)
    static constexpr int kHalf = 16;                 // longest halfband: +-15 taps
    struct Channel {
        alignas(16) std::array<float, 2 * kPoly> in{};
        alignas(16) std::array<float, 2 * (kDec + 3)> out{};
        // halfband histories, oldest first; the newest block is appended behind them
        std::array<float, kHalf + 4> upA{};
        std::array<float, kHalf + 8> upB{};
        std::array<float, kHalf + 8> dnBe{}, dnBo{};
        std::array<float, kHalf + 4> dnAe{}, dnAo{};
    };
    void core(float* interleaved, int n, double g, double invG, double ratio);

    StudioVoice v_{};
    RecordModel model_ = RecordModel::Full;
    int q_ = 16;
    const StudioFir* fir_ = nullptr;
    StudioCore coef_{};
    alignas(16) double l_[2] = {0, 0}, y1_[2] = {0, 0}, o1_[2] = {0, 0};
    double m_ = 0.0, vJ_ = 0.0;                      // slope and value at the join
    std::array<Channel, 2> ch_{};
    int inPos_ = 0, outPos_ = 0;
    // drive in dB, delayed by the interpolator's 32 base samples so it meets the input it belongs to
    std::array<double, 32> drive_{};
    int drivePos_ = 0;
    double lastS_ = -1.0, lastDb_ = 0.0, db_ = 0.0, g_ = 1.0, invG_ = 1.0;
};

// Tone and gain of the repeats: C = LP(lpHz) / LP(15200) times a broad bell. The common Nyquist zero is cancelled.
class StudioReturn {
public:
    void prepare(double rate, const StudioLoop& loop, double playbackLpHz);
    void reset() { x1_ = {}; y1_ = {}; s1_ = {}; s2_ = {}; }
    bool enabled() const { return on_; }
    double gain() const { return on_ ? gain_ : 1.0; }
    double tick(int c, double x) {
        const size_t i = static_cast<size_t>(c);
        const double y = c0_ * x + c1_ * x1_[i] - d1_ * y1_[i];
        x1_[i] = x;
        y1_[i] = y;
        const double z = b0_ * y + s1_[i];
        s1_[i] = b1_ * y - a1_ * z + s2_[i];
        s2_[i] = b2_ * y - a2_ * z;
        return z;
    }

private:
    bool on_ = false;
    double gain_ = 1.0, c0_ = 1.0, c1_ = 0.0, d1_ = 0.0, b0_ = 1.0, b1_ = 0.0, b2_ = 0.0, a1_ = 0.0, a2_ = 0.0;
    std::array<double, 2> x1_{}, y1_{}, s1_{}, s2_{};
};

} // namespace nnv
