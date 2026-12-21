#include "four_layout.h"
#include "generated/FourFontMetrics.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <unordered_map>

namespace four::ui {

// ---- text -----------------------------------------------------------------------------------------------------
std::u32string toU32(const std::string& s) {
    std::u32string out;
    for (size_t i = 0; i < s.size();) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        char32_t cp = 0xFFFD;
        int n = 1;
        if (c < 0x80) { cp = c; }
        else if ((c >> 5) == 6 && i + 1 < s.size()) { cp = ((c & 0x1F) << 6) | (s[i + 1] & 0x3F); n = 2; }
        else if ((c >> 4) == 14 && i + 2 < s.size()) { cp = ((c & 0x0F) << 12) | ((s[i + 1] & 0x3F) << 6) | (s[i + 2] & 0x3F); n = 3; }
        else if ((c >> 3) == 30 && i + 3 < s.size()) {
            cp = ((c & 0x07) << 18) | ((s[i + 1] & 0x3F) << 12) | ((s[i + 2] & 0x3F) << 6) | (s[i + 3] & 0x3F); n = 4;
        }
        out.push_back(cp);
        i += static_cast<size_t>(n);
    }
    return out;
}

std::string toUtf8(const std::u32string& s) {
    std::string o;
    for (char32_t c : s) {
        if (c < 0x80) o += static_cast<char>(c);
        else if (c < 0x800) { o += static_cast<char>(0xC0 | (c >> 6)); o += static_cast<char>(0x80 | (c & 0x3F)); }
        else if (c < 0x10000) {
            o += static_cast<char>(0xE0 | (c >> 12)); o += static_cast<char>(0x80 | ((c >> 6) & 0x3F));
            o += static_cast<char>(0x80 | (c & 0x3F));
        } else {
            o += static_cast<char>(0xF0 | (c >> 18)); o += static_cast<char>(0x80 | ((c >> 12) & 0x3F));
            o += static_cast<char>(0x80 | ((c >> 6) & 0x3F)); o += static_cast<char>(0x80 | (c & 0x3F));
        }
    }
    return o;
}

namespace {
struct FontTable {
    std::unordered_map<char32_t, float> adv;
    std::unordered_map<uint64_t, float> kern;
    float fallback = 0.5f, ascent = 1, descent = 0;
};

const FontTable& table(Face f) {
    static const FontTable ui = [] {
        FontTable t;
        for (auto& a : metrics::ui::kAdvances) t.adv[a.c] = a.em;
        for (int i = 0; i < metrics::ui::kKerningCount; ++i) {
            const auto& k = metrics::ui::kKerning[i];
            t.kern[(uint64_t(k.a) << 32) | k.b] = k.em;
        }
        t.fallback = t.adv.count(U'n') ? t.adv.at(U'n') : 0.5f;
        t.ascent = metrics::ui::kAscent; t.descent = metrics::ui::kDescent;
        return t;
    }();
    static const FontTable mono = [] {
        FontTable t;
        for (auto& a : metrics::mono::kAdvances) t.adv[a.c] = a.em;
        t.fallback = t.adv.count(U'n') ? t.adv.at(U'n') : 0.6f;   // a monospace font: every glyph is this wide
        t.ascent = metrics::mono::kAscent; t.descent = metrics::mono::kDescent;
        return t;
    }();
    return f == Face::ui ? ui : mono;
}

float advance(const FontTable& t, char32_t c) {
    auto it = t.adv.find(c);
    return it != t.adv.end() ? it->second : t.fallback;
}

float kerning(const FontTable& t, char32_t a, char32_t b) {
    if (t.kern.empty()) return 0;
    auto it = t.kern.find((uint64_t(a) << 32) | b);
    return it != t.kern.end() ? it->second : 0.0f;
}

std::string upper(const std::string& s) {
    std::string o = s;
    for (auto& ch : o)
        if (ch >= 'a' && ch <= 'z') ch = static_cast<char>(ch - 'a' + 'A');
    return o;
}

std::string lower(const std::string& s) {
    std::string o = s;
    for (auto& ch : o)
        if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch - 'A' + 'a');
    return o;
}

