#include "faceplate.h"
#include "controller.h"
#include "format.h"
#include "version.h"
#include "vstgui/lib/cdrawcontext.h"
#include "vstgui/lib/cframe.h"
#include "vstgui/lib/cfont.h"
#include "vstgui/lib/cgradient.h"
#include "vstgui/lib/cgraphicspath.h"
#include "vstgui/lib/cstring.h"
#include "vstgui/lib/events.h"
#include <cmath>
#include <cstdio>

using namespace VSTGUI;

namespace nnv::vst {

namespace {
// §13.2 colour seeds (sRGB)
const CColor kEnamel(0x21, 0x1F, 0x1D), kPanel(0x39, 0x38, 0x36), kGroove(0x16, 0x17, 0x18), kEdge(0x70, 0x6D, 0x64),
    kLegend(0xF4, 0xE7, 0xC8), kAmber(0xFF, 0xBD, 0x67), kReadoutBg(0x19, 0x19, 0x15);
const CColor kAccent[5] = {CColor(0x33, 0x87, 0x8D), CColor(0xD8, 0x9F, 0x4E), CColor(0xB5, 0x5C, 0x48), CColor(0x8B, 0xA2, 0x84),
                           CColor(0xA1, 0x8C, 0xCB)};
const CRect kPlateWindow(746, 166, 1150, 431);
constexpr double kTravel = 270.0;
#ifdef _WIN32
const char* kFont = "Segoe UI";
#else
const char* kFont = "Liberation Sans";
#endif
CColor withAlpha(CColor c, double a) { c.alpha = static_cast<uint8_t>(std::clamp(a, 0.0, 1.0) * 255); return c; }
CColor mix(CColor a, CColor b, double t) {
    auto m = [&](uint8_t x, uint8_t y) { return static_cast<uint8_t>(std::lround(x + t * (y - x))); };
    return CColor(m(a.red, b.red), m(a.green, b.green), m(a.blue, b.blue), m(a.alpha, b.alpha));
}
CRect centered(CPoint c, double w, double h) { return CRect(c.x - w / 2, c.y - h / 2, c.x + w / 2, c.y + h / 2); }
double easeIn(double t) { return t * t * t; }
double easeOut(double t) { return 1.0 - (1.0 - t) * (1.0 - t) * (1.0 - t); }
} // namespace

Faceplate::Faceplate(Controller* c) : CView(CRect(0, 0, kW, kH)), ctrl_(c) {
    setWantsFocus(true);
    plateCart_ = stepIndex(desc(paramIndex(kCartridge)), norm(kCartridge));
    for (int i = 0; i < kNumParams; ++i) shown_[static_cast<size_t>(i)] = norm(desc(i).id);
    layout();
}
Faceplate::~Faceplate() = default;

double Faceplate::nowMs() const {
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - epoch_).count();
}
double Faceplate::norm(uint32_t id) const { return ctrl_ ? ctrl_->getParamNormalized(id) : 0.0; }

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
    auto knob = [&](uint32_t id, double x, double y, double d, const char* label, bool plate = false, bool enabled = true) {
        Ctl c;
        c.id = id;
        c.kind = Kind::Knob;
        c.c = CPoint(x, y);
        c.d = d;
        c.hit = centered(c.c, d + 8, d + 8);
        // values directly below the knob (big knobs tighter so the tone-row legends stay clear)
        const double gap = d >= 100 ? 0 : 3;
        c.readout = CRect(x - 55, y + d / 2 + gap, x + 55, y + d / 2 + gap + 18);
        c.label = label;
        c.onPlate = plate;
        c.enabled = enabled;
        ctls_.push_back(c);
    };
    auto key = [&](uint32_t id, CRect r, int value, const char* label, Kind k = Kind::Key) {
        Ctl c;
        c.id = id;
        c.kind = k;
        c.hit = r;
        c.c = r.getCenter();
        c.value = value;
        c.label = label;
        ctls_.push_back(c);
    };
    // header
    key(0, CRect(1010, 44, 1040, 72), -1, "-", Kind::ScaleBtn);
    key(0, CRect(1044, 44, 1074, 72), 1, "+", Kind::ScaleBtn);
    key(0, CRect(1082, 44, 1160, 72), 0, "MOTION", Kind::MotionBtn);
    // mode row (52,112)-(688,148)
    key(kMode, CRect(52, 114, 150, 146), 0, "SINGLE");
    key(kMode, CRect(156, 114, 254, 146), 1, "DUAL");
    key(kMode, CRect(260, 114, 378, 146), 2, "PING PONG");
    key(kTimeSource, CRect(470, 114, 540, 146), 0, "FREE");
    key(kTimeSource, CRect(546, 114, 616, 146), 1, "SYNC");
    key(kBypass, CRect(622, 114, 688, 146), 1, "BYPASS", Kind::Toggle);
    // time knobs
    const uint32_t tl = sync ? kDivisionL : kTimeL, tr = sync ? kDivisionR : kTimeR;
    if (mode == 1) {
        knob(tl, 105, 303, 86, "TIME L");
        knob(tr, 223, 303, 86, "TIME R");
    } else {
        knob(tl, 148, 304, 118, "TIME");
        ctls_.back().readout = CRect(214, 322, 290, 340); // right of the large Time knob, clear of the tone row
    }
    knob(kNudge, 371, 194, 52, "NUDGE", false, sync);
    ctls_.back().readout = CRect(404, 185, 476, 203);     // beside Nudge, clear of the timing display
    knob(kFeedback, 425, 300, 112, "FEEDBACK");
    knob(kMix, 592, 300, 112, "MIX");
    knob(kSaturation, 106, 437, 76, "SATURATION");
    knob(kLowCut, 237, 437, 76, "LOW CUT");
    knob(kHighCut, 368, 437, 76, "HIGH CUT");
    knob(kWidth, 499, 437, 76, "WIDTH");
    knob(kDucking, 630, 437, 76, "DUCK");
    // selection strip (744,112,408,44)
    for (int i = 0; i < 5; ++i) {
        const double w = 408.0 / 5;
        key(kCartridge, CRect(744 + i * w + 2, 114, 744 + (i + 1) * w - 2, 154), i, std::string(kCartridgeNames[static_cast<size_t>(i)]).c_str(), Kind::Selector);
    }
    // plate knobs: the bank of the plate that is drawn
    const auto& ids = kCartridgeParams[static_cast<size_t>(plateCart_)];
    const double xs[3] = {812, 948, 1084};
    for (int i = 0; i < 3; ++i) knob(ids[static_cast<size_t>(i)], xs[i], 323, 86, std::string(desc(paramIndex(ids[static_cast<size_t>(i)])).shortName).c_str(), true);
    // fixed rail
    key(kProcessorOn, CRect(756, 462, 822, 492), 1, "ON", Kind::Toggle);
    knob(kAmount, 938, 477, 54, "AMOUNT");
    ctls_.back().readout = CRect(966, 466, 1024, 488);
    key(kRoute, CRect(1028, 462, 1084, 492), 0, "POST");
    key(kRoute, CRect(1088, 462, 1144, 492), 1, "LOOP");
    if (focus_ >= static_cast<int>(ctls_.size())) focus_ = -1;
}

