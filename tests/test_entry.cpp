// Value entry of the editor (F04, T06): the strict parser and the text field. Both are free of the plug-in framework.
#include "test.hpp"
#include "../plugin/source/entry_edit.h"
#include "../plugin/source/format.h"

using namespace nnv;
using namespace nnv::vst;
using R = Entry::Result;

TEST_CASE("E01_entry_parser", "Every accepted form gives the exact value, everything else is refused whole; clamps are flagged; displays round-trip") {
    struct Row { uint32_t id; const char* text; R r; double phys; };
    const Row rows[] = {
        {kTimeL, "0.125 s", R::Ok, 125}, {kTimeL, "125 ms", R::Ok, 125}, {kTimeL, "125", R::Ok, 125}, {kTimeR, " 0,125s ", R::Ok, 125}, {kTimeL, "125 MS", R::Ok, 125}, {kTimeL, ".5 s", R::Ok, 500},
        {kMix, "37,5%", R::Ok, 37.5}, {kMix, "37.5 %", R::Ok, 37.5}, {kMix, "+5", R::Ok, 5}, {kLowCut, "1.2 kHz", R::Ok, 1200}, {kLowCut, "1.2k", R::Ok, 1200}, {kLowCut, "Off", R::Ok, 20}, {kHighCut, "OFF", R::Ok, 20000},
        {kResTune, "A3 +25 ct", R::Ok, 57.25}, {kResTune, "a3", R::Ok, 57}, {kResTune, "Bb3", R::Ok, 58}, {kResTune, "C#4-50", R::Ok, 60.5}, {kResTune, "57.25", R::Ok, 57.25}, {kResTune, "E\xE2\x99\xAD""4", R::Ok, 63},
        {kResDecay, "750 ms", R::Ok, .75}, {kResDecay, "1.5", R::Ok, 1.5}, {kPitchShift, "\xE2\x88\x92""2 st", R::Ok, -2}, {kPitchFine, "+12 ct", R::Ok, 12}, {kNudge, "-7.5 ms", R::Ok, -7.5}, {kGrainPitch, "7.02 st", R::Ok, 7.02},
        {kFeedback, "99%", R::Clamped, 94}, {kFeedback, "94", R::Ok, 94}, {kTimeL, "9 s", R::Clamped, 4000}, {kMix, "-3", R::Clamped, 0}, {kPitchShift, "24", R::Clamped, 12}, {kResTune, "C9", R::Clamped, 81}, {kLowCut, "5 Hz", R::Clamped, 20}};
    for (auto& q : rows) {
        const auto& d = desc(paramIndex(q.id));
        const auto e = parseEntry(d, q.text);
        t.expect(e.result == q.r && std::fabs(toPhysical(d, e.normalized) - q.phys) < 1e-9 * std::max(1.0, std::fabs(q.phys)), std::string(d.name) + " '" + q.text + "'");
    }
    t.expectRange("125_ms_normalized", parseEntry(desc(paramIndex(kTimeL)), "0.125 s").normalized, std::log(25.) / std::log(800.) - 1e-15, std::log(25.) / std::log(800.) + 1e-15);
    struct Bad { uint32_t id; const char* text; };
    const Bad bad[] = {{kMix, "NaN"}, {kMix, "inf"}, {kMix, "1e999"}, {kMix, "1e3"}, {kLowCut, "2kgarbage"}, {kMix, "3 Hz"}, {kMix, "1 2"}, {kMix, "1,234.5"}, {kMix, "1.234.5"}, {kMix, ""}, {kMix, "  "}, {kMix, "%"}, {kMix, "-"}, {kMix, "+-3"}, {kMix, "5."},
        {kMix, "5 %%"}, {kMix, "0x10"}, {kMix, "1234567890123456"}, {kTimeL, "1/8"}, {kTimeL, "3 minutes"}, {kTimeL, "12k"}, {kResTune, "A3bad"}, {kResTune, "A"}, {kResTune, "A33"}, {kResTune, "A99999999999999999999"}, {kResTune, "H3"}, {kResTune, "A3 25"},
        {kResTune, "A3 +"}, {kResTune, "A3 +250 ct"}, {kResTune, "A3 +5 hz"}, {kPitchShift, "2.5"}, {kPitchShift, "2 ct"}, {kFeedback, "off"}, {kDivisionL, "125 ms"}, {kDivisionL, "1/3"}, {kDivisionL, "8"}, {kDivisionL, "1/8Q"}, {kMode, "Dual"}, {kMix, "5\n6"}};
    for (auto& q : bad) t.expect(parseEntry(desc(paramIndex(q.id)), q.text).result == R::Bad, std::string("refused: '") + q.text + "'");
    for (int i = 0; i <= 20; ++i) {
        const auto e = parseEntry(desc(paramIndex(kDivisionR)), std::string(kDivisions[static_cast<size_t>(i)].label));
        t.expect(e.result == R::Ok && stepIndex(desc(paramIndex(kDivisionR)), e.normalized) == i, std::string(kDivisions[static_cast<size_t>(i)].label));
    }
    t.expect(stepIndex(desc(paramIndex(kDivisionL)), parseEntry(desc(paramIndex(kDivisionL)), "1/8 dotted").normalized) == 11, "1/8 dotted");
    // what a control shows can be typed back, everywhere on its travel
    for (int i = 0; i < kNumParams; ++i) {
        const auto& d = desc(i);
        if (isDiscrete(d) && d.domain != Domain::Integer && d.id != kDivisionL && d.id != kDivisionR) continue;
        for (int k = 0; k <= 200; ++k) {
            const std::string shown = formatNormalized(d, k / 200.0);
            const auto e = parseEntry(d, shown);
            // 20.3 Hz reads "20 Hz", and typing 20 means the Off end: the display is rounder than the control
            const bool end = d.id == kLowCut && shown == "20 Hz";
            t.expect(e.result == R::Ok && (end || formatNormalized(d, e.normalized) == shown), std::string(d.name) + " shows '" + shown + "'");
        }
        t.expect(!entryHint(d).empty(), "hint");
    }
}