bool containsIgnoreCase(const std::string& hay, const std::string& needle) {
    return lower(hay).find(lower(needle)) != std::string::npos;
}
} // namespace

std::vector<float> Text::positions() const {
    const auto& t = table(face);
    const auto u = toU32(text);
    std::vector<float> x(u.size());
    float pos = 0;
    for (size_t i = 0; i < u.size(); ++i) {
        if (i) pos += kerning(t, u[i - 1], u[i]) * size;
        x[i] = pos;
        pos += advance(t, u[i]) * size + tracking;
    }
    return x;
}

float Text::width() const {
    const auto& t = table(face);
    const auto u = toU32(text);
    float w = 0;
    for (size_t i = 0; i < u.size(); ++i) {
        if (i) w += kerning(t, u[i - 1], u[i]) * size;
        w += advance(t, u[i]) * size + tracking;
    }
    return w;
}

float Text::baselineFor(float centreY) const {
    const auto& t = table(face);
    return centreY + (t.ascent - t.descent) * size * 0.5f;
}

Text uiText(const std::string& s, float px, float em) { return {Face::ui, topbar::kFontUiUpper ? upper(s) : s, px, em * px}; }
Text nameText(const std::string& s) {
    return {Face::ui, upper(s), topbar::kFontNameSize, topbar::kFontNameTrackingEm * topbar::kFontNameSize};
}
Text monoText(const std::string& s, float px) { return {Face::mono, s, px, topbar::kFontPresetTrackingEm * px}; }

Text ellipsised(Text t, float maxWidth) {
    if (t.width() <= maxWidth + 0.01f) return t;
    auto s = toU32(t.text);
    while (!s.empty()) {
        s.pop_back();
        auto trimmed = s;
        while (!trimmed.empty() && trimmed.back() == U' ') trimmed.pop_back();
        Text c = t;
        c.text = toUtf8(trimmed + U"\u2026");
        if (c.width() <= maxWidth + 0.01f) return c;
    }
    t.text = "\xE2\x80\xA6";
    return t;
}

// ---- the bar -----------------------------------------------------------------------------------------------------
namespace {
constexpr float kLabelGap = 7.0f;   // LED to "BYPASS" (reference/top_bar/index.html)

bool isPairSecond(const std::string& id, const std::string& prev) {
    for (int i = 0; i + 1 < topbar::kPairsCount; i += 2)
        if (id == topbar::kPairs[i + 1] && prev == topbar::kPairs[i]) return true;
    return false;
}
} // namespace

std::string barLabelFor(const std::string& id) {
    for (int i = 0; i < topbar::kLabelIdsCount; ++i)
        if (id == topbar::kLabelIds[i]) return topbar::kLabels[i];
    return id;
}

std::string barAccessibleName(const std::string& id) {
    static const std::map<std::string, std::string> n{
        {"prev", "Previous preset"}, {"next", "Next preset"}, {"preset", "Preset menu"}, {"save", "Save preset"},
        {"revert", "Revert preset"}, {"a", "Compare slot A"}, {"b", "Compare slot B"}, {"copy", "Copy slot"},
        {"paste", "Paste slot"}, {"settings", "Settings"}, {"menu", "More"}, {"bypass", "Bypass plugin"}};
    auto it = n.find(id);
    return it != n.end() ? it->second : id;
}

float barKeyContentWidth(const std::string& id) {
    if (id == "preset") return 0.0f;
    const auto label = barLabelFor(id);
    if (label.rfind("icon:", 0) == 0) return topbar::kIconSize;
    float w = uiText(label).width();
    if (id == "bypass") w += topbar::kLedWidth + kLabelGap;
    return w;
}

float barKeyPreferredWidth(const std::string& id) {
    return std::max(topbar::kKeyMinWidth, 2.0f * topbar::kKeyPadX + barKeyContentWidth(id));
}

