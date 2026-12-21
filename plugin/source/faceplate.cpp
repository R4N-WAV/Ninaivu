#include "faceplate.h"
#include "controller.h"
#include "format.h"
#include "four/four_views.h"
#include "four/generated/ControlTokens.h"
#include "generated/NinaivuLayout.h"
#include "vstgui/lib/cdrawcontext.h"
#include "vstgui/lib/cframe.h"
#include "vstgui/lib/cgradient.h"
#include "vstgui/lib/cgraphicspath.h"
#include "vstgui/lib/cgraphicstransform.h"
#include "vstgui/lib/events.h"
#include "vstgui/lib/platform/platformfactory.h"
#include "vstgui/lib/platform/iplatformbitmap.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

using namespace VSTGUI;
namespace CT = four::ui::controls;

namespace nnv::vst {

namespace {
namespace L = nnv::layout;
const CColor kInk(244, 231, 200);       // the face's print ink (ui/layout.py INK)
const CColor kLamp(0xFF, 0xB3, 0x41);   // RENDERING_GUIDE §6: one amber family, lamp #FFB341
const CColor kDigits(0xFF, 0xB3, 0x41);
constexpr double kPi = 3.14159265358979323846;
const CRect kPlateWin(L::kPlate[0], L::kPlate[1], L::kPlate[0] + L::kPlate[2], L::kPlate[1] + L::kPlate[3]);
const double kTravel = L::kPlate[3] + 8.0;
CColor withAlpha(CColor c, double a) { c.alpha = static_cast<uint8_t>(std::clamp(a, 0.0, 1.0) * 255); return c; }
CRect centered(CPoint c, double w, double h) { return CRect(c.x - w / 2, c.y - h / 2, c.x + w / 2, c.y + h / 2); }
double easeIn(double t) { return t * t * t; }
double easeOut(double t) { return 1.0 - (1.0 - t) * (1.0 - t) * (1.0 - t); }
CRect rect(double x, double y, double w, double h) { return CRect(x, y, x + w, y + h); }

// a true minus sign in displayed values (CONTROL_BEHAVIOUR_SPEC §4)
std::string withTrueMinus(const std::string& s) {
    std::string o;
    for (size_t i = 0; i < s.size(); ++i) {
        const bool minus = s[i] == '-' && i + 1 < s.size() && (std::isdigit(static_cast<unsigned char>(s[i + 1])) || s[i + 1] == '.') &&
                           (i == 0 || s[i - 1] == ' ');
        o += minus ? std::string("\xE2\x88\x92") : std::string(1, s[i]);
    }
    return o;
}
} // namespace

Faceplate::Faceplate(Controller* c) : CView(CRect(0, 0, kW, kH)), ctrl_(c) {
    setWantsFocus(true);
    plateCart_ = stepIndex(desc(paramIndex(kCartridge)), norm(kCartridge));
    for (int i = 0; i < kNumParams; ++i) shown_[static_cast<size_t>(i)] = norm(desc(i).id);
    faceSingle_ = loadImage("face_single");
    faceDual_ = loadImage("face_dual");
    for (int i = 0; i < 5; ++i) plates_[i] = loadImage(("plate_" + std::to_string(i)).c_str());
    layout();
}
Faceplate::~Faceplate() = default;

SharedPointer<CBitmap> Faceplate::loadImage(const char* name) {
    // 1x and 2x renders (RENDERING_GUIDE: delivered at 1x and 2x); VSTGUI picks by the context's scale
    auto bmp = makeOwned<CBitmap>(CResourceDescription((std::string(name) + ".png").c_str()));
    if (!bmp->getPlatformBitmap()) return nullptr;
    if (auto hi = getPlatformFactory().createBitmap(CResourceDescription((std::string(name) + "_2x.png").c_str()))) {
        hi->setScaleFactor(2.0);
        bmp->addBitmap(hi);
    }
    return bmp;
}

double Faceplate::nowMs() const {
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - epoch_).count();
}
double Faceplate::norm(uint32_t id) const { return ctrl_ ? ctrl_->getParamNormalized(id) : 0.0; }

bool Faceplate::bipolar(uint32_t id) const {
    const auto& d = desc(paramIndex(id));
    return d.domain == Domain::Continuous && d.lo < 0 && d.hi > 0 && std::abs(defaultNormalized(d) - 0.5) < 1e-9;
}

