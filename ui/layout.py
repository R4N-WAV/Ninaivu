#!/usr/bin/env python3
"""NINAIVU face layout: the single source for the rendered face, the face description (4 UI KIT face check)
and the plug-in's geometry header.

Units: logical px at 100 % host scale (4 px = 1 mm, 4 UI KIT LAYOUT_SPEC). Every box sits on the 4 px grid.
Window 1200 x 560, one-row top bar (40 px zone at the top, kept clear).

usage: python3 ui/layout.py            -> writes plugin/source/generated/NinaivuLayout.h and ui/out/face_description.json
"""
import json
import os

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
FONTS = os.path.join(HERE, "fonts")

W, H = 1200, 560
BAR_ZONE = 40
PLATE = (57, 56, 54)          # faceplate paint, sRGB (plateBase for the top bar)
INK = (244, 231, 200)         # panel ink (cream)

# Cartridge accents (paint on each plate; lamps stay amber, RENDERING_GUIDE section 6)
CARTRIDGES = [
    ("RIPPLE", (0x33, 0x87, 0x8D)), ("RESONANCE", (0xD8, 0x9F, 0x4E)), ("FOLD", (0xB5, 0x5C, 0x48)),
    ("GRAIN", (0x8B, 0xA2, 0x84)), ("PITCH", (0xA1, 0x8C, 0xCB)),
]
CART_PARAMS = [(100, 101, 102), (110, 111, 112), (120, 121, 122), (130, 131, 132), (140, 141, 142)]
CART_LABELS = [("RADIUS", "DENSITY", "DAMPING"), ("TUNE", "DECAY", "MATERIAL"), ("FOLD", "SCALE", "SYMMETRY"),
               ("SIZE", "SCATTER", "PITCH"), ("SHIFT", "FINE", "FORMANT")]

# ---------------------------------------------------------------------------------------------------- sections
DELAY = [48, 88, 648, 424]
SLOT = [720, 88, 432, 424]
PLATE_WIN = [736, 148, 400, 272]          # the cartridge plate (moves during an exchange)
WORDMARK = [384, 100, 144, 40]

# ---------------------------------------------------------------------------------------------------- controls
# knob: (name, param id, centre x, centre y, diameter, label, label slot width, readout box or None)
KNOBS_SINGLE = [("Time", 12, 152, 312, 128, "TIME", 152, None)]
KNOBS_DUAL = [("Time L", 12, 112, 312, 96, "TIME L", 112, None), ("Time R", 13, 232, 312, 96, "TIME R", 112, None)]
KNOBS = [
    ("Nudge", 16, 424, 184, 48, "NUDGE", 96, [460, 172, 92, 24]),
    ("Feedback", 17, 424, 312, 96, "FEEDBACK", 148, [376, 364, 96, 20]),
    ("Mix", 23, 584, 312, 96, "MIX", 148, [536, 364, 96, 20]),
    ("Saturation", 18, 104, 440, 64, "SATURATION", 116, [56, 476, 96, 20]),
    ("Low Cut", 19, 228, 440, 64, "LOW CUT", 116, [180, 476, 96, 20]),
    ("High Cut", 20, 352, 440, 64, "HIGH CUT", 116, [304, 476, 96, 20]),
    ("Width", 21, 476, 440, 64, "WIDTH", 116, [428, 476, 96, 20]),
    ("Duck", 22, 600, 440, 64, "DUCK", 116, [552, 476, 96, 20]),
    ("Amount", 32, 936, 468, 48, "AMOUNT", 96, [820, 456, 84, 24]),
]
# plate knobs (on the moving plate): centre y 316, x 804 / 936 / 1068, diameter 80
PLATE_KNOBS = [(804, 316), (936, 316), (1068, 316)]
PLATE_KNOB_D = 80
PLATE_READOUTS = [[748, 360, 112, 20], [880, 360, 112, 20], [1012, 360, 112, 20]]

# keys: (name, param id, value index, box, legend)
KEYS = [
    ("Single", 10, 0, [64, 104, 96, 32], "SINGLE"),
    ("Dual", 10, 1, [164, 104, 96, 32], "DUAL"),
    ("Ping Pong", 10, 2, [264, 104, 96, 32], "PING PONG"),
    ("Free", 11, 0, [548, 104, 64, 32], "FREE"),
    ("Sync", 11, 1, [616, 104, 64, 32], "SYNC"),
    ("On", 30, 1, [744, 452, 64, 32], "ON"),
    ("Post", 33, 0, [1012, 452, 64, 32], "POST"),
    ("Loop", 33, 1, [1080, 452, 64, 32], "LOOP"),
] + [(n.title() + " selector", 31, i, [728 + 84 * i, 104, 80, 32], n) for i, (n, _a) in enumerate(CARTRIDGES)]

