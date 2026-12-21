// NINAIVU faceplate (§13): one custom-rendered VSTGUI view in a fixed 1200x560 logical grid.
// The delay panel is static; only the clipped cartridge plate moves. Visual state never drives DSP.
#pragma once
#include "vstgui/lib/cview.h"
#include "vstgui/lib/cvstguitimer.h"
#include <ninaivu/engine.hpp>
#include <ninaivu/params.hpp>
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
    bool reducedMotion() const { return reducedMotion_; }
    std::function<void(int)> onScaleStep; // -1 / +1, handled by the editor (host resize)
    // Called by the editor's timer: polls parameters/telemetry, advances animation. Returns true if animating.
    bool tick();

private:
    enum class Kind { Knob, Key, Toggle, Selector, ScaleBtn, MotionBtn };
    struct Ctl {
        uint32_t id = 0;
        Kind kind = Kind::Knob;
        VSTGUI::CRect hit, readout;
        VSTGUI::CPoint c;
        double d = 0;
        int value = 0;   // for keys / selectors: index this control sets
        std::string label;
        bool onPlate = false, enabled = true;
    };
    void layout();
    double norm(uint32_t id) const;
    void edit(uint32_t id, double v);           // begin/perform/end in one gesture
    void beginGesture(uint32_t id);
    void performGesture(uint32_t id, double v);
    void endGesture();
    int hitTest(VSTGUI::CPoint p) const;
    void stepControl(int idx, double dir, bool fine);
    void setDefault(int idx);
    void startTyping(int idx);
    void commitTyping();
    std::string valueText(const Ctl& c) const;
    double plateOffset() const;
    bool plateInteractive() const;

    // drawing
    void drawChassis(VSTGUI::CDrawContext* ctx);
    void drawHeader(VSTGUI::CDrawContext* ctx);
    void drawDelayPanel(VSTGUI::CDrawContext* ctx);
    void drawTimingDisplay(VSTGUI::CDrawContext* ctx);
    void drawSlot(VSTGUI::CDrawContext* ctx);
    void drawPlate(VSTGUI::CDrawContext* ctx, int cart, double dy);
    void drawKnob(VSTGUI::CDrawContext* ctx, const Ctl& c, bool focused, VSTGUI::CColor accent);
    void drawKey(VSTGUI::CDrawContext* ctx, const Ctl& c, bool on, bool focused, VSTGUI::CColor accent);
    void drawReadout(VSTGUI::CDrawContext* ctx, const Ctl& c, bool focused);
    void drawText(VSTGUI::CDrawContext* ctx, const std::string& s, VSTGUI::CRect r, double size, VSTGUI::CColor col,
                  int align = 1, bool bold = false);

    Controller* ctrl_;
    std::vector<Ctl> ctls_;
    int focus_ = -1, drag_ = -1, typing_ = -1;
    std::string typed_;
    double dragStartY_ = 0, dragStartV_ = 0;
    uint32_t gestureId_ = 0;
    bool inGesture_ = false;
    // display cache for change detection
    std::array<double, kNumParams> shown_{};
    nnv::Telemetry tele_{};
    bool haveTele_ = false;
    // plate exchange animation (§13.2)
    enum class Anim { Seated, LatchDown, Out, In, LatchUp };
    Anim anim_ = Anim::Seated;
    int plateCart_ = 0;   // plate currently drawn
    double animT0_ = 0, fromY_ = 0;
    bool reducedMotion_ = false;
    double nowMs() const;
    std::chrono::steady_clock::time_point epoch_ = std::chrono::steady_clock::now();
};

} // namespace nnv::vst