int layoutBar(float realW, const std::string& productName, float markAspect, std::vector<BarItem>& out, float& scale) {
    using G = std::string;
    scale = realW < topbar::kScaleBelowWidth ? std::max(0.01f, realW / topbar::kScaleBelowWidth) : 1.0f;
    const float LW = realW / scale, avail = LW - 2.0f * topbar::kPadX;
    auto margin = [](const G& id) {
        return id == "name" ? std::pair<float, float>(topbar::kNameGapX, topbar::kNameGapX)
             : id == "mark" ? std::pair<float, float>(0.0f, topbar::kMarkGapRight) : std::pair<float, float>(0.0f, 0.0f);
    };
    auto height = [](const G& id) {
        return id == "mark" ? topbar::kMarkHeight : id == "name" ? topbar::kFontNameSize : topbar::kControlHeight;
    };
    const float nameW = nameText(productName).width(), markW = topbar::kMarkHeight * markAspect;
    auto widthOf = [&](const G& id, float presetW) {
        if (id == "preset") return presetW;
        if (id == "mark") return markW;
        if (id == "name") return nameW;
        return barKeyPreferredWidth(id);
    };
    auto orderIndex = [](const G& id) {
        for (int i = 0; i < topbar::kOrderCount; ++i)
            if (id == topbar::kOrder[i]) return i;
        return -1;
    };

    struct Unit { std::vector<G> items; G before; int group; };
    std::vector<Unit> groups;
    for (int i = 0; i < topbar::kGroupItemsCount; ++i) {
        if (groups.empty() || groups.back().group != topbar::kGroupOf[i]) groups.push_back({{}, {}, topbar::kGroupOf[i]});
        groups.back().items.push_back(topbar::kGroupItems[i]);
    }
    int spacerAt = -1;
    for (size_t g = 1; g < groups.size(); ++g) {
        const int a = orderIndex(groups[g - 1].items.back()), b = orderIndex(groups[g].items.front());
        for (int k = a + 1; k < b; ++k) {
            if (G(topbar::kOrder[k]) == "spacer") groups[g].before = "spacer";
            else if (G(topbar::kOrder[k]) == "separator" && groups[g].before.empty()) groups[g].before = "separator";
        }
        if (groups[g].before == "spacer" && spacerAt < 0) spacerAt = static_cast<int>(g);
    }
    auto groupW = [&](const Unit& u, float presetW) {
        float w = 0;
        for (size_t i = 0; i < u.items.size(); ++i) {
            const auto m = margin(u.items[i]);
            w += widthOf(u.items[i], presetW) + m.first + m.second;
            if (i) w += isPairSecond(u.items[i], u.items[i - 1]) ? topbar::kPairGap : topbar::kItemGap;
        }
        return w;
    };
    auto joinW = [](const Unit& u) {
        return u.before == "separator" ? 2 * topbar::kItemGap + topbar::kSeparatorBox
             : u.before == "spacer" ? 2 * topbar::kItemGap : topbar::kItemGap;
    };
    auto rowW = [&](const std::vector<Unit>& row, float presetW) {
        float w = 0;
        for (size_t i = 0; i < row.size(); ++i) w += (i ? joinW(row[i]) : 0.0f) + groupW(row[i], presetW);
        return w;
    };
    const float pmin = topbar::kPresetMinWidth;
    auto has = [](const std::vector<G>& v, const G& s) { return std::find(v.begin(), v.end(), s) != v.end(); };

    std::vector<std::vector<Unit>> rowsOut{groups};
    if (rowW(groups, pmin) > avail + 0.01f) {
        std::vector<Unit> units;
        for (auto& g : groups) {
            const auto kIt = std::find(g.items.begin(), g.items.end(), G("preset"));
            if (kIt != g.items.end() && groupW(g, pmin) > avail + 0.01f) {   // only this group may split
                const auto k = static_cast<size_t>(kIt - g.items.begin());
                std::vector<G> a(g.items.begin(), g.items.begin() + static_cast<long>(k));
                std::vector<G> c(g.items.begin() + static_cast<long>(k) + 1, g.items.end());
                if (!a.empty()) units.push_back({a, g.before, -1});
                units.push_back({{"preset"}, a.empty() ? g.before : G(), -1});
                if (!c.empty()) units.push_back({c, {}, -1});
            } else {
                units.push_back(g);
            }
        }
        // the fewest rows (greedy)...
        rowsOut.clear();
        std::vector<Unit> cur;
        for (auto& u : units) {
            auto test = cur;
            test.push_back(u);
            if (!cur.empty() && rowW(test, pmin) > avail + 0.01f) { rowsOut.push_back(cur); cur.clear(); }
            cur.push_back(u);
        }
        rowsOut.push_back(cur);
        // ...then the most even split, breaks away from a separator or the spacer costing kBreakPenalty
        const int n = static_cast<int>(units.size()), R = static_cast<int>(rowsOut.size());
        float bestCost = 1e30f;
        std::vector<std::vector<Unit>> best;
        std::function<void(int, int, std::vector<int>)> tryBreaks = [&](int start, int left, std::vector<int> cuts) {
            if (left == 1) {
                std::vector<int> bounds{0};
                bounds.insert(bounds.end(), cuts.begin(), cuts.end());
                bounds.push_back(n);
                std::vector<std::vector<Unit>> rs;
                float widest = 0;
                for (int r = 0; r < R; ++r) {
                    rs.emplace_back(units.begin() + bounds[static_cast<size_t>(r)], units.begin() + bounds[static_cast<size_t>(r) + 1]);
                    widest = std::max(widest, rowW(rs.back(), pmin));
                }
                if (widest > avail + 0.01f) return;
                float cost = widest;
                for (int c : cuts)
                    if (units[static_cast<size_t>(c)].before.empty()) cost += topbar::kBreakPenalty;
                if (cost < bestCost - 0.001f) { bestCost = cost; best = rs; }
                return;
            }
            for (int c = start + 1; c <= n - left + 1; ++c) {
                auto next = cuts;
                next.push_back(c);
                tryBreaks(c, left - 1, next);
            }
        };
        tryBreaks(0, R, {});
        if (!best.empty()) rowsOut = best;
    }

    out.clear();
    for (size_t r = 0; r < rowsOut.size(); ++r) {
        const auto& row = rowsOut[r];
        bool hasPreset = false;
        for (auto& u : row) hasPreset = hasPreset || has(u.items, "preset");
        float presetW = pmin, free = avail - rowW(row, pmin), spacerW = 0, lead = 0;
        int firstPost = -1;
        for (size_t i = 0; i < row.size() && firstPost < 0; ++i)
            if (row[i].before == "spacer" || (spacerAt >= 0 && row[i].group > groups[static_cast<size_t>(spacerAt)].group))
                firstPost = static_cast<int>(i);
        if (rowsOut.size() == 1) {
            const float pref = std::min(topbar::kPresetMaxWidth, LW * topbar::kPresetWidthFraction);
            presetW = std::min(pref, pmin + free);
            spacerW = std::max(0.0f, free - (presetW - pmin));
        } else if (hasPreset) {
            presetW += free;
        } else if (firstPost == 0) {
            lead = free;
        } else if (firstPost > 0) {
            spacerW = free;
        }
        float x = topbar::kPadX + lead;
        const float cy = static_cast<float>(r) * topbar::kRowHeight + topbar::kBarHeight * 0.5f;
        for (size_t gi = 0; gi < row.size(); ++gi) {
            const auto& u = row[gi];
            if (gi) {
                if (u.before == "separator") {
                    x += topbar::kItemGap;
                    out.push_back({"separator", {x, cy - topbar::kControlHeight * 0.5f, topbar::kSeparatorBox, topbar::kControlHeight}});
                    x += topbar::kSeparatorBox;
                }
                if (u.before == "spacer" || (static_cast<int>(gi) == firstPost && spacerW > 0)) {
                    x += topbar::kItemGap;
                    out.push_back({"spacer", {x, cy, spacerW, 0.0f}});
                    x += spacerW;
                }
                x += topbar::kItemGap;
            }
            for (size_t i = 0; i < u.items.size(); ++i) {
                const auto& id = u.items[i];
                if (i) x += isPairSecond(id, u.items[i - 1]) ? topbar::kPairGap : topbar::kItemGap;
                const auto m = margin(id);
                const float w = widthOf(id, presetW), h = height(id);
                x += m.first;
                out.push_back({id, {x, cy - h * 0.5f, w, h}});
                x += w + m.second;
            }
        }
    }
    return static_cast<int>(rowsOut.size());
}

