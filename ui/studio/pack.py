#!/usr/bin/env python3
"""ui/work/parts (production.py) -> plugin/resource/face/*.png, plugin/source/generated/NinaivuLayout.h and the face
descriptions for the 4 UI KIT face check.   usage: <python with bpy 4.2> ui/studio/pack.py"""
import glob
import json
import math
import os
import sys

import numpy as np
from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import studio as S
from palettes import P as PAL, cartset

IN = os.path.join(S.UI, "work", "parts"); RES = os.path.join(S.ROOT, "plugin", "resource", "face"); os.makedirs(RES, exist_ok=True)
load = lambda n: np.asarray(Image.open(os.path.join(IN, n + ".png")).convert("RGBA"), np.float64) / 255
to_l = lambda c: np.where(c <= .04045, c / 12.92, ((c + .055) / 1.055) ** 2.4)
to_s = lambda c: np.where(c <= .0031308, c * 12.92, 1.055 * np.maximum(c, 0) ** (1 / 2.4) - .055)


def half(a):
    """2x -> 1x in linear light"""
    h, w = a.shape[0] // 2 * 2, a.shape[1] // 2 * 2; rgb, al = to_l(a[:h, :w, :3]), a[:h, :w, 3:]
    box = lambda v: (v[::2, ::2] + v[1::2, ::2] + v[::2, 1::2] + v[1::2, 1::2]) / 4
    A = box(al); return np.concatenate([to_s(box(rgb * al) / np.maximum(A, 1e-6)), A], -1)


def onto(a, ground):
    """The renderer mixes light, the host's canvas mixes display values. Re-solve colour and alpha so the part looks
    over its ground exactly as rendered (this is what keeps soft shadows from turning muddy)."""
    g = np.asarray(ground, float) / 255; rgb, al = to_l(a[..., :3]), a[..., 3:]
    want = to_s(rgb * al + to_l(g) * (1 - al)); al2 = 1 - (1 - al) ** (1 / 2.2)
    solid = al > .995; al2 = np.where(solid, 1, al2)
    col = np.clip((want - g * (1 - al2)) / np.maximum(al2, 1e-4), 0, 1)
    al2 = np.where(solid, 1, np.clip((al2 - .014) / (1 - .014), 0, 1))   # the catcher's last whisper of shade would show as a box
    return np.concatenate([col, al2], -1)


def save(a, name, one=False, opaque=False):
    im = lambda v: Image.fromarray((np.clip(v, 0, 1) * 255 + .5).astype(np.uint8), "RGBA").convert("RGB" if opaque else "RGBA")
    im(a).save(os.path.join(RES, name + "_2x.png"), optimize=True)
    if one:
        im(half(a)).save(os.path.join(RES, name + ".png"), optimize=True)


PAD = 3   # clear units round every knob cell: Direct2D clips a slightly turned image to its unturned box


