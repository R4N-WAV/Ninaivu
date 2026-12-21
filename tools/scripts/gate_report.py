#!/usr/bin/env python3
"""Build docs/reports/ENGINE_GATE.md and docs/CHECKLIST.{json,md} from evidence/current.
Statuses: pending, implemented, verified, failed, blocked. Only test results produce 'verified'/'failed'."""
import glob, json, os, subprocess
root = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
ev = os.path.join(root, 'evidence', 'current')
res = {}
for f in glob.glob(os.path.join(ev, 'results', '*.json')):
    d = json.load(open(f)); res[d['id']] = d
rev = subprocess.run(['git', 'rev-parse', '--short=12', 'HEAD'], cwd=root, capture_output=True, text=True).stdout.strip()
def st(ids):
    vs = [res[i]['verdict'] for i in ids if i in res]
    if len(vs) < len(ids): return 'pending'
    return 'verified' if all(v == 'pass' for v in vs) else 'failed'
def m(i, k, fmt='{:.4g}'):
    try: return fmt.format(res[i]['metrics'][k])
    except KeyError: return 'n/a'
def vst3_status():
    try:
        v = open(os.path.join(ev, 'vst3', 'validator_linux_with_editor.log')).read()
        h = json.load(open(os.path.join(ev, 'vst3', 'hosttest.json')))
        return 'verified' if (' 0 tests failed' in v and h['verdict'] == 'pass') else 'failed'
    except Exception:
        return 'pending'
rows = [
 ("Independent engine builds without SDK; repeatable renders", "engine/*", "P01-P10,T15,T16", "core configure/build/test with NNV_BUILD_PLUGIN=OFF; T15-A residual 0", st(['T15_partitions','T16_stress','P10_scalar_regression'])),
 ("Studio tape signature: frozen §17.2 fixture", "engine/src/tape.cpp", "T03", "gain ±.05 dB, H3 ±1 dB", st(['T03_tape_fixture'])),
 ("Oversampling / alias control", "tape.cpp", "T04", "4x tanh < −90 dBr; full model non-harmonic < −75 dBr", st(['T04_oversampling'])),
 ("Timing: 53.57 / 62.50 / 58.57 ms, 5 and 4000 ms", "transport, sinc", "T01", "|err| ≤ .05 sample", st(['T01_timing'])),
 ("Time moves bend pitch; bounded speed; drift", "transport.hpp", "T02,P08", "900/1100 Hz ±1; hold ±1 ct; speed .4997–1.5003", st(['T02_retiming','P08_transport_law'])),
 ("Modes, dry integrity, send use", "engine.cpp", "T06,S01", "bit-exact dry; L,R,L,R ping pong; Dual independent", st(['T06_identities','S01_modes'])),
 ("Feedback bounded, POST/LOOP", "engine.cpp guard", "T05,T14", "returns .5/.25 ±.001; all cartridges LOOP f=.94 reach quiet", st(['T05_feedback','T14_post_loop'])),
 ("Width mono invariant, Ducking", "spatial.hpp", "T07", "mono err ≤ 2e−6; 18 dB duck; <1 dB after .8 s", st(['T07_width_duck'])),
 ("Ripple", "cartridges.cpp", "T08", "anchor .2, Σw .8±1e−5", st(['T08_ripple'])),
 ("Resonance tuned ringing", "cartridges.cpp", "T09", "±1 cent, T60 ±1%", st(['T09_resonance'])),
 ("Fold backward motion at full depth", "cartridges.cpp", "T10", "fractions .1542/.2054/.2567 ±2 samples", st(['T10_fold'])),
 ("Grain", "cartridges.cpp", "T11", "Σw 2±1e−5, lag ≥ 32, deterministic, unison null", st(['T11_grain'])),
 ("Clean Pitch", "pitch.cpp", "T12,S05", "≤3 cents; identity < −100 dBr; P table; 38 ms floor", st(['T12_pitch','S05_pitch_timing'])),
 ("Formant (conditional)", "pitch.cpp", "T13", "≥3/4 clips improved, no boost — real vowels pending", st(['T13_formant'])),
 ("State, recall, bank independence", "state.cpp", "P09,S02", "NNV1 fixtures, transactional reject, §03.1 example", st(['P09_state_chunk','S02_bank_recall'])),
 ("Exchange / automation during exchange", "engine.cpp slot", "S03,T16", "12/warm/18 ms, coalescing, reversal, no clicks", st(['S03_exchange','T16_stress'])),
 ("Tempo fallback, limits", "engine.cpp", "S04", "last valid then 120; limit flag", st(['S04_tempo'])),
 ("No audio-thread allocation; sanitizers", "all", "T16 + ASan/UBSan run", "0 allocations; ASan/UBSan clean", st(['T16_stress'])),
 ("Memory ≤ 8 MiB private @48k", "engine", "S06", "privateBytes", st(['S06_memory_lifecycle'])),
 ("VST3 adapter, Linux development bundle", "plugin/", "validator -e, nnv_hosttest", "0 validator failures; host == harness; malformed chunks rejected", vst3_status()),
 ("Windows VST3 + FL Studio", "plugin/", "T17", "validator on Windows, FL sequence", "blocked"),
 ("Hardware timing budgets", "bench", "T18", "p99 ≤ 2% base / 8% heavy @48k/512 on i5-11600K", "blocked"),
 ("Cartridge faceplate UI (Linux/X11 captures)", "plugin/source/faceplate.cpp", "UI captures", "every plate, Dual, Ping Pong, focus, typing, min/max, exchange; panel static", "implemented" if os.path.exists(os.path.join(ev, 'ui', 'exchange_pitch_to_ripple.gif')) else "pending"),
 ("Faceplate on Windows/FL, DPI, UI stress", "plugin/", "T18", "captures and timing on target", "pending"),
 ("Owner listening / blind test", "—", "T19", "owner decision", "pending"),
 ("Windows x64 release zip", "packaging", "§14.3", "4_Audio_NINAIVU_v0.1.0_Windows_x64.zip", "blocked"),
]
os.makedirs(os.path.join(root, 'docs', 'reports'), exist_ok=True)
cl = [{"requirement": r[0], "module": r[1], "test": r[2], "pass_condition": r[3], "status": r[4], "evidence": "evidence/current/results/", "revision": rev} for r in rows]
json.dump(cl, open(os.path.join(root, 'docs', 'CHECKLIST.json'), 'w'), indent=1, ensure_ascii=False)
with open(os.path.join(root, 'docs', 'CHECKLIST.md'), 'w') as f:
    f.write(f"# Requirement checklist (generated, revision {rev})\n\n|Requirement|Module|Test|Pass condition|Status|\n|---|---|---|---|---|\n")
    for r in rows: f.write("|" + "|".join(c.replace("|", "\\|") for c in r) + "|\n")
