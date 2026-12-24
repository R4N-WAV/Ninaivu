// Display and text-entry rules (§03.1): shared by the controller and the editor.
#pragma once
#include <ninaivu/params.hpp>
#include <string>

namespace nnv::vst {
std::string formatPhysical(const nnv::ParamDesc& d, double physical);
std::string formatNormalized(const nnv::ParamDesc& d, double normalized);
// Parses user text (units optional, case-insensitive labels). Returns false if not understood.
bool parseText(const nnv::ParamDesc& d, const std::string& text, double& normalizedOut);
std::string noteName(double midi); // "A3 +0 ct"

// The editor's own value entry: every character must make sense for this control, or nothing is written. (parseText
// above stays as it is for hosts, which rely on its tolerance.)
struct Entry {
    enum class Result { Ok, Clamped, Bad };
    Result result = Result::Bad;
    double normalized = 0.0;
};
Entry parseEntry(const nnv::ParamDesc& d, const std::string& text);
std::string entryHint(const nnv::ParamDesc& d);   // what may be typed, for the error line
} // namespace nnv::vst
