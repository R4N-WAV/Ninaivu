"""Three design proposals for the v0.2.0 editor, all from the real controls in one matched state (DUAL, SYNC, PITCH).
usage: <python with bpy 4.2> ui/studio/concepts.py <A|B|C> <seated|empty|mid> <out.png> [--samples N] [--scale S] [--cart 0..4] [--slide px] [--region x,y,w,h]
Proposals only: nothing here is a shipping asset until the owner has chosen."""
import argparse
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from studio import *  # noqa: F401,F403
import studio as S

ap = argparse.ArgumentParser()
ap.add_argument("concept"); ap.add_argument("state"); ap.add_argument("out")
ap.add_argument("--samples", type=int, default=24); ap.add_argument("--scale", type=float, default=1.0)
ap.add_argument("--cart", type=int, default=4); ap.add_argument("--slide", type=float, default=None); ap.add_argument("--region", default="")
ap.add_argument("--palette", default="ivory", help="colourway of design B (palettes.py)")
ap.add_argument("--set", default="orchard", help="cartridge colour set"); ap.add_argument("--logo", default="echo"); ap.add_argument("--first", type=float, default=None, help="value 0..1 of the cartridge's first control")
A = ap.parse_args() if __name__ == "__main__" else ap.parse_args(["B", "seated", "-", "--palette", "pista-cream", "--set", "silk2", "--logo", "halftone"])
from palettes import P as PALETTES, CREAM, cartset  # noqa: E402
import logo as LG  # noqa: E402
PAL = PALETTES[A.palette]

CART = ["RIPPLE", "RESONANCE", "FOLD", "GRAIN", "PITCH"]
CLAB = [("RADIUS", "DENSITY", "DAMPING"), ("TUNE", "DECAY", "MATERIAL"), ("FOLD", "SCALE", "SYMMETRY"), ("SIZE", "SCATTER", "PITCH"), ("SHIFT", "FINE", "FORMANT")]
geo = lambda v, lo, hi: math.log(v / lo) / math.log(hi / lo)
lin01 = lambda v, lo, hi: (v - lo) / (hi - lo)
PCT = [(0, "0"), (.25, "25"), (.5, "50"), (.75, "75"), (1, "100")]
PMIN = [i / 20 for i in range(21)]
DIV = [(i / 6, "1/" + d) for i, d in enumerate(("64", "32", "16", "8", "4", "2", "1"))]
FB = [(lin01(v, 0, 94), str(v)) for v in (0, 25, 50, 75, 94)]
FBMIN = [lin01(v, 0, 94) for v in range(0, 95, 5)]
NUD = [(lin01(v, -25, 25), t) for v, t in ((-25, "−25"), (-10, "−10"), (0, "0"), (10, "+10"), (25, "+25"))]
LC = [(0, "OFF"), (geo(50, 20, 1500), "50"), (geo(150, 20, 1500), "150"), (geo(400, 20, 1500), "400"), (1, "1.5k")]
HC = [(0, "1.8k"), (geo(3000, 1800, 20000), "3k"), (geo(6000, 1800, 20000), "6k"), (geo(11000, 1800, 20000), "11k"), (1, "OFF")]
CSC = [
    [[(0, "12"), (geo(40, 12, 480), "40"), (geo(110, 12, 480), "110"), (geo(240, 12, 480), "240"), (1, "480 ms")], PCT, PCT],
    [[(lin01(m, 36, 81), t) for m, t in ((36, "C2"), (48, "C3"), (57, "A3"), (69, "A4"), (81, "A5"))],
     [(0, ".12"), (geo(.4, .12, 4), ".4"), (geo(1, .12, 4), "1"), (geo(2, .12, 4), "2"), (1, "4 s")], PCT],
    [[(0, "0"), (.25, "25"), (.5, "50"), (.692, "69"), (1, "100")], [(0, "20"), (geo(60, 20, 500), "60"), (geo(145, 20, 500), "145"), (geo(300, 20, 500), "300"), (1, "500 ms")], PCT],
    [[(0, "12"), (geo(30, 12, 160), "30"), (geo(64, 12, 160), "64"), (geo(110, 12, 160), "110"), (1, "160 ms")], PCT,
     [(0, "−12"), (5 / 24, "−7"), (.5, "0"), (19 / 24, "+7"), (1, "+12")]],
    [[(0, "−12"), (5 / 24, "−7"), (.5, "0"), (19 / 24, "+7"), (1, "+12")], [(0, "−100"), (.25, ""), (.5, "0"), (.75, ""), (1, "+100")], PCT],
]
CVAL = [[geo(110, 12, 480), .42, .55], [lin01(57, 36, 81), geo(1, .12, 4), .35], [.85, geo(145, 20, 500), .5], [geo(64, 12, 160), .38, .5], [10 / 24, .5, .5]]
if A.first is not None:
    CVAL[A.cart][0] = A.first
ang = lambda u: -135 + 270 * u
LAMP = tuple(np.array(lin((255, 150, 40))) * 1.05)
UNIT = {"FEEDBACK": "%", "MIX": "%", "SATURATION": "%", "LOW CUT": "Hz", "HIGH CUT": "Hz", "WIDTH": "%", "DUCK": "%", "AMOUNT": "%"}
CUN = [("", "%", "%"), ("", "", "%"), ("%", "", "%"), ("", "%", "st"), ("st", "ct", "%")]
MT = {"AMOUNT": [(0, "0"), (1, "100")]}


