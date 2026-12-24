#include "faceplate.h"
#include "controller.h"
#include "format.h"
#include "four/four_views.h"
#include "four/generated/ControlTokens.h"
#include "generated/NinaivuLayout.h"
#include "vstgui/lib/cdrawcontext.h"
#include "vstgui/lib/cdropsource.h"
#include "vstgui/lib/idatapackage.h"
#include "vstgui/lib/cframe.h"
#include "vstgui/lib/cgraphicspath.h"
#include "vstgui/lib/cgraphicstransform.h"
#include "vstgui/lib/events.h"
#include "vstgui/lib/platform/iplatformbitmap.h"
#include "vstgui/lib/platform/platformfactory.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>

using namespace VSTGUI;
namespace CT = four::ui::controls;

namespace nnv::vst {

namespace {
namespace L = nnv::layout;
constexpr double kPi = 3.14159265358979323846;
constexpr double kSweep = 270.0, kFrameDeg = kSweep / L::kFrames;
CColor argb(unsigned v, double a = 1.0) {
    return CColor(static_cast<uint8_t>(v >> 16), static_cast<uint8_t>(v >> 8), static_cast<uint8_t>(v), static_cast<uint8_t>(std::clamp(a, 0.0, 1.0) * 255));
}
CRect rect(double x, double y, double w, double h) { return CRect(x, y, x + w, y + h); }
CRect rect(const double (&r)[4]) { return rect(r[0], r[1], r[2], r[3]); }
CRect centered(CPoint c, double w, double h) { return rect(c.x - w / 2, c.y - h / 2, w, h); }
bool meets(CRect a, const CRect& b) { a.bound(b); return !a.isEmpty(); }
double smooth(double t) { t = std::clamp(t, 0.0, 1.0); return t * t * (3.0 - 2.0 * t); }

// One copy of the renders for every open editor; gone when the last one closes.
struct Images {
    std::map<std::string, SharedPointer<CBitmap>> all;
    int users = 0;
    CBitmap* get(const std::string& name) {
        auto it = all.find(name);
        if (it != all.end()) return it->second;
        auto& f = getPlatformFactory();
        auto hi = f.createBitmap(CResourceDescription((name + "_2x.png").c_str()));
        auto lo = f.createBitmap(CResourceDescription((name + ".png").c_str()));
        SharedPointer<CBitmap> b;
        if (hi) hi->setScaleFactor(2.0);
        if (lo) { b = makeOwned<CBitmap>(lo); if (hi) b->addBitmap(hi); }
        else if (hi) b = makeOwned<CBitmap>(hi);
        return (all[name] = b);
    }
};
Images& images() { static Images* i = new Images; return *i; }   // never destroyed after the host's graphics are gone

// the meter's ink, unrolled: coverage only
struct Strip { int w = 0, h = 0; std::vector<uint8_t> a; };
const Strip& coverage(const char* file) {
    static std::map<std::string, Strip> loaded;
    if (auto it = loaded.find(file); it != loaded.end()) return it->second;
    return loaded[file] = [&] {
        Strip t;
        auto b = makeOwned<CBitmap>(CResourceDescription(file));
        if (!b->getPlatformBitmap()) return t;
        auto px = owned(CBitmapPixelAccess::create(b, false));
        if (!px) return t;
        t.w = static_cast<int>(px->getBitmapWidth());
        t.h = static_cast<int>(px->getBitmapHeight());
        t.a.resize(static_cast<size_t>(t.w * t.h));
        for (int y = 0; y < t.h; ++y)
            for (int x = 0; x < t.w; ++x) {
                CColor c;
                px->setPosition(static_cast<uint32_t>(x), static_cast<uint32_t>(y));
                px->getColor(c);
                t.a[static_cast<size_t>(y * t.w + x)] = c.red;
            }
        return t;
    }();
}

std::string withTrueMinus(const std::string& s) {
    std::string o;
    for (size_t i = 0; i < s.size(); ++i) {
        const bool minus = s[i] == '-' && i + 1 < s.size() && (std::isdigit(static_cast<unsigned char>(s[i + 1])) || s[i + 1] == '.') && (i == 0 || s[i - 1] == ' ');
        o += minus ? std::string("\xE2\x88\x92") : std::string(1, s[i]);
    }
    return o;
}
} // namespace

Faceplate::Faceplate(Controller* c) : CView(CRect(0, 0, kW, kH)), ctrl_(c) {
    ++images().users;
    setWantsFocus(true);
    for (int i = 0; i < kNumParams; ++i) shown_[static_cast<size_t>(i)] = norm(desc(i).id);
    // decoded now, so the first exchange does not wait for a file
    for (const char* n : {"lip", "keys", "nudge", "knob_big", "knob_tone", "knob_cart", "cart_0", "cart_1", "cart_2", "cart_3", "cart_4"}) images().get(n);
    coverage("tune_strip.png");
    coverage("tune_veil.png");
    cart_ = step(kCartridge);
    anim_ = cartTarget() >= 0 ? Anim::Seated : Anim::Empty;
    layout();
}
Faceplate::~Faceplate() {
    if (--images().users == 0) images().all.clear();
}

double Faceplate::nowMs() const { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - epoch_).count(); }
double Faceplate::norm(uint32_t id) const { return ctrl_ ? ctrl_->getParamNormalized(id) : 0.0; }
int Faceplate::step(uint32_t id) const { return stepIndex(desc(paramIndex(id)), norm(id)); }
int Faceplate::cartTarget() const { return step(kProcessorOn) ? step(kCartridge) : -1; }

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
    for (size_t i = 0; i < ctls_.size(); ++i)
        if (ctls_[i].id == id) invalidCtl(static_cast<int>(i));
    updateTag();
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

void Faceplate::insertCartridge(int cart) {
    // choose, then switch on: real host edits, and only those that change something. Selection by automation alone
    // never comes through here, so it never overrides an automated Off.
    if (step(kCartridge) != cart) edit(kCartridge, cart / 4.0);
    if (!step(kProcessorOn)) edit(kProcessorOn, 1.0);
}

void Faceplate::stepDivision(uint32_t id, int stops) {
    const int i = step(id), j = std::clamp(i / 3 + stops, 0, 6);
    const int n = 3 * j + i % 3;   // the T / straight / D choice stays
    if (n != i) performGesture(id, n / 20.0);
}