def grid(cells, cols):
    cells = [np.pad(c, ((2 * PAD, 2 * PAD), (2 * PAD, 2 * PAD), (0, 0))) for c in cells]
    h, w = cells[0].shape[:2]; rows = math.ceil(len(cells) / cols); out = np.zeros((rows * h, cols * w, 4))
    for i, c in enumerate(cells):
        assert c.shape == cells[0].shape, (i, c.shape, cells[0].shape)
        out[i // cols * h:i // cols * h + h, i % cols * w:i % cols * w + w] = c
    return out


for f in glob.glob(os.path.join(RES, "*.png")):
    os.remove(f)
face = load("face"); save(face, "face", one=True, opaque=True)
px = lambda x, y: tuple(int(v * 255) for v in np.median(face[int(y * 2) - 6:int(y * 2) + 6, int(x * 2) - 6:int(x * 2) + 6, :3], axis=(0, 1)))
plate = px(330, 330); base = px(650, 20)
for t in ("single_sync", "dual_free", "single_free"):
    save(load("time_" + t), "time_" + t, one=True, opaque=True)
save(onto(load("lip"), (60, 70, 66)), "lip", one=True)
floor = px(960, 250)
for c in range(5):
    save(onto(load(f"cart{c}"), floor), f"cart_{c}", one=True)
save(grid([onto(load(f"big_{i:02d}"), plate) for i in range(97)], 10), "knob_big")
save(grid([onto(load(f"tone_{i:02d}"), plate) for i in range(4)], 4), "knob_tone")
save(grid([onto(load(f"ck{c}_{i:02d}"), cartset("silk2", c if c < 5 else 2)["shell"]) for c in range(6) for i in range(8)], 8), "knob_cart")
save(onto(load("nudge"), plate), "nudge")
Image.open(os.path.join(IN, "strip.png")).convert("RGB").save(os.path.join(RES, "tune_strip.png"), optimize=True)

# where the meter's ink is veiled: by the glass's reflections (its share), fully by the marker. Window 44 x 80 units.
veil = S.glass_alpha(22, 40, 2); veil[75:85, 0:35] = 1
Image.fromarray((veil * 255 + .5).astype(np.uint8), "L").convert("RGB").save(os.path.join(RES, "tune_veil.png"), optimize=True)

# lit keys, one atlas
L = json.load(open(os.path.join(IN, "layout.json"))); lit = {"dual": load("lit_dual"), "single": load("lit_single")}
PARAM = {"SINGLE": (10, 0), "DUAL": (10, 1), "PING PONG": (10, 2), "FREE": (11, 0), "SYNC": (11, 1), "RIPPLE": (31, 0), "RESONANCE": (31, 1), "FOLD": (31, 2),
         "GRAIN": (31, 3), "PITCH": (31, 4), "ON": (30, 1), "OUTPUT ONLY": (33, 0), "IN FEEDBACK": (33, 1)}
keys, tiles, ax, ay, rowh = [], [], 0, 0, 0; GUT = 2
for mode in ("dual", "single"):
    for r in L[mode + "_sync"]:
        if r["kind"] != "key" or (mode == "single" and not r["small"]):
            continue
        x, y, w_, h_ = r["box"]; X0, Y0, X1, Y1 = math.floor(x) - 4, math.floor(y) - 4, math.ceil(x + w_) + 7, math.ceil(y + h_) + 9
        if r["small"]:                               # neighbours touch: keep to the key's own outline
            X0, X1 = math.floor(x) - 1, math.ceil(x + w_) + 1
        im, ox, oy = (lit["dual"], 0, 0) if mode == "dual" else (lit["single"], 20, 128)
        t = im[(Y0 - oy) * 2:(Y1 - oy) * 2, (X0 - ox) * 2:(X1 - ox) * 2]
        # each tile gets its own edge repeated round it: a scaled picture is read a little past its border
        t = np.pad(t, ((2 * GUT, 2 * GUT), (2 * GUT, 2 * GUT), (0, 0)), mode="edge")
        if ax + X1 - X0 + 2 * GUT > 600:
            ax, ay, rowh = 0, ay + rowh, 0
        if r["small"]:
            pid = 15 if mode == "dual" and x > 200 else 14; val = "T-D".index(r["t"]); scope = 2 if mode == "dual" else 1
        else:
            (pid, val), scope = PARAM[r["t"]], 0
        keys.append((pid, val, x, y, w_, h_, X0, Y0, X1 - X0, Y1 - Y0, ax + GUT, ay + GUT, scope, r["t"])); tiles.append((t, ax, ay)); ax += X1 - X0 + 2 * GUT; rowh = max(rowh, Y1 - Y0 + 2 * GUT)
atlas = np.zeros(((ay + rowh) * 2, 1200, 4))
for t, x, y in tiles:
    atlas[y * 2:y * 2 + t.shape[0], x * 2:x * 2 + t.shape[1]] = t
save(atlas, "keys", opaque=True)

strip = json.load(open(os.path.join(IN, "strip.json")))
o = ["// GENERATED by ui/studio/pack.py from the rendered scene. Do not edit. Logical px at 100 %%, window 1200 x %d." % S.H, "#pragma once", "namespace nnv::layout {",
     "inline constexpr double kWidth = 1200, kHeight = %d, kBarZone = 40;" % S.H,
     "enum Type { kBig, kTone, kCart };", "struct Knob { unsigned param; double cx, cy, d; Type type; };",
     "// box: the key; tile: what is drawn when it is lit (kx.. in the atlas). scope 0: always, 1: single / ping pong + sync, 2: dual + sync",
     "struct Key { unsigned param; int value; double x, y, w, h; double tx, ty, tw, th, ax, ay; int scope; };"]
kn = [r for r in L["dual_sync"] if r["kind"] == "knob"]; ids = [12, 13, 17, 23, 18, 19, 20, 21, 22, 32]
assert len(kn) == len(ids)
row = lambda i, r: f"    {{{i}, {r['x']:g}, {r['y']:g}, {r['d']}, {'kBig' if r['type'] == 'main' else 'kTone'}}},"
o += ["inline constexpr Knob kTimeDual[] = {", row(12, kn[0]), row(13, kn[1]), "};", "inline constexpr Knob kTimeSingle[] = {", row(12, [r for r in L["single_sync"] if r["kind"] == "knob"][0]), "};",
      "inline constexpr Knob kKnobs[] = {"] + [row(i, r) for i, r in list(zip(ids, kn))[2:]] + ["};"]
o += ["inline constexpr Key kKeys[] = {"] + [f"    {{{', '.join(f'{v:g}' for v in k[:-1])}}},  // {k[-1]}" for k in keys] + ["};"]
f = [r for r in L["dual_sync"] if r["kind"] == "fader"][0]
o += [f"inline constexpr double kNudge[4] = {{{f['x'] - 62:g}, {f['x'] + 62:g}, {f['y']:g}, 24}};   // travel x0..x1, centre y, height",
      "inline constexpr double kCartX[3] = {804, 934, 1064}, kCartY = 302, kCartD = 50;",
      "inline constexpr double kSlot[4] = {724, 104, 476, 296};      // the opening the cartridge moves in",
      "inline constexpr double kCartImage[4] = {716, 100, 484, 304}, kLip[4] = {700, 92, 60, 320}, kTimeImage[4] = {20, 128, 352, 200};",
      "inline constexpr double kTravel = 484;",
      "inline constexpr unsigned kCartParams[5][3] = {{100, 101, 102}, {110, 111, 112}, {120, 121, 122}, {130, 131, 132}, {140, 141, 142}};",
      "// sprite cells: size and where the knob's centre sits in the cell; frames cover the 270 degree travel in 96 steps",
      "inline constexpr double kBigCell = 124, kBigC = 51, kToneCell = 94, kToneC = 37, kCartCell = 88, kCartC = 33;",
      "inline constexpr double kNudgeCell[4] = {44, 50, 14, 18};",
      "inline constexpr int kFrames = 96;",
      f"inline constexpr double kMeter[4] = {{782, 262, 44, 80}}, kMeterR = 44, kMeterDeg = 16.0, kStripPerSt = {strip['perSemitone']:.6f}, kStripTop = {strip['top']}, kStripK = {strip['k']};",
      "inline constexpr unsigned kPlateBase = 0xFF%02X%02X%02Xu, kInk = 0xFF%02X%02X%02Xu, kDeep = 0xFF142420u, kCream = 0xFFFCF4E2u, kPaint = 0xFFF4EDDDu, kConsole = 0xFF2F2D31u;" % (*base, *PAL["pista-cream"]["ink"]),
      "}  // namespace nnv::layout"]
open(os.path.join(S.ROOT, "plugin", "source", "generated", "NinaivuLayout.h"), "w").write("\n".join(o) + "\n")
print("packed", len(os.listdir(RES)), "images", round(sum(os.path.getsize(os.path.join(RES, x)) for x in os.listdir(RES)) / 1e6, 1), "MB; plate", plate, base)
