#include "four_views.h"
#include "generated/FourFontMetrics.h"
#include "vstgui/lib/cdrawcontext.h"
#include "vstgui/lib/cframe.h"
#include "vstgui/lib/cgradient.h"
#include "vstgui/lib/cgraphicspath.h"
#include "vstgui/lib/cgraphicstransform.h"
#include "vstgui/lib/coffscreencontext.h"
#include "vstgui/lib/events.h"
#include <algorithm>
#include <cmath>
#include <unordered_map>

using namespace VSTGUI;

namespace four::ui {

namespace {
constexpr double kPi = 3.14159265358979323846;
CRect cr(const Rect& r) { return CRect(r.x, r.y, r.right(), r.bottom()); }
} // namespace

// =================================================================================================================
// drawing helpers
// =================================================================================================================
namespace draw {

CColor argb(unsigned v) {
    return CColor(static_cast<uint8_t>(v >> 16), static_cast<uint8_t>(v >> 8), static_cast<uint8_t>(v), static_cast<uint8_t>(v >> 24));
}
CColor ink(InkMode m) { return argb(m == InkMode::light ? topbar::lightInk::kInk : topbar::darkInk::kInk); }
CColor withAlpha(CColor c, double a) {
    c.alpha = static_cast<uint8_t>(std::lround(std::clamp(a, 0.0, 1.0) * 255.0));
    return c;
}
CColor mulAlpha(CColor c, double a) { return withAlpha(c, c.alpha / 255.0 * a); }

double deviceScale(CDrawContext* ctx) {
    const auto& t = ctx->getCurrentTransform();
    return std::max(0.25, std::abs(t.m11) * ctx->getScaleFactor());
}
double strokeFor(CDrawContext* ctx) {
    const double s = deviceScale(ctx);
    return std::max(1.0, std::round(topbar::kStroke * s)) / s;
}
Rect snap(CDrawContext* ctx, Rect r) {
    // device pixel boundaries in the context's own (logical) space; the frame offset is whole pixels
    const double s = deviceScale(ctx);
    const double x0 = std::round(r.x * s) / s, y0 = std::round(r.y * s) / s;
    const double x1 = std::round(r.right() * s) / s, y1 = std::round(r.bottom() * s) / s;
    return {static_cast<float>(x0), static_cast<float>(y0), static_cast<float>(x1 - x0), static_cast<float>(y1 - y0)};
}

namespace {
struct GlyphIndex {
    std::unordered_map<char32_t, std::pair<int, int>> ui, mono;
    GlyphIndex() {
        for (auto& o : metrics::ui::kOutlines) ui[o.c] = {o.offset, o.count};
        for (auto& o : metrics::mono::kOutlines) mono[o.c] = {o.offset, o.count};
    }
};
const GlyphIndex& glyphs() { static const GlyphIndex g; return g; }

void addGlyph(CGraphicsPath* p, const float* d, int n, double x, double y, double s) {
    double cx = 0, cy = 0;
    bool open = false;
    for (int i = 0; i < n;) {
        const int op = static_cast<int>(d[i]);
        auto X = [&](int k) { return x + d[i + k] * s; };
        auto Y = [&](int k) { return y + d[i + k] * s; };
        switch (op) {
        case 0:
            if (open) p->closeSubpath();
            p->beginSubpath(CPoint(X(1), Y(2))); cx = X(1); cy = Y(2); open = true; i += 3; break;
        case 1: p->addLine(CPoint(X(1), Y(2))); cx = X(1); cy = Y(2); i += 3; break;
        case 2: {   // quadratic -> cubic
            const double qx = X(1), qy = Y(2), ex = X(3), ey = Y(4);
            p->addBezierCurve(CPoint(cx + 2.0 / 3.0 * (qx - cx), cy + 2.0 / 3.0 * (qy - cy)),
                              CPoint(ex + 2.0 / 3.0 * (qx - ex), ey + 2.0 / 3.0 * (qy - ey)), CPoint(ex, ey));
            cx = ex; cy = ey; i += 5; break;
        }
        case 3: p->addBezierCurve(CPoint(X(1), Y(2)), CPoint(X(3), Y(4)), CPoint(X(5), Y(6))); cx = X(5); cy = Y(6); i += 7; break;
        default: if (open) p->closeSubpath(); open = false; i += 1; break;
        }
    }
    if (open) p->closeSubpath();
}

SharedPointer<CGraphicsPath> textPath(CDrawContext* ctx, const Text& t, double x, double baseline) {
    auto path = owned(ctx->createGraphicsPath());
    if (!path) return path;
    const auto u = toU32(t.text);
    const auto pos = t.positions();
    const auto& idx = t.face == Face::ui ? glyphs().ui : glyphs().mono;
    const float* data = t.face == Face::ui ? metrics::ui::kOutlineData : metrics::mono::kOutlineData;
    for (size_t i = 0; i < u.size(); ++i) {
        auto it = idx.find(u[i]);
        if (it == idx.end()) it = idx.find(U'?');   // a character the font lacks
        if (it == idx.end()) continue;
        addGlyph(path, data + it->second.first, it->second.second, x + pos[i], baseline, t.size);
    }
    return path;
}
} // namespace

void text(CDrawContext* ctx, const Text& t, double x, double baseline, CColor c) {
    auto p = textPath(ctx, t, x, baseline);
    if (!p) return;
    ctx->setFillColor(c);
    ctx->drawGraphicsPath(p, CDrawContext::kPathFilled);
}

void inkText(CDrawContext* ctx, const Text& t, double x, double baseline, CColor c, InkMode m, bool withShadow) {
    auto p = textPath(ctx, t, x, baseline);
    if (!p) return;
    if (withShadow) {
        const bool light = m == InkMode::light;
        const auto col = argb(light ? topbar::lightInk::kTextShadowArgb : topbar::darkInk::kTextShadowArgb);
        const double dx = light ? topbar::lightInk::kTextShadowX : topbar::darkInk::kTextShadowX;
        const double dy = light ? topbar::lightInk::kTextShadowY : topbar::darkInk::kTextShadowY;
        const double blur = light ? topbar::lightInk::kTextShadowBlur : topbar::darkInk::kTextShadowBlur;
        if (blur > 0) {   // a 1 px blur as a small 3 x 3 tent of offset copies (same total weight)
            static const double w[3] = {0.25, 0.5, 0.25};
            for (int i = -1; i <= 1; ++i)
                for (int j = -1; j <= 1; ++j) {
                    CGraphicsTransform tr;
                    tr.translate(dx + i * blur * 0.5, dy + j * blur * 0.5);
                    ctx->setFillColor(mulAlpha(col, w[i + 1] * w[j + 1] * 1.6));
                    ctx->drawGraphicsPath(p, CDrawContext::kPathFilled, &tr);
                }
        } else {
            CGraphicsTransform tr;
            tr.translate(dx, dy);
            ctx->setFillColor(col);
            ctx->drawGraphicsPath(p, CDrawContext::kPathFilled, &tr);
        }
    }
    ctx->setFillColor(c);
    ctx->drawGraphicsPath(p, CDrawContext::kPathFilled);
}

namespace {
SharedPointer<CGraphicsPath> cutPath(CDrawContext* ctx, Rect r, double s) {
    const double c = topbar::kCutOffset * r.h / topbar::kControlHeight;
    auto p = owned(ctx->createGraphicsPath());
    p->beginSubpath(CPoint(r.x + s, r.y + s));
    p->addLine(CPoint(r.right() - c - s, r.y + s));
    p->addLine(CPoint(r.right() - s, r.bottom() - s));
    p->addLine(CPoint(r.x + c + s, r.bottom() - s));
    p->closeSubpath();
    return p;
}
} // namespace

void cutFill(CDrawContext* ctx, Rect r, double inset, CColor fill) {
    auto p = cutPath(ctx, r, inset);
    ctx->setFillColor(fill);
    ctx->drawGraphicsPath(p, CDrawContext::kPathFilled);
}

void cutFrame(CDrawContext* ctx, Rect r, CColor stroke, CColor fill, bool outline) {
    const double sw = strokeFor(ctx);
    auto p = cutPath(ctx, snap(ctx, r), sw * 0.5);
    if (fill.alpha > 0) {
        ctx->setFillColor(fill);
        ctx->drawGraphicsPath(p, CDrawContext::kPathFilled);
    }
    if (outline) {
        ctx->setLineWidth(sw);
        ctx->setLineStyle(CLineStyle(CLineStyle::kLineCapButt, CLineStyle::kLineJoinMiter));
        ctx->setFrameColor(stroke);
        ctx->drawGraphicsPath(p, CDrawContext::kPathStroked);
    }
}

void icon(CDrawContext* ctx, const std::string& name, Rect box, CColor c) {
    // the reference page's 14 x 14 icons (juce/four_ui FourStyle.cpp), as paths
    const double k = box.w / 14.0;
    auto P = [&](double x, double y) { return CPoint(box.x + x * k, box.y + y * k); };
    ctx->setFrameColor(c);
    ctx->setFillColor(c);
    ctx->setLineStyle(CLineStyle(CLineStyle::kLineCapButt, CLineStyle::kLineJoinMiter));
    auto stroke = [&](SharedPointer<CGraphicsPath> p, double w) {
        ctx->setLineWidth(w * k);
        ctx->drawGraphicsPath(p, CDrawContext::kPathStroked);
    };
    auto path = [&] { return owned(ctx->createGraphicsPath()); };
    if (name == "dots") {
        for (double cx : {3.0, 7.0, 11.0}) {
            auto p = path();
            p->addEllipse(CRect(P(cx - 1.3, 7 - 1.3), CPoint(2.6 * k, 2.6 * k)));
            ctx->drawGraphicsPath(p, CDrawContext::kPathFilled);
        }
    } else if (name == "chevron-left") {
        auto p = path(); p->beginSubpath(P(9, 2)); p->addLine(P(4, 7)); p->addLine(P(9, 12)); stroke(p, 1.8);
    } else if (name == "chevron-right") {
        auto p = path(); p->beginSubpath(P(5, 2)); p->addLine(P(10, 7)); p->addLine(P(5, 12)); stroke(p, 1.8);
    } else if (name == "disk") {
        auto p = path();
        p->beginSubpath(P(2, 2)); p->addLine(P(10, 2)); p->addLine(P(12, 4)); p->addLine(P(12, 12)); p->addLine(P(2, 12)); p->closeSubpath();
        p->beginSubpath(P(4.5, 2)); p->addLine(P(4.5, 5.5)); p->addLine(P(9.5, 5.5)); p->addLine(P(9.5, 2));
        p->beginSubpath(P(4, 12)); p->addLine(P(4, 8.5)); p->addLine(P(10, 8.5)); p->addLine(P(10, 12));
        stroke(p, 1.3);
    } else if (name == "revert") {
        // "M3.5 4.5A4.5 4.5 0 1 1 2.6 8.6": the large arc around (7, 7.1) from 3.5,4.5 clockwise to 2.6,8.6
        auto p = path();
        const double cx = 7.0, cy = 7.0, r = 4.5;
        const double a0 = std::atan2(4.5 - cy, 3.5 - cx), a1 = std::atan2(8.6 - cy, 2.6 - cx);
        double sweep = a1 - a0;
        while (sweep <= 0) sweep += 2 * kPi;   // clockwise on screen (y down) = increasing angle
        const int n = 24;
        p->beginSubpath(P(3.5, 4.5));
        for (int i = 1; i <= n; ++i) {
            const double a = a0 + sweep * i / n;
            p->addLine(P(cx + r * std::cos(a), cy + r * std::sin(a)));
        }
        stroke(p, 1.5);
        auto q = path(); q->beginSubpath(P(1.5, 1.8)); q->addLine(P(1.5, 5.4)); q->addLine(P(5.1, 5.4)); stroke(q, 1.5);
    } else if (name == "gear") {
        auto p = path(); p->addEllipse(CRect(P(4.8, 4.8), CPoint(4.4 * k, 4.4 * k))); stroke(p, 1.4);
        auto q = path();
        const double seg[8][4] = {{7, 1, 7, 3.2}, {7, 10.8, 7, 13}, {1, 7, 3.2, 7}, {10.8, 7, 13, 7},
                                  {2.8, 2.8, 4.4, 4.4}, {9.6, 9.6, 11.2, 11.2}, {2.8, 11.2, 4.4, 9.6}, {9.6, 4.4, 11.2, 2.8}};
        for (auto& s : seg) { q->beginSubpath(P(s[0], s[1])); q->addLine(P(s[2], s[3])); }
        stroke(q, 1.4);
    }
}

void glyph(CDrawContext* ctx, char32_t ch, Rect b, CColor c, double strokePx) {
    // shapes for the few symbols the two fonts lack (as the JUCE module)
    auto p = owned(ctx->createGraphicsPath());
    ctx->setFillColor(c);
    ctx->setFrameColor(c);
    if (ch == 0x25BC) {
        p->beginSubpath(CPoint(b.x, b.y)); p->addLine(CPoint(b.right(), b.y)); p->addLine(CPoint(b.cx(), b.bottom())); p->closeSubpath();
        ctx->drawGraphicsPath(p, CDrawContext::kPathFilled);
    } else if (ch == 0x2715) {
        p->beginSubpath(CPoint(b.x, b.y)); p->addLine(CPoint(b.right(), b.bottom()));
        p->beginSubpath(CPoint(b.right(), b.y)); p->addLine(CPoint(b.x, b.bottom()));
        ctx->setLineWidth(strokePx);
        ctx->setLineStyle(CLineStyle(CLineStyle::kLineCapButt));
        ctx->drawGraphicsPath(p, CDrawContext::kPathStroked);
    } else if (ch == 0x2605) {
        const double cx = b.cx(), cy = b.cy(), ro = b.w * 0.5, ri = b.w * 0.21;
        for (int i = 0; i < 10; ++i) {
            const double a = i * kPi / 5.0, r = i % 2 ? ri : ro;
            const CPoint pt(cx + r * std::sin(a), cy - r * std::cos(a));
            if (i == 0) p->beginSubpath(pt); else p->addLine(pt);
        }
        p->closeSubpath();
        ctx->drawGraphicsPath(p, CDrawContext::kPathFilled);
    }
}

SharedPointer<CBitmap> blurred(CBitmap* src, double sigma) {
    if (!src) return nullptr;
    auto in = owned(CBitmapPixelAccess::create(src, false));
    if (!in) return nullptr;
    const int w = static_cast<int>(in->getBitmapWidth()), h = static_cast<int>(in->getBitmapHeight());
    std::vector<float> a(static_cast<size_t>(w * h * 4)), b(a.size());
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            in->setPosition(static_cast<uint32_t>(x), static_cast<uint32_t>(y));
            CColor c;
            in->getColor(c);
            float* p = &a[static_cast<size_t>((y * w + x) * 4)];
            p[0] = c.red; p[1] = c.green; p[2] = c.blue; p[3] = c.alpha;
        }
    in = nullptr;
    if (sigma > 0) {
        const int r = static_cast<int>(std::ceil(sigma * 3.0));
        std::vector<float> k(static_cast<size_t>(2 * r + 1));
        float sum = 0;
        for (int i = -r; i <= r; ++i) sum += k[static_cast<size_t>(i + r)] = std::exp(-static_cast<float>(i * i) / static_cast<float>(2 * sigma * sigma));
        for (auto& v : k) v /= sum;
        auto pass = [&](const std::vector<float>& from, std::vector<float>& to, bool horiz) {
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x)
                    for (int ch = 0; ch < 4; ++ch) {
                        float s = 0;
                        for (int i = -r; i <= r; ++i) {
                            const int xx = horiz ? std::clamp(x + i, 0, w - 1) : x, yy = horiz ? y : std::clamp(y + i, 0, h - 1);
                            s += from[static_cast<size_t>((yy * w + xx) * 4 + ch)] * k[static_cast<size_t>(i + r)];
                        }
                        to[static_cast<size_t>((y * w + x) * 4 + ch)] = s;
                    }
        };
        pass(a, b, true);
        pass(b, a, false);
    }
    auto out = makeOwned<CBitmap>(CPoint(src->getWidth(), src->getHeight()), src->getPlatformBitmap() ? src->getPlatformBitmap()->getScaleFactor() : 1.0);
    auto px = owned(CBitmapPixelAccess::create(out, false));
    if (!px) return nullptr;
    for (int y = 0; y < h && y < static_cast<int>(px->getBitmapHeight()); ++y)
        for (int x = 0; x < w && x < static_cast<int>(px->getBitmapWidth()); ++x) {
            px->setPosition(static_cast<uint32_t>(x), static_cast<uint32_t>(y));
            const float* p = &a[static_cast<size_t>((y * w + x) * 4)];
            auto q = [](float v) { return static_cast<uint8_t>(std::clamp(std::lround(v), 0L, 255L)); };
            px->setColor(CColor(q(p[0]), q(p[1]), q(p[2]), q(p[3])));
        }
    return out;
}