// ------------------------------------------------------------------------------------------------ edits
void Faceplate::beginGesture(uint32_t id) {
    if (inGesture_) endGesture();
    gestureId_ = id;
    inGesture_ = true;
    ctrl_->beginEdit(id);
}
void Faceplate::performGesture(uint32_t id, double v) {
    v = std::clamp(v, 0.0, 1.0);
    ctrl_->setParamNormalized(id, v);
    ctrl_->performEdit(id, v);
    invalid();
}
void Faceplate::endGesture() {
    if (inGesture_) ctrl_->endEdit(gestureId_);
    inGesture_ = false;
    wheelLastMs_ = -1;
}
void Faceplate::edit(uint32_t id, double v) {
    beginGesture(id);
    performGesture(id, v);
    endGesture();
}

// ------------------------------------------------------------------------------------------------ layout
void Faceplate::layout() {
    ctls_.clear();
    const int mode = stepIndex(desc(paramIndex(kMode)), norm(kMode));
    const bool sync = stepIndex(desc(paramIndex(kTimeSource)), norm(kTimeSource)) == 1;
    auto knob = [&](const L::Knob& k, uint32_t id, bool plate = false, bool enabled = true) {
        Ctl c;
        c.id = id;
        c.kind = Kind::Knob;
        c.c = CPoint(k.cx, k.cy);
        c.d = k.d;
        c.hit = centered(c.c, k.d + 8, k.d + 8);
        if (k.rw > 0) c.readout = rect(k.rx, k.ry, k.rw, k.rh);
        c.onPlate = plate;
        c.enabled = enabled;
        ctls_.push_back(c);
    };
    // visual order: left to right, top to bottom (CONTROL_BEHAVIOUR_SPEC §5)
    for (auto& k : L::kKeys) {
        if (k.param == kCartridge || k.y > 400) continue;
        Ctl c;
        c.id = k.param; c.kind = Kind::Key; c.value = k.value;
        c.hit = rect(k.x, k.y, k.w, k.h); c.c = c.hit.getCenter();
        ctls_.push_back(c);
    }
    for (auto& k : L::kKeys) {
        if (k.param != kCartridge) continue;
        Ctl c;
        c.id = k.param; c.kind = Kind::Selector; c.value = k.value;
        c.hit = rect(k.x, k.y, k.w, k.h); c.c = c.hit.getCenter();
        ctls_.push_back(c);
    }
    knob(L::kKnobs[0], kNudge, false, sync);
    if (mode == 1) {
        knob(L::kTimeDual[0], sync ? kDivisionL : kTimeL);
        knob(L::kTimeDual[1], sync ? kDivisionR : kTimeR);
    } else {
        knob(L::kTimeSingle[0], sync ? kDivisionL : kTimeL);
    }
    knob(L::kKnobs[1], kFeedback);
    knob(L::kKnobs[2], kMix);
    const auto& ids = L::kCartParams[plateCart_];
    for (int i = 0; i < 3; ++i) {
        const L::Knob k{ids[i], L::kPlateKnobs[i][0], L::kPlateKnobs[i][1], L::kPlateKnobD,
                        L::kPlateReadouts[i][0], L::kPlateReadouts[i][1], L::kPlateReadouts[i][2], L::kPlateReadouts[i][3]};
        knob(k, ids[i], true);
    }
    for (int i = 3; i < 8; ++i) knob(L::kKnobs[i], L::kKnobs[i].param);
    for (auto& k : L::kKeys) {
        if (k.param != kProcessorOn) continue;
        Ctl c;
        c.id = k.param; c.kind = Kind::Key; c.value = k.value;
        c.hit = rect(k.x, k.y, k.w, k.h); c.c = c.hit.getCenter();
        ctls_.push_back(c);
    }
    knob(L::kKnobs[8], kAmount);
    for (auto& k : L::kKeys) {
        if (k.param != kRoute) continue;
        Ctl c;
        c.id = k.param; c.kind = Kind::Key; c.value = k.value;
        c.hit = rect(k.x, k.y, k.w, k.h); c.c = c.hit.getCenter();
        ctls_.push_back(c);
    }
    if (focus_ >= static_cast<int>(ctls_.size())) focus_ = -1;
}

bool Faceplate::plateInteractive() const {
    return anim_ == Anim::Seated && plateCart_ == stepIndex(desc(paramIndex(kCartridge)), norm(kCartridge));
}
bool Faceplate::usable(const Ctl& c) const {
    if (!c.enabled) return false;
    if (c.onPlate) return plateInteractive() && norm(kProcessorOn) >= 0.5;
    return true;
}

