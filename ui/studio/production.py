#!/usr/bin/env python3
"""NINAIVU's shipping face, made from the approved scene (concepts.Matchbox: pistachio, cream, Silk, dot echo) and split
into the layers the plug-in moves. Everything printed is ink in these renders; the plug-in types nothing on the face.

usage: <python with bpy 4.2> ui/studio/production.py <job> [...]      jobs: face patches keys lip cart0..cart4
                                                                             big0 big1 tone cartknobs nudge strip layout
Raw layers go to ui/work/parts; ui/studio/pack.py turns them into plugin/resource/face and the geometry header."""
import json
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import concepts as C
from concepts import *  # noqa: F401,F403
import studio as S

OUT = os.environ.get("NNV_PARTS", os.path.join(S.UI, "work", "parts")); os.makedirs(OUT, exist_ok=True)
CX, CY = 600, S.H // 2                                   # moving parts are rendered at the window centre
FREE = [(0, "5"), (geo(20, 5, 4000), "20"), (geo(80, 5, 4000), "80"), (geo(320, 5, 4000), "320"), (geo(1280, 5, 4000), "1.3 s"), (1, "4 s")]
NF = 96                                             # knob frames - 1 over the 270 degree travel


class Live(Matchbox):
    """the approved panel without its moving parts; keys all up or all lit"""
    def __init__(self, dual=True, sync=True, lit=False):
        self.dual, self.sync, self.lit = dual, sync, lit; self.rec = []

    def knob(self, x, y, D, a, z, parent, kind):
        self.rec.append(dict(kind="knob", type=kind, x=x, y=y, d=D))

    def fadercap(self, x, y):
        self.rec.append(dict(kind="fader", x=x, y=y))

    def key(self, b, t, on=False, small=False, straight=False, base=None):
        self.rec.append(dict(kind="key", t="-" if straight else t, small=small, box=[round(v, 3) for v in b]))
        super().key(b, t, on=self.lit, small=small, straight=straight, base=base)

    def common(self, prim, tone, ypr, yt, D=84, d=60, mod=68):
        real = self.dial; times = ("TIME L", "TIME R")

        def dial(name, x, y, D_, u, marks, minor=None, **kw):
            if name in times and not self.dual:
                if name == "TIME R":
                    return
                name, x = "TIME", S.LAY["time"]
            if name.startswith("TIME") and not self.sync:
                marks = FREE; kw["unit"] = "ms"
            real(name, x, y, D_, u, marks, minor, **kw)
        self.dial = dial
        k0 = self.key

        def key(b, t, **kw):
            if kw.get("small"):
                if not self.sync:
                    return
                right = b[0] > (prim[0] + prim[1]) / 2 - 20
                if not self.dual:
                    if right:
                        return
                    b = [b[0] + S.LAY["time"] - prim[0], *b[1:]]
            k0(b, t, **kw)
        self.key = key
        super().common(prim, tone, ypr, yt, D, d, mod)
        self.key, self.dial = k0, real


def save(name):
    develop(os.path.join(OUT, name + ".png"))


def clear():
    for im in list(bpy.data.images):
        if im.users == 0:
            bpy.data.images.remove(im)


def catcher(z):
    """what the part stands on: only its shadow is kept, in the alpha"""
    o = slab("catch", rrect(-300, -300, 1800, 1200, 0), z - 1, z, material("catch", (160, 160, 160), .6, grain=0), bevel=.01)
    o.is_shadow_catcher = True
    return o


def part(region, samples, z):
    begin(samples, 2.0, transparent=True, region=region); L = Live(); L.materials(); catcher(z)
    return L


def frames(prefix, idx, build):
    """turn one part through its frames without rebuilding it"""
    sc = bpy.context.scene; root = empty("turn"); build(root)
    for i in idx:
        root.rotation_euler = (0, 0, -math.radians(-135 + 270 * i / NF))
        save(f"{prefix}_{i:02d}"); clear()


def tune(L, layers):
    L.layers = layers


