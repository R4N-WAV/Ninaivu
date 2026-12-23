"""Colourways of design B (Matchbox). Geometry never changes; a colourway is this table and nothing else.
body/ink: panel and its print · key: raised key · acc/acc_ink: lit key, lock bar, rules · mark: wordmark
knob/ptr, tone/tptr: big and small knobs with their pointer lines · carts: five shells (cream print) · la/lb/lp: label inks"""
CREAM = (252, 244, 226)
P = {
 "ivory": dict(name="Ivory & Vermilion", body=(228, 214, 182), ink=(38, 30, 28), key=(240, 230, 204), acc=(196, 40, 24), acc_ink=CREAM, mark=(196, 40, 24),
    knob=(204, 44, 26), ptr=CREAM, tone=(34, 30, 30), tptr=CREAM,
    carts=[(14, 92, 110), (158, 84, 10), (140, 30, 38), (54, 92, 52), (48, 50, 118)], la=(244, 178, 36), lb=(196, 40, 24), lp=(248, 236, 204)),
 "night": dict(name="Night Press", body=(42, 38, 40), ink=(244, 232, 206), key=(70, 64, 66), acc=(196, 44, 26), acc_ink=CREAM, mark=(232, 84, 52),
    knob=(204, 44, 26), ptr=CREAM, tone=(226, 212, 180), tptr=(38, 30, 28),
    carts=[(14, 98, 116), (164, 88, 10), (150, 34, 42), (54, 98, 56), (54, 60, 140)], la=(244, 178, 36), lb=(196, 40, 24), lp=(248, 236, 204)),
 "teal": dict(name="Peacock & Marigold", body=(12, 92, 98), ink=(250, 238, 208), key=(20, 116, 122), acc=(240, 168, 34), acc_ink=(40, 28, 20), mark=(246, 184, 60),
    knob=(238, 156, 24), ptr=(40, 26, 20), tone=(30, 28, 30), tptr=(250, 238, 208),
    carts=[(30, 62, 142), (150, 76, 8), (164, 38, 26), (40, 92, 48), (168, 26, 88)], la=(246, 184, 60), lb=(168, 26, 88), lp=(250, 240, 214)),
 "oxblood": dict(name="Oxblood & Ivory", body=(112, 24, 30), ink=(250, 236, 208), key=(140, 40, 44), acc=(240, 178, 48), acc_ink=(56, 16, 16), mark=(244, 188, 72),
    knob=(234, 220, 188), ptr=(150, 28, 28), tone=(38, 26, 28), tptr=(250, 236, 208),
    carts=[(24, 74, 140), (152, 84, 10), (72, 44, 100), (44, 92, 52), (10, 92, 98)], la=(244, 184, 52), lb=(150, 32, 34), lp=(250, 238, 210)),
 "indigo": dict(name="Indigo & Saffron", body=(38, 46, 116), ink=(248, 238, 214), key=(58, 68, 148), acc=(244, 172, 36), acc_ink=(34, 28, 48), mark=(248, 190, 70),
    knob=(222, 74, 30), ptr=CREAM, tone=(236, 222, 190), tptr=(38, 34, 80),
    carts=[(12, 98, 112), (156, 84, 10), (158, 34, 34), (48, 96, 54), (156, 32, 84)], la=(246, 184, 48), lb=(12, 98, 112), lp=(250, 240, 214)),
 "marigold": dict(name="Marigold & Black", body=(234, 164, 38), ink=(42, 26, 20), key=(248, 200, 96), acc=(150, 26, 34), acc_ink=CREAM, mark=(132, 20, 32),
    knob=(36, 30, 30), ptr=(250, 236, 204), tone=(150, 26, 34), tptr=(250, 236, 204),
    carts=[(12, 88, 104), (112, 52, 20), (140, 28, 36), (44, 88, 52), (44, 44, 116)], la=(250, 236, 204), lb=(150, 26, 34), lp=(250, 236, 204)),
 "pista": dict(name="Pistachio & Chilli", body=(174, 200, 164), ink=(26, 42, 36), key=(204, 222, 190), acc=(20, 84, 74), acc_ink=CREAM, mark=(20, 84, 74),
    knob=(206, 62, 44), ptr=CREAM, tone=(24, 58, 52), tptr=CREAM,
    carts=[(24, 78, 136), (156, 84, 10), (162, 40, 34), (30, 86, 60), (130, 36, 82)], la=(246, 196, 84), lb=(206, 62, 44), lp=(250, 240, 214)),
}
# Pistachio without the chilli (owner, 2026-12-23): same body, print, keys and lock bar; no red anywhere, shells included
_PI = dict(P["pista"], lb=(20, 84, 74), carts=[(14, 92, 110), (156, 84, 10), (62, 58, 132), (34, 92, 62), (124, 36, 82)], cap=(246, 190, 70), cap2=(240, 230, 204))
P["pista-cream"] = dict(_PI, name="Pistachio & Cream", knob=(242, 231, 202), ptr=(20, 84, 74))
P["pista-forest"] = dict(_PI, name="Pistachio & Forest", knob=(20, 84, 74), ptr=CREAM, tone=(236, 225, 196), tptr=(20, 84, 74))
P["pista-saffron"] = dict(_PI, name="Pistachio & Saffron", knob=(236, 164, 40), ptr=(30, 44, 38))
P["pista-plum"] = dict(_PI, name="Pistachio & Plum", knob=(116, 36, 80), ptr=CREAM)