int Faceplate::hitTest(CPoint p) const {
    for (size_t i = 0; i < ctls_.size(); ++i) {
        const Ctl& c = ctls_[i];
        if (c.onPlate && !plateInteractive()) continue;
        const bool inKnob = c.kind == Kind::Knob && (p.x - c.c.x) * (p.x - c.c.x) + (p.y - c.c.y) * (p.y - c.c.y) <= (c.d / 2 + 4) * (c.d / 2 + 4);
        if ((c.kind != Kind::Knob && c.hit.pointInside(p)) || inKnob || (!c.readout.isEmpty() && c.readout.pointInside(p)))
            return static_cast<int>(i);
    }
    return -1;
}

std::string Faceplate::displayText(const Ctl& c) const {
    return withTrueMinus(formatNormalized(desc(paramIndex(c.id)), norm(c.id)));
}

// ------------------------------------------------------------------------------------------------ input
void Faceplate::onMouseDownEvent(MouseDownEvent& e) {
    const int i = hitTest(e.mousePosition);
    if (typing_ >= 0 && i != typing_) commitTyping();   // a click outside accepts the typed value
    if (i < 0) { e.consumed = true; return; }
    Ctl& c = ctls_[static_cast<size_t>(i)];
    if (e.buttonState.isRight()) {   // the host's parameter menu, always (§1)
        if (onContextMenu) onContextMenu(c.id, e.mousePosition);
        e.consumed = true;
        return;
    }
    if (getFrame()) getFrame()->setFocusView(this);
    focus_ = -1;   // the focus ring is for keyboard use
    if (!usable(c)) { e.consumed = true; invalid(); return; }
    const auto& d = desc(paramIndex(c.id));
    const bool ctrl = e.modifiers.has(ModifierKey::Control) || e.modifiers.has(ModifierKey::Super);
    if (c.kind == Kind::Knob) {
        const bool onReadout = !c.readout.isEmpty() && c.readout.pointInside(e.mousePosition);
        if (e.clickCount >= 2 && onReadout) startTyping(i);            // double-click the readout: typed entry
        else if (e.clickCount >= 2 || ctrl) setDefault(i);              // double-click the knob or Ctrl+click: default
        else {
            drag_ = i;
            dragStart_ = e.mousePosition;
            dragStartV_ = 0;   // accumulated pixels (stepped drag, detent)
            dragMoved_ = false;
            detentHeld_ = false;
            beginGesture(c.id);
            (void)d;
        }
    } else {
        edit(c.id, static_cast<double>(c.value) / d.steps);   // a key: the click is the action
        layout();
    }
    invalid();
    e.consumed = true;
}

void Faceplate::onMouseMoveEvent(MouseMoveEvent& e) {
    if (drag_ < 0) return;
    const Ctl& c = ctls_[static_cast<size_t>(drag_)];
    const auto& d = desc(paramIndex(c.id));
    const double dpx = (e.mousePosition.x - dragStart_.x) - (e.mousePosition.y - dragStart_.y);   // up or right increases
    dragStart_ = e.mousePosition;
    if (dpx == 0) { e.consumed = true; return; }
    dragMoved_ = true;
    const bool shift = e.modifiers.has(ModifierKey::Shift);
    if (isDiscrete(d)) {
        // stepped: one step per 24 px of drag (§2)
        dragStartV_ += dpx;   // accumulated pixels
        const int stepsMoved = static_cast<int>(dragStartV_ / CT::kSteppedDragPxPerStep);
        if (stepsMoved != 0) {
            dragStartV_ -= stepsMoved * CT::kSteppedDragPxPerStep;
            performGesture(c.id, std::clamp(norm(c.id) + static_cast<double>(stepsMoved) / d.steps, 0.0, 1.0));
        }
        e.consumed = true;
        return;
    }
    const double cur = norm(c.id);
    double n = cur + dpx * (shift ? CT::kFineFactor : 1.0) / CT::kDragFullTravelPx;
    if (bipolar(c.id) && !shift) {   // the detent holds the default for 6 px of travel
        const double dn = defaultNormalized(d);
        const bool crossing = (cur - dn) * (n - dn) <= 0 && cur != n;
        if (crossing && !detentHeld_) { detentHeld_ = true; n = dn; dragStartV_ = 0; }
        else if (detentHeld_) {
            dragStartV_ += dpx;
            if (std::abs(dragStartV_) < CT::kDetentWidthPx) n = dn;
            else {
                detentHeld_ = false;
                n = dn + (dragStartV_ > 0 ? 1 : -1) * (std::abs(dragStartV_) - CT::kDetentWidthPx) / CT::kDragFullTravelPx;
            }
        }
    }
    performGesture(c.id, n);
    e.consumed = true;
}

