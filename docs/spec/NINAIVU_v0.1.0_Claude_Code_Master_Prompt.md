# NINAIVU · Claude Code Master Prompt

**4 Audio / நினைவு / v0.1.0 / Windows x64 / VST3 effect**

You are the implementation lead for NINAIVU. Work in the actual target repository. Implement, compile, debug, measure, optimize and package this plug-in. The owner has approved the product brief. This is authorization to begin the engineering sequence. Do not spend the first response asking the owner to repeat discovery.

Read this document and the **entire [Engineering and DSP Data Pack](NINAIVU_v0.1.0_Engineering_and_DSP_Data_Pack.md)** before editing. Read all 18 sections, embedded Python fixtures, test IDs and bibliography. Check that both files identify v0.1.0. If the companion file is missing or truncated, locate it in the supplied project materials before requesting it. Do not invent the missing specification.

## 1. The product

The first job is a short vocal double with a beautiful studio tape color. The producer normally reaches for EchoBoy Studio Tape. They value immediate controls, the tone at low drive and the ability to hone timing by ear for each take. Timeless 3 is a creative reference. Build an original instrument with one tape sound and five distinct ways to transform an echo. The left side must remain usable when the right side is switched off.

The example screenshot shows 1/32 at 120.0 BPM. The owner remembers a 140 BPM session. Preserve both 62.50 ms and 53.57 ms examples. No exact drive value, host synchronization or proprietary design can be recovered from that screenshot. Do not make either time a universal preset. Hear the slap with drums and in isolation. Preserve dry articulation, especially on melodic rap and R&B. The owner decides whether the color is ready.

## 2. Decision hierarchy

**Mandatory product behavior**

- Build and objectively validate an independent custom C++20 engine before full VST3 integration. No substituting a stock tape, delay, saturation, pitch, grain or reverb processor. Only supporting infrastructure and mathematical primitives may be dependencies.
- One distinctive tape voice, including at minimum Saturation. Subtle embedded wow and flutter. All intentional delay-time gestures cause tape-style bends. Do not add a pitch-preserving switch. Pitch inside Grain, the dedicated Pitch cartridge and transport bends have different jobs.
- Single, Dual, Ping Pong. Free and Sync with signed Nudge in sync. Feedback, Saturation, Low Cut, High Cut, Width, Ducking, Mix. Preserve dry, wet-only send use and zero added dry latency. No style chooser, separate Motion control or modulation pages.
- One active creative slot, shared Amount, On/Off, POST and LOOP. Maintain independent bank values. Include Ripple, Resonance, Fold, Grain and Pitch. Temporal folding must contain backward motion at full depth. Resonance must produce tuned ringing. No additional stacked rack.
- Five interchangeable vintage cartridges with animated physical exchange. The delay panel stays fixed. Each cartridge has a recognizable faceplate, accent and motif. Keep controls legible, keyboard accessible and resizable. Visual changes cannot drive DSP state.
- Host project recall, stable IDs, deterministic renders on equivalent timelines, variable block processing, bounded feedback, safe automation, no audio-thread allocation, FL Studio verification, Windows x64 versioned release and honest evidence.

**Specified baseline**

Implement the pack's graph, equations, parameter registry, initial ranges, phase order and tests. Use the native Steinberg SDK and VSTGUI route for a new project. For an existing repository reuse its build conventions if they satisfy every contract. Preserve released identities. Prefer a proven equivalent optimization only after checking the reference. Retain a scalar path in tests. Document the before/after result, rationale and affected tests when changing the baseline.

**Experiments and owner decisions**

Color coefficients, defaults, CPU budgets and the proposed materials are initial selections. Calibrate them against evidence. Formant is conditional on §10 and T13. Preserve the control ID even if qualification is unresolved. Do not represent a failed Formant test as finished. Resolve recoverable problems in code. Ask the owner only for a real change in capability, workflow, supported platform, audible intent or a required missing asset. State the practical effect and your recommended resolution. Continue unaffected work. Do not expand scope to hide a weak base sound.

## 3. Working rules