void Faceplate::press(int idx) {
    const Ctl c = ctls_[static_cast<size_t>(idx)];
    if (!usable(c)) return;
    switch (c.kind) {
    case Kind::Selector: insertCartridge(c.value); break;
    case Kind::Power: edit(kProcessorOn, step(kProcessorOn) ? 0.0 : 1.0); break;
    case Kind::Modifier: edit(c.id, (step(c.id) / 3 * 3 + c.value) / 20.0); break;
    default: edit(c.id, static_cast<double>(c.value) / desc(paramIndex(c.id)).steps); break;
    }
    for (size_t i = 0; i < ctls_.size(); ++i)
        if (ctls_[i].key >= 0) invalidCtl(static_cast<int>(i));   // whichever keys changed their light
}

// ------------------------------------------------------------------------------------------------ layout
void Faceplate::layout() {
    const uint32_t fid = focus_ >= 0 && focus_ < static_cast<int>(ctls_.size()) ? ctls_[static_cast<size_t>(focus_)].id : 0;
    const Kind fk = fid ? ctls_[static_cast<size_t>(focus_)].kind : Kind::Knob;
    const int fv = fid ? ctls_[static_cast<size_t>(focus_)].value : 0;
    ctls_.clear();
    const bool dual = step(kMode) == 1, sync = step(kTimeSource) == 1;
    auto knob = [&](const L::Knob& k, uint32_t id, Kind kind = Kind::Knob) {
        Ctl c;
        c.id = id; c.kind = kind; c.art = k.type; c.c = CPoint(k.cx, k.cy); c.d = k.d;
        c.hit = centered(c.c, k.d + 8, k.d + 8);
        c.label = centered(CPoint(k.cx, k.cy - k.d / 2 - (id == kAmount ? 24 : 36)), 110, 20);
        ctls_.push_back(c);
    };
    auto keys = [&](auto want, Kind kind, int scope) {
        for (size_t i = 0; i < std::size(L::kKeys); ++i) {
            const auto& k = L::kKeys[i];
            if (!want(k.param) || k.scope != scope) continue;
            Ctl c;
            c.id = k.param; c.kind = kind; c.value = k.value; c.key = static_cast<int>(i);
            c.hit = rect(k.x, k.y, k.w, k.h); c.c = c.hit.getCenter();
            ctls_.push_back(c);
        }
    };
    // visual order: left to right, top to bottom (CONTROL_BEHAVIOUR_SPEC §5)
    keys([](unsigned p) { return p == kMode || p == kTimeSource; }, Kind::Key, 0);
    {
        Ctl c;
        c.id = kNudge; c.kind = Kind::Fader; c.enabled = sync;
        c.hit = CRect(L::kNudge[0] - 10, L::kNudge[2] - 14, L::kNudge[1] + 10, L::kNudge[2] + 14);
        c.label = centered(CPoint((L::kNudge[0] + L::kNudge[1]) / 2, L::kNudge[2] - 23), 90, 16);
        c.c = c.hit.getCenter();
        ctls_.push_back(c);
    }
    keys([](unsigned p) { return p == kCartridge; }, Kind::Selector, 0);
    const Kind tk = sync ? Kind::Division : Kind::Knob;
    if (dual) {
        knob(L::kTimeDual[0], sync ? kDivisionL : kTimeL, tk);
        knob(L::kTimeDual[1], sync ? kDivisionR : kTimeR, tk);
    } else {
        knob(L::kTimeSingle[0], sync ? kDivisionL : kTimeL, tk);
    }
    knob(L::kKnobs[0], L::kKnobs[0].param);
    knob(L::kKnobs[1], L::kKnobs[1].param);
    const bool meter = cart_ == static_cast<int>(Cartridge::Resonance);
    for (int i = 0; i < 3; ++i) {
        Ctl c;
        c.id = L::kCartParams[cart_][i]; c.kind = Kind::Knob; c.art = L::kCart; c.slot = i; c.onCart = true;
        c.c = CPoint(L::kCartX[i], L::kCartY); c.d = L::kCartD;
        c.hit = centered(c.c, c.d + 10, c.d + 10);
        c.label = centered(CPoint(c.c.x, c.c.y - 66), 112, 20);
        if (meter && i == 0) { c.kind = Kind::Meter; c.hit = centered(c.c, 58, 96); }
        ctls_.push_back(c);
    }
    if (sync) keys([](unsigned p) { return p == kDivisionL || p == kDivisionR; }, Kind::Modifier, dual ? 2 : 1);
    for (size_t i = 2; i < std::size(L::kKnobs) - 1; ++i) knob(L::kKnobs[i], L::kKnobs[i].param);
    keys([](unsigned p) { return p == kProcessorOn; }, Kind::Power, 0);
    knob(L::kKnobs[std::size(L::kKnobs) - 1], kAmount);
    keys([](unsigned p) { return p == kRoute; }, Kind::Key, 0);

    // the same controls keep their focus, drag and entry when the panel changes around them
    focus_ = -1;
    if (fid)
        for (size_t i = 0; i < ctls_.size(); ++i)
            if (ctls_[i].id == fid && ctls_[i].kind == fk && ctls_[i].value == fv) focus_ = static_cast<int>(i);
    hover_ = tag_ = -1;
    if (typing_ >= 0) {   // the entry stays with its parameter; if that is gone from the panel, nothing is written
        typing_ = -1;
        for (size_t i = 0; i < ctls_.size(); ++i)
            if (ctls_[i].id == typingId_ && turns(ctls_[i]) && usable(ctls_[i])) typing_ = static_cast<int>(i);
        if (typing_ < 0) cancelTyping();
    }
    if (drag_ >= 0) { endGesture(); drag_ = -1; }   // never write to a control that is no longer under the hand
    updateTag();
}

bool Faceplate::cartInteractive() const { return anim_ == Anim::Seated && cart_ == cartTarget(); }
bool Faceplate::usable(const Ctl& c) const { return c.enabled && (!c.onCart || cartInteractive()); }

