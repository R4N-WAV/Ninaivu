// Permanent class IDs for NINAIVU. Minted once for v0.1.0 (see docs/DECISIONS.md D-022). NEVER change.
#pragma once
#include "pluginterfaces/base/funknown.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"

namespace nnv::vst {
static const Steinberg::FUID kProcessorUID(0x91FF89E4, 0x789A4ACB, 0xB17CBBB3, 0xA6CAF0B1);
static const Steinberg::FUID kControllerUID(0x30656C52, 0x23E845C3, 0xB91CC85A, 0x56EE5C25);
#define NNV_CATEGORY "Fx|Delay"
} // namespace nnv::vst