SharedPointer<CBitmap> capture(CView* view, Rect area, double scale) {
    auto off = COffscreenContext::create(CPoint(area.w, area.h), scale);
    if (!off) return nullptr;
    off->beginDraw();
    {
        CDrawContext::Transform t(*off, CGraphicsTransform().translate(-area.x, -area.y));
        off->setClipRect(cr(area));
        view->draw(off);
    }
    off->endDraw();
    return shared(off->getBitmap());
}

} // namespace draw

// =================================================================================================================
// the bar
// =================================================================================================================
namespace {
constexpr float kLabelGap = 7.0f, kArrowGap = 6.0f, kArrowAdvanceEm = 0.78f;
const char* kKeyIds[] = {"prev", "next", "preset", "save", "revert", "a", "b", "copy", "paste", "settings", "menu", "bypass"};
} // namespace

TopBar::TopBar(const CRect& size) : CView(size) {
    setWantsFocus(true);
    relayout();
}

void TopBar::setInkMode(InkMode m) { ink_ = m; invalid(); }
void TopBar::setPlateBase(CColor c) { plateBase_ = c; invalid(); }
void TopBar::setProductName(const std::string& n) { productName_ = n; relayout(); }
void TopBar::setMarkImages(CBitmap* w, CBitmap* b) { markWhite_ = w; markBlack_ = b; relayout(); }
void TopBar::setPresetName(const std::string& n, bool e) {
    if (n == presetName_ && e == edited_) return;
    presetName_ = n; edited_ = e; invalid();
}
void TopBar::setActiveSlot(int s) { if (s != slot_) { slot_ = s; invalid(); } }
void TopBar::setBypassed(bool b) { if (b != bypassed_) { bypassed_ = b; invalid(); } }
void TopBar::setPasteEnabled(bool e) { if (e != pasteEnabled_) { pasteEnabled_ = e; invalid(); } }
void TopBar::setBackdrop(CBitmap* b) { backdrop_ = b; invalid(); }
void TopBar::setForcedState(const std::string& h, const std::string& p, const std::string& f) {
    forcedHover_ = h; forcedPressed_ = p; forcedFocus_ = f; invalid();
}

