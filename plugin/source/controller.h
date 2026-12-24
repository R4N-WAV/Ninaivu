#pragma once
#include "public.sdk/source/vst/vsteditcontroller.h"
#include "public.sdk/source/vst/utility/dataexchange.h"
#include <ninaivu/engine.hpp>
#include <memory>
#include <mutex>
#include <ninaivu/presets.hpp>
#include <ninaivu/state.hpp>
#include <string>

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
    bool reducedMotion = false;   // controller-only UI state (bar settings)

    // ---- presets, A/B and bypass (the 4 top bar; UI thread only) ----------------------------------------------
    nnv::presets::Store& presetStore();
    nnv::presets::Session session;
    std::array<double, nnv::kNumParams> liveValues() const;
    /** Counts whole-state changes (project, preset, A/B, paste), so an open value entry can step aside. */
    unsigned stateSerial() const { return stateSerial_; }
    bool presetEdited() const { return session.edited(liveValues(), sound_, space_); }
    /** Sends every parameter but Bypass to the host as one edit each (begin, perform, end). */
    void applySnapshot(const nnv::Snapshot& s);
    nnv::SoundMode soundMode() const { return sound_; }
    /** Deliberate migration (or back): the same values on the other sound version, as one faded transaction. */
    void setSoundMode(nnv::SoundMode m);
    /** Split, wet trim, Mix law and Grain movement (0.4 sound only): part of the preset and the project, not host parameters. */
    const nnv::SpaceSettings& space() const { return space_; }
    void setSpace(const nnv::SpaceSettings& s);
    bool loadPreset(const std::string& name);
    void stepPreset(int dir);
    void revertPreset();
    bool savePreset(const std::string& name, std::string& error);
    bool renamePreset(const std::string& to, std::string& error);
    bool deletePreset();
    void selectSlot(int slot);
    void copySlot();
    void pasteSlot();
    void toggleBypass();
    bool bypassed() const { return const_cast<Controller*>(this)->getParamNormalized(nnv::kBypass) >= 0.5; }
    void showPresetFolder();
private:
    void sendSound(const nnv::Snapshot& target);
    void sendBytes(const char* id, const nnv::Snapshot& s);
    nnv::SpaceSettings space_{}, keptSpace_{};   // kept: while an older sound is switched on for a while
    nnv::SoundMode sound_ = nnv::kCurrentSound;
    unsigned stateSerial_ = 0;
    std::unique_ptr<nnv::presets::Store> store_;
    Steinberg::Vst::DataExchangeReceiverHandler dxReceiver_;
    mutable std::mutex teleMx_;
    nnv::Telemetry tele_{};
    bool haveTele_ = false;
};

} // namespace nnv::vst
