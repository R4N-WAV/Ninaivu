// NINAIVU faceplate, v0.2.0 "Matchbox" (4 UI KIT 1.5.x). The face, its print, every knob position, the lit keys, the
// cartridges and the meter are renders of one scene (ui/studio, rig L1); this view only puts them together and moves
// them. Nothing is typed on the face: the one thing drawn as text is a transient value tag (hover, drag, focus, entry).
// Controls behave per CONTROL_BEHAVIOUR_SPEC 1.0.1. The top bar zone (40 px) belongs to the 4 top bar.
#pragma once
#include "vstgui/lib/cbitmap.h"
#include "vstgui/lib/cview.h"
#include "entry_edit.h"
#include "generated/NinaivuLayout.h"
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
    static constexpr double kW = nnv::layout::kWidth, kH = nnv::layout::kHeight;
    explicit Faceplate(Controller* c);
    ~Faceplate() override;

    void draw(VSTGUI::CDrawContext* ctx) override;
    void onMouseDownEvent(VSTGUI::MouseDownEvent& e) override;
    void onMouseMoveEvent(VSTGUI::MouseMoveEvent& e) override;
    void onMouseUpEvent(VSTGUI::MouseUpEvent& e) override;
    void onMouseCancelEvent(VSTGUI::MouseCancelEvent& e) override;
    void onMouseExitEvent(VSTGUI::MouseExitEvent& e) override;
    void onMouseWheelEvent(VSTGUI::MouseWheelEvent& e) override;
    void onKeyboardEvent(VSTGUI::KeyboardEvent& e) override;
    bool removed(VSTGUI::CView* parent) override;
    void looseFocus() override;
    bool typing() const { return typing_ >= 0; }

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
    /** Asks the host for its parameter context menu at a point (Shift+right-click on a control, right-click on a key). */
    std::function<void(uint32_t paramId, VSTGUI::CPoint where)> onContextMenu;

private:
    // Division: a seven-stop knob plus a T / straight / D row (Modifier) that share one 21-step parameter
    enum class Kind { Knob, Division, Fader, Meter, Key, Selector, Modifier, Power };
    struct Ctl {
        uint32_t id = 0;
        Kind kind = Kind::Knob;
        int art = 0;                  // layout::Type
        VSTGUI::CRect hit;            // the control
        VSTGUI::CRect label;          // its printed name: double-click types a value
        VSTGUI::CPoint c;
        double d = 0;
        int value = 0;                // keys, selectors, modifiers: the step this key sets
        int slot = 0;                 // cartridge controls: 0..2
        int key = -1;                 // index in layout::kKeys
        bool onCart = false, enabled = true;
    };
    void layout();
    double norm(uint32_t id) const;
    int step(uint32_t id) const;
    bool turns(const Ctl& c) const { return c.kind <= Kind::Meter; }
    double position(const Ctl& c) const;        // 0..1 along the control's travel
    bool lit(const Ctl& c) const;
    void beginGesture(uint32_t id);
    void performGesture(uint32_t id, double v);
    void endGesture();
    void edit(uint32_t id, double v);           // one gesture
    void press(int idx);                        // keys, selectors, modifiers, power
    void insertCartridge(int cart);
    void stepDivision(uint32_t id, int stops);
    int hitTest(VSTGUI::CPoint p, bool* onLabel = nullptr) const;
    bool usable(const Ctl& c) const;
    void nudge(int idx, double amount);         // keyboard / wheel step of the normalised range (stepped: one step)
    void setDefault(int idx);
    void startTyping(int idx);
    // Why an entry ends. Enter and Tab accept what is shown; a click elsewhere only what needs no second look.
    enum class Commit { Enter, Blur };
    bool commitTyping(Commit how);              // false: still open, with a message
    void cancelTyping();
    bool typeKey(VSTGUI::KeyboardEvent& e);
    std::string typingHelp() const;
    std::string valueText(const Ctl& c) const;
    std::string helpText(const Ctl& c) const;
    double cartOffset() const;
    bool cartInteractive() const;
    int cartTarget() const;                     // -1: nothing in the slot
    bool bipolar(uint32_t id) const;
    void invalidCtl(int idx);
    void updateTag();
    VSTGUI::CRect tagRect(int idx) const;

    // live layers
    void cell(VSTGUI::CDrawContext* ctx, const char* sheet, int col, int row, double size, double anchor, VSTGUI::CPoint at, double turnDeg, float alpha = 1.f);
    void drawTurning(VSTGUI::CDrawContext* ctx, const Ctl& c, double dx, float alpha);
    void drawMeter(VSTGUI::CDrawContext* ctx, double dx);
    void drawFocus(VSTGUI::CDrawContext* ctx, const Ctl& c, double dx);
    void drawTag(VSTGUI::CDrawContext* ctx);

    Controller* ctrl_;
    std::vector<Ctl> ctls_;
    int focus_ = -1, drag_ = -1, typing_ = -1, hover_ = -1, tag_ = -1;
    double hoverSince_ = 0;
    VSTGUI::CRect tagShown_;
    std::string tagText_, tagHelp_, tagShownText_;
    EntryEdit edit_;
    uint32_t typingId_ = 0;         // the parameter, not a position in ctls_: the panel may change around it
    std::string typedFrom_;         // what the control showed when the entry opened
    double typedFromNorm_ = 0;      // and its exact value
    bool typedBad_ = false, typedConflict_ = false;
    unsigned typedState_ = 0;       // Controller::stateSerial at that moment
    VSTGUI::CPoint dragStart_;
    double dragPx_ = 0;             // accumulated pixels (stepped drag, detent)
    bool dragMoved_ = false, detentHeld_ = false;
    uint32_t gestureId_ = 0;
    bool inGesture_ = false;
    double wheelLastMs_ = -1;       // a wheel burst is one gesture; it ends 400 ms after the last notch
    std::array<double, kNumParams> shown_{};
    nnv::Telemetry tele_{};
    bool haveTele_ = false;
    // the meter's paper, bent to the note it shows
    VSTGUI::SharedPointer<VSTGUI::CBitmap> meter_;
    double meterFor_ = -1;
    // the cartridge in the slot: pulled out through the open side, the next one pushed in behind the lock bar
    enum class Anim { Empty, Seated, Out, In };
    Anim anim_ = Anim::Empty;
    int cart_ = 0;
    double animT0_ = 0, fromX_ = 0;
    bool reducedMotion_ = false;
    double nowMs() const;
    std::chrono::steady_clock::time_point epoch_ = std::chrono::steady_clock::now();
};

} // namespace nnv::vst