int Faceplate::hitTest(CPoint p, bool* onLabel) const {
    if (onLabel) *onLabel = false;
    for (size_t i = 0; i < ctls_.size(); ++i) {
        const Ctl& c = ctls_[i];
        if (c.onCart && !cartInteractive()) continue;
        const bool round = c.kind == Kind::Knob || c.kind == Kind::Division;
        const double r = c.d / 2 + 5;
        const bool in = round ? (p.x - c.c.x) * (p.x - c.c.x) + (p.y - c.c.y) * (p.y - c.c.y) <= r * r : c.hit.pointInside(p);
        if (in) return static_cast<int>(i);
    }
    for (size_t i = 0; i < ctls_.size(); ++i) {
        const Ctl& c = ctls_[i];
        if (c.label.isEmpty() || !c.label.pointInside(p) || (c.onCart && !cartInteractive())) continue;
        if (onLabel) *onLabel = true;
        return static_cast<int>(i);
    }
    return -1;
}

double Faceplate::position(const Ctl& c) const { return c.kind == Kind::Division ? (step(c.id) / 3) / 6.0 : norm(c.id); }

bool Faceplate::lit(const Ctl& c) const {
    switch (c.kind) {
    case Kind::Selector: return cartTarget() == c.value;
    case Kind::Power: return step(kProcessorOn) != 0;
    case Kind::Modifier: return step(c.id) % 3 == c.value;
    default: return step(c.id) == c.value;
    }
}

// ------------------------------------------------------------------------------------------------ words (the tag)
std::string Faceplate::valueText(const Ctl& c) const {
    if (c.id == kRoute) return c.value ? "In feedback" : "Output only";
    if (c.kind == Kind::Selector) return std::string(kCartridgeNames[static_cast<size_t>(c.value)]);
    if (c.kind == Kind::Power) return step(kProcessorOn) ? "Cartridge in" : "Slot empty";
    std::string v = withTrueMinus(formatNormalized(desc(paramIndex(c.id)), norm(c.id)));
    if (c.kind == Kind::Division || c.kind == Kind::Modifier) {
        const bool right = c.id == kDivisionR;
        if (c.kind == Kind::Modifier) { static const char* m[3] = {"Triplet", "Straight", "Dotted"}; v = m[c.value]; }
        else if (haveTele_) {
            char b[32];
            std::snprintf(b, sizeof b, "  %.1f ms", right ? tele_.targetMsR : tele_.targetMsL);
            v += b;
        }
    }
    return v;
}

std::string Faceplate::helpText(const Ctl& c) const {
    const bool on = step(kProcessorOn) != 0;
    if (c.id == kRoute) {
        if (!on) return "Insert a cartridge to hear it.";
        if (norm(kFeedback) <= 0.0) return "Raise Feedback to hear this.";
        return c.value ? "Stacks up with every repeat." : "The same on every repeat.";
    }
    if (c.kind == Kind::Selector) return lit(c) ? "" : "Click to insert.";
    if (c.kind == Kind::Power) return on ? "Click to eject. Its settings are kept." : "Click to insert the last cartridge.";
    if (c.id == kAmount && !on) return "Insert a cartridge to hear it.";
    if (c.id == kNudge && !c.enabled) return "Works with SYNC.";
    if (c.id == kDivisionL || c.id == kDivisionR || c.id == kTimeL || c.id == kTimeR) {
        const bool right = c.id == kDivisionR || c.id == kTimeR;
        if (!haveTele_) return "";
        if (tele_.tempoFallback && c.id != kTimeL && c.id != kTimeR) return "No tempo from the host: using the last one known.";
        const double ms = right ? tele_.targetMsR : tele_.targetMsL;
        if (tele_.soundingCartridge == static_cast<int>(Cartridge::Pitch) && tele_.pitchMinTime && ms < tele_.pitchNominalMs - 0.05) {
            char b[64];
            std::snprintf(b, sizeof b, "Pitch needs %.0f ms, so its part comes later.", tele_.pitchNominalMs);
            return b;
        }
        if (right ? tele_.limitR : tele_.limitL) return "Held at the shortest or longest time.";
    }
    return "";
}

CRect Faceplate::tagRect(int idx) const {
    const Ctl& c = ctls_[static_cast<size_t>(idx)];
    const auto v = four::ui::monoText(typing_ == idx ? edit_.text() : tagText_, 13.f);
    const auto h = four::ui::monoText(tagHelp_, 11.f);
    // a long entry scrolls inside the tag instead of growing over the panel
    const double w = std::max(typing_ == idx ? 96.0 : 64.0, std::max(std::min(v.width(), 240.f), tagHelp_.empty() ? 0.f : h.width()) + 24.0), ht = tagHelp_.empty() ? 26 : 42;
    // under the control, or over it near the bottom edge; never off the panel
    const double r = turns(c) && c.d > 0 && c.kind != Kind::Meter ? c.d / 2 + 26 : c.hit.getHeight() / 2 + 8;
    double y = c.c.y + r;
    if (y + ht > kH - 6) {
        const double low = kH - 6 - ht;   // a little closer to the control rather than over the names of its row
        y = turns(c) && low >= c.c.y + c.d / 2 + 14 ? low : c.c.y - r - ht;
    }
    if (c.id == kRoute) {   // over the pair, so neither key is covered
        for (const Ctl& k : ctls_) if (k.id == kRoute && k.value == 0) y = k.hit.top - 4 - ht;
    }
    const double x = std::clamp(c.c.x - w / 2, 6.0, kW - 6.0 - w);
    return rect(std::floor(x), std::floor(y), std::ceil(w), ht);
}

void Faceplate::updateTag() {
    const int n = static_cast<int>(ctls_.size());
    int t = typing_ >= 0 ? typing_ : drag_ >= 0 ? drag_ : focus_ >= 0 ? focus_ : (hover_ >= 0 && nowMs() - hoverSince_ >= 400) ? hover_ : -1;
    if (wheelLastMs_ > 0 && hover_ >= 0) t = hover_;
    if (t >= n || (t >= 0 && ctls_[static_cast<size_t>(t)].onCart && !cartInteractive())) t = -1;
    std::string v, h;
    if (t >= 0) { v = valueText(ctls_[static_cast<size_t>(t)]); h = typing_ == t ? typingHelp() : helpText(ctls_[static_cast<size_t>(t)]); }
    // mode, source and lit selectors say it themselves
    if (t >= 0 && ctls_[static_cast<size_t>(t)].kind == Kind::Key && ctls_[static_cast<size_t>(t)].id != kRoute) t = -1;
    const std::string shown = typing_ >= 0 ? edit_.text() + "|" + std::to_string(edit_.caret()) + "|" + edit_.selected() : std::string();
    if (t == tag_ && v == tagText_ && h == tagHelp_ && shown == tagShownText_) return;
    tagShownText_ = shown;
    if (!tagShown_.isEmpty()) invalidRect(tagShown_);
    tag_ = t; tagText_ = v; tagHelp_ = h;
    tagShown_ = CRect();
    if (t >= 0) { tagShown_ = tagRect(t); tagShown_.extend(3, 3); invalidRect(tagShown_); }
}

