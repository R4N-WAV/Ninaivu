#!/usr/bin/env python3
"""Runs the 4 UI KIT face check on the shipping face with each cartridge seated.
usage: python3 ui/studio/face_check.py <4-UI-KIT checkout>   (after pack.py; needs numpy, scipy, pillow)"""
import json, os, subprocess, sys
from PIL import Image
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(os.path.dirname(HERE)); R = os.path.join(ROOT, "plugin", "resource", "face")
OUT = os.path.join(ROOT, "docs", "ui_audit", "face_check_v3"); os.makedirs(OUT, exist_ok=True)
L = json.load(open(os.path.join(HERE, "..", "work", "parts", "layout.json")))["dual_sync"]
el = [{"name": "Cartridge slot", "kind": "section", "box": [712, 100, 488, 304]}, {"name": "Tamil wordmark", "kind": "wordmark", "box": [404, 296, 264, 72]}]
for r in L:
    if r["kind"] == "knob":
        el.append({"name": f"Knob {r['x']:g},{r['y']:g}", "kind": "control", "box": [r["x"] - r["d"] / 2, r["y"] - r["d"] / 2, r["d"], r["d"]]})
    elif r["kind"] == "fader":
        el.append({"name": "Nudge", "kind": "control", "box": [528, 68, 140, 24]})
    else:
        el.append({"name": r["t"], "kind": "control", "box": r["box"]})
for x in (804, 934, 1064):
    el.append({"name": f"Cartridge control {x}", "kind": "control", "box": [x - 25, 277, 50, 50]})
T = lambda t, role, fam, size, w: {"text": t, "role": role, "family": fam, "size": size, "weight": w, "kind": "print"}
tx = [T(t, "controlLabel", "Archivo Expanded", 14, 600) for t in ("TIME L", "FEEDBACK", "MIX", "SATURATION", "LOW CUT", "HIGH CUT", "WIDTH", "DUCK", "AMOUNT", "NUDGE")]
tx += [T(t, "switchLabel", "Archivo Expanded", 12.5, 700) for t in ("SINGLE", "DUAL", "PING PONG", "FREE", "SYNC", "RESONANCE", "ON", "OUTPUT ONLY", "IN FEEDBACK")]
d = {"product": "NINAIVU", "inkMode": "dark", "barRows": 1, "plateBase": "#acc5a2", "wearLevel": 0, "renderPipeline": "blender-4.2 (light panel rig L1), ui/studio/production.py", "lightPanel": "PASS", "texts": tx, "elements": el}
json.dump(d, open(os.path.join(OUT, "face.json"), "w"), indent=1)
for c in range(5):
    f = Image.open(os.path.join(R, "face.png")).convert("RGBA")
    for n, at in ((f"cart_{c}", (716, 100)), ("lip", (700, 92))):
        f.alpha_composite(Image.open(os.path.join(R, n + ".png")).convert("RGBA"), at)
    p = os.path.join(HERE, "..", "work", f"check_{c}.png"); f.convert("RGB").save(p)
    r = subprocess.run([sys.executable, os.path.join(sys.argv[1], "tools", "face_check.py"), p, os.path.join(OUT, "face.json")], capture_output=True, text=True)
    open(os.path.join(OUT, f"cartridge_{c}.txt"), "w").write(r.stdout + r.stderr)
    if c == 0: print(r.stdout + r.stderr)
    else: print(c, [l.split()[0] for l in r.stdout.splitlines() if "FAIL" in l])