int barHeightForWidth(float w, const std::string& productName, float markAspect) {
    std::vector<BarItem> tmp;
    float sc = 1.0f;
    const int r = layoutBar(w, productName, markAspect, tmp, sc);
    return static_cast<int>(std::lround(static_cast<float>(r) * topbar::kRowHeight * sc));
}

bool barFits(const std::vector<BarItem>& items, float W) {
    bool ok = true;
    const BarItem* prev = nullptr;
    for (auto& it : items) {
        if (it.id == "spacer") continue;
        ok = ok && it.r.x >= topbar::kPadX - 0.5f && it.r.right() <= W - topbar::kPadX + 0.5f;
        if (prev != nullptr && std::abs(prev->r.cy() - it.r.cy()) < 1.0f) ok = ok && it.r.x >= prev->r.right() - 0.01f;
        prev = &it;
    }
    return ok;
}

// ---- the preset menu -----------------------------------------------------------------------------------------------
namespace pm = presetmenu;
namespace {
// fixed spacing inside the sheet, as in reference/preset_menu/menu.js (not separate tokens)
constexpr float kRowPadX = 14.0f, kRowGap = 8.0f, kStarBox = 9.0f, kKeyPadX = 12.0f;
constexpr float kHeaderGap = 6.0f, kFooterGap = 4.0f;
} // namespace

