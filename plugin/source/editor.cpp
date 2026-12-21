#include "editor.h"
#include "controller.h"
#include "faceplate.h"
#include "vstgui/lib/cframe.h"
#if SMTG_OS_LINUX
#include "vstgui/lib/platform/linux/linuxfactory.h"
#include "vstgui/lib/platform/platform_x11.h"
#include "vstgui/lib/platform/platformfactory.h"
#endif
#include <algorithm>
#include <cmath>

using namespace Steinberg;
using namespace VSTGUI;

namespace nnv::vst {

static ViewRect sizeFor(double scale) {
    return ViewRect(0, 0, static_cast<int32>(std::lround(1200 * scale)), static_cast<int32>(std::lround(560 * scale)));
}

Editor::Editor(Controller* c) : VSTGUIEditor(c), ctrl_(c) {
    const double s = std::clamp(c->ui.scale, 0.75, 1.75);
    ViewRect r = sizeFor(s);
    rect = r;
}

bool PLUGIN_API Editor::open(void* parent, const PlatformType& platformType) {
    if (frame) return false;
    // logical 1200x560 grid; the zoom alone maps it to the window (vector marks and text redrawn at scale)
    frame = new CFrame(CRect(0, 0, Faceplate::kW, Faceplate::kH), this);
    frame->setZoom(rect.getWidth() / Faceplate::kW);
    face_ = new Faceplate(ctrl_);
    face_->onScaleStep = [this](int d) { stepScale(d); };
    frame->addView(face_);
#if SMTG_OS_LINUX
    // VSTGUI's X11 frame needs the host run loop (set up from the factory host context by the SDK)
    X11::FrameConfig cfg;
    if (auto lf = getPlatformFactory().asLinuxFactory()) cfg.runLoop = lf->getRunLoop();
    if (!cfg.runLoop) { frame->forget(); frame = nullptr; face_ = nullptr; return false; }
    frame->open(parent, platformType, &cfg);
#else
    frame->open(parent, platformType);
#endif
    // 30 Hz poll at rest (invalidates only what changed), 60 Hz while the plate is moving
    timer_ = makeOwned<CVSTGUITimer>([this](CVSTGUITimer* t) {
        if (!face_) return;
        const bool anim = face_->tick();
        if (anim != fast_) { fast_ = anim; t->setFireTime(anim ? 16 : 33); }
    }, 33, true);
    return true;
}

void PLUGIN_API Editor::close() {
    if (timer_) { timer_->stop(); timer_ = nullptr; } // timers stop on editor close
    face_ = nullptr;
    if (frame) { frame->forget(); frame = nullptr; }
}

tresult PLUGIN_API Editor::checkSizeConstraint(ViewRect* r) {
    if (!r) return kInvalidArgument;
    double w = std::clamp<double>(r->getWidth(), 900, 2100);
    w = std::min(w, r->getHeight() * (1200.0 / 560.0) + 1); // keep fixed aspect inside the offered area
    w = std::clamp(w, 900.0, 2100.0);
    r->right = r->left + static_cast<int32>(std::lround(w));
    r->bottom = r->top + static_cast<int32>(std::lround(w * 560.0 / 1200.0));
    return kResultTrue;
}

tresult PLUGIN_API Editor::onSize(ViewRect* newSize) {
    if (!newSize) return kInvalidArgument;
    checkSizeConstraint(newSize);
    const tresult r = EditorView::onSize(newSize); // not VSTGUIEditor::onSize: the frame keeps its logical size
    if (frame) frame->setZoom(newSize->getWidth() / Faceplate::kW);
    if (newSize) ctrl_->ui.scale = newSize->getWidth() / 1200.0;
    return r;
}


void Editor::stepScale(int dir) {
    static const double steps[] = {0.75, 0.875, 1.0, 1.25, 1.5, 1.75};
    const double cur = rect.getWidth() / 1200.0;
    int i = 0;
    while (i < 5 && steps[i] < cur - 1e-3) ++i;
    i = std::clamp(i + dir, 0, 5);
    ViewRect r = sizeFor(steps[i]);
    if (plugFrame) plugFrame->resizeView(this, &r);
}

} // namespace nnv::vst
