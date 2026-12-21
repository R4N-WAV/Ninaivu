#!/usr/bin/env python3
"""Compares the VSTGUI port of the 4 top bar and preset menu with the kit's browser reference.

usage: python3 ui/four_compare.py [--kit ../4-ui-kit] [--boxes build/.../fourbar_boxes] [--snap build/.../fourbar_snapshot]
Runs the kit's reference/juce_compare/browser.js (Chromium + Playwright), lays out the same cases with the port's
layout core (tools/fourbar/boxes.cpp), and applies the kit's compare rules (reference/juce_compare/compare.py):
every bar item and every menu part within 1 logical px, the same fit verdicts and row counts. When the snapshot
tool is given, it also renders the cases with VSTGUI and the pixel difference is reported (not judged), as the kit does.
Writes ui/out/four_compare/ (browser boxes, port boxes, side-by-side PNGs) and prints PASS or FAIL.
"""
import argparse, importlib.util, json, os, shutil, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
ap = argparse.ArgumentParser()
ap.add_argument("--kit", default=os.environ.get("NNV_KIT_ROOT", os.path.join(ROOT, "..", "4-ui-kit")))
ap.add_argument("--boxes", default=os.path.join(ROOT, "build", "tools", "fourbar", "fourbar_boxes"))
ap.add_argument("--snap", default="")
ap.add_argument("--skip-browser", action="store_true")
a = ap.parse_args()
kit = os.path.abspath(a.kit)
cmp_dir = os.path.join(kit, "reference", "juce_compare")
out = os.path.join(HERE, "out", "four_compare")
os.makedirs(out, exist_ok=True)

if not a.skip_browser:
    subprocess.run(["node", os.path.join(cmp_dir, "browser.js")], check=True)
for f in os.listdir(os.path.join(cmp_dir, "out")):
    if f.endswith("_browser.png") or f == "browser_boxes.json":
        shutil.copy(os.path.join(cmp_dir, "out", f), out)

cfg = json.load(open(os.path.join(cmp_dir, "cases.json")))
pd = cfg["presetData"]
lines = []
for c in pd["categoryOrder"]:
    for n in pd["factory"][c]:
        lines.append(f"PRESET {n}\t{c}\t1\t{int(n in pd['favourites'])}")
for n in pd["user"]:
    lines.append(f"PRESET {n}\tUser\t0\t{int(n in pd['favourites'])}")
for c in pd["categoryOrder"]:
    lines.append(f"ORDER {c}")
for c in cfg["cases"]:
    m = c.get("menu")
    fields = [c["id"], str(c["w"]), str(c.get("h", 0)), c["name"], "1" if m else "0"]
    if m:
        fields += [m.get("search", ""), m.get("category", ""), m.get("loaded", pd["current"]), m.get("selection", ""), "1" if m.get("edited") else "0"]
    else:
        fields += ["", "", "", "", "0"]
    # for the snapshot tool: ink, plate, plateBase, preset, edited, on, hover, pressed, focus, paste enabled
    fields += [c.get("ink", "light"), c.get("plate", ""), c.get("plateBase", "#202020"), c["preset"], "1" if c.get("edited") else "0",
               ",".join(c.get("on", [])), c.get("hover", ""), c.get("pressed", ""), c.get("focus", ""),
               "1" if ("disabled" in c and "paste" not in c["disabled"]) else "0"]
    lines.append("CASE " + "\t".join(fields))
from PIL import Image
w, h = Image.open(os.path.join(kit, "assets", "brand", "4_white.png")).size
res = subprocess.run([a.boxes, repr(w / h)], input="\n".join(lines) + "\n", capture_output=True, text=True, check=True)
open(os.path.join(out, "juce_boxes.json"), "w").write(res.stdout)
if a.snap:
    subprocess.run([a.snap, kit, out], input="\n".join(lines) + "\n", text=True, check=True)
else:   # no renders: the pixel part compares the browser image with itself (layout is what is judged)
    for c in cfg["cases"]:
        shutil.copy(os.path.join(out, c["id"] + "_browser.png"), os.path.join(out, c["id"] + "_juce.png"))

spec = importlib.util.spec_from_file_location("kit_compare", os.path.join(cmp_dir, "compare.py"))
mod = importlib.util.module_from_spec(spec)
spec.loader.exec_module(mod)
mod.OUT = out
mod.main()