def motif(sh, cart, x0, y0, x1, y1, col):
    """each effect's own mark, printed"""
    cx, cy = (x0 + x1) / 2, (y0 + y1) / 2; h = y1 - y0; w = x1 - x0

    def f(d, k):
        L = lambda pts, wd: d.line([(x * k, y * k) for x, y in pts], fill=255, width=round(wd * k), joint="curve")
        if cart == 0:
            fx = min(2.2, w / 2 / (h * .91))
            for i in range(1, 8):
                r = h * .13 * i; d.arc([(cx - r * fx) * k, (y1 - r) * k, (cx + r * fx) * k, (y1 + r) * k], 180, 360, fill=255, width=round(max(1.2, 3.6 - .38 * i) * k))
        elif cart == 1:
            for i in range(12):
                bh = h * (1 - .062 * i); bx = x0 + w * (i + .5) / 12
                bw = min(5, w / 40)
                d.rounded_rectangle([(bx - bw) * k, (y1 - bh) * k, (bx + bw) * k, y1 * k], radius=min(2, bw) * k, fill=255)
        elif cart == 2:
            a, b, c = cy + h * .36, cy, cy - h * .36; xr, xl = x1 - h * .3, x0 + h * .9
            L([(x0, a), (xr, a)], 3); L([(xl, b), (xr, b)], 3); L([(xl, c), (x1, c)], 3)
            r = h * .18
            d.arc([(xr - r) * k, (b - 1.5) * k, (xr + r) * k, (a + 1.5) * k], 270, 90, fill=255, width=round(3 * k))
            d.arc([(xl - r) * k, (c - 1.5) * k, (xl + r) * k, (b + 1.5) * k], 90, 270, fill=255, width=round(3 * k))
        elif cart == 3:
            r0 = np.random.default_rng(7)
            for i in range(70):
                t = i / 69; x = x0 + w * t; y = cy + (r0.random() - .5) * h * (0.12 + .88 * t); r = 1.2 + 3.2 * r0.random()
                d.ellipse([(x - r) * k, (y - r) * k, (x + r) * k, (y + r) * k], fill=255)
        else:
            st = [0, 2, 4, 5, 7, 9, 11, 12]; s = w / 8; pts = []
            for i, v in enumerate(st):
                y = y1 - h * v / 12; pts += [(x0 + s * i, y), (x0 + s * (i + 1), y)]
            L(pts, 3)
    sh.draw(f, col)


def dots(z, mat, pts, r=3.0, parent=None):
    for x, y in pts:
        lathe("led", x, y, [(r + 1.2, z - .5, 0), (r + 1.2, z + .5, 0), (r, z + .9, 0), (r * .6, z + 1.9, 0), (.01, z + 2.2, 0)], mat, parent=parent)


# ============================================================================================================
class Concept:
    LAB = 14; NUM = 12
    values = dict(tl=1 / 6, tr=2 / 6, fb=lin01(35, 0, 94), mix=.22, nudge=.5, sat=.12, lc=geo(85, 20, 1500), hc=geo(11500, 1800, 20000), width=.4, duck=.2, amt=.7)

    def label(self, t, x, y, slot=120, sh=None, col=None):
        (sh or self.sheet).text(t, x, y, self.LAB, weight=600, track=.08, slot=slot, col=col)

    def dial(self, t, cx, cy, D, u, marks, minor=None, slot=130, base=None, sh=None, parent=None, kind="main", lab_dy=None, col=None, unit=None):
        sh = sh or self.sheet
        sh.scale(cx, cy, D / 2 + 1, marks, minor, size=self.NUM, col=col)
        self.label(t, cx, cy - (lab_dy or (D / 2 + 36)), slot, sh, col)
        un = unit if unit is not None else UNIT.get(t, "")
        if un:
            sh.text(un, cx, cy + D / 2 + 15, self.NUM, file="Archivo-600", col=col)
        self.knob(cx, cy, D, ang(u), S.P if base is None else base, parent, kind)

    def nudge(self, x0, y, w=140):
        """NUDGE is a short fader beside FREE/SYNC: it only shifts a synced echo"""
        sh = self.sheet; z = S.P; m = self.mk
        sh.text("NUDGE", x0 + w / 2, y - 23, self.LAB, weight=600, track=.08, slot=w)
        for v in range(-25, 26, 5):
            x = x0 + 8 + (w - 16) * (v + 25) / 50; L = 6 if v in (-25, 0, 25) else 3.5
            sh.draw(lambda d, k, x=x, L=L: d.line([(x * k, (y + 11) * k), (x * k, (y + 11 + L) * k)], fill=255, width=round(1.4 * k)))
        for v, t in ((-25, "−25"), (0, "0"), (25, "+25")):
            sh.text(t, x0 + 8 + (w - 16) * (v + 25) / 50, y + 25, self.NUM, file="Archivo-600")
        sh.text("ms", x0 + 8 + (w - 16) * .77, y + 25, self.NUM, file="Archivo-600")
        slab("ntrack", rrect(x0, y - 4, w, 8, 4), z - 1, z + .4, m["cavity"], bevel=.3)
        self.fadercap(x0 + w / 2, y)

    def common(self, prim, tone, ypr, yt, D=84, d=60, mod=68):
        v = self.values
        for name, x, u in (("TIME L", prim[0], v["tl"]), ("TIME R", prim[1], v["tr"])):
            self.dial(name, x, ypr, D, u, DIV)
            for i, t in enumerate(("T", "•", "D")):
                self.key([x - 45 + 31 * i, ypr + mod, 28, 22], "" if t == "•" else t, on=i == 1, small=True, straight=t == "•")
        self.dial("FEEDBACK", prim[2], ypr, D, v["fb"], FB, FBMIN)
        self.dial("MIX", prim[3], ypr, D, v["mix"], PCT, PMIN)
        for (t, k, m, mi), x in zip((("SATURATION", "sat", PCT, PMIN), ("LOW CUT", "lc", LC, None), ("HIGH CUT", "hc", HC, None), ("WIDTH", "width", PCT, PMIN), ("DUCK", "duck", PCT, PMIN)), tone):
            self.dial(t, x, yt, d, v[k], m, mi, slot=132, kind="tone")