with open(os.path.join(root, 'docs', 'reports', 'ENGINE_GATE.md'), 'w') as f:
    f.write(f"# Engine acceptance gate (generated, revision {rev})\n\nEnvironment: Linux x86_64 container, Intel Xeon @ 2.10 GHz (4 vCPU), gcc 13.3 -O3, float32 I/O. **Not** the reference Windows machine.\n\n")
    f.write("| Test | Title | Verdict | Selected measurements |\n|---|---|---|---|\n")
    for i in sorted(res):
        ms = res[i]['metrics']; keys = list(ms)[:6]
        f.write(f"| {i} | {res[i]['title']} | **{res[i]['verdict'].upper()}** | " + "; ".join(f"{k}={ms[k]:.4g}" if isinstance(ms[k], (int, float)) else f"{k}={ms[k]}" for k in keys) + " |\n")
    asan = os.path.join(ev, 'asan_ctest.log')
    if os.path.exists(asan):
        tail = open(asan).read().strip().splitlines()[-4:]
        f.write("\n## ASan + UBSan (RelWithDebInfo)\n\n```\n" + "\n".join(tail) + "\n```\n")
    bench = os.path.join(ev, 'bench', 'matrix_after_opt.json')
    if os.path.exists(bench):
        b = json.load(open(bench))
        f.write("\n## Callback timing (this container; NOT certification)\n\n|Case|F|p99 µs|p99 % of deadline|max µs|misses|\n|---|---|---|---|---|---|\n")
        for r in b['runs']: f.write(f"|{r['name']}|{r['rate']:.0f}|{r['p99Us']:.1f}|{100*r['p99Fraction']:.2f}|{r['maxUs']:.1f}|{r['deadlineMisses']}|\n")
    f.write("\nRemaining gates: T17 (Windows/FL), T18 (reference hardware, UI captures), T19 (owner listening) — see docs/LIMITATIONS.md.\n")
print("written; verified:", sum(r[4] == 'verified' for r in rows), "of", len(rows))