void Faceplate::invalidCtl(int idx) {
    const Ctl& c = ctls_[static_cast<size_t>(idx)];
    CRect r = c.hit;
    r.extend(16, 16);
    r.right += 16; r.bottom += 16;   // the shadow falls to the lower right
    invalidRect(r);
}

// ------------------------------------------------------------------------------------------------ input
void Faceplate::onMouseDownEvent(MouseDownEvent& e) {
    bool onLabel = false;
    const int i = hitTest(e.mousePosition, &onLabel);
    e.consumed = true;
    if (typing_ >= 0) {
        if (i == typing_ && !e.buttonState.isRight()) return;   // its own control: the entry stays open
        if (!commitTyping(Commit::Blur)) return;                // not accepted: the entry keeps the click
    }
    if (i < 0) { if (focus_ >= 0) clearFocus(); return; }
    const Ctl c = ctls_[static_cast<size_t>(i)];
    if (e.buttonState.isRight()) {
        // Owner, v0.4.0 (exception to the kit's §1): right-click types a value. The host's parameter menu is one key
        // away (Shift), and still first on everything that has no value to type.
        if (turns(c) && usable(c) && !e.modifiers.has(ModifierKey::Shift)) {
            endGesture();                                       // a wheel burst may still be open
            if (getFrame()) getFrame()->setFocusView(this);
            startTyping(i);
        } else if (onContextMenu) onContextMenu(c.id, e.mousePosition);
        return;
    }
    if (getFrame()) getFrame()->setFocusView(this);
    if (focus_ >= 0) { invalidCtl(focus_); focus_ = -1; }   // the focus ring is for keyboard use
    if (!usable(c)) { updateTag(); return; }
    const bool ctrl = e.modifiers.has(ModifierKey::Control) || e.modifiers.has(ModifierKey::Super);
    if (!turns(c)) { press(i); return; }   // a key: the click is the action
    if (onLabel) { if (e.clickCount >= 2) startTyping(i); return; }        // double-click the name: type a value
    if (e.clickCount >= 2 || ctrl) { setDefault(i); return; }               // double-click the knob or Ctrl+click: default
    drag_ = i;
    dragStart_ = e.mousePosition;
    dragPx_ = 0;
    dragMoved_ = detentHeld_ = false;
    beginGesture(c.id);
    updateTag();
}

void Faceplate::onMouseMoveEvent(MouseMoveEvent& e) {
    if (drag_ < 0) {
        const int h = hitTest(e.mousePosition);
        if (h != hover_) { hover_ = h; hoverSince_ = nowMs(); updateTag(); }
        return;
    }
    e.consumed = true;
    const Ctl& c = ctls_[static_cast<size_t>(drag_)];
    const auto& d = desc(paramIndex(c.id));
    const double dpx = (e.mousePosition.x - dragStart_.x) - (e.mousePosition.y - dragStart_.y);   // up or right increases
    dragStart_ = e.mousePosition;
    if (dpx == 0) return;
    dragMoved_ = true;
    const bool shift = e.modifiers.has(ModifierKey::Shift);
    if (c.kind == Kind::Division || isDiscrete(d)) {   // stepped: one stop per 24 px of drag (§2)
        dragPx_ += dpx;
        const int n = static_cast<int>(dragPx_ / CT::kSteppedDragPxPerStep);
        if (n != 0) {
            dragPx_ -= n * CT::kSteppedDragPxPerStep;
            if (c.kind == Kind::Division) stepDivision(c.id, n);
            else performGesture(c.id, norm(c.id) + static_cast<double>(n) / d.steps);
        }
        return;
    }
    const double cur = norm(c.id);
    const double full = c.kind == Kind::Fader ? L::kNudge[1] - L::kNudge[0] : CT::kDragFullTravelPx;   // the cap stays under the hand
    double n = cur + dpx * (shift ? CT::kFineFactor : 1.0) / full;
    if (bipolar(c.id) && !shift) {   // the detent holds the default for 6 px of travel
        const double dn = defaultNormalized(d);
        const bool crossing = (cur - dn) * (n - dn) <= 0 && cur != n;
        if (crossing && !detentHeld_) { detentHeld_ = true; n = dn; dragPx_ = 0; }
        else if (detentHeld_) {
            dragPx_ += dpx;
            if (std::abs(dragPx_) < CT::kDetentWidthPx) n = dn;
            else {
                detentHeld_ = false;
                n = dn + (dragPx_ > 0 ? 1 : -1) * (std::abs(dragPx_) - CT::kDetentWidthPx) / full;
            }
        }
    }
    performGesture(c.id, n);
}

void Faceplate::onMouseUpEvent(MouseUpEvent& e) {
    e.consumed = true;
    if (drag_ < 0) return;
    const Ctl c = ctls_[static_cast<size_t>(drag_)];
    if (!dragMoved_ && c.kind == Kind::Division) {   // a stepped control: click = next stop, Shift+click = previous (§2)
        const int j = step(c.id) / 3, dir = e.modifiers.has(ModifierKey::Shift) ? -1 : 1;
        stepDivision(c.id, j + dir > 6 ? -6 : j + dir < 0 ? 6 : dir);
    }
    endGesture();
    drag_ = -1;
    updateTag();
}
void Faceplate::onMouseCancelEvent(MouseCancelEvent& e) {
    if (drag_ >= 0) { endGesture(); drag_ = -1; }   // capture loss ends the gesture
    updateTag();
    e.consumed = true;
}
void Faceplate::onMouseExitEvent(MouseExitEvent&) { hover_ = -1; updateTag(); }