class Peacock(Concept):
    """A: vitreous enamel and brass; the cartridge drops in from the top, under the header bridge, into a brass dock"""
    plate, ink = (10, 88, 96), (250, 238, 208)
    carts = [(24, 74, 158), (226, 140, 20), (196, 48, 30), (52, 124, 58), (190, 30, 98)]
    slide_axis = (0, -1)

    def knob(self, x, y, D, a, z, parent, kind):
        R = D / 2; h = .17 * D + 4; m = self.mk
        lathe("k", x, y, [(R, z, .3), (R, z + 2, 1), (R, z + h * .72, 1), (R * .95, z + h * .93, .6), (R * .86, z + h, 0), (.01, z + h, 0)], m["phen"], flutes=22 if D > 70 else 18, depth=.05 * D, sharp=.8, angle=a, parent=parent)
        lathe("kc", x, y, [(R * .70, z + h - .3, 0), (R * .70, z + h + 1, 0), (R * .665, z + h + 1.8, 0), (R * .3, z + h + 1.4, 0), (.01, z + h + 1.3, 0)], m["brass"], angle=a, parent=parent)
        bar("kp", x, y, a, R * .72, R * .985, max(3, D * .045), z + h * .85, z + h + .9, m["ivory"], parent=parent)
        bar("kq", x, y, a, R * .16, R * .62, max(2, D * .028), z + h + 1.0, z + h + 2.0, m["phen"], bevel=.2, parent=parent)

    def fadercap(self, x, y):
        z = S.P
        slab("fc", rrect(x - 8, y - 12, 16, 24, 3), z + 1, z + 13, self.mk["phen"], bevel=2)
        slab("fl", rrect(x - 1.4, y - 11, 2.8, 22, 1), z + 12.6, z + 13.4, self.mk["ivory"], bevel=.3)

    def key(self, b, t, on=False, small=False, straight=False, base=None):
        x, y, w, h = b; z = S.P if base is None else base
        slab("well", rrect(x - 2, y - 2, w + 4, h + 4, 5), z - 1, z + .3, self.mk["dark"], bevel=.3)
        top = z + (3.0 if on else 6.0)
        slab("key", rrect(x, y, w, h, 4), z - 1, top, self.mk["ivsheet"], bevel=1.6)
        if straight:
            self.sheet.draw(lambda d, k: d.rounded_rectangle([(x + w / 2 - 6) * k, (y + h / 2 - 1.2) * k, (x + w / 2 + 6) * k, (y + h / 2 + 1.2) * k], radius=k, fill=255), (30, 26, 24))
        elif small:
            self.sheet.text(t, x + w / 2, y + h / 2, 12, file="Archivo-700", col=(30, 26, 24))
        else:
            self.sheet.text(t, x + 10 + (w - 10) / 2, y + h / 2, 12.5, weight=600, track=.02, slot=w - 15, col=(30, 26, 24))
            slab("lampw", rrect(x + 6, y + h / 2 - 6, 5, 12, 2), top - .4, top + .5, self.mk["lamp" if on else "lampoff"], bevel=.4)

    def build(self, state, cart, slide):
        P = S.P; self.sheet = sh = Sheet(self.ink)
        self.mk = m = dict(
            phen=material("phen", (30, 27, 27), .34, grain=.02), brass=material("brass", (222, 176, 92), .34, .55, grain=.02, aniso=.6),
            ivory=material("ivory", (244, 236, 214), .4), dark=material("dark", (14, 18, 20), .6), cavity=material("cavity", (20, 26, 28), .7),
            lamp=material("lamp", (255, 170, 70), .3, emit=LAMP), lampoff=material("lampoff", (96, 60, 34), .3), pin=material("pin", (226, 182, 96), .25, 1.0, grain=0),
            screw=material("screw", (206, 164, 88), .32, 1.0), slotm=material("slotm", (40, 28, 14), .6))
        # placeholders for sheet materials: replaced once the print is drawn
        m["ivsheet"] = material("ivsheet", (236, 226, 200), .45)
        sh.text("நினைவு", 532, 334, 34, file="Catamaran-800")
        self.nudge(528, 82)
        for i, t in enumerate(("SINGLE", "DUAL", "PING PONG")):
            self.key([[40, 82], [128, 72], [206, 104]][i][0:1] + [66] + [[40, 82], [128, 72], [206, 104]][i][1:] + [28], t, on=i == 1)
        for i, t in enumerate(("FREE", "SYNC")):
            self.key([342 + 74 * i, 66, 68, 28], t, on=i == 1)
        self.common((112, 280, 448, 616), (112, 238, 364, 490, 616), 226, 456)
        pass
        # bay
        cx0, cw, cy1 = 728, 416, 372
        ch = rrect(cx0, 44, cw, cy1 - 44, [0, 0, 10, 10])
        for i, t in enumerate(CART):
            self.key([720 + 87 * i, 404, 84, 28], t, on=i == cart and state == "seated")
        self.key([728, 474, 84, 34], "ON", on=state == "seated")
        self.dial("AMOUNT", 888, 498, 52, self.values["amt"], MT["AMOUNT"], [i / 10 for i in range(11)], slot=110, kind="tone", lab_dy=48)
        self.key([964, 460, 176, 28], "OUTPUT ONLY", on=False)
        self.key([964, 496, 176, 28], "IN FEEDBACK", on=True)
        im = sh.image("A_face")
        enamel = material("enamel", self.plate, .30, coat=.6, grain=.02, bump=.05, bump_scale=.05, sheet=im)
        fix = material("ivsheet2", (236, 226, 200), .42, sheet=im, grain=.015)
        for o in bpy.data.objects:
            if o.type == "CURVE" and o.data.materials and o.data.materials[0].name == "ivsheet":
                o.data.materials[0] = fix
        slab("face", rrect(-20, 40, W + 40, H, 0), P - 6, P, enamel, bevel=1.6, holes=[ch])
        slab("bridge", rrect(-20, -20, W + 40, 64, 0), P + 26, P + 32, enamel, bevel=2.0)
        slab("floor", rrect(600, -20, 600, 420, 0), -4, 0, m["cavity"], bevel=.5)
        for x in (cx0 - 14, cx0 + cw + 2):                                          # the channel's side rails
            slab("wall", rrect(x, 0, 12, cy1 + 10, 0), 0, P - 6, m["dark"], bevel=.5)
        for x in (cx0 + 3, cx0 + cw - 9):
            slab("rail", rrect(x, 0, 6, cy1 - 6, 0), 0, 5, m["brass"], bevel=1)
        for i in range(26):
            slab("pin", rrect(836 + 7.6 * i, cy1 - 44, 4.2, 40, 1), 0, 2.2, m["pin"], bevel=.4)
        # brass dock: the lip the cartridge seats behind
        slab("lip", rrect(cx0 - 10, cy1 - 14, cw + 20, 24, 5), P - 2, P + 7, m["brass"], bevel=2.4)
        for x in (cx0 + 6, cx0 + cw - 6):
            screw(x, cy1 - 2, P + 7, m["screw"], m["slotm"], r=5)
        for x, y in ((20, 64), (692, 64), (20, 540), (692, 540), (1180, 64), (1180, 540)):
            screw(x, y, P, m["screw"], m["slotm"])
        if state != "empty":
            self.cart(cart, slide)

    def cart(self, c, slide):
        m = self.mk; z0, z1 = 5, S.P - 1; col = self.carts[c]
        root = empty("cart", 0, -slide)
        s2 = Sheet(self.ink); x, y, w, h = 738, 62, 396, 304
        # paper label with the effect's print, above the controls
        pap, tint = (246, 236, 210), tuple(int(v * .82) for v in col)
        s2.text(CART[c], x + 24, y + 62, 26, file="ArchivoExpanded-700", track=.04, col=tint, anchor="l")
        motif(s2, c, x + 24 + (232 if c == 1 else 176), y + 46, x + w - 28, y + 82, tint)
        D = 72; cy = y + 200
        for i, t, cx, u, mk in zip(range(3), CLAB[c], (x + 72, x + 198, x + 324), CVAL[c], CSC[c]):
            self.dial(t, cx, cy, D, u, mk, slot=112, base=z1, sh=s2, parent=root, kind="cart", unit=CUN[c][i])
        im = s2.image("A_cart")
        shell = material("shell", col, .33, grain=.02, bump=.04, bump_scale=.5, sheet=im)
        paper = material("paper", pap, .75, grain=.02, sheet=im)
        slab("shell", rrect(x, y, w, h, [16, 16, 6, 6]), z0, z1, shell, bevel=3, parent=root)
        slab("label", rrect(x + 12, y + 36, w - 24, 56, 5), z1 - .3, z1 + .5, paper, bevel=.2, parent=root)
        for i in range(9):                                                             # grip ribs at the pulling end
            slab("rib", rrect(x + 118 + 18 * i, y + 8, 10, 18, 4), z1 - 1, z1 + 3.6, shell, bevel=1.6, parent=root)


