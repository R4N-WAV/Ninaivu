// T06: the real controller and faceplate, driven by events, against a host handler that writes down every call.
// Linux, no window: view code and gestures only. usage: nnv_facetest <out.json>
#include "controller.h"
#include "faceplate.h"
#include "format.h"
#include "ids.h"
#include "public.sdk/source/common/memorystream.h"
#include "public.sdk/source/vst/hosting/hostclasses.h"
#include "vstgui/lib/events.h"
#include "vstgui/lib/vstguiinit.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <thread>

using namespace Steinberg;
using namespace VSTGUI;
using namespace nnv;
using nnv::vst::Controller;
using nnv::vst::Faceplate;
namespace L = nnv::layout;

struct Handler : Vst::IComponentHandler {
    std::string log;                       // b12 p12 e12 ...
    double last = -1;
    int menus = 0;
    tresult PLUGIN_API beginEdit(Vst::ParamID id) override { log += "b" + std::to_string(id) + " "; return kResultOk; }
    tresult PLUGIN_API performEdit(Vst::ParamID id, Vst::ParamValue v) override { log += "p" + std::to_string(id) + " "; last = v; return kResultOk; }
    tresult PLUGIN_API endEdit(Vst::ParamID id) override { log += "e" + std::to_string(id) + " "; return kResultOk; }
    tresult PLUGIN_API restartComponent(int32) override { return kResultOk; }
    tresult PLUGIN_API queryInterface(const TUID iid, void** o) override { QUERY_INTERFACE(iid, o, FUnknown::iid, IComponentHandler) QUERY_INTERFACE(iid, o, IComponentHandler::iid, IComponentHandler) *o = nullptr; return kNoInterface; }
    uint32 PLUGIN_API addRef() override { return 1; }
    uint32 PLUGIN_API release() override { return 1; }
    std::string take() { std::string s = log; log.clear(); return s; }
};

static int fails = 0, checks = 0;
static std::string js;
static void check(bool ok, const std::string& what) {
    ++checks;
    if (!ok) { ++fails; std::printf("FAIL %s\n", what.c_str()); }
    js += std::string(js.empty() ? "" : ",") + "\n  {\"check\":\"" + what + "\",\"pass\":" + (ok ? "true" : "false") + "}";
}

struct Rig {
    Handler h;
    Vst::HostApplication app;
    Controller* c = new Controller;
    Faceplate* f = nullptr;
    uint32_t menuId = 0;
    int menus = 0;
    Rig() {
        c->initialize(static_cast<Vst::IHostApplication*>(&app));
        c->setComponentHandler(&h);
        f = new Faceplate(c);
        f->setReducedMotion(true);
        f->onContextMenu = [this](uint32_t id, CPoint) { ++menus; menuId = id; };
        f->tick();
    }
    ~Rig() { f->forget(); c->setComponentHandler(nullptr); c->terminate(); c->release(); }
    void set(uint32_t id, double phys) { c->setParamNormalized(id, toNormalized(desc(paramIndex(id)), phys)); f->tick(); f->tick(); }   // as automation does
    double norm(uint32_t id) { return c->getParamNormalized(id); }
    double phys(uint32_t id) { return toPhysical(desc(paramIndex(id)), norm(id)); }
    bool click(CPoint p, bool right = false, ModifierKey mod = ModifierKey::None, int count = 1) {
        MouseDownEvent e(p, right ? MouseButton::Right : MouseButton::Left);
        e.clickCount = static_cast<uint32_t>(count);
        if (mod != ModifierKey::None) e.modifiers.add(mod);
        f->onMouseDownEvent(e);
        MouseUpEvent u(p, right ? MouseButton::Right : MouseButton::Left);
        f->onMouseUpEvent(u);
        return e.consumed;
    }
    void key(VirtualKey v, ModifierKey mod = ModifierKey::None, char32_t ch = 0) {
        KeyboardEvent e;
        e.type = EventType::KeyDown;
        e.virt = v;
        e.character = ch;
        if (mod != ModifierKey::None) e.modifiers.add(mod);
        f->onKeyboardEvent(e);
    }
    void type(const char* s) { for (; *s; ++s) { if (*s == ' ') key(VirtualKey::Space); else key(VirtualKey::None, ModifierKey::None, static_cast<char32_t>(*s)); } }
    void enter() { key(VirtualKey::Return); }
};
static CPoint at(uint32_t id) { for (auto& k : L::kKnobs) if (k.param == id) return CPoint(k.cx, k.cy); return CPoint(L::kTimeSingle[0].cx, L::kTimeSingle[0].cy); }