float TopBar::markAspect() const {
    CBitmap* img = markWhite_ ? markWhite_.get() : markBlack_.get();
    if (!img || img->getHeight() <= 0) return 0.0f;
    return static_cast<float>(img->getWidth() / img->getHeight());
}

void TopBar::relayout() {
    rows_ = layoutBar(static_cast<float>(getViewSize().getWidth()), productName_, markAspect(), items_, scale_);
    invalid();
}

void TopBar::setViewSize(const CRect& r, bool inv) {
    CView::setViewSize(r, inv);
    relayout();
}

bool TopBar::fits() const { return barFits(items_, static_cast<float>(getViewSize().getWidth()) / scale_); }

Rect TopBar::presetWindow() const {
    for (auto& it : items_)
        if (it.id == "preset") {
            const auto v = getViewSize();
            Rect r = it.r.scaled(scale_);
            r.x += static_cast<float>(v.left);
            r.y += static_cast<float>(v.top);
            return r;
        }
    return {};
}

bool TopBar::isKey(const std::string& id) const {
    for (auto* k : kKeyIds) if (id == k) return true;
    return false;
}
bool TopBar::enabled(const std::string& id) const { return id != "paste" || pasteEnabled_; }
bool TopBar::isOn(const std::string& id) const {
    return (id == "a" && slot_ == 0) || (id == "b" && slot_ == 1) || (id == "bypass" && bypassed_);
}

CPoint TopBar::toLayout(CPoint p) const {
    const auto v = getViewSize();
    return CPoint((p.x - v.left) / scale_, (p.y - v.top) / scale_);
}

std::string TopBar::keyAt(CPoint p) const {
    const auto q = toLayout(p);
    for (auto& it : items_)
        if (isKey(it.id) && it.r.contains(static_cast<float>(q.x), static_cast<float>(q.y))) return it.id;
    return {};
}

void TopBar::click(const std::string& id) {
    auto call = [](auto& fn) { if (fn) fn(); };
    if (!enabled(id)) return;
    if (id == "prev") call(onPrevPreset);
    else if (id == "next") call(onNextPreset);
    else if (id == "preset") call(onOpenPresetMenu);
    else if (id == "save") call(onSavePreset);
    else if (id == "revert") call(onRevertPreset);
    else if (id == "copy") call(onCopySlot);
    else if (id == "paste") call(onPasteSlot);
    else if (id == "settings") call(onSettings);
    else if (id == "menu") call(onMenu);
    else if (id == "a" || id == "b") { if (onSelectSlot) onSelectSlot(id == "a" ? 0 : 1); }
    else if (id == "bypass") call(onToggleBypass);
    invalid();
}

std::vector<std::string> TopBar::keyOrder() const {
    std::vector<std::string> v;
    for (auto& it : items_) if (isKey(it.id) && enabled(it.id)) v.push_back(it.id);
    return v;
}

void TopBar::focusFirst(bool fromEnd) {
    const auto o = keyOrder();
    focus_ = o.empty() ? std::string() : (fromEnd ? o.back() : o.front());
    invalid();
}
void TopBar::clearFocus() { focus_.clear(); invalid(); }

void TopBar::onMouseDownEvent(MouseDownEvent& e) {
    if (!e.buttonState.isLeft()) return;   // right-click: nothing in the bar
    pressed_ = keyAt(e.mousePosition);
    if (!enabled(pressed_)) pressed_.clear();
    focus_.clear();   // the focus ring is for keyboard use
    invalid();
    e.consumed = true;
}
void TopBar::onMouseMoveEvent(MouseMoveEvent& e) {
    const auto h = keyAt(e.mousePosition);
    if (h != hover_) { hover_ = h; invalid(); }
    e.consumed = true;
}
void TopBar::onMouseUpEvent(MouseUpEvent& e) {
    const auto id = keyAt(e.mousePosition);
    const auto was = pressed_;
    pressed_.clear();
    invalid();
    if (!was.empty() && id == was) click(id);
    e.consumed = true;
}
void TopBar::onMouseCancelEvent(MouseCancelEvent& e) { pressed_.clear(); invalid(); e.consumed = true; }
void TopBar::onMouseExitEvent(MouseExitEvent& e) { hover_.clear(); invalid(); e.consumed = true; }

void TopBar::onKeyboardEvent(KeyboardEvent& e) {
    if (e.type != EventType::KeyDown) return;
    if (focus_.empty()) {
        if (e.virt != VirtualKey::Tab) return;
        focusFirst(e.modifiers.has(ModifierKey::Shift));
        e.consumed = true;
        return;
    }
    const auto o = keyOrder();
    auto it = std::find(o.begin(), o.end(), focus_);
    if (e.virt == VirtualKey::Tab) {
        const bool back = e.modifiers.has(ModifierKey::Shift);
        if (it == o.end() || (back && it == o.begin()) || (!back && it + 1 == o.end())) {
            focus_.clear();
            invalid();
            if (onFocusLeave) onFocusLeave(!back);
        } else {
            focus_ = back ? *(it - 1) : *(it + 1);
            invalid();
        }
        e.consumed = true;
        return;
    }
    if (focus_ == "preset" && e.virt == VirtualKey::Left) { click("prev"); e.consumed = true; return; }
    if (focus_ == "preset" && e.virt == VirtualKey::Right) { click("next"); e.consumed = true; return; }
    if (e.virt == VirtualKey::Return || e.virt == VirtualKey::Enter || e.virt == VirtualKey::Space || e.character == ' ') {
        click(focus_);
        e.consumed = true;
    }
}