bool Faceplate::plateInteractive() const {
    return anim_ == Anim::Seated && plateCart_ == stepIndex(desc(paramIndex(kCartridge)), norm(kCartridge));
}

int Faceplate::hitTest(CPoint p) const {
    for (size_t i = 0; i < ctls_.size(); ++i) {
        const Ctl& c = ctls_[i];
        if (c.onPlate && !plateInteractive()) continue;
        if (c.hit.pointInside(p) || (c.kind == Kind::Knob && c.readout.pointInside(p))) return static_cast<int>(i);
    }
    return -1;
}

std::string Faceplate::valueText(const Ctl& c) const {
    if (c.id == 0) return c.label;
    return formatNormalized(desc(paramIndex(c.id)), norm(c.id));
}

// ------------------------------------------------------------------------------------------------ input
void Faceplate::onMouseDownEvent(MouseDownEvent& e) {
    const int i = hitTest(e.mousePosition);
    if (typing_ >= 0 && i != typing_) commitTyping();
    if (i < 0) { e.consumed = true; return; }
    getFrame()->setFocusView(this);
    focus_ = i;
    Ctl& c = ctls_[static_cast<size_t>(i)];
    if (!c.enabled) { e.consumed = true; invalid(); return; }
    switch (c.kind) {
    case Kind::Knob:
        if (e.clickCount >= 2) {
            if (c.readout.pointInside(e.mousePosition)) startTyping(i); // double-click readout: typed value
            else setDefault(i);                                         // double-click knob: default
        } else {
            drag_ = i;
            dragStartY_ = e.mousePosition.y;
            dragStartV_ = norm(c.id);
            beginGesture(c.id);
        }
        break;
    case Kind::Key:
    case Kind::Selector: edit(c.id, static_cast<double>(c.value) / desc(paramIndex(c.id)).steps); layout(); break;
    case Kind::Toggle: edit(c.id, norm(c.id) >= 0.5 ? 0.0 : 1.0); break;
    case Kind::ScaleBtn: if (onScaleStep) onScaleStep(c.value); break;
    case Kind::MotionBtn: reducedMotion_ = !reducedMotion_; break;
    }
    invalid();
    e.consumed = true;
}

void Faceplate::onMouseMoveEvent(MouseMoveEvent& e) {
    if (drag_ < 0) return;
    const Ctl& c = ctls_[static_cast<size_t>(drag_)];
    const bool fine = e.modifiers.has(ModifierKey::Shift);
    // 180 logical px over the full 270 degree travel; Shift for 10x fine
    double v = dragStartV_ + (dragStartY_ - e.mousePosition.y) / 180.0 * (fine ? 0.1 : 1.0);
    const auto& d = desc(paramIndex(c.id));
    if (isDiscrete(d)) v = std::round(std::clamp(v, 0.0, 1.0) * d.steps) / d.steps;
    performGesture(c.id, v);
    e.consumed = true;
}

