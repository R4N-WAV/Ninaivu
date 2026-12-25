# Changelog

## 0.4.0 (GitHub release v0.4.0, 4 Audio Launcher r4n.ninaivu)

- Published 2026-12-25 from commit 0a0b507 as buildId r4n.ninaivu@0.4.0+0a0b50744f37.c301b527f039 (workflow run
  51774122945). In the signed launcher catalog since sequence 33.
- The first echo can open around the voice: L early, R late by up to 25 ms, on the audible echo only. The return stays centred, so every repeat keeps the same distance. ⋯ > *Space*.
- A second Mix law that keeps the voice up, and a separate wet level.
- Grain: held notes no longer dip. Its new optional movement balances pairs of grains between the ears.
- Seven presets in a new bank, *Vocal Space*. Init and all older presets are unchanged.
- Right-click a knob to type its value. Shift+right-click opens the host's menu. Entry is strict and never rounds what you did not change.
- The panel is 16 px lower with the same parts.
- Sound record 3 in the project state (internal name Space). 0.3.0 refuses such a project (see the release notes for the way back).
- The 0.3 sound is pinned byte for byte by a test.

## 0.3.0 (GitHub release v0.3.0, 4 Audio Launcher r4n.ninaivu)

- Published 2026-12-24 from commit a73dc9f as buildId r4n.ninaivu@0.3.0+a73dc9f39571.81df09cf8c7a (workflow run
  51628975735). In the signed launcher catalog since sequence 29.
- The tape engine is rebuilt and is now the Ninaivu sound: new instances and all factory presets use it. Saved projects and
  user presets keep the sound they were made with; *Use new sound (0.3)* in the ⋯ menu moves one over, or back.
- Record curve: clean until a phrase gets loud, then two gentle knees; highs reach it first. 16x oversampled with the
  same 64-sample round trip, no level detector, no memory.
- Repeats: gain and tone of the return refitted, so later echoes step back evenly and keep their air.
- Sound record 2 in the project state (internal name Studio). 0.2.0 refuses such a project, 0.1.0 plays it with its own old sound (see the
  release notes for the way back).
- The Updated voice is now pinned byte for byte to 0.2.0 by a test; the engine suite runs on all three sounds (93 cases).
- CI: update from 0.1.0 and 0.2.0, roll back to 0.2.0, update again.

## 0.2.0 (published 2026-12-23, GitHub release v0.2.0, 4 Audio Launcher r4n.ninaivu)

- Published from commit 03bb2ce as buildId r4n.ninaivu@0.2.0+03bb2ce4d08c.44edbbe7807c. In the signed launcher catalog
  since sequence 26.
- Two sound versions: saved 0.1.0 projects keep their voice bit for bit; new instances and factory presets use the
  Updated voice. Stored in the component state, carried by presets, A/B, paste and Revert, switchable in the ⋯ menu.
- Updated voice: Saturation spread over the whole control, Amount law with blend make-up, a loudness trim per cartridge
  that stays out of the feedback path, Resonance held to its input and timed by Decay, wider Grain scatter.
- New editor ("Matchbox", owner's selection): pistachio panel, cream pointer knobs, five Silk cartridges that slide in
  behind a lock bar, a glass note meter for Tune, printed scales in place of value screens, detented note values with
  T / straight / D, OUTPUT ONLY / IN FEEDBACK, transient value tags with help, dot-echo logo.
- 7 presets added (Cartridge Tour). The 15 existing ones keep their settings.
- 7 new tests; the engine suite also runs on the 0.1.0 voice (64 cases in all).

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