void TopBar::drawKey(CDrawContext* ctx, const BarItem& it) {
    const auto& id = it.id;
    const auto inkC = draw::ink(ink_);
    const bool on = isOn(id), en = enabled(id);
    const bool over = (hover_ == id && en) || forcedHover_ == id;
    const bool down = (pressed_ == id && en) || forcedPressed_ == id;
    const double alpha = en ? 1.0 : topbar::kDisabledOpacity;
    const Rect r = it.r;
    CColor fill(0, 0, 0, 0);
    if (id == "preset") fill = draw::argb(ink_ == InkMode::light ? topbar::lightInk::kPresetFillArgb : topbar::darkInk::kPresetFillArgb);
    if (over) fill = draw::withAlpha(inkC, topbar::kHoverFillOpacity);
    if (down) fill = draw::withAlpha(inkC, topbar::kPressedFillOpacity);
    if (on) fill = inkC;
    draw::cutFrame(ctx, r, draw::mulAlpha(inkC, alpha), draw::mulAlpha(fill, alpha), true);
    const auto c = draw::mulAlpha(on ? plateBase_ : inkC, alpha);
    const float cy = r.cy();
    if (id == "preset") {
        const Rect inner = r.reduced(topbar::kPresetPadX, 0);
        const float arrowW = kArrowAdvanceEm * topbar::kFontPresetArrowSize;
        const auto ed = monoText(edited_ ? barLabelFor("presetEdited") : std::string());
        const auto name = ellipsised(monoText(presetName_), inner.w - ed.width() - kArrowGap - arrowW);
        const float base = name.baselineFor(cy);
        draw::inkText(ctx, name, inner.x, base, c, ink_, true);
        if (edited_) draw::inkText(ctx, ed, inner.x + name.width(), base, c, ink_, true);
        const float s = topbar::kFontPresetArrowSize;
        draw::glyph(ctx, 0x25BC, {inner.right() - arrowW + 0.12f * s, cy - 0.22f * s, arrowW - 0.24f * s, 0.48f * s},
                    draw::mulAlpha(c, topbar::kFontPresetArrowOpacity));
        return;
    }
    const auto label = barLabelFor(id);
    const float w = barKeyContentWidth(id);
    float x = r.cx() - w * 0.5f;
    if (label.rfind("icon:", 0) == 0) {
        draw::icon(ctx, label.substr(5), {x, cy - topbar::kIconSize * 0.5f, topbar::kIconSize, topbar::kIconSize}, c);
        return;
    }
    if (id == "bypass") {
        const double lw = topbar::kLedWidth, lh = topbar::kLedHeight, lc = lh * topbar::kCutOffset / topbar::kControlHeight;
        const double ly = cy - lh * 0.5;
        auto led = [&](double grow) {
            auto p = owned(ctx->createGraphicsPath());
            p->beginSubpath(CPoint(x - grow, ly - grow));
            p->addLine(CPoint(x + lw - lc + grow, ly - grow));
            p->addLine(CPoint(x + lw + grow, ly + lh + grow));
            p->addLine(CPoint(x + lc - grow, ly + lh + grow));
            p->closeSubpath();
            return p;
        };
        if (bypassed_) {
            // the 5 px glow: widening rings of the LED's amber, fading out
            for (int k = 5; k >= 1; --k) {
                ctx->setFillColor(draw::withAlpha(draw::argb(topbar::kLed), 0.10 * (1.0 - (k - 1) / 5.0)));
                ctx->drawGraphicsPath(led(k * topbar::kLedGlowBlur / 5.0), CDrawContext::kPathFilled);
            }
            ctx->setFillColor(draw::argb(topbar::kLed));
        } else {
            ctx->setFillColor(draw::argb(ink_ == InkMode::light ? topbar::lightInk::kLedOffArgb : topbar::darkInk::kLedOffArgb));
        }
        ctx->drawGraphicsPath(led(0), CDrawContext::kPathFilled);
        x += static_cast<float>(lw) + kLabelGap;
    }
    const auto t = uiText(label);
    draw::inkText(ctx, t, x, t.baselineFor(cy), c, ink_, !on);
}

void TopBar::draw(CDrawContext* ctx) {
    const auto v = getViewSize();
    ctx->setDrawMode(kAntiAliasing | kNonIntegralMode);
    CDrawContext::Transform t0(*ctx, CGraphicsTransform().translate(v.left, v.top));
    // smoked glass: the face behind, blurred, then the tint, the sheen and the shade (TOP_BAR_SPEC §1.1)
    if (backdrop_) ctx->drawBitmap(backdrop_, CRect(0, 0, v.getWidth(), v.getHeight()));
    CDrawContext::Transform t1(*ctx, CGraphicsTransform().scale(scale_, scale_));
    const double W = v.getWidth() / scale_, H = rows_ * topbar::kRowHeight;
    const bool light = ink_ == InkMode::light;
    ctx->setFillColor(draw::argb(light ? topbar::lightInk::kGlassFillArgb : topbar::darkInk::kGlassFillArgb));
    ctx->drawRect(CRect(0, 0, W, H), kDrawFilled);
    {
        const double a = topbar::kGlassSheenAngleDeg * kPi / 180.0;
        const CPoint dir(std::sin(a), -std::cos(a));
        const double len = std::abs(W * dir.x) + std::abs(H * dir.y);
        const CPoint p0(W * 0.5 - dir.x * len * 0.5, H * 0.5 - dir.y * len * 0.5);
        const auto sheen = draw::argb(light ? topbar::lightInk::kGlassSheenArgb : topbar::darkInk::kGlassSheenArgb);
        auto g = owned(CGradient::create(0.0, 1.0, sheen, draw::withAlpha(sheen, 0.0)));
        auto p = owned(ctx->createGraphicsPath());
        p->addRect(CRect(0, 0, W, H));
        ctx->fillLinearGradient(p, *g, p0, CPoint(p0.x + dir.x * len * topbar::kGlassSheenStop, p0.y + dir.y * len * topbar::kGlassSheenStop));
    }
    {
        auto g = owned(CGradient::create(0.0, 1.0, draw::argb(light ? topbar::lightInk::kShadeTopArgb : topbar::darkInk::kShadeTopArgb),
                                         draw::argb(light ? topbar::lightInk::kShadeBottomArgb : topbar::darkInk::kShadeBottomArgb)));
        auto p = owned(ctx->createGraphicsPath());
        p->addRect(CRect(0, 0, W, H));
        ctx->fillLinearGradient(p, *g, CPoint(0, 0), CPoint(0, H));
    }
    // the bottom rule, on whole device pixels
    const double th = draw::strokeFor(ctx) * topbar::kRuleThickness;
    ctx->setFillColor(draw::withAlpha(draw::ink(ink_), topbar::kRuleOpacity));
    const Rect rule = draw::snap(ctx, {topbar::kRuleInsetX, static_cast<float>(H - th), static_cast<float>(W - 2 * topbar::kRuleInsetX), static_cast<float>(th)});
    ctx->drawRect(cr(rule), kDrawFilled);

    ctx->setBitmapInterpolationQuality(BitmapInterpolationQuality::kHigh);
    for (auto& it : items_) {
        const Rect b = it.r;
        if (it.id == "mark") {
            CBitmap* img = light ? markWhite_.get() : markBlack_.get();
            if (img && img->getHeight() > 0) {
                const double s = b.h / img->getHeight();
                CDrawContext::Transform tm(*ctx, CGraphicsTransform().scale(s, s).translate(b.x, b.y));
                ctx->drawBitmap(img, CRect(0, 0, img->getWidth(), img->getHeight()));
            }
        } else if (it.id == "name") {
            const auto n = nameText(productName_);
            draw::inkText(ctx, n, b.x, n.baselineFor(b.cy()), draw::ink(ink_), ink_, true);
        } else if (it.id == "separator") {
            auto p = owned(ctx->createGraphicsPath());
            const double s = topbar::kSeparatorStroke, c = topbar::kCutOffset;
            p->beginSubpath(CPoint(b.x, b.y)); p->addLine(CPoint(b.x + s, b.y));
            p->addLine(CPoint(b.x + c + s, b.bottom())); p->addLine(CPoint(b.x + c, b.bottom())); p->closeSubpath();
            ctx->setFillColor(draw::withAlpha(draw::ink(ink_), topbar::kSeparatorOpacity));
            ctx->drawGraphicsPath(p, CDrawContext::kPathFilled);
        } else if (isKey(it.id)) {
            drawKey(ctx, it);
        }
    }
    // keyboard focus: a second 75-degree outline 2 px outside the key, ink at 70 %
    const std::string f = !forcedFocus_.empty() ? forcedFocus_ : focus_;
    for (auto& it : items_)
        if (it.id == f && isKey(it.id))
            draw::cutFrame(ctx, it.r.expanded(topbar::kFocusOffset), draw::withAlpha(draw::ink(ink_), topbar::kFocusOpacity), CColor(0, 0, 0, 0), true);
    setDirty(false);
}