int main(int argc, char** argv) {
    VSTGUI::init(nullptr);
    const CPoint mix = at(kMix), fb = at(kFeedback), time = at(kTimeL), empty(330, 330);
    const std::string mixEdit = "b23 p23 e23 ";
    {
        Rig r;
        r.click(mix, true);
        check(r.f->typing() && r.h.take().empty() && r.menus == 0, "right-click opens the entry at once: no gesture, no reset, no menu");
        r.type("37,5%");
        check(r.h.take().empty(), "nothing is written while typing");
        r.enter();
        check(!r.f->typing() && r.h.take() == mixEdit && std::fabs(r.phys(kMix) - 37.5) < 1e-9, "Enter writes once: begin, perform, end");
        r.click(mix, true);
        r.enter();
        check(!r.f->typing() && r.h.take().empty(), "accepting the shown value writes nothing");
        r.set(kMix, 33.3333333);
        const double exact = r.norm(kMix);
        r.click(mix, true);
        r.key(VirtualKey::End);
        r.click(empty);
        check(r.h.take().empty() && r.norm(kMix) == exact, "an untouched display never rounds the value");
        r.click(mix, true);
        r.type("50");
        r.key(VirtualKey::Escape);
        check(!r.f->typing() && r.h.take().empty(), "Escape cancels");
        r.click(mix, true);
        r.type("50");
        r.click(empty);
        check(!r.f->typing() && r.h.take() == mixEdit && r.phys(kMix) == 50, "a click elsewhere accepts, once");
        r.click(mix, true);
        r.type("50.0");
        r.enter();
        check(r.h.take().empty(), "the same value typed differently writes nothing");
        r.click(mix, true);
        r.type("3 Hz");
        r.enter();
        check(r.f->typing() && r.h.take().empty(), "an invalid text stays open and writes nothing");
        r.click(fb);
        check(r.f->typing() && r.h.take().empty() && r.phys(kFeedback) == 0, "a click elsewhere on an invalid text is kept: the other knob does not move");
        r.key(VirtualKey::Back); r.key(VirtualKey::Back); r.key(VirtualKey::Back);
        r.enter();
        check(r.h.take() == mixEdit && r.phys(kMix) == 3, "the typed text was preserved and can be corrected");
        r.click(fb, true);
        r.type("99%");
        r.click(empty);
        check(r.f->typing() && r.h.take().empty(), "over the limit: a click elsewhere does not accept the clamp");
        r.enter();
        check(r.h.take() == "b17 p17 e17 " && r.phys(kFeedback) == 94, "Enter does, once, at 94 %");
        r.click(mix, true);
        r.type("60");
        r.key(VirtualKey::Tab);
        check(!r.f->typing() && r.h.take() == mixEdit && r.f->hasItemFocus(), "Tab accepts and moves on");
        r.click(mix, false, ModifierKey::None, 2);
        check(r.h.take() == mixEdit && std::fabs(r.phys(kMix) - 16) < 1e-9, "double-click on a knob still resets");
        r.click(CPoint(mix.x, mix.y - 42 - 36), false, ModifierKey::None, 2);
        check(r.f->typing(), "double-click on a name still types");
        r.key(VirtualKey::Escape);
        r.click(mix, true, ModifierKey::Shift);
        check(!r.f->typing() && r.menus == 1 && r.menuId == kMix, "Shift+right-click asks for the host's menu of that parameter");
        for (auto& k : L::kKeys) if (k.param == kMode && k.value == 1) r.click(CPoint(k.x + 10, k.y + 10), true);
        check(r.menus == 2 && r.menuId == kMode && !r.f->typing(), "a key keeps the host's menu on a plain right-click");
        check(r.h.take().empty(), "menus write nothing");
        r.click(CPoint(598, 80), true);   // Nudge
        r.type("-7.5");
        r.enter();
        check(r.h.take() == "b16 p16 e16 " && r.phys(kNudge) == -7.5, "Nudge");
    }
    {
        Rig r;
        r.click(time, true);
        r.type("1/8D");
        r.enter();
        check(r.h.take() == "b14 p14 e14 " && stepIndex(desc(paramIndex(kDivisionL)), r.norm(kDivisionL)) == 11, "a note value sets the L division, dotted");
        check(stepIndex(desc(paramIndex(kDivisionR)), r.norm(kDivisionR)) == 7 && r.norm(kTimeSource) == 1.0, "R and the time source are left alone");
        r.click(time, true);
        r.type("125 ms");
        r.enter();
        check(r.f->typing() && r.h.take().empty(), "milliseconds are refused in SYNC, never a silent change of source");
        r.key(VirtualKey::Escape);
        r.set(kTimeSource, 0);
        r.click(time, true);
        r.type("0.125 s");
        r.enter();
        check(r.h.take() == "b12 p12 e12 " && std::fabs(r.phys(kTimeL) - 125) < 1e-9, "FREE takes 0.125 s");
        // the panel changes under the entry
        r.click(mix, true);
        r.type("44");
        r.set(kMode, 1);
        r.enter();
        check(r.h.take() == mixEdit && r.phys(kMix) == 44, "Mode automation while typing: the entry stays with Mix");
        r.click(CPoint(L::kTimeDual[1].cx, L::kTimeDual[1].cy), true);
        r.type("300");
        r.set(kMode, 0);
        check(!r.f->typing() && r.h.take().empty(), "the control left the panel: cancelled, nothing written");
        r.set(kProcessorOn, 1);
        r.set(kCartridge, 3);
        r.click(CPoint(L::kCartX[0], L::kCartY), true);
        r.type("99");
        r.set(kCartridge, 0);
        check(!r.f->typing() && r.h.take().empty(), "another cartridge while typing: cancelled");
        r.set(kCartridge, 4);
        r.click(CPoint(L::kCartX[0], L::kCartY), true);
        r.type("2.5");
        r.enter();
        check(r.f->typing() && r.h.take().empty(), "Shift refuses half a semitone");
        r.key(VirtualKey::None, ModifierKey::Control, 'a');
        r.type("-2 st");
        r.enter();
        check(r.h.take().empty(), "-2 is already there: nothing written");
        r.click(CPoint(L::kCartX[1], L::kCartY), true);
        r.type("+12 ct");
        r.set(kProcessorOn, 0);
        check(!r.f->typing() && r.h.take().empty(), "ejected while typing: cancelled");
        r.set(kProcessorOn, 1);
        r.set(kCartridge, 1);
        r.click(CPoint(L::kCartX[0], L::kCartY), true);
        r.type("A3 +25 ct");
        r.enter();
        check(r.h.take() == "b110 p110 e110 " && std::fabs(r.phys(kResTune) - 57.25) < 1e-9, "Tune takes a note with cents");
    }
    {   // the host moves the value during the entry
        Rig r;
        r.click(mix, true);
        r.type("70");
        r.set(kMix, 20);
        r.click(empty);
        check(!r.f->typing() && r.h.take().empty() && std::fabs(r.phys(kMix) - 20) < 1e-9, "moved by the host meanwhile: a click elsewhere leaves the host's value");
        r.click(mix, true);
        r.type("70");
        r.set(kMix, 25);
        r.enter();
        check(r.h.take() == mixEdit && r.phys(kMix) == 70, "Enter still sets the typed one");
        r.click(mix, true);
        r.type("10");
        Snapshot s = Snapshot::defaults();
        const auto b = encodeState(s);
        auto* ms = new MemoryStream(const_cast<uint8_t*>(b.data()), static_cast<TSize>(b.size()));
        r.c->setComponentState(ms);
        ms->release();
        r.f->tick();
        check(!r.f->typing() && r.h.take().empty(), "a new project state cancels the entry");
        r.click(mix, true);
        r.type("10");
        r.f->looseFocus();
        check(!r.f->typing() && r.h.take().empty(), "the window lost the focus: cancelled");
        // wheel burst, then right-click: the burst's gesture is closed first
        MouseWheelEvent w;
        w.mousePosition = mix;
        w.deltaY = 1;
        r.f->onMouseWheelEvent(w);
        r.click(mix, true);
        check(r.h.take() == mixEdit, "an open wheel gesture ends before the entry opens");
        r.f->onMouseWheelEvent(w);
        check(r.h.take().empty(), "the wheel is quiet during an entry");
        r.type("12");
        r.enter();
        check(r.h.take() == mixEdit, "and the entry is its own gesture");
        r.click(mix, true);
        r.type("33");
        r.f->removed(nullptr);
        check(r.h.take().empty(), "the editor closes: nothing written");
    }
    {   // the settings that are not parameters
        Rig r;
        r.c->setSpace({8, -2.85, true, false});
        check(r.c->space().splitMs == 8 && r.c->presetEdited() && r.h.take().empty(), "Space settings: edited mark, no parameter gesture");
        r.c->setSoundMode(SoundMode::Studio);
        check(r.c->space().neutral(), "the 0.3 sound has none");
        r.c->setSoundMode(SoundMode::Space);
        check(r.c->space() == SpaceSettings{8, -2.85, true, false}, "and back, they return");
        r.c->copySlot();
        r.c->selectSlot(1);
        check(r.c->space().neutral(), "slot B is still neutral");
        r.c->pasteSlot();
        check(r.c->space().splitMs == 8, "paste carries them");
        r.c->selectSlot(0);
        r.c->revertPreset();
        check(r.c->space().neutral() && !r.c->presetEdited(), "Revert restores the stored ones");
        check(r.c->loadPreset("Vocal Slap Open") && r.c->space().splitMs == 4 && r.c->space().calibrated && !r.c->presetEdited(), "a preset brings its own");
        check(r.c->loadPreset("Init") && r.c->space().neutral(), "Init is neutral");
    }
    {   // T07: hit regions and the names above the knobs, in every arrangement of the time section, inside the panel, apart
        struct Box { std::string n; double x0, y0, x1, y1, r; };   // r > 0: a disc of that radius round the middle
        for (int dual = 0; dual < 2; ++dual) {
            std::vector<Box> b;
            auto knob = [&](const L::Knob& k) {
                const double r = k.d / 2 + 5, ly = k.cy - k.d / 2 - (k.param == kAmount ? 24 : 36);
                b.push_back({"knob " + std::to_string(k.param), k.cx - r, k.cy - r, k.cx + r, k.cy + r, r});
                b.push_back({"name " + std::to_string(k.param), k.cx - 55, ly - 8, k.cx + 55, ly + 8, 0});
            };
            if (dual) for (auto& k : L::kTimeDual) knob(k); else for (auto& k : L::kTimeSingle) knob(k);
            for (auto& k : L::kKnobs) knob(k);
            for (auto& k : L::kKeys) if (k.scope == 0 || k.scope == (dual ? 2 : 1)) b.push_back({"key " + std::to_string(k.param) + "/" + std::to_string(k.value), k.x, k.y, k.x + k.w, k.y + k.h, 0});
            b.push_back({"nudge", L::kNudge[0] - 10, L::kNudge[2] - 14, L::kNudge[1] + 10, L::kNudge[2] + 14, 0});
            b.push_back({"slot", L::kSlot[0], L::kSlot[1], L::kSlot[0] + L::kSlot[2], L::kSlot[1] + L::kSlot[3], 0});
            std::string bad;
            for (size_t i = 0; i < b.size(); ++i) {
                if (b[i].x0 < 0 || b[i].y0 < L::kBarZone || b[i].x1 > L::kWidth || b[i].y1 > L::kHeight) bad += b[i].n + " leaves the panel; ";
                for (size_t j = 0; j < i; ++j) {
                    const Box &p = b[i], &q = b[j];
                    if (std::min(p.x1, q.x1) <= std::max(p.x0, q.x0) || std::min(p.y1, q.y1) <= std::max(p.y0, q.y0)) continue;
                    const Box &d = p.r > 0 ? p : q, &o = p.r > 0 ? q : p;
                    if (d.r > 0) {
                        const double cx = (d.x0 + d.x1) / 2, cy = (d.y0 + d.y1) / 2;
                        const double dx = o.r > 0 ? cx - (o.x0 + o.x1) / 2 : cx - std::clamp(cx, o.x0, o.x1), dy = o.r > 0 ? cy - (o.y0 + o.y1) / 2 : cy - std::clamp(cy, o.y0, o.y1);
                        if (std::hypot(dx, dy) >= d.r + o.r) continue;
                    }
                    bad += p.n + " meets " + q.n + "; ";
                }
            }
            check(bad.empty(), std::string(dual ? "dual" : "single") + " panel: hit regions and names apart and inside " + bad);
        }
    }
    std::printf("%d checks, %d failed\n", checks, fails);
    if (argc > 1) std::ofstream(argv[1]) << "{\"test\":\"T06 entry\",\"checks\":" << checks << ",\"failed\":" << fails << ",\"results\":[" << js << "\n]}\n";
    return fails ? 1 : 0;
}