1. Inspect local repository instructions, uncommitted changes, tags, targets, dependency versions, prior build outputs, shared styles and assets. Keep unrelated work intact. Use an isolated build directory. Avoid modifying other plug-ins, global VST locations, signed artifacts or shared UI libraries without explicit scope. Preserve any owner-provided visual/audio sources.
2. Create a living requirement checklist based on §16. Each row needs requirement, module, test, pass condition, observed result, evidence path, revision and status. Use pending, implemented, verified, failed or blocked. A screenshot cannot verify DSP and an executable cannot verify taste.
3. Keep a decision log and an artifact manifest. Include deterministic seeds, compiler and flags, OS, actual CPU, DAW version, SDK commit, buffer distribution, channel layout, quality mode, revision, asset provenance and usage rights. Document any divergence from reference code and re-run affected tests.
4. Use the embedded research fixtures as control experiments. They validate isolated concepts. They are not finished plug-in outputs or production dependencies. Build separate C++ tests exercising the actual implementation. Never use pre-rendered audio to simulate the engine. Keep the source of measurements visible.
5. Keep implementation independent of editor creation, host block boundaries and installation paths. No unbounded work, locks, disk access or cross-thread lifetime hazards in process. No automatic quality reduction during playback. Preserve the approved sound while optimizing.
6. If Windows hardware, a commercial reference or FL Studio is unavailable, do every portable build and test possible, supply reproducible remaining commands or steps, and identify exactly which gates are blocked. Do not claim a Linux harness validated a Windows binary. Do not fabricate measurements or preference.

## 4. Mandatory implementation sequence

Proceed through dependencies in order. An early technical spike may validate an uncertainty. Keep a spike isolated from production integration. The complete plug-in must be built around the qualified engine.

### Phase 0 — Inspect and prepare

**Depends on** both complete documents. **Read** §§01–03, 11–16, 18.

Inventory the repository and compatible tooling. Establish machine-readable registry and checklist skeletons, CTest, headless render and benchmark targets. Capture a clean baseline of any existing work. For a blank project create the core-only build first. Choose a deterministic fixture location and a test report layout.

**Exit evidence** includes the inventory, selected dependency versions, clean core configure, an executable smoke test and an explicit plan for missing assets. No VST3 dependency in the core build.

### Phase 1 — Establish numerical references

**Depends on** Phase 0. **Read** §§04–10, 15, 17.

Reproduce the five fenced Python programs separately with NumPy and SciPy. Record the environment and compare to §17. Derive expected timing, return levels, finite bounds and mode frequencies independently. Implement a small C++ double-precision oracle where necessary. Exercise the 140/120 examples, the Pitch floor, Fold's negative region, the 4× oversampling check and impulse identity before trusting production code.

**Exit evidence** includes machine-readable results and explanations for significant discrepancies. A single-tone Pitch success is insufficient for the whole cartridge. Fix equation or indexing errors here before adding features.

### Phase 2 — Build custom primitives

**Depends on** Phase 1. **Read** §§03–06, 08–11, 15.

Build double phase/time math, normalized parameter curves, smoothers, deterministic PRNG, causal stereo history, fractional readers, FIR polyphases, complex modal update, playback filters, drift and transport, linked detectors, allpass cells, FFT adapter and window overlap. Test wrap boundaries, cold history, invalid input, 1-frame and zero-frame calls. Test FFT scale and impulse alignment independently. Provide a diagnostic-only option to isolate linear, motion-off, memoryless and full paths. Never expose internal bench controls as product features.

**Exit evidence** includes primitive unit tests, memory bounds and applicable T01–04, T07, T09–12 results. No dependence on GUI, SDK or host transport objects.

### Phase 3 — Assemble the standalone engine

**Depends on** Phase 2. **Read** §§02–11, 15–17.

1. Implement the normal head and record/playback loop. Make the standalone tool render an impulse, tone and a user-selected WAV with exact event and tempo schedules. Expose dry, normal read, creative return and final output as optional harness traces. Verify that Mix zero copies dry and a single colored repeat is convincing before adding the cartridge code.
2. Add mode routing, Width, Ducking, return protection, safety instrumentation and state reset. Test quiet words after strong transients, stereo collapse and long silences. Preserve matched dry and wet timing in the reference slap renders.
3. Add Ripple and Resonance, then Fold and Grain. Commit evidence for each separately. Use the pack's exact control IDs, per-cartridge settings and envelopes. Reject unstable returns even when ordinary presets sound fine.
4. Implement Pitch with the earlier read, independent filtering, phase-region continuity, scheduled overlap and bounded Formant. Validate `−2 → −4 → −6` semitone LOOP against constant −2 POST. At ordinary slap times the pitch work must fit inside the nominal delay. Mark the floor at shorter times. Never shift dry to cover a missed deadline.
5. Add exchange, warm-up, bypass and recall transitions. Test repeated target changes with the editor absent. Render all five on the same phrase and at least one percussive input.

**Exit evidence** includes a working standalone renderer, full registry, automated T01–16 results, test WAVs, graphs and known limitations. A staged blind listening set can remain pending owner evaluation. Mark every missing real reference.

### Phase 4 — Qualify and optimize the engine

**Depends on** Phase 3. **Read** §§06, 09–11, 14–17.

