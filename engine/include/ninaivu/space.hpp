// The v0.4.0 audible-path settings (internal name Space): where the first echo sits around the voice, and how it is
// mixed. They belong to the sound record, travel with presets and the project, and are never host parameters. Every
// neutral value leaves the v0.3.0 signal path bit for bit.
#pragma once
#include <cmath>
#include <cstdint>

namespace nnv {

struct SpaceSettings {
    static constexpr double kMaxSplitMs = 25.0, kMinTrimDb = -6.0;
    double splitMs = 0.0;      // R minus L arrival of the audible echo; the feedback clock stays centred
    double trimDb = 0.0;       // wet level, constant over the Mix sweep
    bool calibrated = false;   // Mix law: false linear (as always), true cos/sin
    bool movement = false;     // the per-cartridge stereo variants, Output Only

    bool operator==(const SpaceSettings&) const = default;
    bool neutral() const { return *this == SpaceSettings{}; }
    // Comparisons are false for NaN, so a nonfinite value is never valid.
    bool valid() const { return splitMs >= 0.0 && splitMs <= kMaxSplitMs && trimDb >= kMinTrimDb && trimDb <= 0.0; }
};

struct MixGains { double dry, wet; };
// Trim not included. Endpoints are exact: cos(pi/2) in floating point is not zero.
inline MixGains mixGains(double m, bool calibrated) {
    if (!calibrated) return {1.0 - m, m};
    if (m <= 0.0) return {1.0, 0.0};
    if (m >= 1.0) return {0.0, 1.0};
    const double a = 0.5 * 3.14159265358979323846 * m;
    return {std::cos(a), std::sin(a)};
}

// Why the split is not (fully) heard. Display only.
enum class SplitNote : uint8_t { Off = 0, Active = 1, Limited = 2, NeedsSingle = 3, NeedsOutputOnly = 4, TooShort = 5 };

} // namespace nnv