float menuSymbolWidth(char32_t ch) {
    // The fonts lack the star and the close cross; the glyph box is as wide as the browser reference's fallback
    // glyph (as in the JUCE module), plus the 0.1 em tracking.
    const float em = ch == 0x2605 ? 1.045f : 0.839f;
    return (em + topbar::kFontUiTrackingEm) * topbar::kFontUiSize;
}

float menuScaleFor(float W) { return W < topbar::kScaleBelowWidth ? std::max(0.01f, W / topbar::kScaleBelowWidth) : 1.0f; }

Rect sheetBoundsFor(float W, float H, float barHeight) {
    const float s = menuScaleFor(W), VW = W / s, VH = H / s, vb = barHeight / s;
    const float sw = std::min(VW - 2.0f * pm::kSheetInsetX, pm::kSheetMaxWidth);
    const float avail = std::min(VH - vb - pm::kSheetGapBelowBar - pm::kSheetInsetBottom, pm::kSheetMaxHeight);
    // no clipping: the height snaps down to whole list rows
    const float fixed = pm::kLayoutHeaderHeight + pm::kLayoutFooterHeight + pm::kLayoutSectionHeadHeight;
    const float rows = std::max(0.0f, std::floor((avail - fixed) / pm::kLayoutRowHeight + 1e-6f));
    const float sh = fixed + rows * pm::kLayoutRowHeight;
    return {pm::kSheetInsetX * s, (vb + pm::kSheetGapBelowBar) * s, sw * s, sh * s};
}

std::vector<std::string> menuCategoryRows(const MenuState& m) {
    std::vector<std::string> c{"All"};
    c.insert(c.end(), m.categories.begin(), m.categories.end());
    c.push_back("User");
    return c;
}

bool menuCurrentIsFactory(const MenuState& m) {
    for (auto& p : m.presets)
        if (p.name == m.current) return p.factory;
    return false;
}

std::vector<std::pair<std::string, std::string>> menuListedItems(const MenuState& m) {
    std::vector<std::pair<std::string, std::string>> out;
    auto sourceOk = [&](const PresetInfo& p) {
        if (m.source == "Factory") return p.factory;
        if (m.source == "User") return !p.factory;
        if (m.source == "\xE2\x98\x85") return p.favourite;
        return true;
    };
    if (!m.search.empty()) {
        // across all categories and sources, factory banks first in bank order, then user presets
        for (auto& c : m.categories)
            for (auto& p : m.presets)
                if (p.factory && p.category == c && sourceOk(p) && containsIgnoreCase(p.name, m.search)) out.push_back({p.name, c});
        for (auto& p : m.presets)
            if (!p.factory && sourceOk(p) && containsIgnoreCase(p.name, m.search)) out.push_back({p.name, "User"});
        return out;
    }
    for (auto& c : m.categories)
        for (auto& p : m.presets)
            if (sourceOk(p) && p.factory && p.category == c && (m.category == "All" || m.category == c)) out.push_back({p.name, {}});
    for (auto& p : m.presets)
        if (sourceOk(p) && !p.factory && (m.category == "All" || m.category == "User")) out.push_back({p.name, {}});
    return out;
}

