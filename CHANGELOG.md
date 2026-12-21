# Changelog

## 0.1.0 (published 2026-12-21, GitHub release v0.1.0, R4N launcher r4n.ninaivu)

- Standalone C++20 engine: studio tape voice (4× record circuit with two-timescale memory), bounded
  retiming transport with embedded drift, 48-tap speed-aware reads, Single/Dual/Ping Pong, Free/Sync +
  Nudge, protected feedback with POST/LOOP, Width, Ducking, Mix, bypass, quarantine and tail safety.
- Cartridges: Ripple, Resonance, Fold, Grain, Pitch (stereo-linked phase vocoder with deadline-sliced
  jobs and Formant), one sounding slot with exchange, independent banks.
- VST3 adapter (Linux development bundle validated with the SDK validator), NNV1 state.
- Editor on 4 UI KIT 1.5.2: rendered face (rig L1, wear 0), the 4 top bar and preset menu, kit control
  behaviour; animated cartridge exchange.
- Presets: 15 factory presets in 3 banks, user presets, favourites, A/B, copy/paste.
- Windows x64: built, tested (ctest, validator 537/0) and packaged with an Inno installer in CI (installer test
  passed). Published from commit 9f75949 as buildId r4n.ninaivu@0.1.0+9f7594963e56.8f5cc360490e.
- Not yet: an FL Studio session, the editor seen on Windows, owner listening (docs/LIMITATIONS.md).
