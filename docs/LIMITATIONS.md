# Known limitations and pending items

## v0.4.0

| ID | Item | Status |
|---|---|---|
| L-40 | Nobody has listened to 0.4.0. Whether the open echo beats Studio Tape or 0.3.0 on a voice is undecided, so Init is unchanged. `tools/space/audition.py` builds the blind sets from the owner's clips; it was only exercised on synthetic ones. | Owner listening |
| L-41 | EchoBoy, Crystallizer, Portal, PluginDoctor, REAPER and FL Studio were not available, nor the campaign's WAV archive. The archive's 0.3.0 figures are reproduced from its probe recipe; the residual against Studio Tape (+7 samples, three taps) could not be repeated. | Owner check |
| L-42 | The split thins the wet echo in mono (nulls at 62.5, 187.5, 312.5 Hz for 8 ms). With the voice at Mix 50 the loss at those tones is 1.6 to 1.8 dB. *Center* is one row away in the Space sheet. | By design |
| L-43 | 0.3.0 refuses a project saved on the new sound, which includes every new instance. Before going back: *Use new sound (0.4)* off in each instance, save a copy. | By design |
| L-44 | Split, wet level, Mix law and movement cannot be automated or undone by the host. Revert and A/B cover them. | By design |
| L-45 | Inserting a cartridge into a sounding echo makes a small tick, worst with Grain. Same in 0.3.0: the slot starts from an empty history. Fixing it changes 0.3-identical behaviour, so it was left. | Open, older |
| L-46 | Paste into a value works on Windows only (VSTGUI has no Linux clipboard); it was not exercised by hand. | Owner check |
| L-47 | Windows scaling of 125 to 200 % and moving between monitors were not tested. Editor sizes 75 to 175 % were, on Linux. Frame times with playback were not measured. | Owner check |
| L-48 | CPU figures come from a shared 4-core container with 5 to 16 s runs, not the pack's five 120 s runs, and without the editor open. | Reference PC |

## v0.3.0

| ID | Item | Status |
|---|---|---|
| L-30 | Nobody has compared the new engine (internal name Studio) by ear. It is the default by the owner's decision of 2026-12-24, before the blind test. `tools/studio/audition.py` builds the blind set from the owner's vocals. | Owner listening |
| L-31 | 0.2.0 refuses a project saved on the new sound, which now includes every new instance, and starts with its defaults; 0.1.0 opens it on its own old sound. Before going back to 0.2.0, switch *Use new sound (0.3)* off in each instance and save a copy. | By design |
| L-32 | A loud click keeps more treble on Studio than on the reference: 1.20 dB RMS from 100 Hz to 10 kHz at -6 dBFS (goal 1.0; Updated 2.40). The moving treble control that would close it made audible-band spurs of -70 to -79 dBc and was rejected. | Open |
| L-33 | At Saturation 100 and -6 dBFS the repeats fall faster than the reference (R8 -4.6 dB); harmonic error at Saturation 75 to 100 has a 95th percentile of 12.4 dB (goal 8). | Open |
| L-34 | At 44.1 kHz and Saturation 100, one 10.25 kHz full-level sine leaves a folded line at -88.9 dBc (Updated: -93.0). At Saturation 50 every measured fold is below -95. | Accepted |
| L-35 | Studio compresses less than Updated, so a loud vocal returns louder at the same Mix (about 1.8 dB on the synthetic phrase at Saturation 50). Match levels before judging. | By design |
| L-36 | EchoBoy, PluginDoctor, REAPER and FL Studio were not available: every comparison uses the measurements printed in the data pack. | Owner check |

## v0.2.0