DISPLAYS = [("Timing display", [64, 152, 296, 64])]

TICK_STEP_DEG, TICK_SWEEP_DEG = 27.0, 270.0   # cream scale marks every 27 degrees over the 270 degree travel


# ---------------------------------------------------------------------------------------------------- label fitting
def ladder_fit(text, size, weight, track_em, slot):
    """4 UI KIT width ladder (PANEL_TYPOGRAPHY_SPEC section 4): Expanded -> Archivo -> Narrow, never smaller."""
    from PIL import ImageFont
    for fam, file in (("Archivo Expanded", "ArchivoExpanded"), ("Archivo", "Archivo"), ("Archivo Narrow", "ArchivoNarrow")):
        f = ImageFont.truetype(os.path.join(FONTS, f"{file}-{weight}.ttf"), 200)
        width = (f.getlength(text) + track_em * 200 * (len(text) - 1)) * size / 200.0
        if width <= slot + 0.01:
            return fam, os.path.join(FONTS, f"{file}-{weight}.ttf"), width
    raise SystemExit(f"label '{text}' does not fit {slot} px even in Archivo Narrow: give it more room")


def labels(variant="single"):
    """Every printed label: (text, role, size, weight, tracking em, centre x, centre y, slot)."""
    out = []
    knobs = (KNOBS_DUAL if variant == "dual" else KNOBS_SINGLE) + KNOBS
    for name, pid, cx, cy, d, lab, slot, ro in knobs:
        out.append((lab, "controlLabel", 11.5, 600, 0.12, cx, cy - d / 2 - 14, slot))
    for name, pid, v, b, leg in KEYS:
        out.append((leg, "switchLabel", 11.5, 600, 0.12, b[0] + b[2] / 2, b[1] + 13, b[2] - 8))
    return out


def plate_labels(cart):
    out = [(CARTRIDGES[cart][0], "sectionHeading", 13, 700, 0.18, 936, 172, 200)]
    for (cx, cy), lab in zip(PLATE_KNOBS, CART_LABELS[cart]):
        out.append((lab, "controlLabel", 11.5, 600, 0.12, cx, cy - PLATE_KNOB_D / 2 - 14, 124))
    return out


# ---------------------------------------------------------------------------------------------------- outputs
def face_description(variant="single"):
    els = [{"name": "Delay section", "kind": "section", "box": DELAY},
           {"name": "Cartridge slot", "kind": "section", "box": SLOT},
           {"name": "Cartridge plate", "kind": "section", "box": PLATE_WIN},
           {"name": "Tamil wordmark", "kind": "wordmark", "box": WORDMARK}]
    knobs = (KNOBS_DUAL if variant == "dual" else KNOBS_SINGLE) + KNOBS
    for name, pid, cx, cy, d, lab, slot, ro in knobs:
        els.append({"name": name, "kind": "control", "box": [cx - d / 2, cy - d / 2, d, d]})
        if ro:
            els.append({"name": name + " readout", "kind": "display", "box": ro})
    for i, (cx, cy) in enumerate(PLATE_KNOBS):
        els.append({"name": f"Plate knob {i + 1}", "kind": "control", "box": [cx - PLATE_KNOB_D / 2, cy - PLATE_KNOB_D / 2, PLATE_KNOB_D, PLATE_KNOB_D]})
        els.append({"name": f"Plate readout {i + 1}", "kind": "display", "box": PLATE_READOUTS[i]})
    for name, pid, v, b, leg in KEYS:
        els.append({"name": name, "kind": "control", "box": b})
    for name, b in DISPLAYS:
        els.append({"name": name, "kind": "display", "box": b})
    texts = []
    for (t, role, size, wt, tr, x, y, slot) in labels(variant) + plate_labels(0):
        fam, _f, _w = ladder_fit(t, size, wt, tr, slot)
        texts.append({"text": t, "role": role, "family": fam, "size": size, "weight": wt, "kind": "print"})
    # The Tamil wordmark (நினைவு, Catamaran 800) is baked print in the render. Wordmarks are free per product
    # (PANEL_TYPOGRAPHY_SPEC section 2) and have no typography role, so it is listed as an element, not a text.
    texts.append({"text": "(readouts and timing window)", "role": "display", "family": "IBM Plex Mono", "size": 13, "weight": 500, "kind": "display"})
    return {"product": "NINAIVU", "inkMode": "light", "barRows": 1, "plateBase": "#%02x%02x%02x" % PLATE,
            "wearLevel": 0, "renderPipeline": "4 UI KIT tools/light_panel scene_lib + render_rig (rig L1), ui/face_scene.py",
            "lightPanel": "PASS", "texts": texts, "elements": els}