Run precision, alias, stability, pitch, overlap, extreme automation, memory and repeatability tests. Include the high-feedback silence test and timing across changing blocks. Profile on suitable machines. Measure before and after improvements, including the worst hop alignment. Retain optimized code only when it passes scalar regression, audible checks and the required precision. Compare offline processing where justified. Output a standalone gate report and checklist.

**Engine acceptance gate.** Do not begin full plug-in integration until the engine builds and renders without the SDK, passes applicable objective T01–16 checks and the standalone stability, memory and performance checks of T18 on the available test platform. Resolve critical failures before proceeding. Explicitly classify outstanding host-specific, designated hardware and owner tests as pending. A conditional feature conflict requires a documented decision. No unresolved severe defect can be called a pass.

### Phase 5 — Integrate VST3

**Depends on** accepted Phase 4. **Read** §§02–04, 10–12, 14–16, 18.

Use permanent processor/controller IDs and stable decimal ParamIDs. Translate queue offsets and tempo validity, implement layouts, silence, reset, latency, tails, state and bypass. Test malformed chunks, restored inactive controls and deterministic playback. Ensure zero- and variable-size buffers work without forcing fixed buffering. Run SDK validator. Compare host and harness output with equivalent events. Keep all signal processing in the tested core.

**Exit evidence** includes a loadable development bundle, validator log, parameter map, state fixtures and documented host results or concrete host dependency blockers. Resolve integration regressions before visual polish.

### Phase 6 — Implement the cartridge interface

**Depends on** the integrated parameter API. **Read** §§01, 03, 10–13, 15.

Use the owner’s mark and available 4 UI KIT, with precise custom rendering for unsupported elements. Follow the dimensions and material proposals, establish a reusable static chassis and moving cartridge view. Implement focus, drag, typing, inactive states, accurate values, animated exchange, scale and reduced motion. Verify that the display follows host automation correctly even if a new selection interrupts animation. No generic framework defaults in the finished UI. Report unavailable assets and any temporary mark.

**Exit evidence** includes labeled captures of every cartridge, Dual and Ping Pong, resizing, disabled and pitch-limited states and an exchange recording. Compare to the reference inventory and correct discrepancies. A static picture overlay does not count as an interactive editor.

### Phase 7 — Validate the complete product

**Depends on** Phases 5 and 6. **Read** §§12–17.

Re-run core regression plus host T17, T18 and listening T19. Include scan, routing, send, bypass, automation clips, project save/reopen, transport, long export, different rates, aligned multiple instances, UI stress, smart disable and tail reporting. Validate both fresh and upgraded state if an earlier build exists. Confirm that opening the UI does not alter the render. Run blind comparisons on authorized material, separately evaluating default slap and creative throws. Investigate owner concerns at matched level.

**Exit evidence** includes a signed-off checklist for tests actually run, raw measurements, host and UI evidence, pending owner items and the disposition of every defect. Fix regressions at their source.

### Phase 8 — Deliver v0.1.0

**Depends on** completed applicable product validation. **Read** §§12, 14–16.

Build from the recorded revision in a clean Release directory. Stage the entire **NINAIVU.vst3** bundle. Preserve installation name for project recall. Version the containing archive **4_Audio_NINAIVU_v0.1.0_Windows_x64.zip** and any existing installer workflow. Verify the plugin metadata, Windows file version, displayed version and archive name agree. Extract into a clean test location, run validation against that exact bundle, and record the artifact fingerprint, size, timestamp and commit. Never package just the inner module. Do not publish externally.

Include reproducible build and installation instructions, dependency notices, tested system matrix, timing and CPU report, parameter table, reference and screenshot inventory, change log, limitations and owner listening guide. If the target cannot be built here, deliver the verified source and accurate blocker report without labeling it a Windows release.

## 5. Required completion report

Report the actual status of the engine, VST3, UI and packaged build separately. List build commands and artifact paths. Include a concise table with test ID, expected condition, measured result, environment, evidence and verdict. Highlight the worst observed callback, every deadline miss, unresolved audible artifacts, timing floors, Formant status, unknown reference settings and any missing owner asset. Include rejected approaches that materially affected the sound. Never say “better than EchoBoy” on the basis of a graph.

Finish with an owner evaluation sequence that takes only a few minutes. Start at 140 BPM 1/32, tune Nudge, switch to 120, test a single low-drive echo, turn up drive, fold Width to mono, speak through Ducking and send one phrase into each cartridge. Compare Pitch POST and LOOP on an isolated throw. Ask for the phrase, tempo and setting that failed if any. Keep the full session available for later revision.

**Definition of completion.** The agreed controls work, the five cartridges sound and behave distinctly, every mandatory objective gate passes, the delivered binary is the tested one, all outstanding owner judgments are labeled and no unverified assumption is disguised as a result. Do not call the sound owner-approved until the owner has heard it.