void Faceplate::onMouseWheelEvent(MouseWheelEvent& e) {
    const int i = hitTest(e.mousePosition);
    if (i < 0) return;
    e.consumed = true;
    const Ctl& c = ctls_[static_cast<size_t>(i)];
    if (!turns(c) || !usable(c) || e.deltaY == 0 || drag_ >= 0 || typing_ >= 0) return;
    const auto& d = desc(paramIndex(c.id));
    // one gesture per wheel burst (ends 400 ms after the last notch, in tick())
    if (!inGesture_ || gestureId_ != c.id || wheelLastMs_ < 0) beginGesture(c.id);
    wheelLastMs_ = nowMs();
    hover_ = i;
    const int dir = e.deltaY > 0 ? 1 : -1;
    if (c.kind == Kind::Division) stepDivision(c.id, dir);
    else performGesture(c.id, norm(c.id) + dir * (isDiscrete(d) ? 1.0 / d.steps : (e.modifiers.has(ModifierKey::Shift) ? CT::kWheelFinePerNotch : CT::kWheelPerNotch)));
    updateTag();
}

void Faceplate::nudge(int idx, double amount) {
    const Ctl c = ctls_[static_cast<size_t>(idx)];
    if (!usable(c)) return;
    if (!turns(c)) return;
    const auto& d = desc(paramIndex(c.id));
    if (c.kind == Kind::Division) {
        beginGesture(c.id);
        stepDivision(c.id, amount > 0 ? 1 : -1);
        endGesture();
        return;
    }
    edit(c.id, std::clamp(norm(c.id) + (isDiscrete(d) ? (amount > 0 ? 1.0 : -1.0) / d.steps : amount), 0.0, 1.0));   // one gesture per key press
}

void Faceplate::setDefault(int idx) {
    const Ctl& c = ctls_[static_cast<size_t>(idx)];
    if (turns(c) && usable(c)) edit(c.id, defaultNormalized(desc(paramIndex(c.id))));
}

void Faceplate::startTyping(int idx) {
    const Ctl& c = ctls_[static_cast<size_t>(idx)];
    endGesture();
    drag_ = -1;
    typing_ = idx;
    typingId_ = c.id;
    typedFromNorm_ = norm(c.id);
    typedFrom_ = withTrueMinus(formatNormalized(desc(paramIndex(c.id)), typedFromNorm_));
    edit_.open(typedFrom_);   // all of it selected: the first key replaces it
    typedBad_ = typedConflict_ = false;
    typedState_ = ctrl_->stateSerial();
    updateTag();
}

void Faceplate::cancelTyping() {
    typing_ = -1;
    typingId_ = 0;
    typedBad_ = typedConflict_ = false;
    updateTag();
}

std::string Faceplate::typingHelp() const {
    const auto& d = desc(paramIndex(typingId_));
    if (typedBad_) return entryHint(d);
    const std::string t = edit_.text();
    const auto e = parseEntry(d, t);
    if (e.result == Entry::Result::Clamped) return "Goes to " + withTrueMinus(formatNormalized(d, e.normalized)) + ". Enter accepts.";
    if (typedConflict_) return "Now at " + withTrueMinus(formatNormalized(d, norm(typingId_))) + ". Enter sets yours.";
    return "";
}

bool Faceplate::commitTyping(Commit how) {
    if (typing_ < 0) return true;
    const uint32_t id = typingId_;
    const std::string t = edit_.text();
    if (t == typedFrom_ || t.find_first_not_of(' ') == std::string::npos) { cancelTyping(); return true; }   // as shown, or empty: the exact value stays
    const auto e = parseEntry(desc(paramIndex(id)), t);
    if (e.result == Entry::Result::Bad) { typedBad_ = true; updateTag(); return false; }
    if (how == Commit::Blur && e.result == Entry::Result::Clamped) { updateTag(); return false; }   // the tag shows where it would go
    if (how == Commit::Blur && typedConflict_) { cancelTyping(); return true; }                     // automation moved it meanwhile: leave it
    cancelTyping();
    if (e.normalized != norm(id)) edit(id, e.normalized);   // one gesture
    return true;
}

bool Faceplate::typeKey(KeyboardEvent& e) {
    const bool shift = e.modifiers.has(ModifierKey::Shift), ctrl = (e.modifiers.has(ModifierKey::Control) || e.modifiers.has(ModifierKey::Super)) && !e.modifiers.has(ModifierKey::Alt);   // AltGr types
    const std::string before = edit_.text();
    switch (e.virt) {
    case VirtualKey::Return: case VirtualKey::Enter: commitTyping(Commit::Enter); return true;
    case VirtualKey::Escape: cancelTyping(); return true;
    case VirtualKey::Tab: {
        const int at = typing_;
        if (!commitTyping(Commit::Enter)) return true;
        focus_ = at;          // and on to the next control
        return false;
    }
    case VirtualKey::Left: ctrl ? edit_.home(shift) : edit_.left(shift); break;
    case VirtualKey::Right: ctrl ? edit_.end(shift) : edit_.right(shift); break;
    case VirtualKey::Home: edit_.home(shift); break;
    case VirtualKey::End: edit_.end(shift); break;
    case VirtualKey::Back: edit_.backspace(); break;
    case VirtualKey::Delete: edit_.del(); break;
    case VirtualKey::Space: edit_.insert(" "); break;
    default:
        if (ctrl) {
            const char32_t k = e.character < 32 ? e.character + 96 : (e.character | 32);
            if (k == 'a') edit_.selectAll();
            else if (k == 'c' || k == 'x') {
                const std::string sel = edit_.selected();
                if (!sel.empty() && getFrame()) getFrame()->setClipboard(CDropSource::create(sel.data(), static_cast<uint32_t>(sel.size()), IDataPackage::kText));
                if (k == 'x' && !sel.empty()) edit_.backspace();
            } else if (k == 'v' && getFrame()) {
                if (auto clip = getFrame()->getClipboard())
                    for (uint32_t i = 0; i < clip->getCount(); ++i) {
                        if (clip->getDataType(i) != IDataPackage::kText) continue;
                        const void* p = nullptr;
                        IDataPackage::Type type;
                        const uint32_t n = clip->getData(i, p, type);
                        std::string v(static_cast<const char*>(p), p ? n : 0);
                        while (!v.empty() && v.back() == '\0') v.pop_back();
                        if (!edit_.insert(v)) { typedBad_ = true; updateTag(); return true; }   // several lines, or too long
                        break;
                    }
            }
        } else if (e.character >= 32 && e.character != 127) edit_.insert(four::ui::toUtf8(std::u32string(1, e.character)));
    }
    if (edit_.text() != before) typedBad_ = false;
    updateTag();
    return true;
}