void Faceplate::onMouseUpEvent(MouseUpEvent& e) {
    if (drag_ >= 0) {
        const Ctl& c = ctls_[static_cast<size_t>(drag_)];
        const auto& d = desc(paramIndex(c.id));
        if (!dragMoved_ && isDiscrete(d)) {   // a stepped control: click = next step, Shift+click = previous (§2)
            const double step = 1.0 / d.steps;
            double v = norm(c.id) + (e.modifiers.has(ModifierKey::Shift) ? -step : step);
            if (v > 1.0 + 1e-9) v = 0.0;
            if (v < -1e-9) v = 1.0;
            performGesture(c.id, v);
        }
        endGesture();
        drag_ = -1;
    }
    e.consumed = true;
}
void Faceplate::onMouseCancelEvent(MouseCancelEvent& e) {
    if (drag_ >= 0) { endGesture(); drag_ = -1; }   // capture loss ends the gesture
    e.consumed = true;
}

void Faceplate::onMouseWheelEvent(MouseWheelEvent& e) {
    const int i = hitTest(e.mousePosition);
    if (i < 0) return;
    const Ctl& c = ctls_[static_cast<size_t>(i)];
    if (c.kind != Kind::Knob || !usable(c) || e.deltaY == 0) { e.consumed = true; return; }
    const auto& d = desc(paramIndex(c.id));
    // one gesture per wheel burst (ends 400 ms after the last notch, in tick())
    if (!inGesture_ || gestureId_ != c.id || wheelLastMs_ < 0) beginGesture(c.id);
    wheelLastMs_ = nowMs();
    const double dir = e.deltaY > 0 ? 1.0 : -1.0;
    const double step = isDiscrete(d) ? 1.0 / d.steps : (e.modifiers.has(ModifierKey::Shift) ? CT::kWheelFinePerNotch : CT::kWheelPerNotch);
    performGesture(c.id, norm(c.id) + dir * step);
    e.consumed = true;
}

void Faceplate::nudge(int idx, double amount) {
    Ctl& c = ctls_[static_cast<size_t>(idx)];
    if (!usable(c)) return;
    const auto& d = desc(paramIndex(c.id));
    double v = norm(c.id);
    if (c.kind == Kind::Knob) v += isDiscrete(d) ? (amount > 0 ? 1.0 : -1.0) / d.steps : amount;
    else v = static_cast<double>(c.value) / d.steps;
    edit(c.id, std::clamp(v, 0.0, 1.0));   // one gesture per key press
    if (c.id == kMode || c.id == kTimeSource || c.id == kCartridge) layout();
}

void Faceplate::setDefault(int idx) {
    const Ctl& c = ctls_[static_cast<size_t>(idx)];
    if (c.id) edit(c.id, defaultNormalized(desc(paramIndex(c.id))));
}

void Faceplate::startTyping(int idx) {
    typing_ = idx;
    typed_.clear();
    invalid();
}
void Faceplate::commitTyping() {
    if (typing_ < 0) return;
    const Ctl& c = ctls_[static_cast<size_t>(typing_)];
    double v;
    if (!typed_.empty() && parseText(desc(paramIndex(c.id)), typed_, v)) edit(c.id, v);   // clamped visibly
    typing_ = -1;
    typed_.clear();
    invalid();
}

void Faceplate::focusFirst(bool fromEnd) {
    const int n = static_cast<int>(ctls_.size());
    focus_ = -1;
    for (int k = 0; k < n; ++k) {
        const int i = fromEnd ? n - 1 - k : k;
        if (usable(ctls_[static_cast<size_t>(i)])) { focus_ = i; break; }
    }
    invalid();
}
void Faceplate::clearFocus() { focus_ = -1; invalid(); }

