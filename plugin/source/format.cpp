#include "format.h"
#include <algorithm>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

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

// ---- strict entry --------------------------------------------------------------------------------------------------
namespace {
std::string normalise(const std::string& text) {
    std::string s = text;
    auto swap = [&](const char* from, const char* to) {
        const std::string f = from;
        for (size_t p = 0; (p = s.find(f, p)) != std::string::npos;) s.replace(p, f.size(), to);
    };
    swap("\xE2\x88\x92", "-");        // minus sign
    swap("\xE2\x99\xAF", "#");        // sharp
    swap("\xE2\x99\xAD", "b");        // flat
    swap("\xC2\xA0", " ");            // no-break space
    size_t a = s.find_first_not_of(' '), b = s.find_last_not_of(' ');
    s = a == std::string::npos ? "" : s.substr(a, b - a + 1);
    for (char& c : s) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    return s;
}
// [+-] digits [. or , digits], nothing else; moves p behind it
bool number(const std::string& s, size_t& p, double& v, bool sign = true) {
    size_t q = p;
    bool neg = false;
    if (sign && q < s.size() && (s[q] == '+' || s[q] == '-')) neg = s[q++] == '-';
    std::string n;
    int digits = 0, points = 0;
    for (; q < s.size(); ++q) {
        if (s[q] >= '0' && s[q] <= '9') { n += s[q]; ++digits; }
        else if ((s[q] == '.' || s[q] == ',') && points == 0) { n += '.'; ++points; }
        else break;
    }
    if (digits == 0 || digits > 15) return false;
    if (n.front() == '.') n.insert(0, "0");
    if (n.back() == '.') return false;
    const auto r = std::from_chars(n.data(), n.data() + n.size(), v);   // never depends on the host's locale
    if (r.ec != std::errc() || r.ptr != n.data() + n.size()) return false;
    if (neg) v = -v;
    p = q;
    return true;
}
struct Unit { const char* name; double factor; };
std::vector<Unit> units(const ParamDesc& d) {
    switch (d.id) {
    case kTimeL: case kTimeR: case kNudge: case kRippleRadius: case kFoldScale: case kGrainSize: return {{"", 1}, {"ms", 1}, {"s", 1000}};
    case kResDecay: return {{"", 1}, {"s", 1}, {"ms", .001}};
    case kLowCut: case kHighCut: return {{"", 1}, {"hz", 1}, {"k", 1000}, {"khz", 1000}};
    case kGrainPitch: case kPitchShift: return {{"", 1}, {"st", 1}};
    case kPitchFine: return {{"", 1}, {"ct", 1}};
    default: break;
    }
    if (d.percent) return {{"", 1}, {"%", 1}};
    if (d.unit == "ms") return {{"", 1}, {"ms", 1}};   // Space sheet: Split
    if (d.unit == "dB") return {{"", 1}, {"db", 1}};   // Space sheet: Wet trim
    return {{"", 1}};
}
Entry finish(const ParamDesc& d, double v) {
    if (!std::isfinite(v)) return {};
    // the last digit of a limit as displayed is not an overrange
    const double tol = 1e-9 * std::max(1.0, std::fabs(d.hi));
    return {v < d.lo - tol || v > d.hi + tol ? Entry::Result::Clamped : Entry::Result::Ok, toNormalized(d, v)};
}
} // namespace

Entry parseEntry(const ParamDesc& d, const std::string& text) {
    const std::string s = normalise(text);
    if (s.empty() || s.size() > 64) return {};
    if (d.id == kDivisionL || d.id == kDivisionR) {
        for (int i = 0; i <= 20; ++i) {
            std::string l = normalise(std::string(kDivisions[static_cast<size_t>(i)].label));
            const bool plain = l.back() != 't' && l.back() != 'd';
            const std::string stem = plain ? l : l.substr(0, l.size() - 1), mod = plain ? "" : l.substr(l.size() - 1);
            for (const char* w : mod == "t" ? std::vector<const char*>{"t", " t", " triplet"} : mod == "d" ? std::vector<const char*>{"d", " d", " dotted", "."} : std::vector<const char*>{""})
                if (s == stem + w) return {Entry::Result::Ok, i / 20.0};
        }
        return {};
    }
    if (isDiscrete(d) && d.domain != Domain::Integer) return {};
    if (d.id == kLowCut && s == "off") return {Entry::Result::Ok, 0.0};
    if (d.id == kHighCut && s == "off") return {Entry::Result::Ok, 1.0};
    size_t p = 0;
    double v = 0;
    if (d.id == kResTune && s[0] >= 'a' && s[0] <= 'g') {
        static const int base[7] = {9, 11, 0, 2, 4, 5, 7};   // a b c d e f g
        int semi = base[s[0] - 'a'];
        p = 1;
        if (p < s.size() && (s[p] == '#' || s[p] == 'b')) semi += s[p++] == '#' ? 1 : -1;
        const bool neg = p < s.size() && s[p] == '-';
        if (neg) ++p;
        if (p >= s.size() || s[p] < '0' || s[p] > '9' || (p + 1 < s.size() && s[p + 1] >= '0' && s[p + 1] <= '9')) return {};   // one digit: C-1 to G9
        const int octave = (s[p++] - '0') * (neg ? -1 : 1);
        double cents = 0;
        if (p < s.size()) {
            if (s[p] == ' ') ++p;
            if (p >= s.size() || (s[p] != '+' && s[p] != '-') || !number(s, p, cents)) return {};
            if (p < s.size() && s[p] == ' ') ++p;
            const std::string u = s.substr(p);
            if ((!u.empty() && u != "ct") || std::fabs(cents) > 100.0) return {};
        }
        return finish(d, (octave + 1) * 12 + semi + cents / 100.0);
    }
    if (!number(s, p, v)) return {};
    if (p < s.size() && s[p] == ' ') { if (++p == s.size()) return {}; }
    const std::string u = s.substr(p);
    for (const Unit& k : units(d)) {
        if (u != k.name) continue;
        v *= k.factor;
        if (d.domain == Domain::Integer && v != std::floor(v)) return {};
        return finish(d, v);
    }
    return {};
}

std::string entryHint(const ParamDesc& d) {
    switch (d.id) {
    case kDivisionL: case kDivisionR: return "A note value, like 1/8, 1/8T or 1/8D.";
    case kResTune: return "A note, like A3 or A3 +25 ct.";
    case kLowCut: case kHighCut: return "Like 1200, 1.2 kHz or Off.";
    case kPitchShift: return "Whole semitones, like -2.";
    case kResDecay: return "Like 0.75 s or 750 ms.";
    case kTimeL: case kTimeR: case kRippleRadius: case kFoldScale: case kGrainSize: return "Like 125 ms or 0.125 s.";
    default: break;
    }
    return "A number" + (d.unit.empty() ? std::string(".") : " in " + std::string(d.unit) + ".");
}
} // namespace nnv::vst