void Faceplate::looseFocus() {
    // Another part of the editor was clicked: the same as a click elsewhere on the face, but focus has already gone, so
    // whatever is not accepted is dropped. The window itself lost the focus (no new focus view): nothing is written.
    if (typing_ >= 0) {
        if (getFrame() && getFrame()->getFocusView()) commitTyping(Commit::Blur);
        if (typing_ >= 0) cancelTyping();
    }
    CView::looseFocus();
}

void Faceplate::focusFirst(bool fromEnd) {
    const int n = static_cast<int>(ctls_.size());
    focus_ = -1;
    for (int k = 0; k < n; ++k) {
        const int i = fromEnd ? n - 1 - k : k;
        if (usable(ctls_[static_cast<size_t>(i)])) { focus_ = i; break; }
    }
    updateTag();
    invalid();
}
void Faceplate::clearFocus() { focus_ = -1; updateTag(); invalid(); }

void Faceplate::onKeyboardEvent(KeyboardEvent& e) {
    if (e.type != EventType::KeyDown) return;
    const bool shift = e.modifiers.has(ModifierKey::Shift);
    if (typing_ >= 0 && typeKey(e)) { e.consumed = true; return; }   // every key, so none reaches the host while typing
    if (focus_ < 0) {
        if (e.virt == VirtualKey::Escape) return;
        if (e.virt != VirtualKey::Tab) return;
        focusFirst(shift);
        e.consumed = true;
        return;
    }
    const int n = static_cast<int>(ctls_.size());
    const bool turn = turns(ctls_[static_cast<size_t>(focus_)]);
    switch (e.virt) {
    case VirtualKey::Tab: {
        int i = focus_;
        for (;;) {
            i += shift ? -1 : 1;
            if (i < 0 || i >= n) { clearFocus(); if (onFocusLeave) onFocusLeave(!shift); e.consumed = true; return; }
            if (usable(ctls_[static_cast<size_t>(i)])) break;
        }
        invalidCtl(focus_);
        focus_ = i;
        break;
    }
    case VirtualKey::Right: case VirtualKey::Up: nudge(focus_, shift ? CT::kKeyFineStep : CT::kKeyStep); break;
    case VirtualKey::Left: case VirtualKey::Down: nudge(focus_, -(shift ? CT::kKeyFineStep : CT::kKeyStep)); break;
    case VirtualKey::PageUp: nudge(focus_, CT::kKeyPageStep); break;
    case VirtualKey::PageDown: nudge(focus_, -CT::kKeyPageStep); break;
    case VirtualKey::Home: case VirtualKey::Delete: case VirtualKey::Back: setDefault(focus_); break;
    case VirtualKey::Return: case VirtualKey::Enter: case VirtualKey::F2:
        if (turn) startTyping(focus_);
        else press(focus_);
        break;
    case VirtualKey::Space: if (!turn) press(focus_); break;
    case VirtualKey::Escape: clearFocus(); break;
    default: return;
    }
    if (focus_ >= 0) invalidCtl(focus_);
    updateTag();
    e.consumed = true;
}

bool Faceplate::removed(CView* parent) {
    typing_ = -1;   // an unfinished entry is never written
    endGesture();
    return CView::removed(parent);
}

// ------------------------------------------------------------------------------------------------ animation
double Faceplate::cartOffset() const {
    const double t = nowMs() - animT0_;
    switch (anim_) {
    case Anim::Empty: return L::kTravel;
    case Anim::Out: return fromX_ + (L::kTravel - fromX_) * smooth(t / 100.0);
    case Anim::In: return L::kTravel * (1.0 - smooth(t / 140.0));
    default: return 0.0;
    }
}

bool Faceplate::tick() {
    bool relayout = false, whole = false;
    for (int i = 0; i < kNumParams; ++i) {
        const auto id = desc(i).id;
        const double v = norm(id);
        if (v == shown_[static_cast<size_t>(i)]) continue;
        shown_[static_cast<size_t>(i)] = v;
        if (id == kMode || id == kTimeSource) relayout = whole = true;
        for (size_t k = 0; k < ctls_.size(); ++k)
            if (ctls_[k].id == id || (id == kProcessorOn && ctls_[k].kind == Kind::Selector)) invalidCtl(static_cast<int>(k));
    }
    if (typing_ >= 0) {
        if (ctrl_->stateSerial() != typedState_) cancelTyping();                      // another preset or project state
        else if (norm(typingId_) != typedFromNorm_ && !typedConflict_) typedConflict_ = true;   // automation or the host moved it
    }
    // the end of a wheel burst closes its gesture
    if (inGesture_ && wheelLastMs_ > 0 && drag_ < 0 && nowMs() - wheelLastMs_ >= CT::kWheelGestureIdleMs) endGesture();
    nnv::Telemetry t;
    if (ctrl_ && ctrl_->telemetry(t)) { tele_ = t; haveTele_ = true; }
    // the slot: the newest wish wins; a cartridge on its way in turns round where it is
    const int target = cartTarget();
    const double now = nowMs();
    const Anim before = anim_;
    auto show = [&](int c) { if (c != cart_) { cart_ = c; relayout = true; } };
    if (reducedMotion_) {
        const Anim want = target >= 0 ? Anim::Seated : Anim::Empty;
        if (target >= 0) show(target);
        anim_ = want;
    }
    switch (anim_) {
    case Anim::Empty: if (target >= 0) { show(target); anim_ = Anim::In; animT0_ = now; } break;
    case Anim::Seated: if (target != cart_) { anim_ = Anim::Out; animT0_ = now; fromX_ = 0; } break;
    case Anim::Out:
        if (now - animT0_ >= 100) {
            if (target >= 0) { show(target); anim_ = Anim::In; animT0_ = now; }
            else anim_ = Anim::Empty;
        }
        break;
    case Anim::In:
        if (target != cart_) { fromX_ = cartOffset(); anim_ = Anim::Out; animT0_ = now; }
        else if (now - animT0_ >= 140) anim_ = Anim::Seated;
        break;
    }
    if (relayout) layout();
    if (typing_ >= 0 && !usable(ctls_[static_cast<size_t>(typing_)])) cancelTyping();   // ejected, or Nudge without SYNC
    if (whole) invalid();
    const bool moving = anim_ == Anim::Out || anim_ == Anim::In;
    if (moving || anim_ != before) invalidRect(rect(L::kLip[0], L::kSlot[1] - 6, kW - L::kLip[0], L::kSlot[3] + 14));
    updateTag();
    return moving;
}