void Faceplate::onMouseUpEvent(MouseUpEvent& e) {
    if (drag_ >= 0) { endGesture(); drag_ = -1; }
    e.consumed = true;
}
void Faceplate::onMouseCancelEvent(MouseCancelEvent& e) {
    if (drag_ >= 0) { endGesture(); drag_ = -1; } // capture loss ends the gesture
    e.consumed = true;
}
void Faceplate::onMouseWheelEvent(MouseWheelEvent& e) {
    const int i = hitTest(e.mousePosition);
    if (i < 0 || ctls_[static_cast<size_t>(i)].kind != Kind::Knob) return;
    stepControl(i, e.deltaY > 0 ? 1 : -1, e.modifiers.has(ModifierKey::Shift));
    e.consumed = true;
}

void Faceplate::stepControl(int idx, double dir, bool fine) {
    Ctl& c = ctls_[static_cast<size_t>(idx)];
    if (c.id == 0 || !c.enabled || (c.onPlate && !plateInteractive())) return;
    const auto& d = desc(paramIndex(c.id));
    double v = norm(c.id);
    if (c.kind == Kind::Knob) v += isDiscrete(d) ? dir / d.steps : dir * (fine ? 0.001 : 0.01);
    else if (c.kind == Kind::Toggle) v = v >= 0.5 ? 0.0 : 1.0;
    else v = static_cast<double>(c.value) / d.steps;
    edit(c.id, std::clamp(v, 0.0, 1.0));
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
    if (!typed_.empty() && parseText(desc(paramIndex(c.id)), typed_, v)) edit(c.id, v); // clamped visibly
    typing_ = -1;
    typed_.clear();
    invalid();
}

void Faceplate::onKeyboardEvent(KeyboardEvent& e) {
    if (e.type != EventType::KeyDown) return;
    const bool shift = e.modifiers.has(ModifierKey::Shift);
    if (typing_ >= 0) {
        if (e.virt == VirtualKey::Return || e.virt == VirtualKey::Enter) commitTyping();
        else if (e.virt == VirtualKey::Escape) { typing_ = -1; typed_.clear(); }
        else if (e.virt == VirtualKey::Back) { if (!typed_.empty()) typed_.pop_back(); }
        else if (e.character >= 32 && e.character < 127 && typed_.size() < 24) typed_ += static_cast<char>(e.character);
        invalid();
        e.consumed = true;
        return;
    }
    const int n = static_cast<int>(ctls_.size());
    switch (e.virt) {
    case VirtualKey::Tab: {
        for (int k = 0; k < n; ++k) {
            focus_ = (focus_ + (shift ? n - 1 : 1) + n) % n;
            const Ctl& c = ctls_[static_cast<size_t>(focus_)];
            if (c.enabled && !(c.onPlate && !plateInteractive())) break;
        }
        break;
    }
    case VirtualKey::Right: case VirtualKey::Up: if (focus_ >= 0) stepControl(focus_, 1, shift); break;
    case VirtualKey::Left: case VirtualKey::Down: if (focus_ >= 0) stepControl(focus_, -1, shift); break;
    case VirtualKey::Home: if (focus_ >= 0) setDefault(focus_); break;
    case VirtualKey::Return: case VirtualKey::Enter:
        if (focus_ >= 0 && ctls_[static_cast<size_t>(focus_)].kind == Kind::Knob) startTyping(focus_);
        break;
    case VirtualKey::Space:
        if (focus_ >= 0 && ctls_[static_cast<size_t>(focus_)].kind != Kind::Knob) stepControl(focus_, 1, false);
        break;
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
    // host automation and restore: redraw only what changed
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
    nnv::Telemetry t;
    const bool have = ctrl_ && ctrl_->telemetry(t);
    if (have && (std::memcmp(&t, &tele_, sizeof t) != 0 || !haveTele_)) { tele_ = t; haveTele_ = true; invalidRect(CRect(54, 160, 332, 228)); }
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
    case Anim::Seated:
        if (plateCart_ != target) { anim_ = Anim::LatchDown; animT0_ = now; }
        break;
    case Anim::LatchDown:
        if (now - animT0_ >= 35) { anim_ = Anim::Out; animT0_ = now; fromY_ = 0; }
        break;
    case Anim::Out:
        if (now - animT0_ >= 95) { plateCart_ = target; relayout = true; anim_ = Anim::In; animT0_ = now; }
        break;
    case Anim::In:
        if (plateCart_ != target) { fromY_ = plateOffset(); anim_ = Anim::Out; animT0_ = now; } // replaced mid-entry
        else if (now - animT0_ >= 120) { anim_ = Anim::LatchUp; animT0_ = now; }
        break;
    case Anim::LatchUp:
        if (plateCart_ != target) { anim_ = Anim::LatchDown; animT0_ = now; }
        else if (now - animT0_ >= 40) anim_ = Anim::Seated;
        break;
    }
    if (relayout) layout();
    const bool animating = anim_ != Anim::Seated;
    if (animating || relayout || anim_ != before) invalidRect(CRect(728, 98, 1168, 528)); // incl. the final seat frame
    if (changed) invalid();
    return animating;
}