TEST_CASE("E02_entry_field", "Text field: first key replaces, caret, selection, paste limits") {
    EntryEdit e;
    e.open("37.5 %");
    t.expect(e.selected() == "37.5 %" && e.insert("4") && e.text() == "4", "the first key replaces the shown value");
    e.open("37.5 %");
    e.end(false);
    e.backspace();
    e.backspace();
    t.expect(e.text() == "37.5" && e.caret() == 4, "End, Backspace");
    e.home(false);
    e.del();
    e.right(false);
    e.insert(",");
    t.expect(e.text() == "7,.5" && e.beforeCaret() == "7,", "Home, Delete, Right, insert");
    e.home(false);
    e.right(true);
    e.right(true);
    t.expect(e.selected() == "7,", "Shift+Right selects");
    e.left(false);
    t.expect(!e.hasSelection() && e.caret() == 0, "Left collapses to the start");
    e.selectAll();
    t.expect(!e.insert("12\n13") && e.text() == "7,.5", "several lines refused, nothing lost");
    t.expect(!e.insert(std::string(65, '1')) && e.text() == "7,.5", "65 characters refused");
    t.expect(e.insert(std::string(64, '1')) && !e.insert("2") && e.text().size() == 64, "64 fit");
    e.open("");
    e.backspace();
    e.del();
    e.left(true);
    t.expect(e.text().empty() && e.insert("\xE2\x88\x92""2") && e.caret() == 2, "a true minus is one character");
    e.backspace();
    e.backspace();
    t.expect(e.text().empty(), "and leaves as one");
    t.expect(!e.insert("\xFF\xFE"), "broken UTF-8 refused");
}
