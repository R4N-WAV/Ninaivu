# NINAIVU (நினைவு), 4 Audio tape delay, v0.3.0 (private audition build; the released version is 0.2.0)

A tape slap and echo with one tape voice and five interchangeable cartridges: Ripple, Resonance, Fold, Grain, Pitch.
VST3 for Windows x64. Released through the 4 Audio Launcher (product `r4n.ninaivu`).

| Layer | Where | State |
|---|---|---|
| Engine | `engine/` | C++20, no SDK. 93 tests on Linux and Windows CI, clean under ASan and UBSan |
| VST3 adapter and editor | `plugin/` | SDK validator 537/0; host output identical to the engine on all three sounds |
| Face | `ui/studio/` | One Blender scene in 4 UI KIT rig L1, split into the layers the plug-in moves |
| Not verified | | FL Studio, Windows display scaling, listening by the owner (docs/LIMITATIONS.md) |

Start with `docs/reports/V0.3.0_REPORT.md`, `docs/BUILD.md`, `docs/DECISIONS.md` and `docs/OWNER_GUIDE.md`.

Layout: `tests/` C++ tests and fixtures, `tools/` render, bench, host test, tuning bench and captures, `presets/`,
`packaging/` installer, `research/` Python references, `evidence/` measured results.
