// fourbar_snapshot: renders the kit's juce_compare cases with the VSTGUI views of the 4 top bar and preset menu
// (plugin/source/four/four_views.*), offscreen, at the cases' scale. Writes <out>/<id>_juce.png (the kit's compare
// script reads that name). Input on stdin: the lines ui/four_compare.py writes (PRESET, ORDER, CASE ...).
// usage: fourbar_snapshot <kit root> <out dir>
#include "four_views.h"
#include "vstgui/lib/cbitmap.h"
#include "vstgui/lib/cdrawcontext.h"
#include "vstgui/lib/cgraphicstransform.h"
#include "vstgui/lib/coffscreencontext.h"
#include "vstgui/lib/platform/platformfactory.h"
#include "vstgui/lib/vstguiinit.h"
#include <cstdio>
#include <fstream>
#include <iostream>
#include <sstream>

using namespace VSTGUI;
using namespace four::ui;

namespace {
std::vector<std::string> split(const std::string& s, char sep) {
    std::vector<std::string> v;
    std::string cur;
    for (char c : s) { if (c == sep) { v.push_back(cur); cur.clear(); } else cur += c; }
    v.push_back(cur);
    return v;
}
CColor css(const std::string& s, CColor fb) {
    if (s.size() != 7 || s[0] != '#') return fb;
    const unsigned v = static_cast<unsigned>(std::stoul(s.substr(1), nullptr, 16));
    return CColor(static_cast<uint8_t>(v >> 16), static_cast<uint8_t>(v >> 8), static_cast<uint8_t>(v));
}
struct Plate : CView {
    CColor c;
    explicit Plate(const CRect& r, CColor col) : CView(r), c(col) {}
    void draw(CDrawContext* ctx) override { ctx->setFillColor(c); ctx->drawRect(getViewSize(), kDrawFilled); }
};
SharedPointer<CBitmap> loadPng(const std::string& path) {
    auto pb = getPlatformFactory().createBitmapFromPath(path.c_str());
    return pb ? makeOwned<CBitmap>(pb) : nullptr;
}
} // namespace

int main(int argc, char** argv) {
    if (argc < 3) { std::fprintf(stderr, "usage: fourbar_snapshot <kit root> <out dir>\n"); return 2; }
    VSTGUI::init(nullptr);
    const std::string kit = argv[1], out = argv[2];
    auto white = loadPng(kit + "/assets/brand/4_white.png"), black = loadPng(kit + "/assets/brand/4_black.png");
    const double scale = 2.0;
    std::vector<PresetInfo> presets;
    std::vector<std::string> order;
    std::string line;
    int n = 0;
    while (std::getline(std::cin, line)) {
        const auto sp = line.find(' ');
        const std::string tag = line.substr(0, sp), rest = sp == std::string::npos ? "" : line.substr(sp + 1);
        const auto f = split(rest, '\t');
        if (tag == "PRESET") { presets.push_back({f[0], f[1], f[2] == "1", f[3] == "1"}); continue; }
        if (tag == "ORDER") { order.push_back(rest); continue; }
        if (tag != "CASE" || f.size() < 20) continue;
        const std::string id = f[0];
        const float W = std::stof(f[1]);
        const bool dark = f[10] == "dark";
        const CColor plateBase = css(f[12], CColor(0x20, 0x20, 0x20));
        const CColor plate = css(f[11], plateBase);
        const auto on = split(f[15], ',');
        auto has = [&](const char* k) { return std::find(on.begin(), on.end(), k) != on.end(); };

        TopBar bar(CRect(0, 0, W, 40));
        bar.setInkMode(dark ? InkMode::dark : InkMode::light);
        bar.setPlateBase(plateBase);
        bar.setMarkImages(white, black);
        bar.setProductName(f[3]);
        bar.setPresetName(f[13], f[14] == "1");
        bar.setActiveSlot(has("b") ? 1 : (has("a") || f[15].empty()) ? 0 : -1);
        bar.setBypassed(has("bypass"));
        bar.setPasteEnabled(f[19] == "1");
        bar.setForcedState(f[16], f[17], f[18]);
        const float barH = static_cast<float>(bar.rows()) * topbar::kRowHeight * bar.scale();
        bar.setViewSize(CRect(0, 0, W, std::round(barH)));
        const float H = std::stof(f[2]) > 0 ? std::stof(f[2]) : std::round(barH + 30.0f * bar.scale());
        Plate face(CRect(0, 0, W, H), plate);
        bar.setBackdrop(draw::blurred(draw::capture(&face, {0, 0, W, std::round(barH)}, 1.0), topbar::kGlassBlur * bar.scale()));

        std::unique_ptr<PresetMenu> menu;
        if (f[4] == "1") {
            menu = std::make_unique<PresetMenu>(CRect(0, 0, W, H), barH);
            menu->setInkMode(dark ? InkMode::dark : InkMode::light);
            menu->setPresets(presets, order);
            menu->setCurrent(f[7], f[9] == "1");
            menu->openFresh();
            menu->setView(f[5], f[6].empty() ? "Vocals" : f[6], "", f[8]);
            const Rect s = menu->sheet();
            menu->setBackdrop(draw::blurred(draw::capture(&face, s, 1.0), presetmenu::kSurfacesBackdropBlur * menuScaleFor(W)));
        }
        // a full-size bitmap and a scale transform (the Linux offscreen ignores a backing scale factor)
        auto off = COffscreenContext::create(CPoint(std::round(W * scale), std::round(H * scale)), 1.0);
        off->beginDraw();
        {
            CDrawContext::Transform t(*off, CGraphicsTransform().scale(scale, scale));
            face.draw(off);
            bar.draw(off);
            if (menu) menu->draw(off);
        }
        off->endDraw();
        auto png = getPlatformFactory().createBitmapMemoryPNGRepresentation(off->getBitmap()->getPlatformBitmap());
        std::ofstream(out + "/" + id + "_juce.png", std::ios::binary).write(reinterpret_cast<const char*>(png.data()), static_cast<std::streamsize>(png.size()));
        ++n;
    }
    std::printf("vstgui: %d cases\n", n);
    VSTGUI::exit();
    return 0;
}
