// VSTGUI views for the 4 UI KIT top bar ("Silkscreen" v1.4.0) and preset menu ("Browser sheet" v1.3.0).
// Layout comes from four_layout.* (checked against the kit's browser reference); drawing follows the kit's JUCE
// module (juce/four_ui) call for call: the same layers, cut, states, ink and glass. Text is filled from the kit
// fonts' own glyph outlines (generated/FourFontMetrics.h), so no system font is ever used.
#pragma once
#include "four_layout.h"
#include "vstgui/lib/cbitmap.h"
#include "vstgui/lib/ccolor.h"
#include "vstgui/lib/cview.h"
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace VSTGUI { class CDrawContext; }

namespace four::ui {

// ---- drawing helpers (shared with the product's live displays) -------------------------------------------------
namespace draw {
VSTGUI::CColor argb(unsigned v);
VSTGUI::CColor ink(InkMode m);
VSTGUI::CColor withAlpha(VSTGUI::CColor c, double a);
/** Device pixels per logical pixel of this context (frame zoom x backing scale). */
double deviceScale(VSTGUI::CDrawContext* ctx);
/** Outline width in logical px: 1 device px at 100 and 125 %, 2 at 150 and 200 %. */
double strokeFor(VSTGUI::CDrawContext* ctx);
Rect snap(VSTGUI::CDrawContext* ctx, Rect r);
/** Fills a run of text at (x, baseline) from the font's glyph outlines. */
void text(VSTGUI::CDrawContext* ctx, const Text& t, double x, double baseline, VSTGUI::CColor c);
/** Text with the bar's ink shadow (TOP_BAR_SPEC §4) under it. */
void inkText(VSTGUI::CDrawContext* ctx, const Text& t, double x, double baseline, VSTGUI::CColor c, InkMode m, bool withShadow);
/** The 75-degree cut box, inset by `inset` on every side. */
void cutFrame(VSTGUI::CDrawContext* ctx, Rect r, VSTGUI::CColor stroke, VSTGUI::CColor fill, bool outline);
void cutFill(VSTGUI::CDrawContext* ctx, Rect r, double inset, VSTGUI::CColor fill);
void icon(VSTGUI::CDrawContext* ctx, const std::string& name, Rect box, VSTGUI::CColor c);
void glyph(VSTGUI::CDrawContext* ctx, char32_t ch, Rect box, VSTGUI::CColor c, double strokePx = 1.4);
/** Gaussian blur (CSS backdrop-filter: blur(sigma)) of `src`, edges clamped. */
VSTGUI::SharedPointer<VSTGUI::CBitmap> blurred(VSTGUI::CBitmap* src, double sigmaPx);
/** Draws `view` alone into an offscreen bitmap of `area` (the view's parent coordinates), at `scale`. */
VSTGUI::SharedPointer<VSTGUI::CBitmap> capture(VSTGUI::CView* view, Rect area, double scale);
} // namespace draw

// ---- the bar -----------------------------------------------------------------------------------------------------
class TopBar : public VSTGUI::CView {
public:
    explicit TopBar(const VSTGUI::CRect& size);

    void setInkMode(InkMode m);
    void setPlateBase(VSTGUI::CColor c);
    void setProductName(const std::string& n);
    /** The 4, white for light ink and black (the master) for dark ink. Images only: never redrawn. */
    void setMarkImages(VSTGUI::CBitmap* white, VSTGUI::CBitmap* black);
    void setPresetName(const std::string& name, bool edited);
    void setActiveSlot(int slot);
    void setBypassed(bool b);
    void setPasteEnabled(bool e);
    /** The face behind the bar, already blurred (draw::blurred of draw::capture), drawn under the glass. */
    void setBackdrop(VSTGUI::CBitmap* b);
    void setForcedState(const std::string& hover, const std::string& pressed, const std::string& focus);

