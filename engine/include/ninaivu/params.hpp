// NINAIVU parameter registry, version 1 (data pack §03.1).
// Shared immutable description used by the CLI, the VST3 adapter and the UI.
// IDs are permanent decimal VST3 ParamIDs. Never renumber.
#pragma once
#include <array>
#include <cmath>
#include <cstdint>
#include <string_view>

namespace nnv {

enum class Domain : uint8_t { Continuous, Geometric, Integer, Enumerated, Binary };

enum ParamId : uint32_t {
    kBypass = 1,
    kMode = 10,
    kTimeSource = 11,
    kTimeL = 12,
    kTimeR = 13,
    kDivisionL = 14,
    kDivisionR = 15,
    kNudge = 16,
    kFeedback = 17,
    kSaturation = 18,
    kLowCut = 19,
    kHighCut = 20,
    kWidth = 21,
    kDucking = 22,
    kMix = 23,
    kProcessorOn = 30,
    kCartridge = 31,
    kAmount = 32,
    kRoute = 33,
    kRippleRadius = 100,
    kRippleDensity = 101,
    kRippleDamping = 102,
    kResTune = 110,
    kResDecay = 111,
    kResMaterial = 112,
    kFoldDepth = 120,
    kFoldScale = 121,
    kFoldSymmetry = 122,
    kGrainSize = 130,
    kGrainScatter = 131,
    kGrainPitch = 132,
    kPitchShift = 140,
    kPitchFine = 141,
    kPitchFormant = 142,
};

enum class Mode : uint8_t { Single = 0, Dual = 1, PingPong = 2 };
enum class TimeSource : uint8_t { Free = 0, Sync = 1 };
enum class Cartridge : uint8_t { Ripple = 0, Resonance = 1, Fold = 2, Grain = 3, Pitch = 4 };
enum class Route : uint8_t { Post = 0, Loop = 1 };

inline constexpr int kNumCartridges = 5;

struct ParamDesc {
    ParamId id;
    std::string_view name;      // host name
    std::string_view shortName; // faceplate legend
    std::string_view unit;      // display unit
    Domain domain;
    double lo, hi;              // physical range (index range for E/I/B)
    double def;                 // initial physical value (index for E/I, 0/1 for B)
    int steps;                  // step count for E/I/B, 0 for continuous
    double tauSeconds;          // smoothing time constant (0 = discrete or special)
    bool percent;               // displayed in %, DSP divides by 100
};

// §03.1 Division order: 1/64 .. 1/1, each triplet, straight, dotted. 21 entries, step count 20.
struct Division { int denominator; double modifier; std::string_view label; };
inline constexpr std::array<Division, 21> kDivisions{{
    {64, 2.0 / 3.0, "1/64T"}, {64, 1.0, "1/64"}, {64, 1.5, "1/64D"},
    {32, 2.0 / 3.0, "1/32T"}, {32, 1.0, "1/32"}, {32, 1.5, "1/32D"},
    {16, 2.0 / 3.0, "1/16T"}, {16, 1.0, "1/16"}, {16, 1.5, "1/16D"},
    {8, 2.0 / 3.0, "1/8T"},   {8, 1.0, "1/8"},   {8, 1.5, "1/8D"},
    {4, 2.0 / 3.0, "1/4T"},   {4, 1.0, "1/4"},   {4, 1.5, "1/4D"},
    {2, 2.0 / 3.0, "1/2T"},   {2, 1.0, "1/2"},   {2, 1.5, "1/2D"},
    {1, 2.0 / 3.0, "1/1T"},   {1, 1.0, "1/1"},   {1, 1.5, "1/1D"},
}};

inline constexpr double kTauMix = 0.005, kTauDrive = 0.012, kTauTimbre = 0.020;

// Registry version 1. Order here is the dense index order used inside the engine.
inline constexpr std::array<ParamDesc, 34> kParams{{
    {kBypass, "Bypass", "BYPASS", "", Domain::Binary, 0, 1, 0, 1, 0, false},
    {kMode, "Mode", "MODE", "", Domain::Enumerated, 0, 2, 0, 2, 0, false},
    {kTimeSource, "Time source", "SOURCE", "", Domain::Enumerated, 0, 1, 1, 1, 0, false},
    {kTimeL, "Time L", "TIME L", "ms", Domain::Geometric, 5, 4000, 55, 0, 0, false},
    {kTimeR, "Time R", "TIME R", "ms", Domain::Geometric, 5, 4000, 82, 0, 0, false},
    {kDivisionL, "Division L", "DIV L", "", Domain::Enumerated, 0, 20, 4, 20, 0, false},
    {kDivisionR, "Division R", "DIV R", "", Domain::Enumerated, 0, 20, 7, 20, 0, false},
    {kNudge, "Nudge", "NUDGE", "ms", Domain::Continuous, -25, 25, 0, 0, 0, false},
    {kFeedback, "Feedback", "FEEDBACK", "%", Domain::Continuous, 0, 94, 0, 0, kTauMix, true},
    {kSaturation, "Saturation", "SATURATION", "%", Domain::Continuous, 0, 100, 12, 0, kTauDrive, true},
    {kLowCut, "Low Cut", "LOW CUT", "Hz", Domain::Geometric, 20, 1500, 85, 0, kTauDrive, false},
    {kHighCut, "High Cut", "HIGH CUT", "Hz", Domain::Geometric, 1800, 20000, 11500, 0, kTauDrive, false},
    {kWidth, "Width", "WIDTH", "%", Domain::Continuous, 0, 100, 0, 0, kTauDrive, true},
    {kDucking, "Ducking", "DUCK", "%", Domain::Continuous, 0, 100, 0, 0, kTauDrive, true},
    {kMix, "Mix", "MIX", "%", Domain::Continuous, 0, 100, 16, 0, kTauMix, true},
    {kProcessorOn, "Processor On", "ON", "", Domain::Binary, 0, 1, 0, 1, 0, false},
    {kCartridge, "Cartridge", "CARTRIDGE", "", Domain::Enumerated, 0, 4, 0, 4, 0, false},
    {kAmount, "Amount", "AMOUNT", "%", Domain::Continuous, 0, 100, 35, 0, kTauMix, true},
    {kRoute, "Route", "ROUTE", "", Domain::Enumerated, 0, 1, 0, 1, 0, false},
    {kRippleRadius, "Ripple Radius", "RADIUS", "ms", Domain::Geometric, 12, 480, 110, 0, kTauTimbre, false},
    {kRippleDensity, "Ripple Density", "DENSITY", "%", Domain::Continuous, 0, 100, 42, 0, kTauTimbre, true},
    {kRippleDamping, "Ripple Damping", "DAMPING", "%", Domain::Continuous, 0, 100, 55, 0, kTauTimbre, true},
    {kResTune, "Resonance Tune", "TUNE", "", Domain::Continuous, 36, 81, 57, 0, kTauTimbre, false},
    {kResDecay, "Resonance Decay", "DECAY", "s", Domain::Geometric, 0.12, 4, 1, 0, kTauTimbre, false},
    {kResMaterial, "Resonance Material", "MATERIAL", "%", Domain::Continuous, 0, 100, 35, 0, kTauTimbre, true},
    {kFoldDepth, "Fold Depth", "FOLD", "%", Domain::Continuous, 0, 100, 85, 0, kTauTimbre, true},
    {kFoldScale, "Fold Scale", "SCALE", "ms", Domain::Geometric, 20, 500, 145, 0, kTauTimbre, false},
    {kFoldSymmetry, "Fold Symmetry", "SYMMETRY", "%", Domain::Continuous, 0, 100, 50, 0, kTauTimbre, true},
    {kGrainSize, "Grain Size", "SIZE", "ms", Domain::Geometric, 12, 160, 64, 0, kTauTimbre, false},
    {kGrainScatter, "Grain Scatter", "SCATTER", "%", Domain::Continuous, 0, 100, 38, 0, kTauTimbre, true},
    {kGrainPitch, "Grain Pitch", "PITCH", "st", Domain::Continuous, -12, 12, 0, 0, kTauTimbre, false},
    {kPitchShift, "Pitch Shift", "SHIFT", "st", Domain::Integer, -12, 12, -2, 24, kTauTimbre, false},
    {kPitchFine, "Pitch Fine", "FINE", "ct", Domain::Continuous, -100, 100, 0, 0, kTauTimbre, false},
    {kPitchFormant, "Pitch Formant", "FORMANT", "%", Domain::Continuous, 0, 100, 50, 0, kTauTimbre, true},
}};

inline constexpr int kNumParams = static_cast<int>(kParams.size());

// Dense index lookup. Returns -1 for unknown IDs.
constexpr int paramIndex(uint32_t id) {
    for (int i = 0; i < kNumParams; ++i)
        if (kParams[static_cast<size_t>(i)].id == id) return i;
    return -1;
}
constexpr const ParamDesc& desc(int index) { return kParams[static_cast<size_t>(index)]; }

constexpr bool isDiscrete(const ParamDesc& d) {
    return d.domain == Domain::Integer || d.domain == Domain::Enumerated || d.domain == Domain::Binary;
}

// §03.1: round u*stepCount to nearest, ties upward.
inline int stepIndex(const ParamDesc& d, double u) {
    if (!(u >= 0.0)) u = 0.0;   // also catches NaN
    if (u > 1.0) u = 1.0;
    return static_cast<int>(std::floor(u * d.steps + 0.5));
}

// Normalized [0,1] -> physical display unit.
inline double toPhysical(const ParamDesc& d, double u) {
    if (!(u >= 0.0)) u = 0.0;
    if (u > 1.0) u = 1.0;
    switch (d.domain) {
    case Domain::Continuous: return d.lo + u * (d.hi - d.lo);
    case Domain::Geometric: return d.lo * std::pow(d.hi / d.lo, u);
    case Domain::Integer: return d.lo + stepIndex(d, u);
    case Domain::Enumerated:
    case Domain::Binary: return static_cast<double>(stepIndex(d, u));
    }
    return d.lo;
}

// Physical -> normalized. Clamps finite overrange.
inline double toNormalized(const ParamDesc& d, double v) {
    double u = 0.0;
    switch (d.domain) {
    case Domain::Continuous: u = (v - d.lo) / (d.hi - d.lo); break;
    case Domain::Geometric:
        u = (v <= d.lo) ? 0.0 : std::log(v / d.lo) / std::log(d.hi / d.lo);
        break;
    case Domain::Integer: u = (v - d.lo) / static_cast<double>(d.steps); break;
    case Domain::Enumerated:
    case Domain::Binary: u = v / static_cast<double>(d.steps); break;
    }
    if (!(u >= 0.0)) u = 0.0;
    if (u > 1.0) u = 1.0;
    return u;
}

inline double defaultNormalized(const ParamDesc& d) { return toNormalized(d, d.def); }

// §03.1 sync time. Saturates before any integer conversion.
inline double syncTimeMs(int divisionIndex, double bpm, double nudgeMs, bool* limited = nullptr) {
    if (divisionIndex < 0) divisionIndex = 0;
    if (divisionIndex > 20) divisionIndex = 20;
    const auto& dv = kDivisions[static_cast<size_t>(divisionIndex)];
    double ms = 240000.0 * dv.modifier / (dv.denominator * bpm) + nudgeMs;
    bool lim = false;
    if (!(ms >= 5.0)) { ms = 5.0; lim = true; }
    if (ms > 4000.0) { ms = 4000.0; lim = true; }
    if (limited) *limited = lim;
    return ms;
}

// The three cartridge-specific parameter IDs in persistent faceplate order (§13.2).
inline constexpr std::array<std::array<ParamId, 3>, kNumCartridges> kCartridgeParams{{
    {kRippleRadius, kRippleDensity, kRippleDamping},
    {kResTune, kResDecay, kResMaterial},
    {kFoldDepth, kFoldScale, kFoldSymmetry},
    {kGrainSize, kGrainScatter, kGrainPitch},
    {kPitchShift, kPitchFine, kPitchFormant},
}};
inline constexpr std::array<std::string_view, kNumCartridges> kCartridgeNames{
    "Ripple", "Resonance", "Fold", "Grain", "Pitch"};

// Registry version number persisted in the state chunk.
inline constexpr uint32_t kRegistryVersion = 1;

} // namespace nnv
