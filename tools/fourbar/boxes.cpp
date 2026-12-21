// fourbar_boxes: lays out the 4 top bar and preset menu with the VSTGUI port's layout core (plugin/source/four)
// for the cases of the kit's reference/juce_compare/cases.json, and prints every box as JSON (the format of the
// kit's juce_boxes.json). Input: the case list from ui/four_compare.py on stdin, one field per line:
//   PRESET <name>\t<category>\t<factory 0/1>\t<favourite 0/1>      (any number, first)
//   ORDER <category>
//   CASE <id>\t<W>\t<H or 0>\t<name>\t<menu 0/1>\t<search>\t<category>\t<loaded>\t<selection>\t<edited 0/1>
// argv[1]: the 4 image's aspect (width / height).
#include "four_layout.h"
#include <cmath>
#include <cstdio>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

using namespace four::ui;

static std::vector<std::string> split(const std::string& s) {
    std::vector<std::string> v;
    std::string cur;
    for (char c : s) {
        if (c == '\t') { v.push_back(cur); cur.clear(); } else cur += c;
    }
    v.push_back(cur);
    return v;
}

static std::string esc(const std::string& s) {
    std::string o;
    for (char c : s) {
        if (c == '"' || c == '\\') o += '\\';
        o += c;
    }
    return o;
}

static std::string box(const Rect& r) {
    char b[160];
    std::snprintf(b, sizeof b, "[%.4f,%.4f,%.4f,%.4f]", r.x, r.y, r.w, r.h);
    return b;
}

int main(int argc, char** argv) {
    const float aspect = argc > 1 ? std::stof(argv[1]) : 897.0f / 1126.0f;
    MenuState base;
    std::string line;
    std::ostringstream out;
    out << "{";
    bool first = true;
    while (std::getline(std::cin, line)) {
        const auto sp = line.find(' ');
        const std::string tag = line.substr(0, sp), rest = sp == std::string::npos ? "" : line.substr(sp + 1);
        const auto f = split(rest);
        if (tag == "PRESET") { base.presets.push_back({f[0], f[1], f[2] == "1", f[3] == "1"}); continue; }
        if (tag == "ORDER") { base.categories.push_back(rest); continue; }
        if (tag != "CASE") continue;
        const std::string id = f[0], name = f[3];
        const float W = std::stof(f[1]);
        std::vector<BarItem> items;
        float sc = 1;
        const int rows = layoutBar(W, name, aspect, items, sc);
        const float barH = static_cast<float>(rows) * four::ui::topbar::kRowHeight * sc;
        const float H = std::stof(f[2]) > 0 ? std::stof(f[2]) : std::round(barH + 30.0f * sc);
        out << (first ? "" : ",") << "\"" << esc(id) << "\":{\"items\":[";
        first = false;
        for (size_t i = 0; i < items.size(); ++i)
            out << (i ? "," : "") << "{\"id\":\"" << items[i].id << "\",\"box\":" << box(items[i].r.scaled(sc)) << "}";
        out << "],\"fits\":" << (barFits(items, W / sc) ? "true" : "false") << ",\"rows\":" << rows;
        if (f[4] == "1") {
            MenuState m = base;
            m.current = f[7];
            m.edited = f[9] == "1";
            // showIn: open on the current preset's category; then the case's view (as the JUCE snapshot)
            m.search = f[5];
            m.category = f[6].empty() ? "Vocals" : f[6];
            m.source = "All";
            m.selection = f[8];
            const auto L = layoutMenu(m, W, H, barH);
            out << ",\"menu\":[";
            for (size_t i = 0; i < L.boxes.size(); ++i)
                out << (i ? "," : "") << "{\"kind\":\"" << L.boxes[i].kind << "\",\"label\":\"" << esc(L.boxes[i].label)
                    << "\",\"box\":" << box(L.boxes[i].r.scaled(L.scale)) << "}";
            const auto fit = menuFit(L, W, H);
            out << "],\"menuFit\":" << (fit.inside && fit.header && fit.footer && fit.rows ? "true" : "false")
                << ",\"visibleRows\":" << fit.visibleRows;
        }
        out << ",\"h\":" << H << "}";
    }
    out << "}";
    std::cout << out.str() << "\n";
    return 0;
}