// =================================================================================================================
// the preset menu
// =================================================================================================================
namespace pm = presetmenu;
namespace {
constexpr float kRowPadX = 14.0f, kRowGap = 8.0f, kStarBox = 9.0f, kSearchPadX = 14.0f, kHeadPadBottom = 3.0f;
constexpr float kNoteSize = 10.0f, kNoteOpacity = 0.55f, kShadowMargin = 16.0f;
} // namespace

PresetMenu::PresetMenu(const CRect& editor, float barHeight)
    : CView(editor), W_(static_cast<float>(editor.getWidth())), H_(static_cast<float>(editor.getHeight())), barH_(barHeight) {
    setWantsFocus(true);
    relayout();
}

void PresetMenu::setPresets(std::vector<PresetInfo> p, std::vector<std::string> order) {
    st_.presets = std::move(p);
    st_.categories = std::move(order);
    relayout();
}
void PresetMenu::setCurrent(const std::string& n, bool e) { st_.current = n; st_.edited = e; relayout(); }
void PresetMenu::setBackdrop(CBitmap* b) { backdrop_ = b; invalid(); }

void PresetMenu::openFresh() {
    for (auto& p : st_.presets)
        if (p.name == st_.current) st_.category = p.factory ? p.category : std::string("User");
    st_.search.clear(); st_.source = "All"; st_.selection.clear(); st_.listScroll = st_.catScroll = 0;
    relayout();
}

void PresetMenu::setView(const std::string& s, const std::string& c, const std::string& src, const std::string& sel) {
    st_.search = s; st_.category = c.empty() ? "All" : c; st_.source = src.empty() ? "All" : src; st_.selection = sel;
    st_.listScroll = 0;
    relayout();
}

void PresetMenu::relayout() {
    lay_ = layoutMenu(st_, W_, H_, barH_);
    invalid();
}

bool PresetMenu::hitTest(const CPoint& where, const Event&) {
    const auto v = getViewSize();
    const Rect s = lay_.sheet.expanded(0);
    return s.contains(static_cast<float>(where.x - v.left), static_cast<float>(where.y - v.top));
}

const MenuBox* PresetMenu::hitAt(CPoint p, float& sx, float& sy) const {
    const auto v = getViewSize();
    sx = static_cast<float>((p.x - v.left - lay_.sheet.x) / lay_.scale);
    sy = static_cast<float>((p.y - v.top - lay_.sheet.y) / lay_.scale);
    return menuHit(lay_, sx, sy);
}

void PresetMenu::onMouseDownEvent(MouseDownEvent& e) {
    float sx, sy;
    const auto* b = hitAt(e.mousePosition, sx, sy);
    downKey_ = b ? b->kind + "\x1f" + b->label : std::string();
    if (b && b->kind == "preset" && e.buttonState.isLeft() && sx >= b->r.x + kRowPadX - 2 && sx <= b->r.x + kRowPadX + kStarBox + 2) {
        // the star box before the name: toggles the favourite (the spec leaves how to mark one to the product)
        if (onFavourite) {
            bool fav = false;
            for (auto& p : st_.presets) if (p.name == b->label) fav = p.favourite;
            onFavourite(b->label, !fav);
        }
        downKey_.clear();
    }
    if (getFrame()) getFrame()->setFocusView(this);
    e.consumed = true;
}

void PresetMenu::onMouseMoveEvent(MouseMoveEvent& e) {
    float sx, sy;
    const auto* b = hitAt(e.mousePosition, sx, sy);
    const std::string h = b ? b->kind + b->label : std::string();
    if (h != st_.hover) { st_.hover = h; invalid(); }
    e.consumed = true;
}

void PresetMenu::onMouseExitEvent(MouseExitEvent& e) { st_.hover.clear(); invalid(); e.consumed = true; }

void PresetMenu::runAction(const std::string& label) {
    const bool dim = menuCurrentIsFactory(st_) && (label == "Rename" || label == "Delete");
    auto call = [](auto& fn) { if (fn) fn(); };
    if (dim) return;
    if (label == "Rename") call(onRename);
    else if (label == "Delete") call(onDelete);
    else if (label == "Show folder") call(onShowFolder);
    else call(onSaveAs);
}

void PresetMenu::onMouseUpEvent(MouseUpEvent& e) {
    e.consumed = true;
    float sx, sy;
    const auto* b = hitAt(e.mousePosition, sx, sy);
    if (!b || downKey_ != b->kind + "\x1f" + b->label) return;
    const auto kind = b->kind, label = b->label;
    if (kind == "preset") { load(label, true); return; }   // single click: load and close (owner)
    if (kind == "category") { st_.category = label; st_.search.clear(); st_.listScroll = 0; }
    else if (kind == "tab") { st_.source = label; st_.listScroll = 0; }
    else if (kind == "close") { if (onClose) onClose(); return; }
    else if (kind == "action") { runAction(label); return; }
    relayout();
}

void PresetMenu::onMouseWheelEvent(MouseWheelEvent& e) {
    const auto v = getViewSize();
    const float sx = static_cast<float>((e.mousePosition.x - v.left - lay_.sheet.x) / lay_.scale);
    const float sy = static_cast<float>((e.mousePosition.y - v.top - lay_.sheet.y) / lay_.scale);
    const float d = static_cast<float>(-e.deltaY * 24.0 * 2.0);   // two rows per notch
    if (lay_.cats.contains(sx, sy))
        st_.catScroll = std::clamp(st_.catScroll + d, 0.0f, std::max(0.0f, lay_.catsContent - lay_.cats.h));
    else
        st_.listScroll = std::clamp(st_.listScroll + d, 0.0f, std::max(0.0f, lay_.listContent - lay_.list.h));
    relayout();
    e.consumed = true;
}

void PresetMenu::load(const std::string& name, bool thenClose) {
    st_.current = name; st_.edited = false; st_.selection = name;
    if (onLoad) onLoad(name);
    if (thenClose) { if (onClose) onClose(); }
    else relayout();
}

void PresetMenu::ensureVisible(int index) {
    if (lay_.perColumn <= 0) return;
    const float rowTop = pm::kLayoutSectionHeadHeight + static_cast<float>(index % lay_.perColumn) * pm::kLayoutRowHeight;
    const float h = lay_.list.h;
    if (rowTop - st_.listScroll < pm::kLayoutSectionHeadHeight) st_.listScroll = rowTop - pm::kLayoutSectionHeadHeight;
    if (rowTop + pm::kLayoutRowHeight - st_.listScroll > h) st_.listScroll = rowTop + pm::kLayoutRowHeight - h;
    st_.listScroll = std::max(0.0f, st_.listScroll);
}