// ------------------------------------------------------------------------------------------------ drawing
void Faceplate::drawText(CDrawContext* ctx, const std::string& s, CRect r, double size, CColor col, int align, bool bold) {
    auto font = makeOwned<CFontDesc>(kFont, size, bold ? kBoldFace : kNormalFace);
    ctx->setFont(font);
    ctx->setFontColor(col);
    ctx->drawString(UTF8String(s).getPlatformString(), r, align == 0 ? kLeftText : (align == 2 ? kRightText : kCenterText), true);
}

void Faceplate::draw(CDrawContext* ctx) {
    ctx->setDrawMode(kAntiAliasing | kNonIntegralMode);
    drawChassis(ctx);
    drawHeader(ctx);
    drawDelayPanel(ctx);
    drawSlot(ctx);
    setDirty(false);
}

void Faceplate::drawChassis(CDrawContext* ctx) {
    // outer enamel case, 12 px radius; inner face 4 px corners with 1 px bevel
    auto p = owned(ctx->createGraphicsPath());
    p->addRoundRect(CRect(0, 0, kW, kH), 12);
    ctx->setFillColor(kEnamel);
    ctx->drawGraphicsPath(p, CDrawContext::kPathFilled);
    auto f = owned(ctx->createGraphicsPath());
    f->addRoundRect(CRect(16, 16, 1184, 544), 4);
    auto g = owned(CGradient::create(0.0, 1.0, mix(kPanel, kLegend, 0.05), mix(kPanel, kEnamel, 0.35)));
    ctx->fillLinearGradient(f, *g, CPoint(0, 16), CPoint(0, 544));
    // stable fine brushed texture (approx. +-2 code values), drawn from a fixed sequence
    uint32_t s = 0x4E494E41u;
    ctx->setLineWidth(1);
    for (int y = 18; y < 542; y += 2) {
        s ^= s << 13; s ^= s >> 17; s ^= s << 5;
        const int dv = static_cast<int>(s % 5) - 2;
        ctx->setFrameColor(dv >= 0 ? withAlpha(kLegend, 0.008 * dv) : withAlpha(CColor(0, 0, 0), -0.012 * dv));
        ctx->drawLine(CPoint(18, y + 0.5), CPoint(1182, y + 0.5));
    }
    ctx->setFrameColor(withAlpha(kEdge, 0.8));
    ctx->drawGraphicsPath(f, CDrawContext::kPathStroked);
    // corner screws
    for (CPoint c : {CPoint(28, 28), CPoint(1172, 28), CPoint(28, 532), CPoint(1172, 532)}) {
        ctx->setFillColor(kGroove);
        ctx->drawEllipse(centered(c, 11, 11), kDrawFilled);
        ctx->setFrameColor(kEdge);
        ctx->drawLine(CPoint(c.x - 4, c.y - 2), CPoint(c.x + 4, c.y + 2));
    }
}

void Faceplate::drawHeader(CDrawContext* ctx) {
    // stand-in mark (owner 4 Audio vector not supplied: labelled explicitly)
    auto m = owned(ctx->createGraphicsPath());
    m->addRoundRect(CRect(40, 36, 84, 80), 6);
    ctx->setFillColor(kLegend);
    ctx->drawGraphicsPath(m, CDrawContext::kPathFilled);
    drawText(ctx, "4", CRect(40, 34, 84, 80), 34, kEnamel, 1, true);
    drawText(ctx, "STAND-IN MARK", CRect(36, 80, 92, 92), 7, withAlpha(kLegend, 0.55));
    drawText(ctx, "NINAIVU", CRect(98, 36, 300, 82), 30, kLegend, 0, true);
    drawText(ctx, "TAPE DELAY", CRect(272, 52, 420, 76), 14, withAlpha(kLegend, 0.75), 0);
    drawText(ctx, std::string("v") + FULL_VERSION_STR, CRect(900, 44, 1000, 72), 14, withAlpha(kLegend, 0.7), 2);
    for (size_t i = 0; i < ctls_.size(); ++i) {
        const Ctl& c = ctls_[i];
        if (c.kind == Kind::ScaleBtn || c.kind == Kind::MotionBtn)
            drawKey(ctx, c, c.kind == Kind::MotionBtn && !reducedMotion_, static_cast<int>(i) == focus_, kAmber);
    }
}