void Faceplate::onKeyboardEvent(KeyboardEvent& e) {
    if (e.type != EventType::KeyDown) return;
    const bool shift = e.modifiers.has(ModifierKey::Shift);
    if (typing_ >= 0) {
        if (e.virt == VirtualKey::Return || e.virt == VirtualKey::Enter) commitTyping();
        else if (e.virt == VirtualKey::Escape) { typing_ = -1; typed_.clear(); }   // cancel
        else if (e.virt == VirtualKey::Back) { if (!typed_.empty()) typed_.pop_back(); }
        else if (e.virt == VirtualKey::Space) typed_ += ' ';
        else if (e.character >= 32 && e.character < 127 && typed_.size() < 24) typed_ += static_cast<char>(e.character);
        invalid();
        e.consumed = true;
        return;
    }
    if (focus_ < 0) {
        if (e.virt != VirtualKey::Tab) return;
        focusFirst(shift);
        e.consumed = true;
        return;
    }
    const int n = static_cast<int>(ctls_.size());
    const Ctl& fc = ctls_[static_cast<size_t>(focus_)];
    switch (e.virt) {
    case VirtualKey::Tab: {
        int i = focus_;
        for (;;) {
            i += shift ? -1 : 1;
            if (i < 0 || i >= n) { focus_ = -1; invalid(); if (onFocusLeave) onFocusLeave(!shift); e.consumed = true; return; }
            if (usable(ctls_[static_cast<size_t>(i)])) break;
        }
        focus_ = i;
        break;
    }
    case VirtualKey::Right: case VirtualKey::Up: nudge(focus_, shift ? CT::kKeyFineStep : CT::kKeyStep); break;
    case VirtualKey::Left: case VirtualKey::Down: nudge(focus_, -(shift ? CT::kKeyFineStep : CT::kKeyStep)); break;
    case VirtualKey::PageUp: nudge(focus_, CT::kKeyPageStep); break;
    case VirtualKey::PageDown: nudge(focus_, -CT::kKeyPageStep); break;
    case VirtualKey::Home: case VirtualKey::Delete: case VirtualKey::Back: setDefault(focus_); break;
    case VirtualKey::Return: case VirtualKey::Enter:
        if (fc.kind == Kind::Knob) startTyping(focus_);
        else nudge(focus_, 0);
        break;
    case VirtualKey::Space: if (fc.kind != Kind::Knob) nudge(focus_, 0); break;
    case VirtualKey::Escape: focus_ = -1; break;
    default: return;
    }
    invalid();
    e.consumed = true;
}

bool Faceplate::removed(CView* parent) {
    endGesture();
    return CView::removed(parent);
}

// ------------------------------------------------------------------------------------------------ animation
double Faceplate::plateOffset() const {
    const double t = nowMs() - animT0_;
    switch (anim_) {
    case Anim::Out: return fromY_ + (kTravel - fromY_) * easeIn(std::clamp(t / 95.0, 0.0, 1.0));
    case Anim::In: return -kTravel * (1.0 - easeOut(std::clamp(t / 120.0, 0.0, 1.0)));
    default: return 0.0;
    }
}

bool Faceplate::tick() {
    bool changed = false, relayout = false;
    for (int i = 0; i < kNumParams; ++i) {
        const double v = norm(desc(i).id);
        if (v != shown_[static_cast<size_t>(i)]) {
            shown_[static_cast<size_t>(i)] = v;
            changed = true;
            const auto id = desc(i).id;
            if (id == kMode || id == kTimeSource) relayout = true;
        }
    }
    // the end of a wheel burst closes its gesture
    if (inGesture_ && wheelLastMs_ > 0 && drag_ < 0 && nowMs() - wheelLastMs_ >= CT::kWheelGestureIdleMs) endGesture();
    nnv::Telemetry t;
    const bool have = ctrl_ && ctrl_->telemetry(t);
    if (have && (std::memcmp(&t, &tele_, sizeof t) != 0 || !haveTele_)) {
        tele_ = t;
        haveTele_ = true;
        invalidRect(rect(L::kTiming[0] - 4, L::kTiming[1] - 4, L::kTiming[2] + 8, L::kTiming[3] + 8));
    }
    // plate exchange: the newest target wins; a pending plate is replaced from its current pose
    const int target = stepIndex(desc(paramIndex(kCartridge)), norm(kCartridge));
    const double now = nowMs();
    const Anim before = anim_;
    if (reducedMotion_ && (anim_ != Anim::Seated || plateCart_ != target)) {
        anim_ = Anim::Seated;
        plateCart_ = target;
        relayout = true;
    }
    switch (anim_) {
    case Anim::Seated: if (plateCart_ != target) { anim_ = Anim::LatchDown; animT0_ = now; } break;
    case Anim::LatchDown: if (now - animT0_ >= 35) { anim_ = Anim::Out; animT0_ = now; fromY_ = 0; } break;
    case Anim::Out: if (now - animT0_ >= 95) { plateCart_ = target; relayout = true; anim_ = Anim::In; animT0_ = now; } break;
    case Anim::In:
        if (plateCart_ != target) { fromY_ = plateOffset(); anim_ = Anim::Out; animT0_ = now; }
        else if (now - animT0_ >= 120) { anim_ = Anim::LatchUp; animT0_ = now; }
        break;
    case Anim::LatchUp:
        if (plateCart_ != target) { anim_ = Anim::LatchDown; animT0_ = now; }
        else if (now - animT0_ >= 40) anim_ = Anim::Seated;
        break;
    }
    if (relayout) layout();
    const bool animating = anim_ != Anim::Seated;
    if (animating || relayout || anim_ != before) invalidRect(CRect(720, 88, 1152, 512));
    if (changed || relayout) invalid();
    return animating;
}

