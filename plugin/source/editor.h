#pragma once
#include "public.sdk/source/vst/vstguieditor.h"
#include "vstgui/lib/cvstguitimer.h"
#include <string>

namespace four::ui { class TopBar; class PresetMenu; class Sheet; }

namespace nnv::vst {
class Controller;
class Faceplate;

// Resizable fixed-aspect editor: 900x408 .. 2100x952, default 1200x544 (§13.1, v0.4.0). The 4 top bar (40 px) sits over the
// face's own plate; the preset menu and the small sheets open under it, inside the window.
class Editor : public Steinberg::Vst::VSTGUIEditor {
public:
    explicit Editor(Controller* c);
    bool PLUGIN_API open(void* parent, const VSTGUI::PlatformType& platformType) SMTG_OVERRIDE;
    void PLUGIN_API close() SMTG_OVERRIDE;
    Steinberg::tresult PLUGIN_API canResize() SMTG_OVERRIDE { return Steinberg::kResultTrue; }
    Steinberg::tresult PLUGIN_API checkSizeConstraint(Steinberg::ViewRect* rect) SMTG_OVERRIDE;
    Steinberg::tresult PLUGIN_API onSize(Steinberg::ViewRect* newSize) SMTG_OVERRIDE;

private:
    void setScale(double s);
    void syncBar();
    void openPresetMenu();
    void openSettings();
    void openMore();
    void openSpace();
    void askSpace(bool split);
    std::string heardNow() const;
    void openSaveAs();
    void openRename();
    void openDelete();
    void showSheet(four::ui::Sheet* s);
    void closeOverlays();
    void refreshGlass();
    void hostContextMenu(unsigned paramId, VSTGUI::CPoint where);

    Controller* ctrl_;
    Faceplate* face_ = nullptr;
    four::ui::TopBar* bar_ = nullptr;
    four::ui::PresetMenu* menu_ = nullptr;
    four::ui::Sheet* sheet_ = nullptr;
    VSTGUI::SharedPointer<VSTGUI::CVSTGUITimer> timer_;
    bool fast_ = false;
    bool spaceOpen_ = false;   // sheet_ is the Space sheet: its last row follows the engine
    int glassMode_ = -1;   // face variant the bar's glass was taken from
};
} // namespace nnv::vst
