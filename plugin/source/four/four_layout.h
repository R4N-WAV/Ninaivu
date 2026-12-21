// The 4 top bar ("Silkscreen" v1.4.0) and preset menu ("Browser sheet" v1.3.0) of the 4 UI KIT, framework-free.
// A port of the kit's JUCE module (juce/four_ui) for VSTGUI products: the same wrap rule, the same menu layout, step
// for step. Text is measured from generated HarfBuzz metrics of the kit's own fonts (FourFontMetrics.h), so the
// layout is the same on every platform and matches the browser reference (reference/juce_compare, 1 px tolerance).
// No VSTGUI types here: drawing lives in four_views.*; this file is testable on its own.
#pragma once
#include "generated/PresetMenuTokens.h"
#include "generated/TopBarTokens.h"
#include <cstdint>
#include <string>
#include <vector>

namespace four::ui {

enum class InkMode { light, dark };

struct Rect {
    float x = 0, y = 0, w = 0, h = 0;
    float right() const { return x + w; }
    float bottom() const { return y + h; }
    float cx() const { return x + w * 0.5f; }
    float cy() const { return y + h * 0.5f; }
    bool contains(float px, float py) const { return px >= x && px < x + w && py >= y && py < y + h; }
    bool intersects(const Rect& o) const { return o.x < right() && x < o.right() && o.y < bottom() && y < o.bottom(); }
    Rect reduced(float dx, float dy) const { return {x + dx, y + dy, w - 2 * dx, h - 2 * dy}; }
    Rect expanded(float d) const { return {x - d, y - d, w + 2 * d, h + 2 * d}; }
    Rect scaled(float s) const { return {x * s, y * s, w * s, h * s}; }
};

// ---- text -----------------------------------------------------------------------------------------------------
enum class Face { ui, mono };   // Archivo Narrow 600, IBM Plex Mono 500 (embedded; never a system font)

std::u32string toU32(const std::string& utf8);
std::string toUtf8(const std::u32string& s);

/** A run of text with CSS-style letter spacing (added after every character, the last included). */
struct Text {
    Face face = Face::ui;
    std::string text;      // UTF-8
    float size = 11.5f;    // CSS font-size (em), px
    float tracking = 0;    // px
    float width() const;
    /** x offset of every character from the run's start (kerning and tracking applied), in code points. */
    std::vector<float> positions() const;
    /** Baseline that centres a CSS line box (line-height 1) on centreY. */
    float baselineFor(float centreY) const;
};
Text uiText(const std::string& s, float sizePx = topbar::kFontUiSize, float trackingEm = topbar::kFontUiTrackingEm);
Text nameText(const std::string& s);
Text monoText(const std::string& s, float sizePx = topbar::kFontPresetSize);
/** The text with "…" at the end so it fits maxWidth (CSS text-overflow: ellipsis). */
Text ellipsised(Text t, float maxWidth);

// ---- the bar -----------------------------------------------------------------------------------------------------
struct BarItem { std::string id; Rect r; };

std::string barLabelFor(const std::string& id);         // "Copy", "icon:disk", ...
std::string barAccessibleName(const std::string& id);   // "Copy slot", ...
float barKeyContentWidth(const std::string& id);
float barKeyPreferredWidth(const std::string& id);

/** The wrap rule (TOP_BAR_SPEC §3), step for step as reference/top_bar/layout.js and the JUCE module.
    markAspect = width / height of the 4 image. Returns the number of rows; scale < 1 below kScaleBelowWidth. */
int layoutBar(float windowWidth, const std::string& productName, float markAspect, std::vector<BarItem>& out, float& scale);
int barHeightForWidth(float windowWidth, const std::string& productName, float markAspect);
/** The fit check: every item inside the padding, nothing overlapping on a row. W in layout px (window / scale). */
bool barFits(const std::vector<BarItem>& items, float layoutWidth);

// ---- the preset menu -----------------------------------------------------------------------------------------------
struct PresetInfo {
    std::string name, category;   // category: a factory bank, or anything for user presets
    bool factory = true, favourite = false;
};

struct MenuState {
    std::vector<PresetInfo> presets;
    std::vector<std::string> categories;   // factory banks, in order
    std::string current, search, category = "All", source = "All", selection, hover;
    bool edited = false;
    float listScroll = 0, catScroll = 0;
};

struct MenuBox { std::string kind, label, note; Rect r; };

struct MenuLayout {
    float scale = 1;                 // below kScaleBelowWidth the menu is drawn scaled with the bar
    Rect sheet;                      // in the editor, px
    Rect header, body, footer, cats, list;   // sheet layout px
    bool twoColumns = false;
    int perColumn = 0;
    float listContent = 0, catsContent = 0;
    std::vector<MenuBox> boxes;      // sheet layout px
};

struct MenuFit { bool inside = false, header = false, footer = false, rows = false; int visibleRows = 0; };

float menuScaleFor(float W);
/** Sheet bounds in an editor of W x H whose bar is barHeight tall (section 2), editor px. */
Rect sheetBoundsFor(float W, float H, float barHeight);
std::vector<std::string> menuCategoryRows(const MenuState&);
std::vector<std::pair<std::string, std::string>> menuListedItems(const MenuState&);   // name, note
bool menuCurrentIsFactory(const MenuState&);
MenuLayout layoutMenu(const MenuState&, float W, float H, float barHeight);
MenuFit menuFit(const MenuLayout&, float W, float H);
/** Which part is under a point given in sheet layout px (nullptr: none). */
const MenuBox* menuHit(const MenuLayout&, float sx, float sy);
float menuSymbolWidth(char32_t ch);

} // namespace four::ui