void Faceplate::drawKnob(CDrawContext* ctx, const Ctl& c, bool focused, CColor accent) {
    const double r = c.d / 2;
    const double a = c.enabled ? 1.0 : 0.38;
    // shadow (0,3), ~5 px blur
    for (int k = 5; k >= 1; --k) {
        ctx->setFillColor(withAlpha(CColor(0, 0, 0), 0.06 * a));
        ctx->drawEllipse(centered(CPoint(c.c.x, c.c.y + 3), 2 * r + k, 2 * r + k), kDrawFilled);
    }
    // scale marks every 27 degrees from -135 to +135
    ctx->setLineWidth(1.5);
    ctx->setFrameColor(withAlpha(kLegend, 0.7 * a));
    for (int k = 0; k <= 10; ++k) {
        const double ang = (-135.0 + 27.0 * k) * kPi / 180.0;
        const double r0 = r + 3, r1 = r + (k % 5 == 0 ? 9 : 6);
        ctx->drawLine(CPoint(c.c.x + r0 * std::sin(ang), c.c.y - r0 * std::cos(ang)), CPoint(c.c.x + r1 * std::sin(ang), c.c.y - r1 * std::cos(ang)));
    }
    // beveled rim and dark radial body, common upper-left light
    auto rim = owned(ctx->createGraphicsPath());
    rim->addEllipse(centered(c.c, 2 * r, 2 * r));
    auto rg = owned(CGradient::create(0.0, 1.0, withAlpha(kEdge, a), withAlpha(kGroove, a)));
    ctx->fillLinearGradient(rim, *rg, CPoint(c.c.x - r, c.c.y - r), CPoint(c.c.x + r, c.c.y + r));
    auto body = owned(ctx->createGraphicsPath());
    body->addEllipse(centered(c.c, 2 * r - 6, 2 * r - 6));
    auto bg = owned(CGradient::create(0.0, 1.0, withAlpha(CColor(0x4A, 0x48, 0x44), a), withAlpha(CColor(0x15, 0x14, 0x13), a)));
    ctx->fillRadialGradient(body, *bg, CPoint(c.c.x - r * 0.3, c.c.y - r * 0.35), r * 1.2);
    // value arc and thin bright pointer
    const double u = norm(c.id);
    const double ang = (-135.0 + 270.0 * u) * kPi / 180.0;
    auto arc = owned(ctx->createGraphicsPath());
    arc->addArc(centered(c.c, 2 * r + 2, 2 * r + 2), 135.0, 135.0 + 270.0 * std::max(u, 1e-4), true);
    ctx->setLineWidth(2);
    ctx->setFrameColor(withAlpha(accent, 0.85 * a));
    ctx->drawGraphicsPath(arc, CDrawContext::kPathStroked);
    ctx->setLineWidth(std::max(2.0, c.d / 40));
    ctx->setLineStyle(CLineStyle(CLineStyle::kLineCapRound));
    ctx->setFrameColor(withAlpha(kLegend, a));
    ctx->drawLine(CPoint(c.c.x + 0.25 * r * std::sin(ang), c.c.y - 0.25 * r * std::cos(ang)),
                  CPoint(c.c.x + (r - 7) * std::sin(ang), c.c.y - (r - 7) * std::cos(ang)));
    ctx->setLineStyle(kLineSolid);
    if (focused) {
        ctx->setLineWidth(2);
        ctx->setFrameColor(kAmber);
        ctx->drawEllipse(centered(c.c, 2 * r + 22, 2 * r + 22), kDrawStroked);
    }
    // legend above, value below
    const double lh = c.d <= 76 && !c.onPlate ? 24 : 30; // tone-row legends sit closer to their knobs
    drawText(ctx, c.label, CRect(c.c.x - 70, c.c.y - r - lh, c.c.x + 70, c.c.y - r - lh + 18), c.d >= 76 ? 15 : 13, withAlpha(kLegend, a), 1, true);
    drawReadout(ctx, c, focused);
}

void Faceplate::drawReadout(CDrawContext* ctx, const Ctl& c, bool focused) {
    const bool typing = typing_ >= 0 && &ctls_[static_cast<size_t>(typing_)] == &c;
    std::string s = typing ? typed_ + "_" : valueText(c); // disabled controls keep their value, dimmed
    CRect r = c.readout;
    auto p = owned(ctx->createGraphicsPath());
    p->addRoundRect(r, 3);
    ctx->setFillColor(kReadoutBg);
    ctx->drawGraphicsPath(p, CDrawContext::kPathFilled);
    if (typing || focused) {
        ctx->setFrameColor(withAlpha(kAmber, typing ? 1.0 : 0.5));
        ctx->setLineWidth(1);
        ctx->drawGraphicsPath(p, CDrawContext::kPathStroked);
    }
    drawText(ctx, s, r, 14, c.enabled ? kAmber : withAlpha(kAmber, 0.35));
}