def header():
    L = []
    w = L.append
    w("// GENERATED by ui/layout.py. Do not edit. Logical px at 100 %, window 1200 x 560.")
    w("#pragma once")
    w("namespace nnv::layout {")
    w(f"inline constexpr double kWidth = {W}, kHeight = {H}, kBarZone = {BAR_ZONE};")
    w("struct Knob { unsigned param; double cx, cy, d; double rx, ry, rw, rh; };  // rw == 0: no readout")
    w("struct Key { unsigned param; int value; double x, y, w, h; };")
    def knob_rows(ks):
        rows = []
        for name, pid, cx, cy, d, lab, slot, ro in ks:
            r = ro or [0, 0, 0, 0]
            rows.append(f"    {{{pid}, {cx}, {cy}, {d}, {r[0]}, {r[1]}, {r[2]}, {r[3]}}},  // {name}")
        return rows
    w("inline constexpr Knob kTimeSingle[] = {"); L.extend(knob_rows(KNOBS_SINGLE)); w("};")
    w("inline constexpr Knob kTimeDual[] = {"); L.extend(knob_rows(KNOBS_DUAL)); w("};")
    w("inline constexpr Knob kKnobs[] = {"); L.extend(knob_rows(KNOBS)); w("};")
    w("inline constexpr Key kKeys[] = {")
    for name, pid, v, b, leg in KEYS:
        w(f"    {{{pid}, {v}, {b[0]}, {b[1]}, {b[2]}, {b[3]}}},  // {name}")
    w("};")
    w(f"inline constexpr double kPlate[4] = {{{PLATE_WIN[0]}, {PLATE_WIN[1]}, {PLATE_WIN[2]}, {PLATE_WIN[3]}}};")
    w(f"inline constexpr double kPlateKnobD = {PLATE_KNOB_D};")
    w("inline constexpr double kPlateKnobs[3][2] = {" + ", ".join(f"{{{x}, {y}}}" for x, y in PLATE_KNOBS) + "};")
    w("inline constexpr double kPlateReadouts[3][4] = {" + ", ".join("{" + ", ".join(str(v) for v in r) + "}" for r in PLATE_READOUTS) + "};")
    w("inline constexpr unsigned kCartParams[5][3] = {" + ", ".join("{" + ", ".join(str(v) for v in p) + "}" for p in CART_PARAMS) + "};")
    d = DISPLAYS[0][1]
    w(f"inline constexpr double kTiming[4] = {{{d[0]}, {d[1]}, {d[2]}, {d[3]}}};")
    w("inline constexpr unsigned kAccent[5] = {" + ", ".join("0xFF%02X%02X%02Xu" % c for _n, c in CARTRIDGES) + "};")
    w("inline constexpr unsigned kPlateBase = 0xFF%02X%02X%02Xu;" % PLATE)
    w(f"inline constexpr double kTickStepDeg = {TICK_STEP_DEG}, kTickSweepDeg = {TICK_SWEEP_DEG};")
    w("}  // namespace nnv::layout")
    return "\n".join(L) + "\n"


def main():
    os.makedirs(os.path.join(HERE, "out"), exist_ok=True)
    gen = os.path.join(ROOT, "plugin", "source", "generated")
    os.makedirs(gen, exist_ok=True)
    open(os.path.join(gen, "NinaivuLayout.h"), "w").write(header())
    for v in ("single", "dual"):
        json.dump(face_description(v), open(os.path.join(HERE, "out", f"face_description_{v}.json"), "w"), indent=1, ensure_ascii=False)
    for v in ("single", "dual"):
        for t in labels(v):
            ladder_fit(t[0], t[2], t[3], t[4], t[7])
    print("layout written: plugin/source/generated/NinaivuLayout.h, ui/out/face_description_{single,dual}.json")


if __name__ == "__main__":
    main()
