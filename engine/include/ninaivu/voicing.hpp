// Sound versions. A saved v0.1.0 session keeps the Legacy voice (bit-identical arithmetic) until it is migrated on
// purpose, and so does a v0.2.0 session its Updated voice. Studio is the v0.3.0 engine (owner, 2026-12-24)
// and Space the v0.4.0 one; users never see the names. Its record curve and repeat tone are in studio.hpp. The version travels in the component state (state.hpp) and
// in every preset transaction. It is never a host parameter.
#pragma once
#include <array>
#include <cstdint>

namespace nnv {

enum class SoundMode : uint8_t { Legacy = 0, Updated = 1, Studio = 2, Space = 3 };
inline constexpr int kNumSounds = 4;
// The Ninaivu sound: new instances and factory presets. The others only exist for projects saved with them.
// Space (v0.4.0) is the Studio engine plus the settings of space.hpp and the Grain continuity search; with neutral
// settings and any other cartridge it is Studio bit for bit.
inline constexpr SoundMode kCurrentSound = SoundMode::Space;
// Everything built on the v0.3.0 tape: record curve, oversampling, drive, return tone and audible shelf.
inline constexpr bool studioFamily(SoundMode m) { return m == SoundMode::Studio || m == SoundMode::Space; }
// Everything the Updated voice changed outside the record circuit (Amount law, trims, cartridges) also holds for Studio.
inline constexpr bool updatedCartridges(SoundMode m) { return m != SoundMode::Legacy; }

// Record drive laws (tape.cpp). S = s + curve*s*(1-s); G = .85*8^S; loading C = .08 + loadSlope*s;
// short-memory share q = .085 + memSlope*s.
struct RecordVoice {
    double curve = 0.0, loadSlope = 0.25, memSlope = 0.0;
    bool operator==(const RecordVoice&) const = default;
};

// Everything the Updated voice changes. Bench tools may override it; the product uses the defaults below.
struct Voicing {
    RecordVoice record{0.65, 0.16, 0.08};
    double playbackLpHz = 15200.0;                    // fixed reproduction low-pass (capped at .43 F)
    double amountCurve = 0.75;                        // f(t) = t + curve*t*(1-t)
    std::array<double, 5> trim{1.85, 1.0, 1.0, 1.60, 1.05};   // audible branch only, never the return
    // A blend of the repeat with a decorrelated copy of itself loses up to 3 dB half way. blendCorr is the correlation
    // assumed when that loss is made up (audible branch only); 1 = no make-up. Fully correlated paths overshoot by at
    // most 10 log10(2 / (1 + blendCorr)) dB, and the make-up fades out towards each exact unity setting.
    std::array<double, 5> blendCorr{0.25, 0.25, 0.25, 0.25, 0.25};
    double resonanceCap = 0.70;                       // modal peak <= cap * input reference
    double resonanceRefMin = 0.080;                   // s; the reference releases with max(this, Decay/ln 1000), so the
                                                      // ring lasts as long as Decay says (floor: the peak follower)
    double grainScatterLin = 0.6;                     // scatter offset S*(lin + (1-lin)*S)
    double foldDepthCurve = 0.0;                      // d' = d + curve*d*(1-d)
    double rippleLagLin = 0.36, rippleLagExp = 1.65;  // lag law lin*r + (1-lin)*r^exp
    bool separatedReturn = true;                      // the trim stays out of the recirculating path
};

} // namespace nnv