    std::function<void()> onPrevPreset, onNextPreset, onOpenPresetMenu, onSavePreset, onRevertPreset;
    std::function<void(int)> onSelectSlot;
    std::function<void()> onCopySlot, onPasteSlot, onSettings, onMenu, onToggleBypass;
    /** Asked when a Tab leaves the bar (forward = true) so the face can take the focus. */
    std::function<void(bool forward)> onFocusLeave;

    int rows() const { return rows_; }
    float scale() const { return scale_; }
    const std::vector<BarItem>& items() const { return items_; }
    bool fits() const;
    Rect presetWindow() const;   // parent px
    void focusFirst(bool fromEnd);
    void clearFocus();
    bool hasItemFocus() const { return !focus_.empty(); }
    void relayout();

    void draw(VSTGUI::CDrawContext* ctx) override;
    void setViewSize(const VSTGUI::CRect& r, bool invalid = true) override;
    void onMouseDownEvent(VSTGUI::MouseDownEvent& e) override;
    void onMouseMoveEvent(VSTGUI::MouseMoveEvent& e) override;
    void onMouseUpEvent(VSTGUI::MouseUpEvent& e) override;
    void onMouseCancelEvent(VSTGUI::MouseCancelEvent& e) override;
    void onMouseExitEvent(VSTGUI::MouseExitEvent& e) override;
    void onKeyboardEvent(VSTGUI::KeyboardEvent& e) override;

private:
    InkMode ink_ = InkMode::light;
    VSTGUI::CColor plateBase_{0x20, 0x20, 0x20};
    std::string productName_ = "PRODUCT", presetName_ = "Default";
    bool edited_ = false, bypassed_ = false, pasteEnabled_ = false;
    int slot_ = 0, rows_ = 1;
    float scale_ = 1;
    std::vector<BarItem> items_;
    VSTGUI::SharedPointer<VSTGUI::CBitmap> markWhite_, markBlack_, backdrop_;
    std::string hover_, pressed_, focus_, forcedHover_, forcedPressed_, forcedFocus_;

    float markAspect() const;
    VSTGUI::CPoint toLayout(VSTGUI::CPoint p) const;
    std::string keyAt(VSTGUI::CPoint p) const;
    bool isKey(const std::string& id) const;
    bool enabled(const std::string& id) const;
    bool isOn(const std::string& id) const;
    void click(const std::string& id);
    void drawKey(VSTGUI::CDrawContext* ctx, const BarItem& it);
    std::vector<std::string> keyOrder() const;
};

// ---- the preset menu -----------------------------------------------------------------------------------------------
class PresetMenu : public VSTGUI::CView {
public:
    /** `editor`: the whole editor area (parent px); `barHeight`: the bar's current height. */
    PresetMenu(const VSTGUI::CRect& editor, float barHeight);

    void setInkMode(InkMode m) { ink_ = m; invalid(); }
    void setPresets(std::vector<PresetInfo> p, std::vector<std::string> factoryOrder);
    void setCurrent(const std::string& name, bool edited);
    /** Opens on the current preset's category with a fresh view (PRESET_MENU_SPEC §3). */
    void openFresh();
    void setView(const std::string& search, const std::string& category, const std::string& source, const std::string& selection);
    void setBackdrop(VSTGUI::CBitmap* b);
    void setProposedClosing(bool on) { proposedClosing_ = on; }

    std::function<void(const std::string&)> onLoad;   // arrow keys: the menu stays open; click: then it closes
    std::function<void()> onClose, onSaveAs, onRename, onDelete, onShowFolder;
    std::function<void(const std::string&, bool)> onFavourite;

    const MenuLayout& layout() const { return lay_; }
    MenuFit fit() const { return menuFit(lay_, W_, H_); }
    Rect sheet() const { return lay_.sheet; }