void PresetMenu::moveSelection(int delta) {
    const auto items = menuListedItems(st_);
    if (items.empty()) return;
    int i = -1;
    const auto from = !st_.selection.empty() ? st_.selection : st_.current;
    for (size_t k = 0; k < items.size(); ++k) if (items[k].first == from) i = static_cast<int>(k);
    i = std::clamp(i < 0 ? 0 : i + delta, 0, static_cast<int>(items.size()) - 1);
    lay_ = layoutMenu(st_, W_, H_, barH_);
    ensureVisible(i);
    load(items[static_cast<size_t>(i)].first, false);   // arrow keys load immediately; the menu stays open (owner)
}

void PresetMenu::typeChar(char32_t c) {
    st_.search += toUtf8(std::u32string(1, c));
    st_.listScroll = 0; st_.selection.clear();
    relayout();
}

void PresetMenu::onKeyboardEvent(KeyboardEvent& e) {
    if (e.type != EventType::KeyDown) return;
    const int col = lay_.twoColumns ? std::max(1, lay_.perColumn) : 0;
    e.consumed = true;
    switch (e.virt) {
    case VirtualKey::Down: moveSelection(1); return;
    case VirtualKey::Up: moveSelection(-1); return;
    case VirtualKey::Right: if (col) moveSelection(col); return;
    case VirtualKey::Left: if (col) moveSelection(-col); return;
    case VirtualKey::Return: case VirtualKey::Enter: if (onClose) onClose(); return;   // keeps the loaded preset
    case VirtualKey::Escape: if (proposedClosing_ && onClose) onClose(); return;
    case VirtualKey::Back: {
        auto u = toU32(st_.search);
        if (!u.empty()) u.pop_back();
        st_.search = toUtf8(u); st_.listScroll = 0; relayout();
        return;
    }
    default: break;
    }
    if (e.virt == VirtualKey::Space) { typeChar(U' '); return; }
    if (e.character >= 32 && !e.modifiers.has(ModifierKey::Control) && !e.modifiers.has(ModifierKey::Super)) {
        typeChar(e.character);   // typing goes to search, across all categories and sources
        return;
    }
    e.consumed = false;
}

void PresetMenu::draw(CDrawContext* ctx) {
    const auto v = getViewSize();
    ctx->setDrawMode(kAntiAliasing | kNonIntegralMode);
    const Rect win = lay_.sheet;
    CDrawContext::Transform t0(*ctx, CGraphicsTransform().translate(v.left + win.x, v.top + win.y));
    CDrawContext::Transform t1(*ctx, CGraphicsTransform().scale(lay_.scale, lay_.scale));
    const float sw = win.w / lay_.scale, sh = win.h / lay_.scale;
    const bool light = ink_ == InkMode::light;
    const auto inkC = draw::ink(ink_);
    const auto stampText = draw::argb(light ? pm::lightInk::kStampText : pm::darkInk::kStampText);
    const CRect sheet(0, 0, sw, sh);

    // shadow to the lower right (2 3 10): a soft stack of offset rectangles, kept inside the margin
    {
        const auto sc = draw::argb(light ? pm::lightInk::kShadowArgb : pm::darkInk::kShadowArgb);
        const double blur = pm::lightInk::kShadowBlur;
        for (int k = 8; k >= 1; --k) {
            const double g = blur * k / 8.0 * 0.5;
            CRect r = sheet;
            r.offset(pm::lightInk::kShadowX, pm::lightInk::kShadowY);
            r.extend(g, g);
            r.bound(CRect(-kShadowMargin, -kShadowMargin, sw + kShadowMargin, sh + kShadowMargin));
            ctx->setFillColor(draw::mulAlpha(sc, 0.16));
            ctx->drawRect(r, kDrawFilled);
        }
    }
    if (backdrop_) ctx->drawBitmap(backdrop_, sheet);
    ctx->setFillColor(draw::argb(light ? pm::lightInk::kFillArgb : pm::darkInk::kFillArgb));
    ctx->drawRect(sheet, kDrawFilled);
    {
        const double a = 160.0 * kPi / 180.0;
        const CPoint dir(std::sin(a), -std::cos(a));
        const double len = std::abs(sw * dir.x) + std::abs(sh * dir.y);
        const CPoint p0(sw * 0.5 - dir.x * len * 0.5, sh * 0.5 - dir.y * len * 0.5);
        const auto sheen = draw::argb(light ? pm::lightInk::kSheenArgb : pm::darkInk::kSheenArgb);
        auto g = owned(CGradient::create(0.0, 1.0, sheen, draw::withAlpha(sheen, 0.0)));
        auto p = owned(ctx->createGraphicsPath());
        p->addRect(sheet);
        ctx->fillLinearGradient(p, *g, p0, CPoint(p0.x + dir.x * len * 0.4, p0.y + dir.y * len * 0.4));
    }
    ctx->setLineWidth(1);
    ctx->setFrameColor(draw::withAlpha(inkC, light ? pm::lightInk::kEdgeOpacity : pm::darkInk::kEdgeOpacity));
    ctx->drawRect(CRect(0.5, 0.5, sw - 0.5, sh - 0.5), kDrawStroked);

    const auto divider = draw::withAlpha(light ? CColor(0, 0, 0) : CColor(255, 255, 255), pm::kLayoutDividerOpacity);
    ctx->setFillColor(divider);
    ctx->drawRect(CRect(lay_.cats.right() - 1, lay_.body.y, lay_.cats.right(), lay_.body.bottom()), kDrawFilled);
    ctx->drawRect(CRect(0, lay_.footer.y, sw, lay_.footer.y + 1), kDrawFilled);

    const bool factoryCurrent = menuCurrentIsFactory(st_);
    auto key = [&](const MenuBox& b, bool on, bool dim) {
        const double alpha = dim ? topbar::kDisabledOpacity : 1.0;
        CColor fill = on ? inkC : (st_.hover == b.kind + b.label && !dim ? draw::withAlpha(inkC, topbar::kHoverFillOpacity) : CColor(0, 0, 0, 0));
        draw::cutFrame(ctx, b.r, draw::mulAlpha(inkC, alpha), draw::mulAlpha(fill, alpha), true);
        const auto c = draw::mulAlpha(on ? stampText : inkC, alpha);
        const auto u = toU32(b.label);
        if (u.size() == 1 && u[0] > 127) {
            const float s = topbar::kFontUiSize * 0.9f;
            Rect g{b.r.cx() - s * 0.5f, b.r.cy() - s * 0.5f, s, s};
            if (u[0] == 0x2715) g = g.reduced(1.5f, 1.5f);
            draw::glyph(ctx, u[0], g, c, 1.3);
            return;
        }
        const auto t = uiText(b.label);
        draw::inkText(ctx, t, b.r.cx() - t.width() * 0.5f, t.baselineFor(b.r.cy()), c, ink_, !on);
    };
    for (auto& b : lay_.boxes) {
        if (b.kind == "search") {
            draw::cutFrame(ctx, b.r, inkC, draw::argb(light ? pm::lightInk::kSearchFillArgb : pm::darkInk::kSearchFillArgb), true);
            auto t = monoText(st_.search.empty() ? std::string(pm::kLayoutSearchPlaceholder) : st_.search);
            t = ellipsised(t, b.r.w - 2 * kSearchPadX);
            draw::inkText(ctx, t, b.r.x + kSearchPadX, t.baselineFor(b.r.cy()), draw::mulAlpha(inkC, st_.search.empty() ? 0.5 : 1.0), ink_, true);
        } else if (b.kind == "tab") key(b, b.label == st_.source, false);
        else if (b.kind == "close") key(b, false, false);
        else if (b.kind == "action") key(b, false, factoryCurrent && (b.label == "Rename" || b.label == "Delete"));
    }

    auto drawRows = [&](Rect clip, bool isList) {
        CRect old;
        ctx->getClipRect(old);
        ctx->setClipRect(cr(clip));
        for (auto& b : lay_.boxes) {
            const bool inList = b.r.x >= lay_.list.x - 0.5f;
            if (inList != isList || !b.r.intersects(clip)) continue;
            if (b.kind == "head") {
                const auto t = uiText(b.label, pm::kLayoutSectionHeadSize);
                const float cy = b.r.bottom() - kHeadPadBottom - pm::kLayoutSectionHeadSize * 0.5f;
                draw::inkText(ctx, t, b.r.x + kRowPadX, t.baselineFor(cy), draw::mulAlpha(inkC, pm::kLayoutSectionHeadOpacity), ink_, true);
                continue;
            }
            const bool isCat = b.kind == "category", isPreset = b.kind == "preset";
            if (!isCat && !isPreset) continue;
            const bool on = isCat ? (st_.search.empty() && b.label == st_.category) : b.label == st_.current;
            const bool sel = !on && ((isPreset && b.label == st_.selection) || st_.hover == b.kind + b.label);
            if (on || sel) draw::cutFill(ctx, b.r, 0.5, on ? inkC : draw::withAlpha(inkC, topbar::kHoverFillOpacity));
            const auto c = on ? stampText : inkC;
            float x = b.r.x + kRowPadX;
            const float cy = b.r.cy();
            bool fav = false;
            for (auto& p : st_.presets) if (isPreset && p.name == b.label) fav = p.favourite;
            if (fav) {   // a 9 x 9 parallelogram in LED amber
                auto star = owned(ctx->createGraphicsPath());
                const double y0 = cy - kStarBox * 0.5;
                star->beginSubpath(CPoint(x + 2.4, y0)); star->addLine(CPoint(x + 9.0, y0));
                star->addLine(CPoint(x + 6.6, y0 + 9.0)); star->addLine(CPoint(x, y0 + 9.0)); star->closeSubpath();
                ctx->setFillColor(draw::argb(topbar::kLed));
                ctx->drawGraphicsPath(star, CDrawContext::kPathFilled);
            }
            x += kStarBox + kRowGap;
            float right = b.r.right() - kRowPadX;
            if (!b.note.empty()) {
                const auto n = uiText(b.note, kNoteSize);
                right -= n.width();
                draw::inkText(ctx, n, right, n.baselineFor(cy), draw::mulAlpha(c, kNoteOpacity), ink_, !on);
                right -= kRowGap;
            }
            auto label = isCat ? uiText(b.label) : monoText(b.label + (b.label == st_.current && st_.edited ? std::string(" *") : std::string()));
            label = ellipsised(label, right - x);
            draw::inkText(ctx, label, x, label.baselineFor(cy), c, ink_, !on);
        }
        ctx->setClipRect(old);
    };
    drawRows({lay_.cats.x, lay_.cats.y, lay_.cats.w - 1, lay_.cats.h}, false);
    drawRows(lay_.list, true);

    auto mark = [&](Rect box, float contentH, float scroll) {
        if (contentH <= box.h + 1.0f) return;
        const float hb = box.h, h = std::max(16.0f, (hb - 4.0f) * hb / contentH);
        const float y = box.y + 2.0f + (hb - 4.0f - h) * std::clamp(scroll / (contentH - hb), 0.0f, 1.0f);
        ctx->setFillColor(draw::withAlpha(inkC, pm::kLayoutScrollBarOpacity));
        ctx->drawRect(CRect(box.right() - 2.0 - pm::kLayoutScrollBarWidth, y, box.right() - 2.0, y + h), kDrawFilled);
    };
    mark({lay_.cats.x, lay_.cats.y, lay_.cats.w - 1, lay_.cats.h}, lay_.catsContent, st_.catScroll);
    mark(lay_.list, lay_.listContent, st_.listScroll);
    setDirty(false);
}

