# Known limitations and pending items (v0.1.0 development)

| ID | Item | Status |
|---|---|---|
| L-01 | No Windows x64 build, FL Studio session, SDK validator on Windows, or reference i5-11600K timing has been run. | **Blocked** in this environment. Commands supplied in docs/BUILD.md. |
| L-02 | CPU figures come from a 2.1 GHz Xeon container with background noise; they are not certification numbers. | Pending on the reference machine (T18). |
| L-03 | Pitch output can diverge (≤ 0.035 peak in T15-B) when equivalent automation curves differ by ~1e−16 in normalized value (host block re-encoding); discrete peak/track decisions amplify ulp differences. Bit-identical curves are block-independent (T15-A residual 0). | Open. Candidate mitigations: hysteresis on peak/region decisions. |
| L-04 | Formant passes T13 on synthetic vowels (4/4 clips improved, level −1.5…−3.1 dB) but has not been confirmed on real vowels. | **Conditional**: owner material needed. |
| L-05 | Resonance on an in-tune sustained note rings ≈9 dB above the input (bounded by the 1.25 knee). | Owner listening decision. |
| L-06 | All listening renders use deterministic synthetic voice/drum stand-ins. No owner vocal, EchoBoy bounce or blind test exists. | T19 pending. |
| L-07 | The 4 Audio mark and 4 UI KIT were not supplied. | Any editor uses a labelled temporary wordmark. |
| L-08 | Full model vs 16× oracle differs by ≈ −60 dBr at 1 kHz, dominated by linear discretisation of the 55 µs memory pole (not aliasing; non-harmonic residual ≤ −75 dBr gate passes). | Accepted; reported in T04. |
| L-09 | On this 2.1 GHz Xeon, 48 kHz/512 p99: base 3.6 % (target 2 %), heaviest cartridge (Pitch) 8.3–8.8 % (target 8 %); 8 base + 2 Pitch aligned ≈ 42 % of one callback (allocation 32 %). Zero deadline misses in all runs, but the budgets are not shown to be met. | Measure on the i5-11600K before deciding; next optimisation candidates: record FIR symmetry folding, AVX2 dispatch at setup, skipping Pitch envelope work when Formant is 0. |
| L-10 | Editor: parameter changes repaint the whole 1200×560 view (animation and telemetry repaint only their regions); static material is redrawn rather than cached per scale; no OS accessibility (screen-reader) names are exported — focus, keyboard control and value units are visible only. | Open. |
| L-11 | Editor rendering verified only on Linux/X11 (Xvfb + SDK editorhost). Windows GDI/D2D rendering, fractional DPI, FL Studio wrapper sizing and missed-frame/input-lag measurements under audio load are not done. | T18 pending. |
| L-12 | The SDK editorhost and any host that releases the module during process exit after the library's static destructors will crash in VSTGUI::exit (host shutdown ordering; reproduced with editorhost's error path). nnv_hosttest releases the module explicitly. | Watch for this in FL Studio scan/unload tests. |
| L-13 | The editor does not follow 4 UI KIT 1.5.1 (R4N-WAV/4-UI-KIT @ 9bc5cc3): no top bar or preset menu, 4 stamped on the face, system fonts, live-drawn text instead of a rendered face with print, off-grid layout, several control-behaviour differences. Kit face check: F5–F9 FAIL. | See docs/ui_audit/4_UI_KIT_AUDIT.md; owner decisions listed in §H there. |