    void draw(VSTGUI::CDrawContext* ctx) override;
    bool hitTest(const VSTGUI::CPoint& where, const VSTGUI::Event& event) override;
    void onMouseDownEvent(VSTGUI::MouseDownEvent& e) override;
    void onMouseMoveEvent(VSTGUI::MouseMoveEvent& e) override;
    void onMouseUpEvent(VSTGUI::MouseUpEvent& e) override;
    void onMouseExitEvent(VSTGUI::MouseExitEvent& e) override;
    void onMouseWheelEvent(VSTGUI::MouseWheelEvent& e) override;
    void onKeyboardEvent(VSTGUI::KeyboardEvent& e) override;

    void moveSelection(int delta);
    void typeChar(char32_t c);

private:
    InkMode ink_ = InkMode::light;
    MenuState st_;
    MenuLayout lay_;
    float W_ = 0, H_ = 0, barH_ = 40;
    bool proposedClosing_ = false;
    VSTGUI::SharedPointer<VSTGUI::CBitmap> backdrop_;
    std::string downKey_;

    void relayout();
    const MenuBox* hitAt(VSTGUI::CPoint p, float& sx, float& sy) const;
    void load(const std::string& name, bool thenClose);
    void ensureVisible(int index);
    void runAction(const std::string& label);
};

// ---- a small sheet in the preset menu's glass: settings, the ⋯ menu, a name entry or a confirmation -----------------
// Not part of the kit's specs (they define only the bar and the preset menu): the product's own small sheets are drawn
// in the same material, type and cut so they read as one family. Opens under the bar, never outside the window.
class Sheet : public VSTGUI::CView {
public:
    struct Row { std::string label, note; bool on = false, enabled = true; std::function<void()> action; };
    /** A list of rows (settings, ⋯). `anchorRight`: the right edge it hangs from, under the bar. */
    static Sheet* list(const VSTGUI::CRect& editor, float barHeight, float anchorRight, const std::string& title, std::vector<Row> rows);
    /** A name entry (Save as, Rename): title, a text field, OK and CANCEL. */
    static Sheet* prompt(const VSTGUI::CRect& editor, float barHeight, const std::string& title, const std::string& text,
                         const std::string& okLabel, std::function<bool(const std::string&, std::string& error)> onOk);
    /** A yes / no question (Delete). */
    static Sheet* confirm(const VSTGUI::CRect& editor, float barHeight, const std::string& title, const std::string& message,
                          const std::string& okLabel, std::function<void()> onOk);

    void setInkMode(InkMode m) { ink_ = m; invalid(); }
    void setBackdrop(VSTGUI::CBitmap* b) { backdrop_ = b; invalid(); }
    std::function<void()> onClose;
    Rect panel() const { return panel_; }
    /** Changes the note of a row while the sheet is open (it must not be wider than the one it was laid out with). */
    void setRowNote(size_t i, const std::string& note) { if (i < rows_.size() && rows_[i].note != note) { rows_[i].note = note; invalid(); } }

    void draw(VSTGUI::CDrawContext* ctx) override;
    bool hitTest(const VSTGUI::CPoint& where, const VSTGUI::Event& event) override;
    void onMouseDownEvent(VSTGUI::MouseDownEvent& e) override;
    void onMouseMoveEvent(VSTGUI::MouseMoveEvent& e) override;
    void onMouseUpEvent(VSTGUI::MouseUpEvent& e) override;
    void onKeyboardEvent(VSTGUI::KeyboardEvent& e) override;

private:
    enum class Kind { list, prompt, confirm } kind_ = Kind::list;
    explicit Sheet(const VSTGUI::CRect& editor) : CView(editor) { setWantsFocus(true); }
    InkMode ink_ = InkMode::light;
    std::string title_, text_, message_, error_, okLabel_ = "OK", hover_, down_;
    std::vector<Row> rows_;
    std::function<bool(const std::string&, std::string&)> onOkText_;
    std::function<void()> onOk_;
    Rect panel_;
    VSTGUI::SharedPointer<VSTGUI::CBitmap> backdrop_;
    struct Part { std::string id; Rect r; };
    std::vector<Part> parts_;
    void layoutParts();
    std::string partAt(VSTGUI::CPoint p) const;
    void activate(const std::string& id);
};

} // namespace four::ui
