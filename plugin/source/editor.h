#pragma once
#include "public.sdk/source/vst/vstguieditor.h"
#include "vstgui/lib/cvstguitimer.h"

namespace nnv::vst {
class Controller;
class Faceplate;

// Resizable fixed-aspect editor: 900x420 .. 2100x980, default 1200x560 (§13.1).
class Editor : public Steinberg::Vst::VSTGUIEditor {
public:
    explicit Editor(Controller* c);
    bool PLUGIN_API open(void* parent, const VSTGUI::PlatformType& platformType) SMTG_OVERRIDE;
    void PLUGIN_API close() SMTG_OVERRIDE;
    Steinberg::tresult PLUGIN_API canResize() SMTG_OVERRIDE { return Steinberg::kResultTrue; }
    Steinberg::tresult PLUGIN_API checkSizeConstraint(Steinberg::ViewRect* rect) SMTG_OVERRIDE;
    Steinberg::tresult PLUGIN_API onSize(Steinberg::ViewRect* newSize) SMTG_OVERRIDE;
private:
    void stepScale(int dir);
    Controller* ctrl_;
    Faceplate* face_ = nullptr;
    VSTGUI::SharedPointer<VSTGUI::CVSTGUITimer> timer_;
    bool fast_ = false;
};
} // namespace nnv::vst