// ------------------------------------------------------------------------------------------------ drawing
void Faceplate::drawStatic(CDrawContext* ctx) {
    if (auto* f = images().get("face")) ctx->drawBitmap(f, CRect(0, 0, kW, kH));
    else {
        ctx->setFillColor(argb(L::kPlateBase));
        ctx->drawRect(CRect(0, 0, kW, kH), kDrawFilled);
    }
    const bool dual = step(kMode) == 1, sync = step(kTimeSource) == 1;
    if (dual && sync) return;   // the face itself
    if (auto* p = images().get(dual ? "time_dual_free" : sync ? "time_single_sync" : "time_single_free")) ctx->drawBitmap(p, rect(L::kTimeImage));
}

void Faceplate::cell(CDrawContext* ctx, const char* sheet, int col, int row, double size, double anchor, CPoint at, double turnDeg, float alpha) {
    auto* b = images().get(sheet);
    if (!b) return;
    const CRect to = rect(at.x - anchor, at.y - anchor, size, size);
    const CPoint from(col * size, row * size);
    if (std::abs(turnDeg) < 1e-3) { ctx->drawBitmap(b, to, from, alpha); return; }
    CDrawContext::Transform t(*ctx, CGraphicsTransform().rotate(turnDeg, at));
    ctx->drawBitmap(b, to, from, alpha);
}

void Faceplate::drawTurning(CDrawContext* ctx, const Ctl& c, double dx, float alpha) {
    // the nearest rendered position, turned by the rest (at most 1.4 degrees): light and shadow stay where they are
    const double f = std::clamp(position(c), 0.0, 1.0) * L::kFrames;
    const int i = static_cast<int>(std::lround(f));
    const double rest = (f - i) * kFrameDeg, whole = -kSweep / 2 + f * kFrameDeg;
    const CPoint at(c.c.x + dx, c.c.y);
    // The painted line of the round knobs: flat paint in the render, so it is drawn at its exact angle. (Not a turned
    // image: VSTGUI's Direct2D backend clips an image to the box of its two turned corners and loses it.)
    const double rad = whole * kPi / 180.0, sx = std::sin(rad), sy = -std::cos(rad);
    auto mark = [&](double r0, double r1, double w, unsigned colour) {
        auto p = owned(ctx->createGraphicsPath());
        const double nx = -sy * w / 2, ny = sx * w / 2;
        p->beginSubpath(CPoint(at.x + sx * r0 + nx, at.y + sy * r0 + ny));
        p->addLine(CPoint(at.x + sx * r1 + nx, at.y + sy * r1 + ny));
        p->addLine(CPoint(at.x + sx * r1 - nx, at.y + sy * r1 - ny));
        p->addLine(CPoint(at.x + sx * r0 - nx, at.y + sy * r0 - ny));
        p->closeSubpath();
        ctx->setFillColor(argb(colour, alpha));
        ctx->drawGraphicsPath(p, CDrawContext::kPathFilled);
    };
    switch (c.art) {
    case L::kBig: cell(ctx, "knob_big", i % 10, i / 10, L::kBigCell, L::kBigC, at, rest, alpha); break;
    case L::kTone:
        cell(ctx, "knob_tone", i % 4, 0, L::kToneCell, L::kToneC, at, rest, alpha);
        mark(9.0, 22.2, 3.0, L::kPaint);
        mark(26.1, 28.7, 3.0, L::kPaint);
        break;
    default:
        cell(ctx, "knob_cart", i % 8, c.slot == 0 ? cart_ : 5, L::kCartCell, L::kCartC, at, rest, alpha);
        mark(0.5, 13.0, 2.6, L::kConsole);
        mark(15.0, 24.6, 2.6, L::kPaint);
    }
}

void Faceplate::drawMeter(CDrawContext* ctx, double dx) {
    const double v = norm(kResTune);
    constexpr int kPx = 2;
    const int w = static_cast<int>(L::kMeter[2]) * kPx, h = static_cast<int>(L::kMeter[3]) * kPx;
    const Strip &s = coverage("tune_strip.png"), &veil = coverage("tune_veil.png");
    if (s.w > 0 && (!meter_ || meterFor_ != v)) {
        // each row of the window looks at one spot of the drum: read the unrolled ink there, over the width it covers
        auto pb = getPlatformFactory().createBitmap(CPoint(w, h));
        if (!pb) return;
        auto bmp = makeOwned<CBitmap>(pb);
        if (auto px = owned(CBitmapPixelAccess::create(bmp, false))) {
            const double note = toPhysical(desc(paramIndex(kResTune)), v), degRad = L::kMeterDeg * kPi / 180.0;
            const double perRow = L::kStripPerSt * L::kStripK;
            const int cw = s.w / w;
            for (int y = 0; y < h; ++y) {
                auto rowAt = [&](double yy) {
                    const double q = std::clamp((yy / kPx - L::kMeter[3] / 2) / L::kMeterR, -0.999, 0.999);
                    return (L::kStripTop - (note - std::asin(q) / degRad)) * perRow;
                };
                const double a = rowAt(y), b = rowAt(y + 1);
                for (int x = 0; x < w; ++x) {
                    double sum = 0, wt = 0;
                    for (int r = static_cast<int>(std::floor(a)); r < b; ++r) {
                        const double cover = std::min(b, r + 1.0) - std::max(a, static_cast<double>(r));
                        if (cover <= 0) continue;
                        wt += cover * cw;
                        if (r < 0 || r >= s.h) continue;
                        for (int k = 0; k < cw; ++k) sum += cover * s.a[static_cast<size_t>(r * s.w + x * cw + k)];
                    }
                    double ink = wt > 0 ? sum / wt : 0.0;
                    if (veil.w == w && veil.h == h) ink *= 1.0 - veil.a[static_cast<size_t>(y * w + x)] / 255.0;   // under glass and marker
                    px->setPosition(static_cast<uint32_t>(x), static_cast<uint32_t>(y));
                    px->setColor(CColor(46, 34, 26, static_cast<uint8_t>(std::clamp(ink, 0.0, 255.0))));
                }
            }
        }
        pb->setScaleFactor(kPx);
        meter_ = bmp;
        meterFor_ = v;
    }
    CRect r = rect(L::kMeter);
    r.offset(dx, 0);
    if (meter_) ctx->drawBitmap(meter_, r);
}