// =================================================================================================================
// sheets
// =================================================================================================================
namespace {
constexpr float kSheetPad = 10.0f, kSheetRowH = 24.0f, kSheetHeadH = 30.0f, kSheetFootH = 34.0f, kKeyPad = 12.0f;
} // namespace

Sheet* Sheet::list(const CRect& editor, float barH, float anchorRight, const std::string& title, std::vector<Row> rows) {
    auto* s = new Sheet(editor);
    s->kind_ = Kind::list;
    s->title_ = title;
    s->rows_ = std::move(rows);
    float w = 0;
    for (auto& r : s->rows_) w = std::max(w, uiText(r.label).width() + 16.0f + (r.note.empty() ? 0.0f : uiText(r.note, 10.0f).width()));
    w = std::max({w + 2 * kRowPadX + kStarBox + kRowGap, uiText(title).width() + 60.0f, 200.0f});
    const float h = kSheetHeadH + static_cast<float>(s->rows_.size()) * kSheetRowH + kSheetPad;
    const float right = std::min(anchorRight, static_cast<float>(editor.getWidth()) - pm::kSheetInsetX);
    s->panel_ = {std::max(pm::kSheetInsetX, right - w), barH + pm::kSheetGapBelowBar, w, h};
    s->layoutParts();
    return s;
}

Sheet* Sheet::prompt(const CRect& editor, float barH, const std::string& title, const std::string& text, const std::string& okLabel,
                     std::function<bool(const std::string&, std::string&)> onOk) {
    auto* s = new Sheet(editor);
    s->kind_ = Kind::prompt;
    s->title_ = title; s->text_ = text; s->okLabel_ = okLabel; s->onOkText_ = std::move(onOk);
    const float w = std::min(420.0f, static_cast<float>(editor.getWidth()) - 2 * pm::kSheetInsetX);
    s->panel_ = {(static_cast<float>(editor.getWidth()) - w) * 0.5f, barH + pm::kSheetGapBelowBar, w, kSheetHeadH + 38.0f + 18.0f + kSheetFootH};
    s->layoutParts();
    return s;
}

Sheet* Sheet::confirm(const CRect& editor, float barH, const std::string& title, const std::string& message, const std::string& okLabel,
                      std::function<void()> onOk) {
    auto* s = new Sheet(editor);
    s->kind_ = Kind::confirm;
    s->title_ = title; s->message_ = message; s->okLabel_ = okLabel; s->onOk_ = std::move(onOk);
    const float w = std::min(420.0f, static_cast<float>(editor.getWidth()) - 2 * pm::kSheetInsetX);
    s->panel_ = {(static_cast<float>(editor.getWidth()) - w) * 0.5f, barH + pm::kSheetGapBelowBar, w, kSheetHeadH + 34.0f + kSheetFootH};
    s->layoutParts();
    return s;
}

void Sheet::layoutParts() {
    parts_.clear();
    const float w = panel_.w, h = panel_.h;
    const float closeW = menuSymbolWidth(0x2715) + 2 * kKeyPad;
    parts_.push_back({"close", {w - pm::kLayoutPadX - closeW, (kSheetHeadH - pm::kLayoutTabHeight) * 0.5f + 2, closeW, pm::kLayoutTabHeight}});
    if (kind_ == Kind::list) {
        for (size_t i = 0; i < rows_.size(); ++i)
            parts_.push_back({"row" + std::to_string(i), {0, kSheetHeadH + static_cast<float>(i) * kSheetRowH, w, kSheetRowH}});
        return;
    }
    if (kind_ == Kind::prompt) parts_.push_back({"field", {kSheetPad, kSheetHeadH + 6, w - 2 * kSheetPad, topbar::kControlHeight}});
    const float okW = uiText(okLabel_).width() + 2 * kKeyPad, cancelW = uiText("Cancel").width() + 2 * kKeyPad;
    const float y = h - kSheetFootH + (kSheetFootH - pm::kLayoutActionHeight) * 0.5f + 0.5f;
    parts_.push_back({"cancel", {w - pm::kLayoutPadX - okW - 4 - cancelW, y, cancelW, pm::kLayoutActionHeight}});
    parts_.push_back({"ok", {w - pm::kLayoutPadX - okW, y, okW, pm::kLayoutActionHeight}});
}

bool Sheet::hitTest(const CPoint&, const Event&) { return true; }   // modal: the sheet takes every click until closed

std::string Sheet::partAt(CPoint p) const {
    const auto v = getViewSize();
    const float x = static_cast<float>(p.x - v.left) - panel_.x, y = static_cast<float>(p.y - v.top) - panel_.y;
    for (auto& pt : parts_)
        if (pt.r.contains(x, y)) return pt.id;
    if (Rect{0, 0, panel_.w, panel_.h}.contains(x, y)) return "panel";
    return {};
}

