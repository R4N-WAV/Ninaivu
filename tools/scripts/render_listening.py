#!/usr/bin/env python3
"""Render every listening fixture with nnv_render and write a summary (sha256, levels, guard counters).
Usage: render_listening.py <nnv_render> <fixture_dir> <out_dir>"""
import hashlib, json, os, subprocess, sys
import numpy as np, scipy.io.wavfile as wav
exe, fdir, out = sys.argv[1:4]
os.makedirs(out, exist_ok=True)
rows = []
for f in sorted(os.listdir(fdir)):
    if not f.endswith('.json'): continue
    name = f[:-5]
    o = os.path.join(out, name + '.wav'); d = os.path.join(out, name + '.dry.wav')
    r = subprocess.run([exe, '--case', os.path.join(fdir, f), '--out', o, '--dry', d], capture_output=True, text=True, check=True)
    diag = json.loads(r.stdout)
    _, y = wav.read(o); y = y.astype(np.float64)
    rms = 20*np.log10(np.sqrt((y**2).mean()) + 1e-30); pk = 20*np.log10(np.abs(y).max() + 1e-30)
    rows.append({"case": name, "description": json.load(open(os.path.join(fdir, f)))["description"],
                 "sha256": hashlib.sha256(open(o, 'rb').read()).hexdigest(), "rms_dbfs": round(rms, 2), "peak_dbfs": round(pk, 2),
                 **{k: diag[k] for k in ("feedbackKnee", "emergencyWetKnee", "tailTerminations", "quarantines", "pitchOverruns", "pitchMinTimeSamples")}})
    print(f"{name:34s} rms {rms:7.2f} peak {pk:7.2f} knee {diag['feedbackKnee']:7d} emerg {diag['emergencyWetKnee']}")
json.dump({"build": diag["build"], "renders": rows}, open(os.path.join(out, 'summary.json'), 'w'), indent=1)