void Faceplate::drawKey(CDrawContext* ctx, const Ctl& c, bool on, bool focused, CColor accent) {
    auto p = owned(ctx->createGraphicsPath());
    p->addRoundRect(c.hit, 4);
    auto g = owned(CGradient::create(0.0, 1.0, on ? mix(kPanel, accent, 0.35) : CColor(0x33, 0x32, 0x30), on ? mix(kGroove, accent, 0.25) : kGroove));
    ctx->fillLinearGradient(p, *g, CPoint(0, c.hit.top), CPoint(0, c.hit.bottom));
    ctx->setLineWidth(1);
    ctx->setFrameColor(focused ? kAmber : kEdge);
    ctx->drawGraphicsPath(p, CDrawContext::kPathStroked);
    // lamp
    ctx->setFillColor(on ? accent : CColor(0x22, 0x21, 0x20));
    ctx->drawEllipse(centered(CPoint(c.hit.left + 9, c.hit.getCenter().y), 6, 6), kDrawFilled);
    drawText(ctx, c.label, CRect(c.hit.left + 14, c.hit.top, c.hit.right - 2, c.hit.bottom), (c.kind == Kind::Selector ? 13.0 : (c.hit.getHeight() > 34 ? 14.0 : 13.0)), on ? kLegend : withAlpha(kLegend, 0.7), 1, true);
}

void Faceplate::drawTimingDisplay(CDrawContext* ctx) {
    const CRect r(54, 160, 332, 228);
    auto p = owned(ctx->createGraphicsPath());
    p->addRoundRect(r, 4);
    ctx->setFillColor(kReadoutBg);
    ctx->drawGraphicsPath(p, CDrawContext::kPathFilled);
    ctx->setFrameColor(kGroove);
    ctx->drawGraphicsPath(p, CDrawContext::kPathStroked);
    const int mode = stepIndex(desc(paramIndex(kMode)), norm(kMode));
    const bool sync = stepIndex(desc(paramIndex(kTimeSource)), norm(kTimeSource)) == 1;
    const int rows = mode == 1 ? 2 : 1;
    for (int row = 0; row < rows; ++row) {
        const double y0 = rows == 1 ? 168 : 164 + row * 30;
        const uint32_t idS = row == 0 ? kDivisionL : kDivisionR, idF = row == 0 ? kTimeL : kTimeR;
        std::string tag = rows == 2 ? (row == 0 ? "L " : "R ") : "";
        std::string left = tag + (sync ? formatNormalized(desc(paramIndex(idS)), norm(idS)) : "FREE");
        char target[48] = "--.-- ms";
        const double tms = row == 0 ? tele_.targetMsL : tele_.targetMsR;
        if (!sync) std::snprintf(target, sizeof target, "%.2f ms", toPhysical(desc(paramIndex(idF)), norm(idF)));
        else if (haveTele_) std::snprintf(target, sizeof target, "%.2f ms", tms);
        drawText(ctx, left, CRect(62, y0, 150, y0 + 24), 15, kAmber, 0, true);
        drawText(ctx, target, CRect(150, y0, 322, y0 + 24), rows == 1 ? 22 : 18, kAmber, 2, true);
        // actual time tick (moving while the tape bends)
        if (haveTele_) {
            const double act = row == 0 ? tele_.actualMsL : tele_.actualMsR;
            const double rel = std::clamp((act - tms) / std::max(1.0, tms) * 4.0, -1.0, 1.0);
            const double x = 236 + 80 * rel, yb = y0 + (rows == 1 ? 46 : 25);
            ctx->setFrameColor(withAlpha(kAmber, 0.35));
            ctx->drawLine(CPoint(156, yb), CPoint(316, yb));
            ctx->setFillColor(kAmber);
            ctx->drawRect(CRect(x - 1.5, yb - 4, x + 1.5, yb + 2), kDrawFilled);
        }
    }
    // badges: tempo fallback, limit, Pitch timing floor; measured values marked unavailable when absent
    std::string badge;
    if (!haveTele_) badge = "ACTUAL N/A";
    else if (tele_.tempoFallback && sync) badge = "TEMPO FALLBACK";
    else if ((tele_.limitL || tele_.limitR) && sync) badge = "LIMIT";
    if (haveTele_ && tele_.soundingCartridge == 4 && tele_.pitchMinTime) {
        char b[40];
        std::snprintf(b, sizeof b, "PITCH %.2f ms", tele_.pitchNominalMs);
        badge = b;
    }
    if (!badge.empty()) drawText(ctx, badge, CRect(62, rows == 1 ? 204 : 210, 200, rows == 1 ? 222 : 226), 10, withAlpha(kAmber, 0.8), 0, true);
}

