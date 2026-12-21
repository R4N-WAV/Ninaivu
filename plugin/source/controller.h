#pragma once
#include "public.sdk/source/vst/vsteditcontroller.h"
#include "public.sdk/source/vst/utility/dataexchange.h"
#include <ninaivu/engine.hpp>
#include <mutex>
#include <ninaivu/state.hpp>

namespace nnv::vst {

class Controller : public Steinberg::Vst::EditControllerEx1, public Steinberg::Vst::IDataExchangeReceiver {
public:
    Controller() : dxReceiver_(this) {}
    // IDataExchangeReceiver (telemetry for display only)
    void PLUGIN_API queueOpened(Steinberg::Vst::DataExchangeUserContextID, Steinberg::uint32, Steinberg::TBool& dispatchOnBackgroundThread) SMTG_OVERRIDE { dispatchOnBackgroundThread = false; }
    void PLUGIN_API queueClosed(Steinberg::Vst::DataExchangeUserContextID) SMTG_OVERRIDE {}
    void PLUGIN_API onDataExchangeBlocksReceived(Steinberg::Vst::DataExchangeUserContextID, Steinberg::uint32 numBlocks,
                                                Steinberg::Vst::DataExchangeBlock* blocks, Steinberg::TBool) SMTG_OVERRIDE;
    Steinberg::tresult PLUGIN_API notify(Steinberg::Vst::IMessage* message) SMTG_OVERRIDE;
    // latest telemetry; returns false when none has arrived (readouts then show targets only)
    bool telemetry(nnv::Telemetry& out) const { std::lock_guard<std::mutex> g(teleMx_); out = tele_; return haveTele_; }
    OBJ_METHODS(Controller, EditControllerEx1)
    DEFINE_INTERFACES
        DEF_INTERFACE(Steinberg::Vst::IDataExchangeReceiver)
    END_DEFINE_INTERFACES(EditControllerEx1)
    REFCOUNT_METHODS(EditControllerEx1)

    static Steinberg::FUnknown* createInstance(void*) { return static_cast<Steinberg::Vst::IEditController*>(new Controller); }
    Steinberg::tresult PLUGIN_API initialize(Steinberg::FUnknown* context) SMTG_OVERRIDE;
    Steinberg::tresult PLUGIN_API setComponentState(Steinberg::IBStream* state) SMTG_OVERRIDE;
    Steinberg::tresult PLUGIN_API setState(Steinberg::IBStream* state) SMTG_OVERRIDE;
    Steinberg::tresult PLUGIN_API getState(Steinberg::IBStream* state) SMTG_OVERRIDE;
    Steinberg::IPlugView* PLUGIN_API createView(Steinberg::FIDString name) SMTG_OVERRIDE;
    nnv::UiState ui{};
private:
    Steinberg::Vst::DataExchangeReceiverHandler dxReceiver_;
    mutable std::mutex teleMx_;
    nnv::Telemetry tele_{};
    bool haveTele_ = false;
};

} // namespace nnv::vst