// ------------------------------------------------------------------------------------------------ drawing
void Faceplate::drawStatic(CDrawContext* ctx) {
    const int mode = stepIndex(desc(paramIndex(kMode)), norm(kMode));
    CBitmap* face = mode == 1 ? faceDual_.get() : faceSingle_.get();
    if (face) ctx->drawBitmap(face, CRect(0, 0, kW, kH));
    else {
        ctx->setFillColor(CColor(57, 56, 54));
        ctx->drawRect(CRect(0, 0, kW, kH), kDrawFilled);
    }
}

void Faceplate::drawPointer(CDrawContext* ctx, const Ctl& c, double dy, bool live) {
    // the painted pointer (live part): cream paint on the dark skirt, a fine dark line across the spun top;
    // its shadow falls 1 px to the lower right (RENDERING_GUIDE §8)
    const double r = c.d / 2, rt = r * 0.78;
    const double u = norm(c.id);
    const double a = (-L::kTickSweepDeg / 2 + L::kTickSweepDeg * u) * kPi / 180.0;
    const double sx = std::sin(a), sy = -std::cos(a);
    const CPoint o(c.c.x, c.c.y + dy);
    const double alpha = live ? 1.0 : 0.38;
    auto line = [&](double r0, double r1, double w, CColor col, double ox, double oy) {
        ctx->setLineWidth(w);
        ctx->setLineStyle(CLineStyle(CLineStyle::kLineCapRound));
        ctx->setFrameColor(col);
        ctx->drawLine(CPoint(o.x + r0 * sx + ox, o.y + r0 * sy + oy), CPoint(o.x + r1 * sx + ox, o.y + r1 * sy + oy));
    };
    const double w = std::max(2.0, c.d / 30.0);
    line(rt + 1.5, r - 2.0, w, withAlpha(CColor(0, 0, 0), 0.45 * alpha), 1, 1);
    line(rt + 1.5, r - 2.0, w, withAlpha(kInk, alpha), 0, 0);
    line(rt * 0.30, rt * 0.90, std::max(1.2, c.d / 64.0), withAlpha(CColor(16, 16, 18), 0.75 * alpha), 0, 0);
    ctx->setLineStyle(kLineSolid);
}

void Faceplate::drawLamp(CDrawContext* ctx, const CRect& k, bool on, double dy) {
    if (!on) return;   // an unlit lamp is the rendered window itself
    const double lw = std::min(24.0, k.getWidth() - 24.0);
    const CRect win(k.getCenter().x - lw / 2, k.bottom - 8 + dy, k.getCenter().x + lw / 2, k.bottom - 5 + dy);
    // light spill onto the cap: two soft falloffs (2.2 mm and 7 mm at 4 px/mm), drawn as radial gradients
    const CPoint c = win.getCenter();
    for (auto [radius, a] : {std::pair<double, double>{28.0, 0.10}, {8.8, 0.30}}) {
        auto p = owned(ctx->createGraphicsPath());
        p->addEllipse(centered(c, radius * 2 + lw, radius * 1.2));
        auto g = owned(CGradient::create(0.0, 1.0, withAlpha(kLamp, a), withAlpha(kLamp, 0.0)));
        ctx->fillRadialGradient(p, *g, c, radius + lw / 2);
    }
    auto p = owned(ctx->createGraphicsPath());
    p->addRoundRect(win, 1.0);
    ctx->setFillColor(kLamp);
    ctx->drawGraphicsPath(p, CDrawContext::kPathFilled);
    auto hl = owned(ctx->createGraphicsPath());   // the lit diffuser is brightest in its upper half
    hl->addRoundRect(CRect(win.left + 1, win.top + 0.5, win.right - 1, win.top + 1.5), 0.5);
    ctx->setFillColor(withAlpha(CColor(255, 236, 200), 0.8));
    ctx->drawGraphicsPath(hl, CDrawContext::kPathFilled);
}

