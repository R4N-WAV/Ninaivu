# NINAIVU (நினைவு) — 4 Audio tape delay, v0.1.0 (development)

A studio tape slap/echo with one tape voice and five interchangeable creative cartridges
(Ripple, Resonance, Fold, Grain, Pitch). Spec: `docs/spec/`.

| Layer | Status |
|---|---|
| Standalone engine (`engine/`) | Implemented; 32/32 automated tests pass (T01–T16 + primitives + system), ASan/UBSan clean |
| VST3 (`plugin/`) | Linux development bundle built; SDK validator 537/537; host output bit-identical to the engine harness |
| Editor | VSTGUI faceplate with animated cartridge exchange; captured headless on Linux. **Does not follow 4 UI KIT 1.5.1** (docs/ui_audit/4_UI_KIT_AUDIT.md) |
| Windows x64 / FL Studio / release zip | **Not built or tested** (no Windows machine here) |
| Owner listening | **Pending** |

Start with `docs/BUILD.md`, `docs/reports/ENGINE_GATE.md`, `docs/CHECKLIST.md`, `docs/LIMITATIONS.md`,
`docs/DECISIONS.md` and `docs/OWNER_GUIDE.md`.

Layout: `engine/` DSP core (no SDK), `tests/` C++ tests and fixtures, `tools/` render/bench/host test
and scripts, `plugin/` VST3 adapter and editor, `research/` Python reference fixtures, `evidence/`
measured results, `docs/` reports.