void Faceplate::drawDelayPanel(CDrawContext* ctx) {
    // anchored delay panel (32,98,680,430)
    auto p = owned(ctx->createGraphicsPath());
    p->addRoundRect(CRect(32, 98, 712, 528), 6);
    ctx->setFillColor(withAlpha(CColor(0, 0, 0), 0.12));
    ctx->drawGraphicsPath(p, CDrawContext::kPathFilled);
    ctx->setFrameColor(withAlpha(kEdge, 0.5));
    ctx->setLineWidth(1);
    ctx->drawGraphicsPath(p, CDrawContext::kPathStroked);
    ctx->setFrameColor(kGroove);
    ctx->drawLine(CPoint(48, 378), CPoint(696, 378)); // shallow groove separating the tone row
    drawTimingDisplay(ctx);
    const int mode = stepIndex(desc(paramIndex(kMode)), norm(kMode));
    const int src = stepIndex(desc(paramIndex(kTimeSource)), norm(kTimeSource));
    for (size_t i = 0; i < ctls_.size(); ++i) {
        const Ctl& c = ctls_[i];
        if (c.onPlate || c.hit.left >= 728 || c.kind == Kind::ScaleBtn || c.kind == Kind::MotionBtn) continue;
        const bool f = static_cast<int>(i) == focus_;
        if (c.kind == Kind::Knob) drawKnob(ctx, c, f, kAmber);
        else {
            bool on = false;
            if (c.id == kMode) on = c.value == mode;
            else if (c.id == kTimeSource) on = c.value == src;
            else if (c.kind == Kind::Toggle) on = norm(c.id) >= 0.5;
            drawKey(ctx, c, on, f, c.id == kBypass ? CColor(0xC8, 0x4B, 0x3C) : kAmber);
        }
    }
}

void Faceplate::drawPlate(CDrawContext* ctx, int cart, double dy) {
    const CColor acc = kAccent[cart];
    const CRect pr(kPlateWindow.left, kPlateWindow.top + dy, kPlateWindow.right, kPlateWindow.bottom + dy);
    auto p = owned(ctx->createGraphicsPath());
    p->addRoundRect(pr, 5);
    auto g = owned(CGradient::create(0.0, 1.0, mix(CColor(0x4A, 0x48, 0x44), acc, 0.10), mix(CColor(0x2B, 0x2A, 0x28), acc, 0.06)));
    ctx->fillLinearGradient(p, *g, CPoint(0, pr.top), CPoint(0, pr.bottom));
    ctx->setFrameColor(mix(kEdge, acc, 0.3));
    ctx->setLineWidth(1.5);
    ctx->drawGraphicsPath(p, CDrawContext::kPathStroked);
    ctx->setFillColor(acc);
    ctx->drawRect(CRect(pr.left + 10, pr.top + 8, pr.right - 10, pr.top + 12), kDrawFilled); // accent stripe
    for (CPoint s : {CPoint(pr.left + 12, pr.top + 22), CPoint(pr.right - 12, pr.top + 22), CPoint(pr.left + 12, pr.bottom - 12), CPoint(pr.right - 12, pr.bottom - 12)}) {
        ctx->setFillColor(kGroove);
        ctx->drawEllipse(centered(s, 8, 8), kDrawFilled);
    }
    drawText(ctx, std::string(kCartridgeNames[static_cast<size_t>(cart)]), CRect(pr.left, pr.top + 16, pr.right, pr.top + 40), 20, kLegend, 1, true);
    // engraved motif band
    const CRect mb(pr.left + 40, pr.top + 44, pr.right - 40, pr.top + 84);
    const CPoint mc = mb.getCenter();
    ctx->setLineWidth(1.5);
    ctx->setFrameColor(withAlpha(acc, 0.9));
    switch (cart) {
    case 0: // expanding engraved rings
        for (int k = 1; k <= 6; ++k) {
            const double rr = 3.0 * std::pow(1.55, k);
            auto a = owned(ctx->createGraphicsPath());
            a->addArc(centered(mc, 2 * rr, 2 * rr * 0.55), 200, 340, true);
            ctx->drawGraphicsPath(a, CDrawContext::kPathStroked);
        }
        break;
    case 1: // tuned bars
        for (int k = 0; k < 12; ++k) {
            const double h = 34.0 / std::pow(1.0 + 0.09 * k, 1.0), x = mb.left + 44 + k * 22;
            ctx->setFillColor(withAlpha(acc, 0.85));
            ctx->drawRect(CRect(x, mc.y - h / 2, x + 9, mc.y + h / 2), kDrawFilled);
        }
        break;
    case 2: { // doubled-back line
        auto l = owned(ctx->createGraphicsPath());
        l->beginSubpath(CPoint(mb.left + 20, mc.y + 10));
        l->addLine(CPoint(mc.x + 60, mc.y + 10));
        l->addArc(CRect(mc.x + 50, mc.y - 10, mc.x + 70, mc.y + 10), 90, -90, false);
        l->addLine(CPoint(mc.x - 40, mc.y - 10));
        l->addArc(CRect(mc.x - 50, mc.y - 10, mc.x - 30, mc.y + 10), 270, 90, false);
        l->addLine(CPoint(mb.right - 20, mc.y + 10));
        ctx->setLineWidth(2.5);
        ctx->drawGraphicsPath(l, CDrawContext::kPathStroked);
        break;
    }
    case 3: { // scattered brass dots (fixed sequence)
        uint32_t s = 0x9E3779B9u;
        for (int k = 0; k < 34; ++k) {
            s ^= s << 13; s ^= s >> 17; s ^= s << 5;
            const double x = mb.left + 10 + (s % 1000) / 1000.0 * (mb.getWidth() - 20);
            const double y = mb.top + 6 + ((s >> 10) % 1000) / 1000.0 * (mb.getHeight() - 12);
            const double rr = 2.0 + (s >> 20) % 3;
            ctx->setFillColor(mix(CColor(0xC9, 0xA2, 0x5B), acc, 0.25));
            ctx->drawEllipse(centered(CPoint(x, y), 2 * rr, 2 * rr), kDrawFilled);
        }
        break;
    }
    default: { // stepped interval cuts
        auto l = owned(ctx->createGraphicsPath());
        double x = mb.left + 30, y = mb.bottom - 6;
        l->beginSubpath(CPoint(x, y));
        const int steps[7] = {2, 2, 1, 2, 2, 2, 1};
        for (int k = 0; k < 7; ++k) {
            x += 40;
            l->addLine(CPoint(x, y));
            y -= steps[k] * 4.0;
            l->addLine(CPoint(x, y));
        }
        ctx->setLineWidth(2.5);
        ctx->drawGraphicsPath(l, CDrawContext::kPathStroked);
        break;
    }
    }
    const bool on = norm(kProcessorOn) >= 0.5;
    const bool live = dy == 0.0 && plateInteractive();
    for (size_t i = 0; i < ctls_.size(); ++i) {
        Ctl c = ctls_[i];
        if (!c.onPlate) continue;
        c.c.y += dy;
        c.readout.offset(0, dy);
        c.enabled = on && live; // plate edits disabled while moving or when the processor is off
        drawKnob(ctx, c, static_cast<int>(i) == focus_, acc);
    }
}

