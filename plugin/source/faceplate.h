// NINAIVU faceplate (§13), 4 UI KIT 1.5.x: the face is the rendered image (ui/face_scene.py, rig L1, wear 0) with
// all face text printed in it. Only the live parts are drawn here (RENDERING_GUIDE §7–8): knob pointers, lamp light,
// display digits, the moving cartridge plate and the focus ring. Controls behave per CONTROL_BEHAVIOUR_SPEC 1.0.1.
// The top bar zone (40 px) is left to the 4 top bar; BYPASS lives in the bar only.
#pragma once
#include "vstgui/lib/cbitmap.h"
#include "vstgui/lib/cview.h"
#include <ninaivu/engine.hpp>
#include <ninaivu/params.hpp>
#include <array>
#include <chrono>
#include <functional>
#include <string>
#include <vector>

namespace nnv::vst {
class Controller;

class Faceplate : public VSTGUI::CView {
public:
    static constexpr double kW = 1200, kH = 560;
    explicit Faceplate(Controller* c);
    ~Faceplate() override;

    void draw(VSTGUI::CDrawContext* ctx) override;
    void onMouseDownEvent(VSTGUI::MouseDownEvent& e) override;
    void onMouseMoveEvent(VSTGUI::MouseMoveEvent& e) override;
    void onMouseUpEvent(VSTGUI::MouseUpEvent& e) override;
    void onMouseCancelEvent(VSTGUI::MouseCancelEvent& e) override;
    void onMouseWheelEvent(VSTGUI::MouseWheelEvent& e) override;
    void onKeyboardEvent(VSTGUI::KeyboardEvent& e) override;
    bool removed(VSTGUI::CView* parent) override;

    void setReducedMotion(bool on) { reducedMotion_ = on; }
    // Called by the editor's timer: polls parameters/telemetry, advances animation. Returns true if animating.
    bool tick();
    /** Draws the face image alone (no live parts): what sits behind the bar and the menu glass. */
    void drawStatic(VSTGUI::CDrawContext* ctx);

    // keyboard focus in the editor's order: the bar first, then the face
    void focusFirst(bool fromEnd);
    void clearFocus();
    bool hasItemFocus() const { return focus_ >= 0; }
    std::function<void(bool forward)> onFocusLeave;
    /** Asks the host for its parameter context menu at a point (right-click on a control). */
    std::function<void(uint32_t paramId, VSTGUI::CPoint where)> onContextMenu;

private:
    enum class Kind { Knob, Key, Selector };
    struct Ctl {
        uint32_t id = 0;
        Kind kind = Kind::Knob;
        VSTGUI::CRect hit, readout;   // readout empty: none
        VSTGUI::CPoint c;
        double d = 0;
        int value = 0;                // keys and selectors: the step this key sets
        bool onPlate = false, enabled = true;
    };
    void layout();
    double norm(uint32_t id) const;
    void beginGesture(uint32_t id);
    void performGesture(uint32_t id, double v);
    void endGesture();
    void edit(uint32_t id, double v);   // one gesture
    int hitTest(VSTGUI::CPoint p) const;
    bool usable(const Ctl& c) const;
    void nudge(int idx, double amount);   // keyboard / wheel step of the normalised range (stepped: one step)
    void setDefault(int idx);
    void startTyping(int idx);
    void commitTyping();
    std::string displayText(const Ctl& c) const;
    double plateOffset() const;
    bool plateInteractive() const;
    bool bipolar(uint32_t id) const;
    VSTGUI::SharedPointer<VSTGUI::CBitmap> loadImage(const char* name);

    // live parts
    void drawPointer(VSTGUI::CDrawContext* ctx, const Ctl& c, double dy, bool live);
    void drawLamp(VSTGUI::CDrawContext* ctx, const VSTGUI::CRect& key, bool on, double dy = 0);
    void drawDigits(VSTGUI::CDrawContext* ctx, const std::string& s, VSTGUI::CRect box, double size, double alpha = 1.0, int align = 1);
    void drawTiming(VSTGUI::CDrawContext* ctx);
    void drawFocus(VSTGUI::CDrawContext* ctx, const Ctl& c, double dy);

    Controller* ctrl_;
    std::vector<Ctl> ctls_;
    int focus_ = -1, drag_ = -1, typing_ = -1;
    std::string typed_;
    VSTGUI::CPoint dragStart_;
    double dragStartV_ = 0;
    bool dragMoved_ = false, detentHeld_ = false;
    uint32_t gestureId_ = 0;
    bool inGesture_ = false;
    double wheelLastMs_ = -1;   // a wheel burst is one gesture; it ends 400 ms after the last notch
    std::array<double, kNumParams> shown_{};
    nnv::Telemetry tele_{};
    bool haveTele_ = false;
    VSTGUI::SharedPointer<VSTGUI::CBitmap> faceSingle_, faceDual_, plates_[5];
    // plate exchange animation (§13.2)
    enum class Anim { Seated, LatchDown, Out, In, LatchUp };
    Anim anim_ = Anim::Seated;
    int plateCart_ = 0;
    double animT0_ = 0, fromY_ = 0;
    bool reducedMotion_ = false;
    double nowMs() const;
    std::chrono::steady_clock::time_point epoch_ = std::chrono::steady_clock::now();
};

} // namespace nnv::vst