MenuLayout layoutMenu(const MenuState& m, float W, float H, float barHeight) {
    MenuLayout L;
    L.scale = menuScaleFor(W);
    L.sheet = sheetBoundsFor(W, H, barHeight);
    const float sw = L.sheet.w / L.scale, sh = L.sheet.h / L.scale;
    auto& boxes = L.boxes;
    boxes.push_back({"sheet", {}, {}, {0, 0, sw, sh}});

    // header: search, source tabs, close
    const float cyH = pm::kLayoutHeaderHeight * 0.5f, closeW = menuSymbolWidth(0x2715) + 2 * kKeyPadX;
    const float searchW = std::clamp(sw * pm::kLayoutSearchWidthFraction, pm::kLayoutSearchMinWidth, pm::kLayoutSearchMaxWidth);
    boxes.push_back({"search", m.search, {}, {pm::kLayoutPadX, cyH - topbar::kControlHeight * 0.5f, searchW, topbar::kControlHeight}});
    {
        float x = pm::kLayoutPadX + searchW + kHeaderGap;
        for (int i = 0; i < pm::kLayoutTabsCount; ++i) {
            const std::string t = pm::kLayoutTabs[i];
            const auto u = toU32(t);
            const float w = (u.size() == 1 && u[0] > 127 ? menuSymbolWidth(u[0]) : uiText(t).width()) + 2 * kKeyPadX;
            boxes.push_back({"tab", t, {}, {x, cyH - pm::kLayoutActionHeight * 0.5f, w, pm::kLayoutActionHeight}});
            x += w + kHeaderGap;
        }
    }
    boxes.push_back({"close", "\xE2\x9C\x95", {}, {sw - pm::kLayoutPadX - closeW, cyH - pm::kLayoutTabHeight * 0.5f, closeW, pm::kLayoutTabHeight}});
    L.header = {0, 0, sw, pm::kLayoutHeaderHeight};

    // footer: actions, right-aligned
    {
        std::vector<float> ws;
        float total = 0;
        for (int i = 0; i < pm::kLayoutFooterActionsCount; ++i) {
            ws.push_back(uiText(pm::kLayoutFooterActions[i]).width() + 2 * kKeyPadX);
            total += ws.back() + (i ? kFooterGap : 0.0f);
        }
        L.footer = {0, sh - pm::kLayoutFooterHeight, sw, pm::kLayoutFooterHeight};
        float fx = pm::kLayoutFooterAlignRight ? sw - pm::kLayoutPadX - total : pm::kLayoutPadX;
        const float cy = L.footer.cy() + 0.5f;   // the 1 px top border sits inside the footer
        for (int i = 0; i < pm::kLayoutFooterActionsCount; ++i) {
            boxes.push_back({"action", pm::kLayoutFooterActions[i], {}, {fx, cy - pm::kLayoutActionHeight * 0.5f, ws[static_cast<size_t>(i)], pm::kLayoutActionHeight}});
            fx += ws[static_cast<size_t>(i)] + kFooterGap;
        }
    }

    // body: category column + list
    const float headerH = pm::kLayoutHeaderHeight;
    L.body = {0, headerH, sw, L.footer.y - headerH};
    const auto catRows = menuCategoryRows(m);
    float needCw = 0;   // no clipping: the column is never narrower than its longest category name needs
    for (auto& c : catRows) needCw = std::max(needCw, std::ceil(uiText(c).width()) + 2 * kRowPadX + kStarBox + kRowGap + 1.0f);
    const float cw = std::min(pm::kLayoutCategoryMaxWidth,
                              std::max(needCw, std::clamp(sw * pm::kLayoutCategoryWidthFraction, pm::kLayoutCategoryMinWidth, pm::kLayoutCategoryMaxWidth)));
    L.cats = {L.body.x, L.body.y, cw, L.body.h};
    L.list = {L.body.x + cw, L.body.y, L.body.w - cw, L.body.h};
    {
        float y = L.cats.y - m.catScroll;
        boxes.push_back({"head", "Category", {}, {0, y, cw - 1, pm::kLayoutSectionHeadHeight}});
        y += pm::kLayoutSectionHeadHeight;
        for (auto& c : catRows) {
            boxes.push_back({"category", c, {}, {0, y, cw - 1, pm::kLayoutRowHeight}});
            y += pm::kLayoutRowHeight;
        }
        L.catsContent = pm::kLayoutSectionHeadHeight + static_cast<float>(catRows.size()) * pm::kLayoutRowHeight;
    }
    const float lx = L.list.x, lw = L.list.w;
    float y = L.list.y - m.listScroll;
    const auto items = menuListedItems(m);
    L.twoColumns = sw >= pm::kLayoutTwoColumnListFromWidth;
    L.perColumn = L.twoColumns ? static_cast<int>(std::ceil(static_cast<double>(items.size()) / 2.0)) : static_cast<int>(items.size());
    boxes.push_back({"head", !m.search.empty() ? std::to_string(items.size()) + " matches" : m.category, {}, {lx, y, lw, pm::kLayoutSectionHeadHeight}});
    y += pm::kLayoutSectionHeadHeight;
    const float colW = L.twoColumns ? lw * 0.5f : lw;
    for (size_t i = 0; i < items.size(); ++i) {
        const int col = L.perColumn > 0 ? static_cast<int>(i) / L.perColumn : 0;
        const int row = L.perColumn > 0 ? static_cast<int>(i) % L.perColumn : 0;
        boxes.push_back({"preset", items[i].first, items[i].second,
                         {lx + static_cast<float>(col) * colW, y + static_cast<float>(row) * pm::kLayoutRowHeight, colW, pm::kLayoutRowHeight}});
    }
    L.listContent = pm::kLayoutSectionHeadHeight + static_cast<float>(L.perColumn) * pm::kLayoutRowHeight;
    return L;
}