void Faceplate::drawSlot(CDrawContext* ctx) {
    // recessed rail with fixed black inner shadow (728,98,440,430)
    auto p = owned(ctx->createGraphicsPath());
    p->addRoundRect(CRect(728, 98, 1168, 528), 6);
    ctx->setFillColor(kGroove);
    ctx->drawGraphicsPath(p, CDrawContext::kPathFilled);
    for (int k = 0; k < 6; ++k) {
        ctx->setFrameColor(withAlpha(CColor(0, 0, 0), 0.25 - 0.04 * k));
        ctx->setLineWidth(1);
        ctx->drawRect(CRect(729 + k, 99 + k, 1167 - k, 527 - k), kDrawStroked);
    }
    const int target = stepIndex(desc(paramIndex(kCartridge)), norm(kCartridge));
    for (size_t i = 0; i < ctls_.size(); ++i) {
        const Ctl& c = ctls_[i];
        if (c.kind == Kind::Selector) drawKey(ctx, c, c.value == target, static_cast<int>(i) == focus_, kAccent[c.value]);
    }
    // the plate window: only this clipped region moves
    CRect old;
    ctx->getClipRect(old);
    ctx->setClipRect(CRect(kPlateWindow.left - 2, kPlateWindow.top - 2, kPlateWindow.right + 2, kPlateWindow.bottom + 4));
    const double dy = plateOffset();
    drawPlate(ctx, plateCart_, dy);
    ctx->setClipRect(old);
    // latch and lamp (latch moves down 2 px and dims the lamp while exchanging)
    const bool latched = anim_ == Anim::Seated || anim_ == Anim::LatchUp;
    const double ly = latched ? 0 : 2;
    ctx->setFillColor(kEdge);
    ctx->drawRect(CRect(930, 432 + ly, 966, 436 + ly), kDrawFilled);
    ctx->setFillColor(latched && norm(kProcessorOn) >= 0.5 ? kAccent[plateCart_] : CColor(0x30, 0x2E, 0x2C));
    ctx->drawEllipse(centered(CPoint(1138, 178), 8, 8), kDrawFilled);
    // fixed rail
    for (size_t i = 0; i < ctls_.size(); ++i) {
        const Ctl& c = ctls_[i];
        if (c.onPlate || c.kind == Kind::Selector || c.hit.left < 728 || c.kind == Kind::ScaleBtn || c.kind == Kind::MotionBtn) continue;
        const bool f = static_cast<int>(i) == focus_;
        if (c.kind == Kind::Knob) {
            Ctl k = c;
            k.label.clear();
            drawKnob(ctx, k, f, kAccent[plateCart_]);
            drawText(ctx, "AMOUNT", CRect(832, 466, 894, 488), 13, kLegend, 2, true);
        } else {
            const bool on = c.kind == Kind::Toggle ? norm(c.id) >= 0.5 : c.value == stepIndex(desc(paramIndex(c.id)), norm(c.id));
            drawKey(ctx, c, on, f, kAccent[plateCart_]);
        }
    }
}

} // namespace nnv::vst