void Faceplate::drawDigits(CDrawContext* ctx, const std::string& s, CRect box, double size, double alpha, int align) {
    // digits behind the display glass: IBM Plex Mono (the kit's bar mono), amber, with a faint glow
    auto t = four::ui::monoText(s, static_cast<float>(size));
    t = four::ui::ellipsised(t, static_cast<float>(box.getWidth() - 8));
    const double w = t.width();
    const double x = align == 0 ? box.left + 6 : (align == 2 ? box.right - 6 - w : box.getCenter().x - w / 2);
    const double base = t.baselineFor(static_cast<float>(box.getCenter().y));
    for (auto [ox, oy] : {std::pair<double, double>{-0.7, 0}, {0.7, 0}, {0, -0.7}, {0, 0.7}})
        four::ui::draw::text(ctx, t, x + ox, base + oy, withAlpha(kDigits, 0.16 * alpha));
    four::ui::draw::text(ctx, t, x, base, withAlpha(kDigits, alpha));
}

void Faceplate::drawTiming(CDrawContext* ctx) {
    const CRect r = rect(L::kTiming[0], L::kTiming[1], L::kTiming[2], L::kTiming[3]);
    const int mode = stepIndex(desc(paramIndex(kMode)), norm(kMode));
    const bool sync = stepIndex(desc(paramIndex(kTimeSource)), norm(kTimeSource)) == 1;
    const int rows = mode == 1 ? 2 : 1;
    for (int row = 0; row < rows; ++row) {
        const double rh = r.getHeight() / rows;
        const CRect rr(r.left, r.top + row * rh, r.right, r.top + (row + 1) * rh);
        const uint32_t idS = row == 0 ? kDivisionL : kDivisionR, idF = row == 0 ? kTimeL : kTimeR;
        std::string tag = rows == 2 ? (row == 0 ? "L " : "R ") : "";
        std::string left = tag + (sync ? formatNormalized(desc(paramIndex(idS)), norm(idS)) : "FREE");
        char target[48] = "--.-- ms";
        const double tms = row == 0 ? tele_.targetMsL : tele_.targetMsR;
        if (!sync) std::snprintf(target, sizeof target, "%.2f ms", toPhysical(desc(paramIndex(idF)), norm(idF)));
        else if (haveTele_) std::snprintf(target, sizeof target, "%.2f ms", tms);
        const double top = rows == 1 ? rr.top + 6 : rr.top + 2;
        drawDigits(ctx, left, CRect(rr.left, top, rr.left + 110, top + 24), 13, 1.0, 0);
        drawDigits(ctx, target, CRect(rr.left + 100, top, rr.right, top + 24), rows == 1 ? 19 : 15, 1.0, 2);
        if (haveTele_) {   // the actual time tick (moves while the tape bends)
            const double act = row == 0 ? tele_.actualMsL : tele_.actualMsR;
            const double rel = std::clamp((act - tms) / std::max(1.0, tms) * 4.0, -1.0, 1.0);
            const double yb = rows == 1 ? rr.top + 40 : rr.bottom - 4;
            const double x = rr.getCenter().x + 40 + 80 * rel;
            ctx->setFrameColor(withAlpha(kDigits, 0.3));
            ctx->setLineWidth(1);
            ctx->drawLine(CPoint(rr.left + 100, yb), CPoint(rr.right - 8, yb));
            ctx->setFillColor(kDigits);
            ctx->drawRect(CRect(x - 1.5, yb - 4, x + 1.5, yb + 2), kDrawFilled);
        }
    }
    std::string badge;
    if (!haveTele_) badge = "ACTUAL N/A";
    else if (tele_.tempoFallback && sync) badge = "TEMPO FALLBACK";
    else if ((tele_.limitL || tele_.limitR) && sync) badge = "LIMIT";
    if (haveTele_ && tele_.soundingCartridge == 4 && tele_.pitchMinTime) {
        char b[40];
        std::snprintf(b, sizeof b, "PITCH %.2f ms", tele_.pitchNominalMs);
        badge = b;
    }
    if (!badge.empty() && rows == 1) drawDigits(ctx, badge, CRect(r.left, r.bottom - 20, r.left + 150, r.bottom - 2), 10, 0.75, 0);
}

