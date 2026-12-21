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
} // namespace nnv::vst
