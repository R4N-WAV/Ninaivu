#include "controller.h"
#include "ids.h"
#include "processor.h"
#include "version.h"
#include "public.sdk/source/main/pluginfactory.h"

using namespace Steinberg;
using namespace Steinberg::Vst;

BEGIN_FACTORY_DEF(stringCompanyName, stringCompanyWeb, stringCompanyEmail)
DEF_CLASS2(INLINE_UID_FROM_FUID(nnv::vst::kProcessorUID), PClassInfo::kManyInstances, kVstAudioEffectClass,
           stringPluginName, Vst::kDistributable, NNV_CATEGORY, FULL_VERSION_STR, kVstVersionString,
           nnv::vst::Processor::createInstance)
DEF_CLASS2(INLINE_UID_FROM_FUID(nnv::vst::kControllerUID), PClassInfo::kManyInstances, kVstComponentControllerClass,
           stringPluginName "Controller", 0, "", FULL_VERSION_STR, kVstVersionString,
           nnv::vst::Controller::createInstance)
END_FACTORY