void Faceplate::drawFocus(CDrawContext* ctx, const Ctl& c, double dx) {
    // the bar's focus outline (CONTROL_BEHAVIOUR_SPEC §5): a second outline 2 px outside the control, in the print's ink
    ctx->setLineWidth(1.5);
    ctx->setLineStyle(kLineSolid);
    ctx->setFrameColor(argb(c.onCart ? L::kCream : L::kInk, 0.8));
    auto p = owned(ctx->createGraphicsPath());
    if (c.kind == Kind::Knob || c.kind == Kind::Division) p->addEllipse(centered(CPoint(c.c.x + dx, c.c.y), c.d + 6, c.d + 6));
    else {
        CRect r = c.hit;
        if (c.kind != Kind::Fader) r.extend(4, 4);
        r.offset(dx, 0);
        p->addRoundRect(r, c.kind == Kind::Meter ? 10 : std::min(r.getHeight() / 2, 21.0));
    }
    ctx->drawGraphicsPath(p, CDrawContext::kPathStroked);
}

void Faceplate::drawTag(CDrawContext* ctx) {
    if (tag_ < 0) return;
    const bool typing = typing_ == tag_;
    const CRect r = tagRect(tag_);
    auto p = owned(ctx->createGraphicsPath());
    p->addRoundRect(r, 13);
    ctx->setFillColor(argb(L::kDeep, 0.97));
    ctx->drawGraphicsPath(p, CDrawContext::kPathFilled);
    ctx->setFrameColor(argb(L::kCream, typing ? 0.9 : 0.35));
    ctx->setLineWidth(typing ? 1.5 : 1);
    ctx->drawGraphicsPath(p, CDrawContext::kPathStroked);
    auto line = [&](const std::string& s, float size, double cy, double a) {
        const auto t = four::ui::monoText(s, size);
        four::ui::draw::text(ctx, t, r.getCenter().x - t.width() / 2, t.baselineFor(static_cast<float>(cy)), argb(L::kCream, a));
    };
    if (typing) {
        // the entry: scrolled so the caret is always inside, selection behind the text, a plain caret line
        const auto all = four::ui::monoText(edit_.text(), 13.f), head = four::ui::monoText(edit_.beforeCaret(), 13.f);
        const double pad = 12, room = r.getWidth() - 2 * pad, caret = head.width();
        const double shift = all.width() <= room ? (room - all.width()) / 2 : -std::clamp(caret - room * 0.8, 0.0, all.width() - room);
        const double x0 = r.left + pad + shift;
        CRect old;
        ctx->getClipRect(old);
        CRect in(r.left + pad - 2, r.top + 2, r.right - pad + 2, r.top + 24);
        in.bound(old);
        ctx->setClipRect(in);
        if (edit_.hasSelection()) {
            const double a = x0 + four::ui::monoText(edit_.before(), 13.f).width();
            ctx->setFillColor(argb(L::kCream, 0.28));
            ctx->drawRect(CRect(a - 1, r.top + 4.5, a + four::ui::monoText(edit_.selected(), 13.f).width() + 1, r.top + 21.5), kDrawFilled);
        }
        four::ui::draw::text(ctx, all, x0, all.baselineFor(static_cast<float>(r.top + 13)), argb(L::kCream));
        ctx->setFillColor(argb(L::kCream));
        ctx->drawRect(CRect(x0 + caret, r.top + 5, x0 + caret + 1.2, r.top + 21), kDrawFilled);
        ctx->setClipRect(old);
    } else line(tagText_, 13.f, r.top + 13, 1.0);
    if (!tagHelp_.empty()) line(tagHelp_, 11.f, r.top + 30, 0.85);
}

void Faceplate::draw(CDrawContext* ctx) {
    ctx->setDrawMode(kAntiAliasing | kNonIntegralMode);
    ctx->setBitmapInterpolationQuality(BitmapInterpolationQuality::kHigh);
    CRect dirty;
    ctx->getClipRect(dirty);
    drawStatic(ctx);
    auto near = [&](const Ctl& c) { CRect r = c.hit; r.extend(36, 36); return meets(r, dirty); };

    for (const Ctl& c : ctls_) {   // lit keys: the same panel, rendered with every key lit
        if (c.key < 0 || !lit(c) || !near(c)) continue;
        const auto& k = L::kKeys[c.key];
        if (auto* a = images().get("keys")) ctx->drawBitmap(a, rect(k.tx, k.ty, k.tw, k.th), CPoint(k.ax, k.ay));
    }
    const CRect bay = rect(L::kLip[0], L::kSlot[1] - 4, kW - L::kLip[0], L::kSlot[3] + 8);
    if (anim_ != Anim::Empty && meets(bay, dirty)) {
        const double dx = cartOffset();
        CRect slot = rect(L::kSlot);
        slot.bound(dirty);
        if (!slot.isEmpty()) {
            ctx->setClipRect(slot);
            CRect r = rect(L::kCartImage);
            r.offset(dx, 0);
            if (auto* b = images().get("cart_" + std::to_string(cart_))) ctx->drawBitmap(b, r);
            for (size_t i = 0; i < ctls_.size(); ++i) {
                const Ctl& c = ctls_[i];
                if (!c.onCart) continue;
                if (c.kind == Kind::Meter) drawMeter(ctx, dx);
                else drawTurning(ctx, c, dx, 1.f);
                if (static_cast<int>(i) == focus_) drawFocus(ctx, c, dx);
            }
            ctx->setClipRect(dirty);
        }
        if (auto* b = images().get("lip")) ctx->drawBitmap(b, rect(L::kLip));   // the lock bar holds it down
    }
    for (size_t i = 0; i < ctls_.size(); ++i) {
        const Ctl& c = ctls_[i];
        if (c.onCart || !near(c)) continue;
        if (c.kind == Kind::Fader) {
            const double x = L::kNudge[0] + norm(c.id) * (L::kNudge[1] - L::kNudge[0]);
            if (auto* b = images().get("nudge"))
                ctx->drawBitmap(b, rect(x - L::kNudgeCell[2], L::kNudge[2] - L::kNudgeCell[3], L::kNudgeCell[0], L::kNudgeCell[1]), CPoint(0, 0), c.enabled ? 1.f : 0.45f);
        } else if (turns(c)) drawTurning(ctx, c, 0, 1.f);
        if (static_cast<int>(i) == focus_) drawFocus(ctx, c, 0);
    }
    drawTag(ctx);
    setDirty(false);
}

} // namespace nnv::vst
