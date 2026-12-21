#!/usr/bin/env python3
"""NINAIVU face, rendered the way 4 UI KIT instructs (RENDERING_GUIDE): the kit's own scene library and height-field
renderer in rig L1 ("Studio 45"), orthographic, 4 px = 1 mm, rendered at 2x with 2x supersampling, delivered at 1x and 2x,
one tone curve. All face print (labels, scales, plate names, wordmark) is ink in the render. Wear level 0 (clean).

Live parts drawn by the plug-in on top (RENDERING_GUIDE section 8): knob pointers, lamp light and display digits.

usage: python3 ui/face_scene.py [--kit <4-UI-KIT checkout>] [--samples N] [--quick]
       -> plugin/resource/face/{face_single,face_dual,plate_0..4}{,_2x}.png
The kit's light test panel must PASS with the same renderer first (tools/light_panel/run.sh in the kit).
"""
import argparse
import math
import os
import sys
import zlib

import numpy as np
from PIL import Image
from scipy import ndimage

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import layout as LY  # noqa: E402

ap = argparse.ArgumentParser()
ap.add_argument("--kit", default=os.environ.get("NNV_KIT_ROOT", os.path.join(os.path.dirname(ROOT), "4-ui-kit")))
ap.add_argument("--samples", type=int, default=32)
ap.add_argument("--quick", action="store_true", help="1x only, k=2 (layout previews)")
ap.add_argument("--only", default="", help="comma list: face_single,face_dual,plate_0..plate_4")
A = ap.parse_args()
LP = os.path.join(A.kit, "tools", "light_panel")
sys.path.insert(0, LP)
import scene_lib as S  # noqa: E402  (the kit's own scene library)
import light_panel as KP  # noqa: E402  (rig_env(): the rig L1 settings from tokens/render.tokens.json)

P = S.PLATE_H
OUT = os.path.join(ROOT, "plugin", "resource", "face")
FONT_WORDMARK = os.path.join(LY.FONTS, "Catamaran-800.ttf")
INK = S.lin(LY.INK)
PLATE = LY.PLATE


def lin(c):
    return S.lin(tuple(c))


def noise(sc, sl, name, sigma_u, amp):
    key = (name, sc.k, sc.W, sc.H, sc.x0, sc.y0)
    if key not in KP._N:
        rng = np.random.default_rng(zlib.crc32(name.encode()))
        n = ndimage.gaussian_filter(rng.standard_normal((sc.H, sc.W)).astype(np.float32), max(0.5, sigma_u * sc.k))
        KP._N[key] = n / (n.std() + 1e-9)
    return KP._N[key][sl] * amp


def plate_fill(sc, box, col, h):
    g = sc.grid(*box)
    sl, X, Y = g
    n = noise(sc, sl, "plate_c", 1.2, 0.025)          # grain <= 3 % albedo (wear level 0)
    sc.put(sl, np.ones_like(X), h=h + noise(sc, sl, "plate_h", 0.35, 0.008),
           alb=lin(col)[None, None, :] * (1 + n[..., None]), rough=0.62)


def rect(sc, x0, y0, x1, y1, h, alb, rough, metal=0.0, r=3.0, base=P):
    g = sc.grid(x0 - 1, y0 - 1, x1 + 1, y1 + 1)
    if g is None:
        return
    sl, X, Y = g
    d = S.sd_rrect(X, Y, x0, y0, x1 - x0, y1 - y0, r)
    m = sc.cov(d)
    edge = np.clip(-d / 1.2, 0, 1)
    sc.put(sl, m, h=base + h * edge ** 0.5 if h > 0 else base + h * edge, alb=lin(alb), rough=rough, metal=metal)