void Sheet::activate(const std::string& id) {
    if (id.empty()) { if (onClose) onClose(); return; }   // a click outside the panel closes it
    if (id == "close" || id == "cancel") { if (onClose) onClose(); return; }
    if (id.rfind("row", 0) == 0) {
        const auto i = static_cast<size_t>(std::stoi(id.substr(3)));
        if (i < rows_.size() && rows_[i].enabled && rows_[i].action) rows_[i].action();
        return;
    }
    if (id == "ok") {
        if (kind_ == Kind::prompt) {
            std::string err;
            if (onOkText_ && onOkText_(text_, err)) { if (onClose) onClose(); }
            else { error_ = err; invalid(); }
        } else {
            if (onOk_) onOk_();
            if (onClose) onClose();
        }
    }
}

void Sheet::onMouseDownEvent(MouseDownEvent& e) {
    down_ = partAt(e.mousePosition);
    if (getFrame()) getFrame()->setFocusView(this);
    e.consumed = true;
}
void Sheet::onMouseMoveEvent(MouseMoveEvent& e) {
    const auto h = partAt(e.mousePosition);
    if (h != hover_) { hover_ = h; invalid(); }
    e.consumed = true;
}
void Sheet::onMouseUpEvent(MouseUpEvent& e) {
    const auto id = partAt(e.mousePosition);
    e.consumed = true;
    if (id != down_ || id == "panel" || id == "field") return;
    activate(id);
}

void Sheet::onKeyboardEvent(KeyboardEvent& e) {
    if (e.type != EventType::KeyDown) return;
    e.consumed = true;
    if (e.virt == VirtualKey::Escape) { if (onClose) onClose(); return; }
    if (e.virt == VirtualKey::Return || e.virt == VirtualKey::Enter) { if (kind_ != Kind::list) activate("ok"); return; }
    if (kind_ == Kind::prompt) {
        if (e.virt == VirtualKey::Back) {
            auto u = toU32(text_);
            if (!u.empty()) u.pop_back();
            text_ = toUtf8(u);
        } else if (e.virt == VirtualKey::Space && toU32(text_).size() < 64) {
            text_ += " ";
        } else if (e.character >= 32 && !e.modifiers.has(ModifierKey::Control) && !e.modifiers.has(ModifierKey::Super) && toU32(text_).size() < 64) {
            text_ += toUtf8(std::u32string(1, e.character));
        } else {
            e.consumed = false;
            return;
        }
        error_.clear();
        invalid();
        return;
    }
    e.consumed = false;
}

void Sheet::draw(CDrawContext* ctx) {
    const auto v = getViewSize();
    ctx->setDrawMode(kAntiAliasing | kNonIntegralMode);
    CDrawContext::Transform t0(*ctx, CGraphicsTransform().translate(v.left + panel_.x, v.top + panel_.y));
    const float sw = panel_.w, sh = panel_.h;
    const bool light = ink_ == InkMode::light;
    const auto inkC = draw::ink(ink_);
    const auto stampText = draw::argb(light ? pm::lightInk::kStampText : pm::darkInk::kStampText);
    const CRect sheet(0, 0, sw, sh);
    {
        const auto sc = draw::argb(light ? pm::lightInk::kShadowArgb : pm::darkInk::kShadowArgb);
        for (int k = 8; k >= 1; --k) {
            const double g = pm::lightInk::kShadowBlur * k / 8.0 * 0.5;
            CRect r = sheet;
            r.offset(pm::lightInk::kShadowX, pm::lightInk::kShadowY);
            r.extend(g, g);
            ctx->setFillColor(draw::mulAlpha(sc, 0.16));
            ctx->drawRect(r, kDrawFilled);
        }
    }
    if (backdrop_) ctx->drawBitmap(backdrop_, sheet);
    ctx->setFillColor(draw::argb(light ? pm::lightInk::kFillArgb : pm::darkInk::kFillArgb));
    ctx->drawRect(sheet, kDrawFilled);
    ctx->setLineWidth(1);
    ctx->setFrameColor(draw::withAlpha(inkC, light ? pm::lightInk::kEdgeOpacity : pm::darkInk::kEdgeOpacity));
    ctx->drawRect(CRect(0.5, 0.5, sw - 0.5, sh - 0.5), kDrawStroked);
    // the title as a section head
    {
        const auto t = uiText(title_, pm::kLayoutSectionHeadSize);
        draw::inkText(ctx, t, kRowPadX, t.baselineFor(kSheetHeadH * 0.5f + 2), draw::mulAlpha(inkC, pm::kLayoutSectionHeadOpacity), ink_, true);
    }
    auto key = [&](const Part& p, const std::string& label, bool on) {
        const CColor fill = on ? inkC : (hover_ == p.id ? draw::withAlpha(inkC, topbar::kHoverFillOpacity) : CColor(0, 0, 0, 0));
        draw::cutFrame(ctx, p.r, inkC, fill, true);
        const auto u = toU32(label);
        if (u.size() == 1 && u[0] > 127) {
            const float s = topbar::kFontUiSize * 0.9f;
            draw::glyph(ctx, u[0], Rect{p.r.cx() - s * 0.5f, p.r.cy() - s * 0.5f, s, s}.reduced(1.5f, 1.5f), inkC, 1.3);
            return;
        }
        const auto t = uiText(label);
        draw::inkText(ctx, t, p.r.cx() - t.width() * 0.5f, t.baselineFor(p.r.cy()), on ? stampText : inkC, ink_, !on);
    };
    for (auto& p : parts_) {
        if (p.id == "close") key(p, "\xE2\x9C\x95", false);
        else if (p.id == "ok") key(p, okLabel_, false);
        else if (p.id == "cancel") key(p, "Cancel", false);
        else if (p.id == "field") {
            draw::cutFrame(ctx, p.r, inkC, draw::argb(light ? pm::lightInk::kSearchFillArgb : pm::darkInk::kSearchFillArgb), true);
            auto t = monoText(text_ + "_");
            t = ellipsised(t, p.r.w - 2 * kSearchPadX);
            draw::inkText(ctx, t, p.r.x + kSearchPadX, t.baselineFor(p.r.cy()), inkC, ink_, true);
            if (!error_.empty()) {
                const auto er = uiText(error_, 10.0f);
                draw::inkText(ctx, er, p.r.x + kSearchPadX, er.baselineFor(p.r.bottom() + 11), draw::argb(topbar::kLed), ink_, true);
            }
        } else if (p.id.rfind("row", 0) == 0) {
            const auto& r = rows_[static_cast<size_t>(std::stoi(p.id.substr(3)))];
            const bool sel = r.enabled && r.action && hover_ == p.id;
            if (r.on || sel) draw::cutFill(ctx, p.r, 0.5, r.on ? inkC : draw::withAlpha(inkC, topbar::kHoverFillOpacity));
            const auto c = draw::mulAlpha(r.on ? stampText : inkC, r.enabled ? 1.0 : topbar::kDisabledOpacity);
            float right = p.r.right() - kRowPadX;
            if (!r.note.empty()) {
                const auto n = uiText(r.note, 10.0f);
                right -= n.width();
                draw::inkText(ctx, n, right, n.baselineFor(p.r.cy()), draw::mulAlpha(c, kNoteOpacity), ink_, !r.on);
            }
            const auto t = ellipsised(uiText(r.label), right - (p.r.x + kRowPadX + kStarBox + kRowGap) - kRowGap);
            draw::inkText(ctx, t, p.r.x + kRowPadX + kStarBox + kRowGap, t.baselineFor(p.r.cy()), c, ink_, !r.on);
        }
    }
    if (kind_ == Kind::confirm) {
        const auto t = ellipsised(monoText(message_), sw - 2 * kRowPadX);
        draw::inkText(ctx, t, kRowPadX, t.baselineFor(kSheetHeadH + 17), inkC, ink_, true);
    }
    if (kind_ != Kind::list) {
        ctx->setFillColor(draw::withAlpha(light ? CColor(0, 0, 0) : CColor(255, 255, 255), pm::kLayoutDividerOpacity));
        ctx->drawRect(CRect(0, sh - kSheetFootH, sw, sh - kSheetFootH + 1), kDrawFilled);
    }
    setDirty(false);
}

} // namespace four::ui
