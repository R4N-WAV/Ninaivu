#include "editor.h"
#include "controller.h"
#include "faceplate.h"
#include "format.h"
#include "four/four_views.h"
#include "generated/NinaivuLayout.h"
#include "version.h"
#include "pluginterfaces/vst/ivstcontextmenu.h"
#include "vstgui/lib/cframe.h"
#include "vstgui/lib/platform/platformfactory.h"
#if SMTG_OS_LINUX
#include "vstgui/lib/platform/linux/linuxfactory.h"
#include "vstgui/lib/platform/platform_x11.h"
#endif
#include <algorithm>
#include <cmath>

using namespace Steinberg;
using namespace VSTGUI;
namespace F = four::ui;

namespace nnv::vst {

namespace {
constexpr double kScales[] = {0.75, 0.875, 1.0, 1.25, 1.5, 1.75};
ViewRect sizeFor(double scale) {
    return ViewRect(0, 0, static_cast<int32>(std::lround(Faceplate::kW * scale)), static_cast<int32>(std::lround(Faceplate::kH * scale)));
}
SharedPointer<CBitmap> loadBrand(const char* name) {
    auto b = makeOwned<CBitmap>(CResourceDescription(name));
    return b->getPlatformBitmap() ? b : nullptr;
}
constexpr size_t kHeardRow = 9;   // of the Space sheet
CColor plateBase() {
    const unsigned v = nnv::layout::kPlateBase;
    return CColor(static_cast<uint8_t>(v >> 16), static_cast<uint8_t>(v >> 8), static_cast<uint8_t>(v));
}
} // namespace

Editor::Editor(Controller* c) : VSTGUIEditor(c), ctrl_(c) {
    rect = sizeFor(std::clamp(c->ui.scale, 0.75, 1.75));
}

bool PLUGIN_API Editor::open(void* parent, const PlatformType& platformType) {
    if (frame) return false;
    // logical 1200 x 544; the zoom alone maps it to the window
    frame = new CFrame(CRect(0, 0, Faceplate::kW, Faceplate::kH), this);
    frame->setZoom(rect.getWidth() / Faceplate::kW);
    face_ = new Faceplate(ctrl_);
    face_->setReducedMotion(ctrl_->reducedMotion);
    frame->addView(face_);

    bar_ = new F::TopBar(CRect(0, 0, Faceplate::kW, nnv::layout::kBarZone));
    bar_->setInkMode(F::InkMode::dark);   // pistachio plate: dark ink through the frosted glass (face_check F1)
    bar_->setPlateBase(plateBase());
    bar_->setProductName(stringPluginName);
    bar_->setMarkImages(loadBrand("4_white.png"), loadBrand("4_black.png"));
    bar_->onPrevPreset = [this] { ctrl_->stepPreset(-1); syncBar(); };
    bar_->onNextPreset = [this] { ctrl_->stepPreset(1); syncBar(); };
    bar_->onOpenPresetMenu = [this] { if (menu_) closeOverlays(); else openPresetMenu(); };
    bar_->onSavePreset = [this] { openSaveAs(); };
    bar_->onRevertPreset = [this] { ctrl_->revertPreset(); syncBar(); };
    bar_->onSelectSlot = [this](int s) { ctrl_->selectSlot(s); syncBar(); };
    bar_->onCopySlot = [this] { ctrl_->copySlot(); syncBar(); };
    bar_->onPasteSlot = [this] { ctrl_->pasteSlot(); syncBar(); };
    bar_->onSettings = [this] { openSettings(); };
    bar_->onMenu = [this] { openMore(); };
    bar_->onToggleBypass = [this] { ctrl_->toggleBypass(); syncBar(); };
    // Tab order: the bar first, then the face (CONTROL_BEHAVIOUR_SPEC §5)
    bar_->onFocusLeave = [this](bool fwd) { if (frame) frame->setFocusView(face_); face_->focusFirst(!fwd); };
    face_->onFocusLeave = [this](bool fwd) { if (frame) frame->setFocusView(bar_); bar_->focusFirst(!fwd); };
    face_->onContextMenu = [this](uint32_t id, CPoint p) { hostContextMenu(id, p); };
    frame->addView(bar_);
    syncBar();

#if SMTG_OS_LINUX
    // VSTGUI's X11 frame needs the host run loop (set up from the factory host context by the SDK)
    X11::FrameConfig cfg;
    if (auto lf = getPlatformFactory().asLinuxFactory()) cfg.runLoop = lf->getRunLoop();
    if (!cfg.runLoop) { frame->forget(); frame = nullptr; face_ = nullptr; bar_ = nullptr; return false; }
    frame->open(parent, platformType, &cfg);
#else
    frame->open(parent, platformType);
#endif
    frame->setFocusView(bar_);
    refreshGlass();
    // 30 Hz poll at rest (invalidates only what changed), 60 Hz while the plate is moving
    timer_ = makeOwned<CVSTGUITimer>([this](CVSTGUITimer* t) {
        if (!face_) return;
        const bool anim = face_->tick();
        syncBar();
        if (spaceOpen_ && sheet_) sheet_->setRowNote(kHeardRow, heardNow());
        if (anim != fast_) { fast_ = anim; t->setFireTime(anim ? 16 : 33); }
    }, 33, true);
    return true;
}

void PLUGIN_API Editor::close() {
    if (timer_) { timer_->stop(); timer_ = nullptr; }
    face_ = nullptr; bar_ = nullptr; menu_ = nullptr; sheet_ = nullptr;
    if (frame) { frame->forget(); frame = nullptr; }
}

void Editor::refreshGlass() {
    // the smoked glass: the face behind the bar zone, blurred once (TOP_BAR_SPEC §1.1); nothing live sits there,
    // so it is taken again only when the face image changes (single / dual)
    if (!face_ || !bar_) return;
    const int mode = stepIndex(desc(paramIndex(kMode)), ctrl_->getParamNormalized(kMode));
    if (mode == glassMode_) return;
    glassMode_ = mode;
    const double s = 2.0;   // taken at 2x so it stays smooth up to 175 % zoom
    if (auto shot = F::draw::capture(face_, {0, 0, static_cast<float>(Faceplate::kW), static_cast<float>(nnv::layout::kBarZone)}, s))
        bar_->setBackdrop(F::draw::blurred(shot, F::topbar::kGlassBlur * s));
}

void Editor::syncBar() {
    if (!bar_) return;
    bar_->setPresetName(ctrl_->session.currentName(), ctrl_->presetEdited());
    bar_->setActiveSlot(ctrl_->session.activeSlot());
    bar_->setBypassed(ctrl_->bypassed());
    bar_->setPasteEnabled(ctrl_->session.canPaste());
    refreshGlass();
}

void Editor::closeOverlays() {
    auto* m = menu_;
    auto* s = sheet_;
    menu_ = nullptr;
    sheet_ = nullptr;
    spaceOpen_ = false;
    if (!frame) return;
    // never remove a view inside its own event: after this event has been processed
    frame->doAfterEventProcessing([f = frame, m, s] {
        if (m) f->removeView(m);
        if (s) f->removeView(s);
    });
    frame->setFocusView(bar_);
}

void Editor::openPresetMenu() {
    closeOverlays();
    const auto& st = ctrl_->presetStore();
    std::vector<F::PresetInfo> list;
    for (auto& e : st.entries()) list.push_back({e.name, e.category, e.factory, e.favourite});
    menu_ = new F::PresetMenu(CRect(0, 0, Faceplate::kW, Faceplate::kH), static_cast<float>(bar_->rows()) * F::topbar::kRowHeight * bar_->scale());
    menu_->setInkMode(F::InkMode::dark);
    menu_->setPresets(list, st.factoryCategories());
    menu_->setCurrent(ctrl_->session.currentName(), ctrl_->presetEdited());
    menu_->openFresh();
    if (auto shot = F::draw::capture(face_, menu_->sheet(), 1.0))
        menu_->setBackdrop(F::draw::blurred(shot, F::presetmenu::kSurfacesBackdropBlur));
    menu_->onLoad = [this](const std::string& n) { ctrl_->loadPreset(n); syncBar(); };
    menu_->onClose = [this] { closeOverlays(); };
    menu_->onSaveAs = [this] { openSaveAs(); };
    menu_->onRename = [this] { openRename(); };
    menu_->onDelete = [this] { openDelete(); };
    menu_->onShowFolder = [this] { ctrl_->showPresetFolder(); };
    menu_->onFavourite = [this](const std::string& n, bool on) {
        ctrl_->presetStore().setFavourite(n, on);
        auto* m = menu_;
        std::vector<F::PresetInfo> l;
        for (auto& e : ctrl_->presetStore().entries()) l.push_back({e.name, e.category, e.factory, e.favourite});
        if (m) m->setPresets(l, ctrl_->presetStore().factoryCategories());
    };
    frame->addView(menu_);
    frame->setFocusView(menu_);
}

void Editor::showSheet(F::Sheet* s) {
    closeOverlays();
    sheet_ = s;
    s->setInkMode(F::InkMode::dark);
    if (auto shot = F::draw::capture(face_, s->panel(), 1.0)) s->setBackdrop(F::draw::blurred(shot, F::presetmenu::kSurfacesBackdropBlur));
    s->onClose = [this] { closeOverlays(); };
    frame->addView(s);
    frame->setFocusView(s);
}

void Editor::openSettings() {
    // the bar's settings key: the window size (moved here from the face)
    std::vector<F::Sheet::Row> rows;
    const double cur = rect.getWidth() / 1200.0;
    for (double s : kScales) {
        char b[16];
        std::snprintf(b, sizeof b, "%d %%", static_cast<int>(std::lround(s * 100)));
        rows.push_back({std::string("Size ") + b, {}, std::abs(s - cur) < 0.01, true, [this, s] { setScale(s); closeOverlays(); }});
    }
    F::Rect anchor{};
    for (auto& it : bar_->items()) if (it.id == "settings") anchor = it.r;
    showSheet(F::Sheet::list(CRect(0, 0, Faceplate::kW, Faceplate::kH), F::topbar::kBarHeight, anchor.right() + 120, "Settings", rows));
}

void Editor::openMore() {
    // the product's own functions (TOP_BAR_SPEC §3: never in the bar)
    std::vector<F::Sheet::Row> rows;
    rows.push_back({"Reduced motion", ctrl_->reducedMotion ? "on" : "off", ctrl_->reducedMotion, true, [this] {
                        ctrl_->reducedMotion = !ctrl_->reducedMotion;
                        if (face_) face_->setReducedMotion(ctrl_->reducedMotion);
                        closeOverlays();
                    }});
    // Projects saved with an older version keep its sound until this is switched on; off returns to exactly that one.
    // On a new instance, off is the 0.3 sound, which a project needs before it goes back to 0.3.0.
    const SoundMode own = ctrl_->session.stored().sound;
    const bool current = ctrl_->soundMode() == nnv::kCurrentSound;
    rows.push_back({"Use new sound (0.4)", current ? "on" : "off", current, true, [this, current, own] {
                        ctrl_->setSoundMode(!current ? nnv::kCurrentSound : own == nnv::kCurrentSound ? SoundMode::Studio : own);
                        syncBar();
                        closeOverlays();
                    }});
    if (current) rows.push_back({"0.3.0 cannot open it: first switch off and save a copy.", {}, false, false, nullptr});
    rows.push_back({"Space: split, wet level, Mix law, movement", "open", false, true, [this] { openSpace(); }});
    rows.push_back({"Right-click a knob: type. Shift+right-click: host menu.", {}, false, false, nullptr});
    rows.push_back({"Show preset folder", {}, false, true, [this] { ctrl_->showPresetFolder(); closeOverlays(); }});
    rows.push_back({std::string("Ninaivu ") + FULL_VERSION_STR, "4 Audio", false, false, nullptr});
    showSheet(F::Sheet::list(CRect(0, 0, Faceplate::kW, Faceplate::kH), F::topbar::kBarHeight, static_cast<float>(Faceplate::kW) - 10, "Ninaivu", rows));
}

namespace {
std::string num(double v, const char* unit) {
    char b[32];
    std::snprintf(b, sizeof b, "%.2f", v);
    std::string s = b;
    while (s.back() == '0') s.pop_back();
    if (s.back() == '.') s.pop_back();
    if (s == "-0") s = "0";
    // the bar's label font has no true minus sign
    return s + " " + unit;
}
} // namespace

std::string Editor::heardNow() const {
    if (ctrl_->soundMode() != SoundMode::Space) return "needs the new sound (0.4)";
    if (ctrl_->space().splitMs <= 0.0) return "centered";
    nnv::Telemetry t;
    if (!ctrl_->telemetry(t)) return "not playing";
    switch (static_cast<SplitNote>(t.splitNote)) {
    case SplitNote::NeedsSingle: return "off: needs SINGLE";
    case SplitNote::NeedsOutputOnly: return "off: needs OUTPUT ONLY";
    case SplitNote::TooShort: return "off: this time is too short";
    case SplitNote::Limited: return num(t.splitMs, "ms") + ", limited by the time";
    case SplitNote::Active: return num(t.splitMs, "ms");
    default: return "centered";
    }
}

// Where the first echo sits. Part of the preset and the project, not host parameters: no automation, by design.
void Editor::openSpace() {
    const SpaceSettings v = ctrl_->space();
    const bool on = ctrl_->soundMode() == SoundMode::Space;
    std::vector<F::Sheet::Row> rows;
    auto set = [this](SpaceSettings n) { ctrl_->setSpace(n); syncBar(); openSpace(); };   // stays open, so choices can be compared
    bool listed = false;
    for (double ms : {0.0, 2.0, 4.0, 8.0, 12.0}) {
        SpaceSettings n = v;
        n.splitMs = ms;
        listed |= v.splitMs == ms;
        rows.push_back({ms == 0.0 ? std::string("Center") : "Split " + num(ms, "ms"), {}, on && v.splitMs == ms, on, [set, n] { set(n); }});
    }
    rows.push_back({"Other split, 0 to 25 ms", listed ? "type" : num(v.splitMs, "ms"), on && !listed, on, [this] { askSpace(true); }});
    rows.push_back({"Wet level, -6 to 0 dB", num(v.trimDb, "dB"), false, on, [this] { askSpace(false); }});
    SpaceSettings law = v, mv = v;
    law.calibrated = !v.calibrated;
    mv.movement = !v.movement;
    rows.push_back({"Mix keeps the voice up (off: linear)", v.calibrated ? "on" : "off", on && v.calibrated, on, [set, law] { set(law); }});
    rows.push_back({"Grain movement, OUTPUT ONLY", v.movement ? "on" : "off", on && v.movement, on, [set, mv] { set(mv); }});
    rows.push_back({"Heard now", "00.00 ms, limited by the time", false, false, nullptr});   // laid out for the longest note
    showSheet(F::Sheet::list(CRect(0, 0, Faceplate::kW, Faceplate::kH), F::topbar::kBarHeight, static_cast<float>(Faceplate::kW) - 10, "Space", rows));
    spaceOpen_ = true;
    sheet_->setRowNote(kHeardRow, heardNow());
}

void Editor::askSpace(bool split) {
    static constexpr ParamDesc kSplit{static_cast<ParamId>(0), "Split", "", "ms", Domain::Continuous, 0, SpaceSettings::kMaxSplitMs, 0, 0, 0, false};
    static constexpr ParamDesc kTrim{static_cast<ParamId>(0), "Wet level", "", "dB", Domain::Continuous, SpaceSettings::kMinTrimDb, 0, 0, 0, 0, false};
    const SpaceSettings v = ctrl_->space();
    showSheet(F::Sheet::prompt(CRect(0, 0, Faceplate::kW, Faceplate::kH), F::topbar::kBarHeight, split ? "Split between the ears, ms" : "Wet level, dB",
                               split ? num(v.splitMs, "ms") : num(v.trimDb, "dB"), "Set", [this, split](const std::string& text, std::string& err) {
                                   const auto& d = split ? kSplit : kTrim;
                                   const auto e = parseEntry(d, text);
                                   if (e.result != Entry::Result::Ok) { err = split ? "0 to 25 ms" : "-6 to 0 dB"; return false; }
                                   SpaceSettings n = ctrl_->space();
                                   (split ? n.splitMs : n.trimDb) = toPhysical(d, e.normalized);
                                   ctrl_->setSpace(n);
                                   syncBar();
                                   return true;
                               }));
}

void Editor::openSaveAs() {
    const auto cur = ctrl_->session.currentName();
    const auto* e = ctrl_->presetStore().find(cur);
    const std::string start = e && !e->factory ? cur : std::string();
    showSheet(F::Sheet::prompt(CRect(0, 0, Faceplate::kW, Faceplate::kH), F::topbar::kBarHeight, "Save preset as", start, "Save",
                               [this](const std::string& name, std::string& err) {
                                   const bool ok = ctrl_->savePreset(name, err);
                                   syncBar();
                                   return ok;
                               }));
}

void Editor::openRename() {
    showSheet(F::Sheet::prompt(CRect(0, 0, Faceplate::kW, Faceplate::kH), F::topbar::kBarHeight, "Rename preset", ctrl_->session.currentName(), "Rename",
                               [this](const std::string& name, std::string& err) {
                                   const bool ok = ctrl_->renamePreset(name, err);
                                   syncBar();
                                   return ok;
                               }));
}

void Editor::openDelete() {
    const auto name = ctrl_->session.currentName();
    showSheet(F::Sheet::confirm(CRect(0, 0, Faceplate::kW, Faceplate::kH), F::topbar::kBarHeight, "Delete preset", name, "Delete",
                                [this] { ctrl_->deletePreset(); syncBar(); }));
}

void Editor::hostContextMenu(unsigned paramId, CPoint where) {
    // right-click: the host's parameter menu (CONTROL_BEHAVIOUR_SPEC §1), never replaced
    FUnknownPtr<Vst::IComponentHandler3> h3(ctrl_->getComponentHandler());
    if (!h3) return;
    Vst::ParamID pid = paramId;
    if (auto* menu = h3->createContextMenu(this, &pid)) {
        const double z = frame ? frame->getZoom() : 1.0;
        menu->popup(static_cast<UCoord>(where.x * z), static_cast<UCoord>(where.y * z));
        menu->release();
    }
}

tresult PLUGIN_API Editor::checkSizeConstraint(ViewRect* r) {
    if (!r) return kInvalidArgument;
    double w = std::clamp<double>(r->getWidth(), 900, 2100);
    w = std::min(w, r->getHeight() * (Faceplate::kW / Faceplate::kH) + 1);   // keep the fixed aspect inside the offered area
    w = std::clamp(w, 900.0, 2100.0);
    r->right = r->left + static_cast<int32>(std::lround(w));
    r->bottom = r->top + static_cast<int32>(std::lround(w * Faceplate::kH / Faceplate::kW));
    return kResultTrue;
}

tresult PLUGIN_API Editor::onSize(ViewRect* newSize) {
    if (!newSize) return kInvalidArgument;
    checkSizeConstraint(newSize);
    const tresult r = EditorView::onSize(newSize);   // not VSTGUIEditor::onSize: the frame keeps its logical size
    if (frame) frame->setZoom(newSize->getWidth() / Faceplate::kW);
    ctrl_->ui.scale = newSize->getWidth() / 1200.0;
    return r;
}

void Editor::setScale(double s) {
    ViewRect r = sizeFor(s);
    if (plugFrame) plugFrame->resizeView(this, &r);
}

} // namespace nnv::vst