def knob(sc, cx, cy, D, base=P):
    """NINAIVU knob: dark satin-anodised skirt, spun aluminium top, polished chamfer. Rotationally symmetric, so one
    render serves every angle; the painted pointer is a live part (RENDERING_GUIDE section 8)."""
    R = D / 2.0
    Rt = R * 0.78
    Hs = 3.2 + 0.07 * D
    Ht = Hs + 0.03 * D + 0.6
    g = sc.grid(cx - R - 1, cy - R - 1, cx + R + 1, cy + R + 1)
    sl, X, Y = g
    r = np.hypot(X - cx, Y - cy)
    m = sc.cov(r - R)
    s = np.clip((R - r) / (R - Rt), 0, 1)
    foot = 1 - (1 - np.clip((R - r) / 0.9, 0, 1)) ** 2
    hs = base + Hs * (1 - (1 - s) ** 2) * foot
    c = 0.10 * Rt
    e = np.clip((r - (Rt - c)) / c, 0, 1)
    ht = base + Ht - (Ht - Hs) * e ** 2 - 0.2 * (r / Rt) ** 2 * (1 - e)
    top = sc.cov(r - Rt)
    sc.put(sl, m, h=hs * (1 - top) + ht * top, alb=lin((48, 48, 52)), rough=0.42, metal=1.0)
    tm = top * (1 - np.clip((r - (Rt - c * 1.05)) * sc.k, 0, 1))
    sc.put(sl, tm, alb=lin((150, 150, 156)), rough=0.4, metal=1.0, aniso=1.0,
           t=(-(Y - cy) / (r + 1e-6), (X - cx) / (r + 1e-6)))
    ring = top * np.clip((r - (Rt - c * 1.05)) * sc.k, 0, 1)
    sc.put(sl, ring, alb=lin((176, 176, 182)), rough=0.28, metal=1.0, aniso=0.0)
    sc.hgt[sl] += 0.006 * np.sin(r * sc.k * 2.1) * (top * (1 - e))