P["pista-cream"].update(dark=(20, 36, 32), logo=((246, 236, 208), (20, 84, 74), (96, 146, 118), (138, 176, 144)))

# Cartridge sets for the cream-and-pistachio panel. carts: Ripple, Resonance, Fold, Grain, Pitch.
# la / lb: the label's two inks (one pair, or one per cartridge); ink: print on the shell; cap / cap2: knob caps
_G = (20, 84, 74); _A = (246, 190, 70); _C = (240, 230, 204); _K = (26, 42, 36)
SETS = {
 "orchard": dict(name="Orchard", carts=P["pista-cream"]["carts"], la=(246, 196, 84), lb=_G, ink=CREAM, cap=_A, cap2=_C),
 "silk": dict(name="Silk", carts=[(22, 74, 158), (166, 82, 4), (98, 50, 146), (8, 100, 78), (166, 28, 98)], la=(250, 240, 214),
    lb=[(12, 44, 104), (108, 48, 6), (60, 26, 98), (6, 62, 50), (104, 14, 62)], ink=CREAM, cap=_A, cap2=_C),
 "silk2": dict(name="Silk", carts=[(22, 74, 158), (166, 82, 4), (98, 50, 146), (8, 100, 78), (166, 28, 98)], la=(250, 240, 214),
    lb=[(12, 44, 104), (108, 48, 6), (60, 26, 98), (6, 62, 50), (104, 14, 62)], ink=CREAM,
    cap=[(112, 166, 236), (246, 176, 62), (188, 150, 232), (92, 200, 160), (244, 136, 184)], cap2=_C),   # the first control wears its cartridge's own colour
 "spice": dict(name="Spice Box", carts=[(48, 74, 70), (156, 88, 8), (76, 48, 42), (92, 96, 34), (112, 56, 40)], la=(240, 206, 138), lb=(66, 38, 32), ink=CREAM, cap=(236, 160, 48), cap2=(236, 214, 168)),
 "sweets": dict(name="Sweet Shop", carts=[(146, 190, 206), (240, 184, 116), (194, 178, 218), (242, 220, 136), (232, 176, 182)], la=(252, 244, 222),
    lb=[(20, 88, 112), (150, 80, 14), (78, 62, 138), (104, 98, 24), (136, 44, 82)], ink=_K, cap=_G, cap2=(252, 244, 226), capline=(252, 244, 226), shine=_K),
 "onebody": dict(name="One Body", carts=[(24, 58, 52)] * 5, la=[(138, 198, 212), (246, 188, 76), (192, 180, 230), (180, 212, 126), (238, 168, 180)],
    lb=[(14, 88, 108), (146, 78, 10), (76, 68, 148), (44, 100, 58), (134, 42, 88)], ink=CREAM, cap=None, cap2=_C),
}


def _l(c):
    f = lambda v: v / 12.92 if v <= .04045 else ((v + .055) / 1.055) ** 2.4
    return sum(w * f(v / 255) for w, v in zip((.2126, .7152, .0722), c))


def contrast(a, b):
    x, y = sorted((_l(a), _l(b)), reverse=True); return (x + .05) / (y + .05)


def cartset(name, c):
    """one cartridge's colours; a cap of None takes the label's first ink"""
    s = SETS[name]; one = lambda v: v[c] if isinstance(v, list) else v
    la = one(s["la"])
    return dict(shell=s["carts"][c], la=la, lb=one(s["lb"]), ink=s["ink"], cap=one(s["cap"]) or la, cap2=s["cap2"], capline=s.get("capline"), shine=s.get("shine"))


if __name__ == "__main__":
    for n in SETS:
        r = [cartset(n, c) for c in range(5)]
        print(f"{n:9s} print {min(contrast(x['shell'], x['ink']) for x in r):.1f}  name on label {min(contrast(x['la'], _K) for x in r):.1f}  mark on label {min(contrast(x['lb'], CREAM) for x in r):.1f}")
    for k, p in P.items():
        r = {"print": contrast(p["body"], p["ink"]), "key": contrast(p["key"], p["ink"]), "lit key": contrast(p["acc"], p["acc_ink"]),
             "cartridge": min(contrast(c, CREAM) for c in p["carts"]), "mark(3)": contrast(p["body"], p["mark"]) * 1.5,
             "pointers(3)": 1.5 * min(contrast(p["knob"], p["ptr"]), contrast(p["tone"], p["tptr"]))}
        print(f"{k:9s}", {a: round(b, 1) for a, b in r.items()}, "LOW " + str([a for a, b in r.items() if b < 4.5]) if min(r.values()) < 4.5 else "ok")
