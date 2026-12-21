#!/usr/bin/env python3
"""Generate the listening-render fixture set (synthetic stand-in material; replace 'voice' with an
authorized owner WAV via {"kind":"wav","path":...} when available). Deterministic."""
import json, os, sys
out = sys.argv[1] if len(sys.argv) > 1 else 'tests/fixtures/listening'
os.makedirs(out, exist_ok=True)
F = 48000
def fx(name, desc, params, stim, frames=F*8, tempo=140, events=None):
    d = {"schema": 1, "description": desc + " [SYNTHETIC stand-in, not a real vocal]", "rate": F, "frames": frames,
         "blocks": [512], "tempo": [{"sample": 0, "bpm": tempo}], "stimulus": stim, "parameters": params, "events": events or []}
    json.dump(d, open(os.path.join(out, name + '.json'), 'w'), indent=1)
voice = [{"kind": "voice", "f0": 185, "sample": F, "length": F*5, "seed": 2, "gainDb": 13}]  # ~ -20 dBFS RMS, -6 dBFS peak
voice_drums = voice + [{"kind": "drums", "bpm": 140, "sample": F, "length": F*5, "seed": 5}]
slap = {"10": "Single", "11": "Sync", "14": "1/32", "16": 0, "17": 0, "18": 12, "23": 22, "30": False}
fx("01_slap140_isolated", "1/32 at 140 BPM, low drive, voice alone", slap, voice)
fx("02_slap140_with_drums", "1/32 at 140 BPM with drums", slap, voice_drums)
fx("03_slap140_nudge+5", "1/32 at 140 BPM, Nudge +5.00 ms (58.57 ms)", {**slap, "16": 5}, voice_drums)
fx("04_slap120", "1/32 at 120 BPM (62.50 ms)", slap, voice_drums, tempo=120)
fx("05_slap140_drive60", "1/32 at 140, Saturation 60%", {**slap, "18": 60}, voice)
fx("06_slap140_drive100", "1/32 at 140, Saturation 100%", {**slap, "18": 100}, voice)
fx("07_wetonly_send", "100% wet send, 1/32 at 140", {**slap, "23": 100}, voice)
fx("08_width100_dual", "Dual 1/32 + 1/16, Width 100%", {**slap, "10": "Dual", "15": "1/16", "21": 100, "23": 35}, voice)
fx("09_duck80", "1/8 throw, Feedback 50, Ducking 80%", {**slap, "14": "1/8", "17": 50, "22": 80, "23": 40}, voice)
fx("10_pingpong", "Ping Pong 1/8, Feedback 55", {**slap, "10": "Ping Pong", "14": "1/8", "17": 55, "23": 40}, voice)
throw = {**slap, "14": "1/4", "17": 45, "23": 45, "30": True, "32": 70}
for c in ["Ripple", "Resonance", "Fold", "Grain", "Pitch"]:
    fx(f"20_{c.lower()}_post_voice", f"{c} cartridge, 1/4 throw, POST", {**throw, "31": c, "33": "POST"}, voice)
    fx(f"21_{c.lower()}_loop_voice", f"{c} cartridge, 1/4 throw, LOOP", {**throw, "31": c, "33": "LOOP"}, voice)
    fx(f"22_{c.lower()}_post_drums", f"{c} cartridge, 1/4 throw, POST, percussive input", {**throw, "31": c, "33": "POST"},
       [{"kind": "drums", "bpm": 140, "sample": F, "length": F*4, "seed": 5}])
iso = {**throw, "31": "Pitch", "32": 100, "23": 100, "17": 65, "140": -2, "141": 0}
burst = [{"kind": "voice", "f0": 200, "sample": F, "length": int(F*0.45), "seed": 3, "gainDb": 13}]
fx("30_pitch_post_isolated", "Pitch -2 POST isolated throw (each echo -2)", {**iso, "33": "POST"}, burst, frames=F*5, tempo=120)
fx("31_pitch_loop_isolated", "Pitch -2 LOOP isolated throw (-2, -4, -6...)", {**iso, "33": "LOOP"}, burst, frames=F*5, tempo=120)
# bench variants A/B for the tape voice (§05.1): linear vs memoryless vs full, same level
for tag, rec in [("A_linear", "linear"), ("B_memoryless", "memoryless"), ("C_full", "full")]:
    d = {"schema": 1, "description": f"Tape bench variant {tag}, 1/32 at 140, Saturation 60, wet only [SYNTHETIC]",
         "rate": F, "frames": F*7, "blocks": [512], "tempo": [{"sample": 0, "bpm": 140}], "stimulus": voice,
         "parameters": {**slap, "18": 60, "23": 100}, "events": [], "diagnostic": {"record": rec}}
    json.dump(d, open(os.path.join(out, f"40_bench_{tag}.json"), 'w'), indent=1)
print("fixtures written to", out)