MenuFit menuFit(const MenuLayout& L, float W, float H) {
    MenuFit f;
    const auto& s = L.sheet;
    f.inside = s.x >= -0.5f && s.right() <= W + 0.5f && s.bottom() <= H + 0.5f && s.h > 0;
    const float sw = s.w / L.scale;
    float beforeClose = 0, closeL = 0, closeR = 0, firstAct = 1e9f, tabsRight = 0, searchW = 0;
    for (auto& b : L.boxes) {
        if (b.kind == "tab") tabsRight = std::max(tabsRight, b.r.right());
        if (b.kind == "search") { searchW = b.r.w; beforeClose = b.r.right(); }
        if (b.kind == "tab") beforeClose = std::max(beforeClose, b.r.right());
        if (b.kind == "close") { closeL = b.r.x; closeR = b.r.right(); }
        if (b.kind == "action") firstAct = std::min(firstAct, b.r.x);
    }
    f.header = beforeClose <= closeL - 4.0f && closeR <= sw - pm::kLayoutPadX + 0.5f && tabsRight <= sw - pm::kLayoutPadX + 0.5f && searchW > 0;
    f.footer = firstAct >= pm::kLayoutPadX - 0.5f;
    f.visibleRows = static_cast<int>(std::floor((L.list.h - pm::kLayoutSectionHeadHeight) / pm::kLayoutRowHeight + 1e-6f)) * (L.twoColumns ? 2 : 1);
    f.rows = static_cast<float>(f.visibleRows) >= pm::kSheetMinVisibleRows;
    (void)H;
    return f;
}

const MenuBox* menuHit(const MenuLayout& L, float sx, float sy) {
    for (auto& b : L.boxes) {
        if (b.kind == "sheet" || b.kind == "head" || !b.r.contains(sx, sy)) continue;
        if ((b.kind == "category" && !L.cats.contains(sx, sy)) || (b.kind == "preset" && !L.list.contains(sx, sy))) continue;
        return &b;
    }
    return nullptr;
}

} // namespace four::ui