void Faceplate::drawFocus(CDrawContext* ctx, const Ctl& c, double dy) {
    // the bar's focus outline (CONTROL_BEHAVIOUR_SPEC §5): a second outline 2 px outside the control, ink at 70 %
    ctx->setLineWidth(1);
    ctx->setFrameColor(withAlpha(kInk, 0.7));
    if (c.kind == Kind::Knob) {
        auto p = owned(ctx->createGraphicsPath());
        p->addEllipse(centered(CPoint(c.c.x, c.c.y + dy), c.d + 4 + 1, c.d + 4 + 1));
        ctx->drawGraphicsPath(p, CDrawContext::kPathStroked);
    } else {
        auto p = owned(ctx->createGraphicsPath());
        CRect r = c.hit;
        r.extend(5, 5);
        p->addRoundRect(r, 4);
        ctx->drawGraphicsPath(p, CDrawContext::kPathStroked);
    }
}

void Faceplate::draw(CDrawContext* ctx) {
    ctx->setDrawMode(kAntiAliasing | kNonIntegralMode);
    ctx->setBitmapInterpolationQuality(BitmapInterpolationQuality::kHigh);
    drawStatic(ctx);
    const int mode = stepIndex(desc(paramIndex(kMode)), norm(kMode));
    const int src = stepIndex(desc(paramIndex(kTimeSource)), norm(kTimeSource));
    const int cart = stepIndex(desc(paramIndex(kCartridge)), norm(kCartridge));
    const bool procOn = norm(kProcessorOn) >= 0.5;
    const int route = stepIndex(desc(paramIndex(kRoute)), norm(kRoute));

    // the cartridge plate: only this clipped window moves
    {
        CRect old;
        ctx->getClipRect(old);
        ctx->setClipRect(kPlateWin);
        const double dy = plateOffset();
        if (auto* pb = plates_[plateCart_].get()) ctx->drawBitmap(pb, CRect(kPlateWin.left, kPlateWin.top + dy, kPlateWin.right, kPlateWin.bottom + dy));
        const bool live = dy == 0.0 && plateInteractive() && procOn;
        for (size_t i = 0; i < ctls_.size(); ++i) {
            const Ctl& c = ctls_[i];
            if (!c.onPlate) continue;
            drawPointer(ctx, c, dy, live);
            const bool typing = typing_ == static_cast<int>(i);
            CRect ro = c.readout;
            ro.offset(0, dy);
            drawDigits(ctx, typing ? typed_ + "_" : displayText(c), ro, 13, live ? 1.0 : 0.35);
            if (static_cast<int>(i) == focus_) drawFocus(ctx, c, dy);
        }
        ctx->setClipRect(old);
    }
    for (size_t i = 0; i < ctls_.size(); ++i) {
        const Ctl& c = ctls_[i];
        if (c.onPlate) continue;
        if (c.kind == Kind::Knob) {
            drawPointer(ctx, c, 0, c.enabled);
            if (!c.readout.isEmpty()) {
                const bool typing = typing_ == static_cast<int>(i);
                drawDigits(ctx, typing ? typed_ + "_" : displayText(c), c.readout, c.readout.getHeight() >= 24 ? 14 : 13, c.enabled ? 1.0 : 0.35);
            }
        } else {
            bool on = false;
            if (c.id == kMode) on = c.value == mode;
            else if (c.id == kTimeSource) on = c.value == src;
            else if (c.id == kCartridge) on = c.value == cart;
            else if (c.id == kProcessorOn) on = procOn;
            else if (c.id == kRoute) on = c.value == route;
            drawLamp(ctx, c.hit, on);
        }
        if (static_cast<int>(i) == focus_) drawFocus(ctx, c, 0);
    }
    drawTiming(ctx);
    setDirty(false);
}

} // namespace nnv::vst