| ID | Item | Status |
|---|---|---|
| L-20 | FL Studio and other DAWs on Windows were not run. CI covers the Windows build, tests, SDK validator and installer. On Windows the editor is opened and clicked through in CI at 100 % (Direct2D, SDK test host); other DPI scales and mixed monitors are unverified. | Owner check |
| L-21 | Nobody has judged the Updated voice by ear. Tuning used recorded speech set to a melody, synthetic drums, guitar and bass. EchoBoy, H-Delay and PluginDoctor were not available: no comparison with them is claimed. | Owner listening |
| L-22 | 0.1.0 can open a project saved by 0.2.0, but plays it with the old sound and drops the version if it saves again. | By design of 0.1.0 |
| L-23 | Changing the sound version is not a parameter, so host undo does not reverse it; the same menu entry does. | Open |
| L-24 | Resonance: IN FEEDBACK is milder on exactly tuned notes than on others (-10.9 dB against -2.8 dB in the pack's fixture), the price of a ring that cannot run away. | Open |
| L-26 | Updating from 0.1.0 with the published 0.2.0 setup leaves 14 unused 0.1.0 pictures (2 MB) in the bundle. Harmless; the installer source now removes them, from the next release on. | Next release |
| L-25 | Of the older entries below, L-05 (Resonance too loud), L-10 (whole-window repaint) and L-14 to L-16 (old face) are settled or replaced; the rest still apply. L-10's missing screen-reader names remain. | |

## v0.1.0

| ID | Item | Status |
|---|---|---|
| L-01 | Windows x64 is now built and checked in CI (GitHub `windows-2022` runner, VS 2022, run 50854813335, 2026-12-21): build, ctest 34/34, SDK validator 537/0 (extensive mode), moduleinfotool, portable zip, Inno installer test (silent install, installed module hash = built, Apps & Features DisplayVersion/InstallLocation/UninstallString, validator on the installed bundle, silent uninstall). **Still not done:** an FL Studio session, the editor drawn on Windows (Direct2D; no UI is opened in CI), and reference i5-11600K timing. | Partly resolved; FL Studio and editor-on-Windows pending. |
| L-02 | CPU figures come from a 2.1 GHz Xeon container with background noise; they are not certification numbers. | Pending on the reference machine (T18). |
| L-03 | Pitch output can diverge (≤ 0.035 peak in T15-B) when equivalent automation curves differ by ~1e−16 in normalized value (host block re-encoding); discrete peak/track decisions amplify ulp differences. Bit-identical curves are block-independent (T15-A residual 0). | Open. Candidate mitigations: hysteresis on peak/region decisions. |
| L-04 | Formant passes T13 on synthetic vowels (4/4 clips improved, level −1.5…−3.1 dB) but has not been confirmed on real vowels. | **Conditional**: owner material needed. |
| L-05 | Resonance on an in-tune sustained note rings ≈9 dB above the input (bounded by the 1.25 knee). | Owner listening decision. |
| L-06 | All listening renders use deterministic synthetic voice/drum stand-ins. No owner vocal, EchoBoy bounce or blind test exists. | T19 pending. |
| L-07 | ~~The 4 Audio mark and 4 UI KIT were not supplied.~~ Resolved: the kit (1.5.2) is followed and the 4 is the kit's own image, in the bar only. | Closed 2026-12-21. |
| L-08 | Full model vs 16× oracle differs by ≈ −60 dBr at 1 kHz, dominated by linear discretisation of the 55 µs memory pole (not aliasing; non-harmonic residual ≤ −75 dBr gate passes). | Accepted; reported in T04. |
| L-09 | On this 2.1 GHz Xeon, 48 kHz/512 p99: base 3.6 % (target 2 %), heaviest cartridge (Pitch) 8.3–8.8 % (target 8 %); 8 base + 2 Pitch aligned ≈ 42 % of one callback (allocation 32 %). Zero deadline misses in all runs, but the budgets are not shown to be met. | Measure on the i5-11600K before deciding; next optimisation candidates: record FIR symmetry folding, AVX2 dispatch at setup, skipping Pitch envelope work when Formant is 0. |
| L-10 | Editor: parameter changes repaint the whole 1200×560 view (animation and telemetry repaint only their regions); no OS accessibility (screen-reader) names are exported — the bar keeps the kit's accessible names in code (`barAccessibleName`) but VSTGUI exposes none; focus, keyboard control and value units are visible only. | Open. |
| L-11 | Editor rendering verified only on Linux/X11 (Xvfb + SDK editorhost). Windows GDI/D2D rendering, fractional DPI, FL Studio wrapper sizing and missed-frame/input-lag measurements under audio load are not done. | T18 pending. |
| L-12 | The SDK editorhost and any host that releases the module during process exit after the library's static destructors will crash in VSTGUI::exit (host shutdown ordering; reproduced with editorhost's error path). nnv_hosttest releases the module explicitly. | Watch for this in FL Studio scan/unload tests. |
| L-13 | ~~The editor does not follow 4 UI KIT 1.5.1.~~ Rebuilt to kit 1.5.2 (2026-12-21): kit face check PASS F1–F9 on all 10 face+plate combinations; bar + menu layout within 0.05 px of the kit reference on its 19 cases. What is still unverified: see L-14…L-17. | Closed; docs/ui_audit/4_UI_KIT_AUDIT.md §0. |
| L-14 | The kit's pixel comparison is reported, not judged: VSTGUI (cairo) vs Chromium differ by mean 0.9–7.6 /255 per case, mostly anti-aliasing at edges. Text shadows (1 px blur), the BYPASS LED glow and the sheet shadow are approximations drawn with offset copies, not true Gaussian blurs. | Look at docs/ui_audit/four_compare/*. |
| L-15 | Control behaviour is ported from the kit's reference (`reference/controls/index.html`) but the kit's 23-check `behaviour_test.js` runs against the browser page only; on the plug-in it was exercised by hand in the Xvfb captures (drag, Tab, typing, A/B, bypass, sizes). One capture moved 60 px and set Feedback to 22.6 % instead of 24 % — most likely the harness dropping a motion event; not yet confirmed. Ctrl+click and Shift in FL Studio are untested (as the kit itself notes). | Verify by hand in FL Studio on Windows. |
| L-16 | Favourites are toggled by clicking the star box before a preset's name; the kit's menu spec shows favourites but does not say how one is marked. Settings (window size) and ⋯ (reduced motion, preset folder, version) open small sheets in the menu's glass; the kit specifies neither. | Owner to confirm, or the kit to specify. |
| L-17 | The Windows copyright string uses the octal escape `\251` (© in code page 1252) in the version resource; it compiles on Windows (CI) but the file properties were not inspected. Preset folder opening uses ShellExecuteW on Windows (untested) and xdg-open on Linux. | With L-01. |
