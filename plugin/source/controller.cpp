#include "controller.h"
#include "format.h"
#include "pluginterfaces/base/ibstream.h"
#include "pluginterfaces/base/ustring.h"
#include "pluginterfaces/vst/ivstplugview.h"
#include <array>
#include <cstring>
#if NNV_WITH_EDITOR
#include "editor.h"
#endif

using namespace Steinberg;
using namespace Steinberg::Vst;

namespace nnv::vst {

namespace {
// One parameter class for every registry entry: stable decimal ID, §03.1 display and text entry.
class NnvParameter : public Parameter {
public:
    explicit NnvParameter(int index) : desc_(nnv::desc(index)) {
        UString(info.title, str16BufferSize(String128)).fromAscii(std::string(desc_.name).c_str());
        UString(info.shortTitle, str16BufferSize(String128)).fromAscii(std::string(desc_.shortName).c_str());
        UString(info.units, str16BufferSize(String128)).fromAscii(std::string(desc_.unit).c_str());
        info.id = desc_.id;
        info.stepCount = nnv::isDiscrete(desc_) ? desc_.steps : 0;
        info.defaultNormalizedValue = nnv::defaultNormalized(desc_);
        info.unitId = kRootUnitId;
        info.flags = ParameterInfo::kCanAutomate;
        if (desc_.id == kBypass) info.flags |= ParameterInfo::kIsBypass;
        if (nnv::isDiscrete(desc_) && desc_.domain != Domain::Integer) info.flags |= ParameterInfo::kIsList;
        setNormalized(info.defaultNormalizedValue);
    }
    void toString(ParamValue v, String128 string) const SMTG_OVERRIDE {
        UString(string, str16BufferSize(String128)).fromAscii(formatNormalized(desc_, v).c_str());
    }
    bool fromString(const TChar* string, ParamValue& v) const SMTG_OVERRIDE {
        char a[128];
        UString(const_cast<TChar*>(string), str16BufferSize(String128)).toAscii(a, sizeof a);
        return parseText(desc_, a, v);
    }
    ParamValue toPlain(ParamValue v) const SMTG_OVERRIDE { return nnv::toPhysical(desc_, v); }
    ParamValue toNormalized(ParamValue p) const SMTG_OVERRIDE { return nnv::toNormalized(desc_, p); }
private:
    const nnv::ParamDesc& desc_;
};
bool readAll(IBStream* s, std::vector<uint8_t>& out, size_t cap) {
    out.clear();
    uint8_t buf[4096];
    int32 got = 0;
    while (out.size() <= cap) {
        if (s->read(buf, sizeof buf, &got) != kResultOk || got <= 0) break;
        out.insert(out.end(), buf, buf + got);
    }
    return out.size() <= cap;
}
} // namespace

tresult PLUGIN_API Controller::initialize(FUnknown* context) {
    const tresult r = EditControllerEx1::initialize(context);
    if (r != kResultOk) return r;
    for (int i = 0; i < nnv::kNumParams; ++i) parameters.addParameter(new NnvParameter(i));
    return kResultOk;
}

tresult PLUGIN_API Controller::setComponentState(IBStream* state) {
    if (!state) return kResultFalse;
    std::vector<uint8_t> bytes;
    Snapshot s;
    if (!readAll(state, bytes, kStateMaxBytes) || !decodeState(bytes.data(), bytes.size(), s)) return kResultFalse;
    // aligned with the processor's restoration; no edits are sent during restore
    for (int i = 0; i < nnv::kNumParams; ++i) setParamNormalized(nnv::desc(i).id, s.norm[static_cast<size_t>(i)]);
    return kResultOk;
}

// Controller-only UI section (scale, last bank focus), same NNV1 framing with zero parameters.
tresult PLUGIN_API Controller::setState(IBStream* state) {
    if (!state) return kResultFalse;
    std::vector<uint8_t> bytes;
    Snapshot s;
    if (!readAll(state, bytes, 4096) || !decodeState(bytes.data(), bytes.size(), s)) return kResultOk; // tolerate
    if (s.hasUi) ui = s.ui;
    return kResultOk;
}

tresult PLUGIN_API Controller::getState(IBStream* state) {
    if (!state) return kResultFalse;
    std::vector<uint8_t> b = {'N', 'N', 'V', '1', 1, 0, 0, 0, 0, 0, 0, 0, 12, 0, 0, 0};
    uint64_t sc;
    std::memcpy(&sc, &ui.scale, 8);
    for (int i = 0; i < 8; ++i) b.push_back(static_cast<uint8_t>(sc >> (8 * i)));
    for (int i = 0; i < 4; ++i) b.push_back(static_cast<uint8_t>(ui.bankFocus >> (8 * i)));
    int32 w = 0;
    return state->write(b.data(), static_cast<int32>(b.size()), &w);
}

void PLUGIN_API Controller::onDataExchangeBlocksReceived(DataExchangeUserContextID, uint32 numBlocks, DataExchangeBlock* blocks, TBool) {
    if (numBlocks == 0 || blocks[numBlocks - 1].size < sizeof(nnv::Telemetry)) return;
    std::lock_guard<std::mutex> g(teleMx_);
    std::memcpy(&tele_, blocks[numBlocks - 1].data, sizeof(nnv::Telemetry));
    haveTele_ = true;
}

tresult PLUGIN_API Controller::notify(IMessage* message) {
    if (dxReceiver_.onMessage(message)) return kResultTrue;
    return EditControllerEx1::notify(message);
}

IPlugView* PLUGIN_API Controller::createView(FIDString name) {
#if NNV_WITH_EDITOR
    if (name && std::strcmp(name, ViewType::kEditor) == 0) return new Editor(this);
#else
    (void)name;
#endif
    return nullptr;
}

} // namespace nnv::vst