def job(name):
    if name == "face":
        begin(40, 2.0); Live().build("empty", 0, 0); save("face")
    elif name == "patches":                        # the time section of the other three faces
        for tag, du, sy in (("single_sync", 0, 1), ("dual_free", 1, 0), ("single_free", 0, 0)):
            begin(40, 2.0, region=(20, 128, 352, 200)); Live(du, sy).build("empty", 0, 0); save("time_" + tag)
    elif name == "keys":                           # every key lit; the plug-in shows the lit ones one by one
        begin(40, 2.0); Live(lit=True).build("empty", 0, 0); save("lit_dual")
        begin(40, 2.0, region=(20, 128, 352, 200)); Live(dual=False, lit=True).build("empty", 0, 0); save("lit_single")
    elif name == "lip":
        L = part((700, 92, 60, 320), 48, S.P - 1); P = S.P
        slab("lip", rrect(712, 102, 26, 300, [13, 6, 6, 13]), P - 2, P + 8, L.mk["red"], bevel=3); save("lip")
    elif name.startswith("cart") and name[4:].isdigit():
        L = part((716, 100, 484, 304), 48, 0); tune(L, ("marker", "pane"));   # the meter: blank paper under its own glass
        L.sheet = Sheet(L.ink); L.cart(int(name[4:]), 0); save(name)
        json.dump([r for r in L.rec if r["kind"] == "knob"], open(os.path.join(OUT, name + ".json"), "w"))
    elif name in ("big0", "big1"):
        L = part((CX - 48, CY - 48, 118, 118), 40, S.P); lo = 0 if name == "big0" else 49
        frames("big", range(lo, 49 if lo == 0 else NF + 1), lambda r: Matchbox.knob(L, CX, CY, 84, 0, S.P, r, "main"))
    elif name == "tone":
        L = part((CX - 34, CY - 34, 88, 88), 48, S.P); keep = globals()["bar"]
        C.bar = lambda *a, **k: None               # the body first, its painted line apart
        frames("tone", range(4), lambda r: Matchbox.knob(L, CX, CY, 60, 0, S.P, r, "tone")); C.bar = keep
        for n, D, kind in (("tone_ptr", 60, "tone"), ("cart_ptr", 50, "cart1")):
            begin(48, 2.0, transparent=True, region=(CX - 34, CY - 34, 68, 68)); L = Live(); L.materials(); bodies = C.lathe
            C.lathe = lambda *a, **k: None; Matchbox.knob(L, CX, CY, D, 0, S.P, None, kind); C.lathe = bodies; save(n)
    elif name == "cartknobs":
        for c in range(6):                         # 0-4: the first control in its cartridge's colour, 5: cream
            L = part((CX - 30, CY - 30, 82, 82), 48, S.P); cs = C.cartset("silk2", min(c, 4))
            L.mk["cap2"] = material("cap", cs["cap"] if c < 5 else cs["cap2"], .35); keep = C.bar; C.bar = lambda *a, **k: None
            frames(f"ck{c}", range(8), lambda r: Matchbox.knob(L, CX, CY, 50, 0, S.P, r, "cart1")); C.bar = keep
    elif name == "nudge":
        L = part((CX - 14, CY - 18, 44, 50), 48, S.P); Matchbox.fadercap(L, CX, CY); save("nudge")
    elif name == "strip":                          # the meter's paper unrolled, ink only: 8 px per unit
        K = 8; per = 44.0 * math.radians(Matchbox.TDEG); H_ = round((45 + 8) * per * K); im = Image.new("L", (44 * K, H_), 0); d = ImageDraw.Draw(im)
        yof = lambda n: (81 + 4 - n) * per * K; ax = (22 - 4.5) * K
        d.line([(ax, yof(81.5)), (ax, yof(35.5))], fill=255, width=round(.8 * K))
        for h2 in range(72, 163):
            n = h2 / 2; whole = h2 % 2 == 0; nm = ("C", "", "D", "", "E", "F", "", "G", "", "A", "", "B")[int(n) % 12] if whole else ""
            d.line([(ax - (9 if nm else 6.5 if whole else 3.5) * K, yof(n)), (ax, yof(n))], fill=255, width=round((1.5 if nm else 1 if whole else .7) * K))
            if nm:
                d.text(((22 - 1.8) * K, yof(n)), nm + str(int(n) // 12 - 1), font=S.font("Archivo-700", round(Matchbox.TNUM * K)), fill=255, anchor="lm")
        im.save(os.path.join(OUT, "strip.png")); json.dump(dict(perSemitone=per, top=85, k=K), open(os.path.join(OUT, "strip.json"), "w"))
    elif name == "layout":
        d = {}
        for tag, du, sy in (("dual_sync", 1, 1), ("single_sync", 0, 1), ("dual_free", 1, 0), ("single_free", 0, 0)):
            begin(1, .1); L = Live(du, sy); L.build("empty", 0, 0); d[tag] = L.rec
        json.dump(d, open(os.path.join(OUT, "layout.json"), "w"), indent=1)
    else:
        raise SystemExit("no job " + name)


for n in sys.argv[1:]:
    job(n)