def ticks(sc, cx, cy, R, ink, base_h=None):
    """cream scale marks every 27 degrees over the 270 degree travel (longer at both ends and the centre)"""
    n = int(round(LY.TICK_SWEEP_DEG / LY.TICK_STEP_DEG)) + 1
    g = sc.grid(cx - R - 12, cy - R - 12, cx + R + 12, cy + R + 12)
    sl, X, Y = g
    dx, dy = X - cx, Y - cy
    msk = np.zeros_like(X)
    for i in range(n):
        a = math.radians(-LY.TICK_SWEEP_DEG / 2 + LY.TICK_STEP_DEG * i)
        long = i in (0, n // 2, n - 1)
        r0, r1 = R + 2.5, R + (8.0 if long else 5.5)
        u = dx * math.sin(a) - dy * math.cos(a)
        v = dx * math.cos(a) + dy * math.sin(a)
        msk = np.maximum(msk, sc.cov(np.maximum(np.abs(v) - (0.8 if long else 0.55), np.maximum(r0 - u, u - r1))))
    full = np.zeros((sc.H, sc.W), np.float32)
    full[sl] = msk
    sc.ink(full, ink, raise_h=0.005)


def key(sc, b, base=P):
    """latching key: a raised cap with a recessed lamp window along its lower edge (the lamp light is live)"""
    x, y, w, h = b
    rect(sc, x, y, x + w, y + h, 3.6, (62, 60, 58), 0.45, r=2.5, base=base)
    lw = min(24, w - 24)
    rect(sc, x + w / 2 - lw / 2, y + h - 8, x + w / 2 + lw / 2, y + h - 5, -0.6, (40, 26, 14), 0.08, r=1.0, base=base + 3.6)


def display(sc, b, base=P):
    """a physical display: bezel, then dark glass behind which the digits glow (live)"""
    x, y, w, h = b
    rect(sc, x - 4, y - 4, x + w + 4, y + h + 4, 1.0, (30, 29, 28), 0.35, r=4, base=base)
    rect(sc, x, y, x + w, y + h, -1.2, (10, 10, 11), 0.06, r=2, base=base + 1.0)


def text(sc, items, ink=INK, raise_h=0.005):
    """print: ink on the plate (0.005 mm), roughness 0.42, takes the plate's grain (RENDERING_GUIDE section 7)"""
    sc.ink(sc.text_mask(items), ink, raise_h=raise_h)


def label_items(lbls):
    out = []
    for (t, role, size, wt, tr, x, y, slot) in lbls:
        _fam, f, _w = LY.ladder_fit(t, size, wt, tr, slot)
        out.append(dict(font=f, size=size, text=t, x=x, y=y, track=tr))
    return out


def heading_rules(sc, t, size, wt, tr, x, y, slot, ink):
    _fam, f, w = LY.ladder_fit(t, size, wt, tr, slot)
    for sgn in (-1, 1):
        x0 = x + sgn * (w / 2 + 10)
        x1 = x + sgn * (w / 2 + 10 + 56)
        g = sc.grid(min(x0, x1), y - 2, max(x0, x1), y + 2)
        sl, X, Y = g
        mm = sc.cov(np.abs(Y - y) - 0.5) * ((X - min(x0, x1)) >= 0) * ((X - max(x0, x1)) <= 0)
        full = np.zeros((sc.H, sc.W), np.float32)
        full[sl] = mm * 0.5                                  # 1 px rule at 50 % (sectionHeading)
        sc.ink(full, ink, raise_h=0.003)


def screw(sc, x, y):
    S.screw(sc, x, y, 30)


# --------------------------------------------------------------------------------------------------- the face
def build_face(variant, k):
    sc = S.Scene((0, 0, LY.W, LY.H), k=k)
    plate_fill(sc, (0, 0, LY.W, LY.H), PLATE, P)          # the plate reaches the top edge; the bar zone stays clear
    for x, y in [(24, 64), (LY.W - 24, 64), (24, LY.H - 24), (LY.W - 24, LY.H - 24)]:
        screw(sc, x, y)
    # cartridge slot: a recessed tray, the plate cavity deeper still
    sx, sy, sw, sh = LY.SLOT
    rect(sc, sx, sy, sx + sw, sy + sh, -1.6, (40, 39, 38), 0.6, r=6)
    px, py, pw, ph = LY.PLATE_WIN
    rect(sc, px - 2, py - 2, px + pw + 2, py + ph + 2, -3.2, (14, 14, 15), 0.7, r=5, base=P - 1.6)
    knobs = (LY.KNOBS_DUAL if variant == "dual" else LY.KNOBS_SINGLE) + LY.KNOBS
    for name, pid, cx, cy, d, lab, slot, ro in knobs:
        base = P - 1.6 if name == "Amount" else P
        ticks(sc, cx, cy, d / 2, INK)
        knob(sc, cx, cy, d, base=base)
        if ro:
            display(sc, ro, base=base)
    for name, pid, v, b, leg in LY.KEYS:
        key(sc, b, base=P - 1.6 if b[0] >= sx else P)
    for name, b in LY.DISPLAYS:
        display(sc, b)
    text(sc, label_items(LY.labels(variant)))
    wx, wy, ww, wh = LY.WORDMARK
    text(sc, [dict(font=FONT_WORDMARK, size=26, text="நினைவு", x=wx + ww / 2, y=wy + wh / 2 - 4, track=0.0)])
    return sc


def plate_colour(cart):
    acc = np.asarray(LY.CARTRIDGES[cart][1], float)
    return tuple(np.clip(0.55 * np.asarray(PLATE, float) + 0.30 * acc, 0, 255))


def build_plate(cart, k):
    px, py, pw, ph = LY.PLATE_WIN
    sc = S.Scene((px, py, pw, ph), k=k)
    base = P + 0.6
    plate_fill(sc, (px, py, px + pw, py + ph), plate_colour(cart), base)
    g = sc.grid(px, py, px + pw, py + ph)
    sl, X, Y = g
    d = S.sd_rrect(X, Y, px, py, pw, ph, 5)
    edge = np.clip(-d / 1.6, 0, 1)
    sc.hgt[sl] = base - 1.2 + (sc.hgt[sl] - base + 1.2) * edge ** 0.5      # chamfered plate edge
    for x, y in [(px + 12, py + 12), (px + pw - 12, py + 12), (px + 12, py + ph - 12), (px + pw - 12, py + ph - 12)]:
        S.screw(sc, x, y, 30)
    acc = LY.CARTRIDGES[cart][1]
    acc_ink = S.lin(tuple(np.clip(np.asarray(acc, float) * 0.6 + np.asarray(LY.INK, float) * 0.4, 0, 255)))
    motif(sc, cart, acc_ink)
    for (cx, cy), ro in zip(LY.PLATE_KNOBS, LY.PLATE_READOUTS):
        ticks(sc, cx, cy, LY.PLATE_KNOB_D / 2, INK)
        knob(sc, cx, cy, LY.PLATE_KNOB_D, base=base)
        display(sc, ro, base=base)
    lbl = LY.plate_labels(cart)
    head = lbl[0]
    text(sc, label_items(lbl))
    heading_rules(sc, head[0], head[2], head[3], head[4], head[5], head[6], head[7], INK)
    return sc


def motif(sc, cart, ink):
    """each cartridge's engraved motif, in the band under its name (P1: the plate's own personality)"""
    x0, y0, x1, y1 = 776, 196, 1096, 244
    cx, cy = (x0 + x1) / 2, (y0 + y1) / 2
    g = sc.grid(x0, y0, x1, y1)
    sl, X, Y = g
    m = np.zeros_like(X)
    if cart == 0:      # expanding engraved rings
        for i in range(1, 7):
            rr = 3.0 * 1.55 ** i
            ring = np.abs(np.hypot((X - cx) / 1.0, (Y - cy) / 0.55) - rr) - 0.7
            m = np.maximum(m, sc.cov(ring) * (Y < cy + 2))
    elif cart == 1:    # tuned bars
        for i in range(12):
            h = 34.0 / (1.0 + 0.09 * i)
            bx = x0 + 46 + i * 20
            m = np.maximum(m, sc.cov(np.maximum(np.abs(X - bx - 4) - 4, np.abs(Y - cy) - h / 2)))
    elif cart == 2:    # doubled-back line
        d = np.minimum.reduce([S.sd_seg(X, Y, x0 + 20, cy + 10, cx + 60, cy + 10, 1.2),
                               np.abs(np.hypot(X - (cx + 60), Y - cy) - 10) - 1.2 + 1e3 * (X < cx + 60),
                               S.sd_seg(X, Y, cx + 60, cy - 10, cx - 40, cy - 10, 1.2),
                               np.abs(np.hypot(X - (cx - 40), Y - cy) - 10) - 1.2 + 1e3 * (X > cx - 40),
                               S.sd_seg(X, Y, cx - 40, cy + 10, x1 - 20, cy + 10, 1.2)])
        m = sc.cov(d)
    elif cart == 3:    # scattered brass dots
        s = 0x9E3779B9
        for _ in range(34):
            s ^= (s << 13) & 0xFFFFFFFF; s ^= s >> 17; s ^= (s << 5) & 0xFFFFFFFF
            x = x0 + 10 + (s % 1000) / 1000 * (x1 - x0 - 20)
            y = y0 + 6 + ((s >> 10) % 1000) / 1000 * (y1 - y0 - 12)
            r = 2.0 + (s >> 20) % 3
            m = np.maximum(m, sc.cov(np.hypot(X - x, Y - y) - r))
        full = np.zeros((sc.H, sc.W), np.float32); full[sl] = m
        sc.ink(full, S.lin((201, 162, 91)), raise_h=0.25, rough=0.3, metal=0.9)   # brass inlay
        return
    else:              # stepped interval cuts
        segs = []
        x, y = x0 + 30, y1 - 6
        for st in (2, 2, 1, 2, 2, 2, 1):
            segs.append(S.sd_seg(X, Y, x, y, x + 40, y, 1.2)); x += 40
            segs.append(S.sd_seg(X, Y, x, y, x, y - st * 4.0, 1.2)); y -= st * 4.0
        m = sc.cov(np.minimum.reduce(segs))
    full = np.zeros((sc.H, sc.W), np.float32)
    full[sl] = m
    sc.ink(full, ink, raise_h=0.005)


def develop(sc, name, samples):
    os.environ.update(KP.rig_env())
    binary = os.path.join(LP, "bin", "render_rig")
    if not os.path.exists(binary):
        sys.exit(f"build the kit renderer first: {LP}/run.sh")
    img = S.render(sc, binary, os.path.join(HERE, "work", name), samples)
    os.makedirs(OUT, exist_ok=True)
    if A.quick:
        Image.fromarray(S.to_srgb8(img, 2)).save(os.path.join(OUT, name + ".png"))
        return
    Image.fromarray(S.to_srgb8(img, 2)).save(os.path.join(OUT, name + "_2x.png"))   # 2x = 8 px/mm
    Image.fromarray(S.to_srgb8(img, 4)).save(os.path.join(OUT, name + ".png"))      # 1x
    print("rendered", name, sc.W, "x", sc.H)


def main():
    k = 2 if A.quick else 4          # 2x output, supersampled 2x (RENDERING_GUIDE section 1)
    jobs = [("face_single", lambda: build_face("single", k)), ("face_dual", lambda: build_face("dual", k))]
    jobs += [(f"plate_{c}", (lambda c=c: build_plate(c, k))) for c in range(5)]
    only = set(filter(None, A.only.split(",")))
    for name, fn in jobs:
        if only and name not in only:
            continue
        develop(fn(), name, A.samples)


if __name__ == "__main__":
    main()