class Matchbox(Concept):
    """B: ivory moulded body, vermilion grips, black print; the cartridge slides in from the open right side"""
    plate, ink, carts = PAL["body"], PAL["ink"], PAL["carts"]
    slide_axis = (1, 0)
    red = PAL["acc"]

    def knob(self, x, y, D, a, z, parent, kind):
        R = D / 2; m = self.mk; h = .11 * D + 3; g = .13 * D + 4
        if kind == "tone":
            # round moulded knob: the big knobs' skirt and plastic, a plain finger-dished cap instead of the pointer grip
            lathe("k", x, y, [(R, z, 0), (R, z + h * .6, 0), (R * .96, z + h, 0), (R * .86, z + h + .8, 0), (R * .60, z + h + .8, 0), (.01, z + h + .8, 0)], m["tone"], angle=a, parent=parent)
            t = z + h + g + 1
            lathe("cap", x, y, [(R * .87, z + h * .7, 0), (R * .845, z + h + 1.4, .5), (R * .82, t - 1.8, 1), (R * .77, t - .2, .3), (R * .70, t + .4, 0), (R * .40, t - .3, 0), (.01, t - .6, 0)], m["tone"], flutes=32, depth=.03 * R, angle=a, parent=parent)
            bar("kp", x, y, a, R * .30, R * .74, max(2.6, D * .05), t - .7, t + 1.0, m["tptr"], bevel=.2, parent=parent)
            bar("kq", x, y, a, R * .87, R * .955, max(2.6, D * .05), z + h * .8, z + h + 1.3, m["tptr"], bevel=.15, parent=parent)
            return
        if kind.startswith("cart"):
            # console knob, small and tall for a small module: flange, ribbed dark body, coloured push-in cap, white line
            t = z + 17
            lathe("k", x, y, [(R, z, 0), (R, z + 1.6, 0), (R * .93, z + 2.6, 0), (R * .82, z + 3.0, .2), (R * .80, z + 4.2, 1), (R * .74, t - 1.4, 1), (R * .70, t, .2), (R * .60, t, 0), (R * .59, t - .8, 0), (.01, t - .8, 0)],
                  m["console"], flutes=16, depth=.13 * R, sharp=.6, angle=a, parent=parent)
            lathe("cap", x, y, [(R * .57, t - 1, 0), (R * .57, t + .7, 0), (R * .53, t + 1.4, 0), (R * .25, t + 1.1, 0), (.01, t + 1.0, 0)], m["cap" if kind == "cart0" else "cap2"], angle=a, parent=parent)
            bar("kp", x, y, a, R * .02, R * .52, 2.6, t + .7, t + 1.75, m["capline"] if kind == "cart0" and "capline" in m else m["console"], bevel=.15, parent=parent)
            bar("kq", x, y, a, R * .60, R * .985, 2.6, z + 2.2, t + .25, m["white"], bevel=.15, parent=parent)
            return
        body, ptr = m["knob"], m["ptr"]
        lathe("k", x, y, [(R, z, 0), (R, z + h * .6, 0), (R * .96, z + h, 0), (R * .80, z + h + 1.4, 0), (R * .74, z + h * .75, 0), (.01, z + h * .72, 0)], body, angle=a, parent=parent)
        bar("grip", x, y, a, -R * .72, R * .93, D * .30, z + h * .6, z + h + g, body, bevel=D * .055, parent=parent, w2=D * .20)
        bar("kp", x, y, a, R * .10, R * .88, max(2.6, D * .05), z + h + g - .6, z + h + g + .5, ptr, bevel=.2, parent=parent)

    def fadercap(self, x, y):
        z = S.P
        slab("fc", rrect(x - 7, y - 12, 14, 24, 6), z + 1, z + 13, self.mk["knob"], bevel=2.5)
        slab("fl", rrect(x - 1.4, y - 8, 2.8, 16, 1), z + 12.6, z + 13.4, self.mk["ptr"], bevel=.3)

    def key(self, b, t, on=False, small=False, straight=False, base=None):
        x, y, w, h = b; z = S.P if base is None else base; r = h / 2
        slab("well", rrect(x - 2.5, y - 2.5, w + 5, h + 5, r + 2), z - 1, z + .3, self.mk["black"], bevel=.3)
        top = z + (2.4 if on else 6.0)
        slab("key", rrect(x, y, w, h, r), z - 1, top, self.mk["ksheet_on" if on else "ksheet"], bevel=2.2)
        c = PAL["acc_ink"] if on else self.ink
        if straight:
            self.sheet.draw(lambda d, k: d.rounded_rectangle([(x + w / 2 - 6) * k, (y + h / 2 - 1.2) * k, (x + w / 2 + 6) * k, (y + h / 2 + 1.2) * k], radius=k, fill=255), c)
        else:
            self.sheet.text(t, x + w / 2, y + h / 2, 12 if small else 12.5, weight=700, track=0 if small else .05, slot=w - 14, col=c)

    def keyrow(self, x0, x1, y, groups, on, gap=7, group_gap=22):
        """keys share the free width as equal padding, so no word is ever squeezed"""
        ws = [[width_of(t, "ArchivoExpanded-700", 12.5, .05) for t in g] for g in groups]
        n = sum(len(g) for g in groups)
        pad = (x1 - x0 - sum(map(sum, ws)) - gap * (n - len(groups)) - group_gap * (len(groups) - 1)) / n
        assert pad >= 15, f"key row too tight: {pad:.1f}"
        x, i = x0, 0
        for g, wg in zip(groups, ws):
            for t, w in zip(g, wg):
                self.key([x, y, w + pad, 28], t, on=i in on); x += w + pad + gap; i += 1
            x += group_gap - gap

    def logo(self, cx, cy, kind):
        if kind in LG.PRINTS:
            inks = {"green": (20, 84, 74), "mid": (92, 142, 114), "light": (246, 238, 214), "amber": (236, 166, 44)}
            for mask, ink in LG.prints(kind, FONTS, 312, 84):
                k = LG.K; g = Image.fromarray((np.clip(LG.ndi.gaussian_filter(np.asarray(mask, np.float32), .8), 0, 1) * 255).astype(np.uint8), "L")
                g = g.resize((round(g.width * Sheet.K / k), round(g.height * Sheet.K / k)), Image.LANCZOS)
                self.sheet._paste(g, inks[ink], (round((cx - 156) * Sheet.K), round((cy - 42) * Sheet.K)))
            return
        W_, H_ = 300, 82; ox, oy = cx - W_ / 2, cy - H_ / 2 - (6 if kind == "sunrise" else 0); z = S.P
        top, dark, mid, pale = [material(f"logo{i}", c, .36, grain=.01) for i, c in enumerate(PAL["logo"])]
        mats = {"top": top, "dark": dark, "mid": mid, "pale": pale, "amber": material("amber", (246, 190, 70), .36, grain=.01)}
        for polys, h, mk in LG.build(kind, FONTS, W_, H_):
            shapes("logo", [[(x + ox, y + oy) for x, y in p_] for p_ in polys], z - .5, z + h, mats[mk], bevel=.9 if mk == "top" else .5)

    def materials(self):
        self.mk = dict(
            red=material("red", self.red, .36, grain=.015, bump=.03), knob=material("knob", PAL["knob"], .36, grain=.015, bump=.03), ptr=material("ptr", PAL["ptr"], .4),
            tone=material("tone", PAL["tone"], .42), tptr=material("tptr", PAL["tptr"], .4), console=material("console", (62, 60, 64), .42), cap=material("cap", PAL.get("cap", PAL["la"]), .35), cap2=material("cap2", PAL.get("cap2", (240, 230, 204)), .35), black=material("black", PAL.get("dark", (34, 30, 30)), .42), white=material("white", (248, 242, 226), .4),
            cavity=material("cavity", PAL.get("dark", (44, 36, 34)), .75), wall=material("wallb", tuple(int(v * .64) for v in PAL["body"]), .6), pin=material("pin", (214, 176, 98), .25, 1.0, grain=0),
            lamp=material("lamp", (255, 170, 70), .3, emit=LAMP), lampoff=material("lampoff", (120, 70, 40), .3), ksheet=material("ksheet", self.plate), ksheet_on=material("ksheet_on", self.red),
            metal=material("nickel", (176, 172, 164), .35, 1.0), slotm=material("slotm", (40, 36, 32), .6))

    def build(self, state, cart, slide):
        P = S.P; self.sheet = sh = Sheet(self.ink); self.materials(); m = self.mk
        self.keyrow(36, 502, 62, (("SINGLE", "DUAL", "PING PONG"), ("FREE", "SYNC")), {1, 4})
        self.logo(532, S.LAY["mark"], A.logo) if "logo" in PAL else sh.text("நினைவு", 532, 334, 36, file="Catamaran-800", col=PAL["mark"])
        self.nudge(528, 80)
        self.common((112, 280, 448, 616), (112, 238, 364, 490, 616), S.LAY["main"], S.LAY["tone"])
        n0, ny0, ny1 = 724, 108, 396
        self.keyrow(718, 1180, 62, (CART,), {cart} if state == "seated" else set())
        ry = S.LAY["right"]
        self.key([728, 474 + ry, 84, 34], "ON", on=state == "seated")
        self.dial("AMOUNT", 898, 492 + ry, 60, self.values["amt"], MT["AMOUNT"], [i / 10 for i in range(11)], slot=110, kind="tone", lab_dy=54)
        self.key([984, 452 + ry, 184, 30], "OUTPUT ONLY", on=False)
        self.key([984, 492 + ry, 184, 30], "IN FEEDBACK", on=True)
        # vermilion band: the body's one printed ornament, a matchbox striker line round the bay
        sh.draw(lambda d, k: d.line([(712 * k, 100 * k), (1200 * k, 100 * k)], fill=255, width=2 * k), self.red)
        sh.draw(lambda d, k: d.line([(712 * k, 404 * k), (1200 * k, 404 * k)], fill=255, width=2 * k), self.red)
        im = sh.image("B_face")
        body = material("body", self.plate, .55, grain=.015, bump=.10, bump_scale=.9, sheet=im)
        rep = {"ksheet": material("ks", PAL["key"], .45, sheet=im, grain=.01), "ksheet_on": material("kso", self.red, .4, sheet=im, grain=.01)}
        for o in bpy.data.objects:
            if o.type == "CURVE" and o.data.materials and o.data.materials[0].name in rep:
                o.data.materials[0] = rep[o.data.materials[0].name]
        outline = [(-20, -20), (W + 20, -20), (W + 20, ny0), *rrect(n0, ny0, 600, ny1 - ny0, [12, 0, 0, 12])[0:11][::-1], *rrect(n0, ny0, 600, ny1 - ny0, [12, 0, 0, 12])[-11:][::-1], (W + 20, ny1), (W + 20, H + 20), (-20, H + 20)]
        slab("face", outline, P - 7, P, body, bevel=3.0)
        slab("floor", rrect(690, 90, 560, 330, 0), -4, 0, m["cavity"], bevel=.5)
        for y in (ny0 - 13, ny1 + 1):
            slab("wall", rrect(690, y, 560, 12, 0), 0, P - 7, m["wall"], bevel=.5)
        for y in (ny0 + 4, ny1 - 12):
            slab("rail", rrect(710, y, 560, 8, 0), 0, 5, m["metal"], bevel=1)
        for i in range(26):
            slab("pin", rrect(n0 + 2, 150 + 7.8 * i, 44, 4.2, 1), 0, 2.2, m["pin"], bevel=.4)
        slab("lip", rrect(n0 - 12, ny0 - 6, 26, ny1 - ny0 + 12, [13, 6, 6, 13]), P - 2, P + 8, m["red"], bevel=3)
        for x, y in ((20, 60), (692, 60), (20, H - 20), (692, H - 20), (1184, H - 20)):
            screw(x, y, P, m["metal"], m["slotm"])
        if state != "empty":
            self.cart(cart, slide)

    TDEG = 16.0; TNUM = 12.5; layers = ("ink", "marker", "pane"); glow = .66
    TW = 29; TH = 48                                              # half size of the housing: as tall as the scales beside it

    def tunemeter(self, cx, cy, u, z1, sh, root, cs):
        """TUNE: a paper note scale on a drum, turning behind curved glass. The whole meter is the control.
        Print is drawn as the eye sees the curve (rows close up towards the top and bottom)."""
        m = self.mk; hw, hh = 22, 40; R, deg, zf = 44.0, self.TDEG, z1 - 5
        self.label("TUNE", cx, cy - 66, 116, sh)
        dr = Sheet((46, 34, 26)); note = 36 + 45 * u; k = dr.K; pap = np.array(cs["la"], float)
        for yy in range(-(hh + 4) * k, (hh + 4) * k):             # paper, darker and warmer as it curves away
            f = math.sqrt(max(0.0, 1 - min(1, abs(yy / k / R)) ** 2)); f = f ** 1.25
            col = np.array((255, 240, 206)) * (np.array((.34, .22, .12)) * (1 - f) + f)
            ImageDraw.Draw(dr.img).line([((cx - hw - 3) * k, cy * k + yy), ((cx + hw + 3) * k, cy * k + yy)], fill=(*[int(v) for v in col], 255))
        if "ink" in self.layers:
          dr.draw(lambda d, k: d.line([((cx - 4.5) * k, (cy - hh - 4) * k), ((cx - 4.5) * k, (cy + hh + 4) * k)], fill=255, width=round(.8 * k)))
        names = ("C", "", "D", "", "E", "F", "", "G", "", "A", "", "B")
        for h2 in range(int((note - 5) * 2), int((note + 5) * 2) + 1) if "ink" in self.layers else ():
            n = h2 / 2; t = math.radians((note - n) * deg)        # higher notes come down from above
            if abs(t) > 1.15 or not 36 <= n <= 81:
                continue
            y = cy + R * math.sin(t); whole = h2 % 2 == 0; nm = names[int(n) % 12] if whole else ""
            L = 9 if nm else 6.5 if whole else 3.5
            dr.draw(lambda d, k: d.line([((cx - 4.5 - L) * k, y * k), ((cx - 4.5) * k, y * k)], fill=255, width=max(2, round((1.5 if nm else 1.0 if whole else .7) * k * math.cos(t)))))
            if nm:
                f = font("Archivo-700", round(self.TNUM * k)); txt = nm + str(int(n) // 12 - 1); wd = f.getlength(txt)
                g = Image.new("L", (math.ceil(wd) + 8, round(16 * k)), 0); ImageDraw.Draw(g).text((4, g.height * .5), txt, font=f, fill=255, anchor="lm")
                g = g.resize((g.width, max(1, round(g.height * math.cos(t)))), Image.LANCZOS)
                dr._paste(g, dr.ink, (round((cx - 1.8) * k), round(y * k - g.height / 2)))
        paper = material("scale", cs["la"], .7, grain=0, sheet=dr.image("B_scale"), glow=self.glow)
        slab("back", rrect(cx - 27, cy - 46, 54, 92, 4), 4, 4.6, m["cavity"], bevel=.2, parent=root)
        drum("scale", cx - hw - 2, cx + hw + 2, cy, R + 1, zf, paper, half=68, parent=root, flat=.36)
        hole = rrect(cx - hw, cy - hh, 2 * hw, 2 * hh, 4)
        slab("housing", rrect(cx - self.TW, cy - self.TH, 2 * self.TW, 2 * self.TH, 8), z1 - .5, z1 + 4.4, m["console"], bevel=1.7, parent=root, holes=[rrect(cx - hw - 2.6, cy - hh - 2.6, 2 * hw + 5.2, 2 * hh + 5.2, 5.5)])
        slab("step", rrect(cx - hw - 3.4, cy - hh - 3.4, 2 * hw + 6.8, 2 * hh + 6.8, 6), z1 - 7, z1 + 1.4, m["black"], bevel=.9, parent=root, holes=[hole])
        # the marker: a bar over the scale half of the paper, so the note beside it stays clear
        if "marker" in self.layers:
          slab("marker", rrect(cx - hw - 1, cy - 1.9, 18.5, 3.8, .8), z1 - 3.6, z1 - 2.2, material("marker", (214, 84, 8), .3, grain=0, emit=tuple(np.array(lin((214, 84, 8))) * .45)), bevel=.5, parent=root)
        if "pane" in self.layers:
          slab("glass", hole, z1 - .6, z1 + .2, glass("glass", cx, cy, hw, hh), bevel=.35, parent=root)

    def cart(self, c, slide):
        m = self.mk; z0, z1 = 5, S.P - 1; cs = cartset(A.set, c); col = cs["shell"]
        root = empty("cart", slide, 0)
        x, y, w, h = 726, 116, 456, 272; s2 = Sheet(cs["ink"])
        m["cap"] = material("capA", cs["cap"], .35); m["cap2"] = material("capB", cs["cap2"], .35)
        if cs["capline"]:
            m["capline"] = material("capL", cs["capline"], .4)
        lx, lw = x + 24, w - 88
        yel, red, pap = cs["la"], cs["lb"], PAL["lp"]
        # the printed label: three flat inks slightly out of register, like a Sivakasi matchbox
        s2.draw(lambda d, k: d.rectangle([lx * k, (y + 12) * k, (lx + lw) * k, (y + 84) * k], fill=255), yel)
        s2.draw(lambda d, k: d.polygon([(px * k, py * k) for px, py in [(lx + lw * .53, y + 12), (lx + lw, y + 12), (lx + lw, y + 84), (lx + lw * .65, y + 84)]], fill=255), red)
        s2.text(CART[c], lx + 14, y + 48, 21.5, file="ArchivoExpanded-700", col=(26, 42, 36), anchor="l", track=.02)
        motif(s2, c, lx + lw * .68, y + 26, lx + lw - 16, y + 70, pap)
        D = 50; cy = y + 186
        for i, t, cx, u, mk in zip(range(3), CLAB[c], (lx + 54, lx + 54 + 130, lx + 54 + 260), CVAL[c], CSC[c]):
            if c == 1 and i == 0:
                self.tunemeter(cx, cy, u, z1, s2, root, cs); continue
            self.dial(t, cx, cy, D, u, mk, slot=112, base=z1, sh=s2, parent=root, kind=f"cart{i}", unit=CUN[c][i], lab_dy=66)
        im = s2.image("B_cart")
        shell = material("shell", col, .42, grain=.015, bump=.08, bump_scale=.9, sheet=im)
        paper = material("paper", pap, .7, grain=.02, sheet=im)
        slab("shell", rrect(x, y, w, h, [5, 18, 18, 5]), z0, z1, shell, bevel=3.4, parent=root, holes=[rrect(lx + 54 - 26, cy - 45, 52, 90, 5)] if c == 1 else [])
        slab("label", rrect(lx, y + 12, lw, 72, 3), z1 - .3, z1 + .4, paper, bevel=.15, parent=root)
        for i in range(8):
            slab("rib", rrect(x + w - 44, y + 50 + 22.6 * i, 26, 12, 5), z1 - 1, z1 + 4, shell, bevel=1.9, parent=root)


class Dusk(Concept):
    """C: violet anodised desk unit seen at an angle; a wide cartridge drawer loads from the front edge"""
    plate, ink = (66, 42, 112), (246, 236, 222)
    carts = [(20, 132, 150), (232, 168, 40), (206, 62, 44), (112, 150, 66), (238, 112, 34)]
    slide_axis = (0, 1)

    def knob(self, x, y, D, a, z, parent, kind):
        R = D / 2; h = .24 * D + 4; m = self.mk
        lathe("k", x, y, [(R, z, .2), (R, z + 1.5, 1), (R, z + h * .82, 1), (R * .97, z + h * .86, 0), (R * .88, z + h, 0), (R * .4, z + h - .5, 0), (.01, z + h - .6, 0)], m["alu"], flutes=56 if D > 60 else 40, depth=.022 * D, sharp=1, angle=a, parent=parent)
        col = m["mark"] if kind != "cart" else m["dark"]
        bar("kp", x, y, a, R * .34, R * .90, max(3, D * .055), z + h - .6, z + h + .6, col, bevel=.2, parent=parent)
        bar("ks", x, y, a, R * .955, R * 1.004, max(3, D * .055), z + 2, z + h * .84, col, bevel=.1, parent=parent)

    def fadercap(self, x, y):
        z = S.P
        slab("fc", rrect(x - 7, y - 11, 14, 22, 2), z + 1, z + 15, self.mk["alu"], bevel=1.5)
        slab("fl", rrect(x - 1.4, y - 10, 2.8, 20, .5), z + 14.6, z + 15.4, self.mk["mark"], bevel=.3)

    def key(self, b, t, on=False, small=False, straight=False, base=None):
        x, y, w, h = b; z = S.P if base is None else base
        slab("well", rrect(x - 2, y - 2, w + 4, h + 4, 4), z - 1, z + .3, self.mk["dark"], bevel=.3)
        top = z + (4 if on else 8)
        slab("key", rrect(x, y, w, h, 2.5), z - 1, top, self.mk["ksheet_on" if on else "ksheet"], bevel=1.2)
        c = (34, 18, 30) if on else self.ink
        if straight:
            self.sheet.draw(lambda d, k: d.rounded_rectangle([(x + w / 2 - 6) * k, (y + h / 2 - 1.2) * k, (x + w / 2 + 6) * k, (y + h / 2 + 1.2) * k], radius=k, fill=255), c)
        else:
            self.sheet.text(t, x + w / 2, y + h / 2, 12.5, weight=700, track=0 if small else .05, slot=w - 12, col=c)

    def build(self, state, cart, slide):
        P = S.P; self.sheet = sh = Sheet(self.ink)
        self.mk = m = dict(
            alu=material("alu", (196, 194, 200), .34, 1.0, grain=.02), mark=material("mark", (240, 96, 30), .4), dark=material("dark", (22, 18, 30), .5),
            cavity=material("cavity", (20, 16, 26), .7), pin=material("pin", (226, 182, 96), .25, 1.0, grain=0), ksheet=material("ksheet", self.plate), ksheet_on=material("ksheet_on", (255, 176, 80)),
            screw=material("screw", (170, 166, 180), .3, 1.0), slotm=material("slotm", (24, 20, 30), .6))
        for i, (x, w, t) in enumerate(((44, 80, "SINGLE"), (130, 70, "DUAL"), (206, 100, "PING PONG"))):
            self.key([x, 60, w, 26], t, on=i == 1)
        for i, t in enumerate(("FREE", "SYNC")):
            self.key([326 + 72 * i, 60, 66, 26], t, on=i == 1)
        sh.text("நினைவு", 1080, 76, 34, file="Catamaran-800"); self.nudge(500, 78)
        v = self.values; y0 = 204; D = 80
        for name, x, u, mk, mi in (("TIME L", 110, v["tl"], DIV, None), ("TIME R", 274, v["tr"], DIV, None), ("FEEDBACK", 432, v["fb"], FB, FBMIN), ("MIX", 586, v["mix"], PCT, PMIN)):
            self.dial(name, x, y0, D, u, mk, mi)
        for x in (110, 274):
            for i, t in enumerate(("T", "•", "D")):
                self.key([x - 45 + 31 * i, y0 + 64, 28, 20], "" if t == "•" else t, on=i == 1, small=True, straight=t == "•")
        for (t, k, mk, mi), x in zip((("SATURATION", "sat", PCT, PMIN), ("LOW CUT", "lc", LC, None), ("HIGH CUT", "hc", HC, None), ("WIDTH", "width", PCT, PMIN), ("DUCK", "duck", PCT, PMIN)), (712, 820, 922, 1036, 1144)):
            self.dial(t, x, y0, 52, v[k], mk, mi, slot=100, kind="tone")
        cx, cw, cy0 = 236, 660, 312
        for i, t in enumerate(CART):
            self.key([44, 318 + 40 * i, 148, 30], t, on=i == cart and state == "seated")
        self.key([940, 352, 84, 34], "ON", on=state == "seated")
        self.dial("AMOUNT", 1104, 374, 60, v["amt"], MT["AMOUNT"], [i / 10 for i in range(11)], slot=120, kind="tone", lab_dy=52)
        self.key([940, 446, 212, 30], "OUTPUT ONLY", on=False)
        self.key([940, 486, 212, 30], "IN FEEDBACK", on=True)
        im = sh.image("C_face")
        ano = material("ano", self.plate, .36, .55, grain=.02, bump=.05, bump_scale=1.2, sheet=im)
        rep = {"ksheet": material("ks", (92, 66, 146), .4, .3, sheet=im), "ksheet_on": material("kso", (255, 190, 104), .35, sheet=im)}
        for o in bpy.data.objects:
            if o.type == "CURVE" and o.data.materials and o.data.materials[0].name in rep:
                o.data.materials[0] = rep[o.data.materials[0].name]
        outline = [(-300, -300), (W + 300, -300), (W + 300, 566), (cx + cw, 566), *rrect(cx, cy0, cw, 400, [10, 10, 0, 0])[0:22][::-1], (cx, 566), (-300, 566)]
        slab("face", outline, P - 8, P, ano, bevel=2.2)
        slab("floor", rrect(150, 290, 860, 276, 0), -4, 0, m["cavity"], bevel=.5)
        for x0, x1 in ((-300, cx), (cx + cw, W + 300)):
            slab("front", rrect(x0, 556, x1 - x0, 10, 0), -80, P - 8, ano, bevel=1)
        for x in (cx - 13, cx + cw + 1):
            slab("wall", rrect(x, cy0 - 10, 12, 262, 0), 0, P - 8, ano, bevel=.5)
        for i in range(40):
            slab("pin", rrect(cx + 138 + 9.6 * i, cy0 + 4, 5, 44, 1), 0, 2.2, m["pin"], bevel=.4)
        slab("lip", rrect(cx - 10, cy0 - 12, cw + 20, 24, 5), P - 2, P + 10, m["alu"], bevel=3)
        slab("desk", rrect(-1500, -1500, 4200, 5000, 0), -90, -80, material("desk", (30, 24, 34), .8), bevel=.5)
        for x, y in ((20, 58), (1180, 58), (20, 540), (1180, 540)):
            screw(x, y, P, m["screw"], m["slotm"])
        if state != "empty":
            self.cart(cart, slide)

    def cart(self, c, slide):
        m = self.mk; z0, z1 = 5, S.P + 2; col = self.carts[c]
        root = empty("cart", 0, slide)
        x, y, w, h = 246, 314, 640, 254; s2 = Sheet((32, 20, 18))
        s2.text(CART[c], x + 28, y + 66, 30 if c != 1 else 25, file="ArchivoExpanded-700", anchor="l")
        motif(s2, c, x + 28, y + 100, x + 196, y + 168, (32, 20, 18))
        for i, t, cx, u, mk in zip(range(3), CLAB[c], (x + 282, x + 416, x + 550), CVAL[c], CSC[c]):
            self.dial(t, cx, y + 122, 74, u, mk, slot=116, base=z1, sh=s2, parent=root, kind="cart", unit=CUN[c][i])
        im = s2.image("C_cart")
        shell = material("shell", col, .34, .35, grain=.02, bump=.04, bump_scale=1.2, sheet=im)
        slab("shell", rrect(x, y, w, h, [4, 4, 20, 20]), z0, z1, shell, bevel=3, parent=root)
        for i in range(3):                                                             # finger grooves along the front edge
            slab("rib", rrect(x + 150, y + h - 38 + 11 * i, w - 300, 6, 3), z1 - 1, z1 + 4, shell, bevel=1.6, parent=root)


if __name__ == "__main__":
    C = {"A": Peacock, "B": Matchbox, "C": Dusk}[A.concept]()
    region = [float(v) for v in A.region.split(",")] if A.region else None
    if A.concept == "C":
        begin(A.samples, A.scale, tilt=21, persp=2600, aim=-9, region=region)
    else:
        begin(A.samples, A.scale, region=region)
    slide = A.slide if A.slide is not None else (0 if A.state == "seated" else 120)
    C.build(A.state, A.cart, slide)
    develop(A.out)
