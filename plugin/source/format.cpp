#include "format.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace nnv::vst {
using namespace nnv;

static std::string fmt(const char* f, double v) { char b[64]; std::snprintf(b, sizeof b, f, v); return b; }
static std::string signedTrim(double v) {
    std::string s = fmt("%+.2f", v);
    while (!s.empty() && s.back() == '0') s.pop_back();
    if (!s.empty() && s.back() == '.') s.pop_back();
    if (s == "-0" || s == "+0") s = "0";
    return s;
}

std::string noteName(double midi) {
    static const char* n[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    const int r = static_cast<int>(std::lround(midi));
    const int c = static_cast<int>(std::lround((midi - r) * 100.0));
    const int octave = r / 12 - 1;
    return std::string(n[((r % 12) + 12) % 12]) + std::to_string(octave) + " " + (c >= 0 ? "+" : "") + std::to_string(c) + " ct";
}

std::string formatPhysical(const ParamDesc& d, double v) {
    switch (d.id) {
    case kBypass: case kProcessorOn: return v >= 0.5 ? "On" : "Off";
    case kMode: { static const char* m[3] = {"Single", "Dual", "Ping Pong"}; return m[static_cast<int>(v) % 3]; }
    case kTimeSource: return v >= 0.5 ? "Sync" : "Free";
    case kDivisionL: case kDivisionR: return std::string(kDivisions[static_cast<size_t>(std::clamp(static_cast<int>(v), 0, 20))].label);
    case kCartridge: return std::string(kCartridgeNames[static_cast<size_t>(std::clamp(static_cast<int>(v), 0, 4))]);
    case kRoute: return v >= 0.5 ? "LOOP" : "POST";
    case kTimeL: case kTimeR: case kRippleRadius: case kFoldScale: case kGrainSize: return fmt("%.2f ms", v);
    case kNudge: return fmt("%+.2f ms", v);
    case kLowCut: case kHighCut:
        if (d.id == kLowCut && v <= 20.0 + 1e-9) return "Off";
        if (d.id == kHighCut && v >= 20000.0 - 1e-6) return "Off";
        return v < 1000.0 ? fmt("%.0f Hz", v) : fmt("%.2f kHz", v / 1000.0);
    case kResTune: return noteName(v);
    case kResDecay: return fmt("%.2f s", v);
    case kGrainPitch: case kPitchShift: return signedTrim(v) + " st";
    case kPitchFine: return signedTrim(v) + " ct";
    default: break;
    }
    if (d.percent) return fmt("%.1f %%", v);
    return fmt("%.2f", v);
}

std::string formatNormalized(const ParamDesc& d, double u) { return formatPhysical(d, toPhysical(d, u)); }

bool parseText(const ParamDesc& d, const std::string& text, double& out) {
    std::string t;
    std::string src = text;
    for (size_t p; (p = src.find("\xE2\x88\x92")) != std::string::npos;) src.replace(p, 3, "-");   // a true minus sign
    for (char c : src) if (!std::isspace(static_cast<unsigned char>(c))) t += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (t.empty()) return false;
    if (isDiscrete(d) && d.domain != Domain::Integer) {
        for (int i = 0; i <= d.steps; ++i) {
            std::string l = formatPhysical(d, i), ll;
            for (char c : l) if (!std::isspace(static_cast<unsigned char>(c))) ll += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if (ll == t) { out = static_cast<double>(i) / d.steps; return true; }
        }
        if (t == "on" || t == "1") { out = 1.0; return d.steps == 1; }
        if (t == "off" || t == "0") { out = 0.0; return true; }
        return false;
    }
    if (d.id == kResTune && !t.empty() && t[0] >= 'a' && t[0] <= 'g') {
        static const int base[7] = {9, 11, 0, 2, 4, 5, 7}; // a b c d e f g
        size_t i = 1;
        int semi = base[t[0] - 'a'];
        if (i < t.size() && t[i] == '#') { ++semi; ++i; }
        else if (i < t.size() && t[i] == 'b') { --semi; ++i; }
        char* e = nullptr;
        const long oct = std::strtol(t.c_str() + i, &e, 10);
        if (e == t.c_str() + i) return false;
        double cents = 0;
        if (*e == '+' || *e == '-') cents = std::strtod(e, nullptr);
        out = toNormalized(d, (oct + 1) * 12 + semi + cents / 100.0);
        return true;
    }
    if (t == "off") {
        if (d.id == kLowCut) { out = 0.0; return true; }
        if (d.id == kHighCut) { out = 1.0; return true; }
    }
    char* end = nullptr;
    double v = std::strtod(t.c_str(), &end);
    if (end == t.c_str() || !std::isfinite(v)) return false;
    const std::string unit(end);
    if (unit.rfind("k", 0) == 0) v *= 1000.0;   // "2k" and "2 kHz" both mean 2000 (CONTROL_BEHAVIOUR_SPEC §4)
    if (d.id == kResDecay && unit.rfind("ms", 0) == 0) v /= 1000.0;
    out = toNormalized(d, v); // clamps finite overrange (visible feedback in the editor)
    return true;
}
} // namespace nnv::vst
