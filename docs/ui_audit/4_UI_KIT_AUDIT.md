# NINAIVU editor vs 4 UI KIT — conformance audit

## 0. Resolution (2026-12-21, kit 1.5.2)

The owner answered the five questions in §H: 1 yes (preset system), 2 yes (BYPASS in the bar only), 3 wear level 0,
4 "exactly as the kit instructs" (render pipeline), 5 yes (NINAIVU added to the kit's metadata, kit 1.5.2).
The editor was rebuilt. What was run, on Linux (Xvfb + SDK editorhost, VSTGUI cairo; **not Windows, not FL Studio**):

| Check | Result | Evidence |
|---|---|---|
| Kit light panel (`tools/light_panel/run.sh`) | PASS, every swatch ΔE 0.00 | rig L1 via the kit's `scene_lib` + `render_rig` |
| Kit `face_check.py` on the rendered face + each of the 5 plates, single and dual | **PASS F1–F9, 10/10** | `face_check_v2/` |
| Bar + menu layout vs the kit's browser reference, 19 cases (`ui/four_compare.py`, kit compare rules) | **PASS**, worst item 0.05 px (tolerance 1 px), fits and row counts agree | `four_compare.txt`, `four_compare/` |
| Pixel difference vs the reference (reported, not judged, as in the kit) | mean 0.9–7.6 /255 | same |
| Real editor captures: bar, menu (click, arrows, Return), Save as, user preset, A/B, BYPASS, settings sizes 100/125/150 %, ⋯, focus rings, drag, cartridge exchange | as expected, see L-15 for one drag reading | `evidence/current/ui_kit/` |
| Engine tests, VST3 validator, host test | 34/34, 537/0, 18/18 pass | — |

Remaining open items are in docs/LIMITATIONS.md L-14…L-17 and L-01/L-11 (Windows, FL Studio).
The sections below are the original audit of the old editor, kept as written.

- **Kit:** R4N-WAV/4-UI-KIT, version **1.5.1**, commit `9bc5cc37a2886612ed10b9a6ea1c7f8dfdff5953` (read-only clone).
- **Audited:** NINAIVU editor at commit `ffc1f64` (`plugin/source/faceplate.cpp`, `editor.cpp`, `format.cpp`, `entry.cpp`, `version.h`).
- **How:** every kit rule file, token file and the decision log were read. The face was checked with the kit's own
  `tools/face_check.py` on the Linux capture `ninaivu_face_current.png`, using an honest face description
  (`ninaivu_face_current.json`: boxes from the code, fonts as actually used, text declared as overlay).
  Raw output: `face_check_current.txt`. Control behaviour was audited against the code, not run in FL Studio.
- **Not tested:** Windows, FL Studio, host scaling at 125/150/200 %.

## Verdict

**The editor does not follow the kit.** It was built from the NINAIVU master prompt's own §13 faceplate
proposal, without the kit. The kit's face check fails on F5–F9 (5 of 9). Structurally, the whole shared frame
(top bar, preset menu, rendered face) is missing.

`face_check.py` result: F1 ok (bar-zone contrast 13.7:1, light ink), F2 ok, F3 ok, F4 ok (1200 × 560),
**F5 FAIL** (typography), **F6 FAIL** (print rule), **F7 FAIL** (render declarations),
**F8 FAIL** (clipping into the bar zone), **F9 FAIL** (proportion).
F1–F3 pass only because the case frame happens to be uniform in the top 40 px. The face was not designed for the bar.

## A. Shared frame (family rules: must change)

| # | Rule (kit file) | NINAIVU today | Gap |
|---|---|---|---|
| A1 | **Top bar "Silkscreen"** in every plugin, identical: smoked glass, 4 + name, ◀ ▶ preset, save, revert, A/B, Copy/Paste, settings, ⋯, BYPASS (TOP_BAR_SPEC §1–§8, tokens v1.4.0) | No bar | Must be built. NINAIVU is VSTGUI, so `four_ui` (JUCE-only) cannot be used: needs a VSTGUI port from `generated/TopBarTokens.h`, checked against `reference/juce_compare/cases.json` (same situation as Cry). |
| A2 | **Preset menu "Browser sheet"** (PRESET_MENU_SPEC) | No preset system at all | NINAIVU has no factory/user presets, save/rename/delete, A/B slots or copy/paste. The bar requires all of them, so a preset system is a new capability, not just UI. |
| A3 | **The 4 only in the top bar, never on the face** (BRAND B8); never redrawn or replaced by a glyph (B2) | A drawn rounded square with a font "4" glyph and "STAND-IN MARK", stamped on the face header | Remove from the face. In the bar use `assets/brand/4_white.png` (light ink; the plate is dark). |
| A4 | **Bar zone clear and the plate reaches the top** (TOP_BAR §6, P5): nothing in the top 40 px | Header wordmark, mark, version, scale and MOTION keys sit at y = 32–92; enamel case edge and screws at the top | Move face content below 40 px. Screws and the wordmark go below the bar zone. Re-measure F1 through the glass. |
| A5 | **BYPASS lives in the bar** (P6, *proposed*); host bypass is the bar key | BYPASS key on the face | Remove once the bar exists. P6 is only proposed, so ask the owner first. |
| A6 | **Fonts ship with the plugin, never a system font** (P8, TOP_BAR §4, PANEL_TYPOGRAPHY §6) | Liberation Sans (Linux) / Segoe UI (Windows), all system fonts | Embed Archivo (Expanded/normal/Narrow, 500–700) and IBM Plex Mono (OFL; `tools/fetch_fonts.sh`). |

## B. Face rendering and print (RENDERING_GUIDE, PANEL_TYPOGRAPHY: must change)

| # | Rule | NINAIVU today | Gap |
|---|---|---|---|
| B1 | **Face is rendered** in the 4 Studio rig L1: orthographic, key upper left 45°, measured exposure, one tone curve; the pipeline must pass the light test panel (§1–§3, §9) | Live VSTGUI vector drawing, ad hoc gradients | Needs a render pipeline (Blender 4.2 scene per `tools/light_panel/blender_panel.py`, or the height-field renderer), passing `run.sh` / `blender_run.sh`, delivered at 1× and 2×. |
| B2 | **All face text is print in the render**; changing print via D + S print-response maps; displays emissive behind glass (§7) | Every label, legend and key text is typed on top at run time (F6 fails on all 24) | Static labels baked into the render. Changing legends (key on-states, plate names during the exchange) through the D/S maps. Readouts and the timing window as displays behind glass. |
| B3 | **Panel typography**: Archivo Expanded; control label 600/11.5 px/0.12 em, switch label 600/11.5, section heading 700/13 with rules, range/note 500/9.5; min 9.5 px; width ladder only (§3–§4) | Liberation Sans 700 at 13–15 px; "STAND-IN MARK" at 7 px; no tracking; no range labels | Re-letter to the roles. Use the ladder for long labels (SATURATION, RESONANCE) instead of resizing. |
| B4 | **Wear level declared** (0/1/2) (§5, F7) | None | Owner/product choice; declare it in the face description. |
| B5 | **Lamps** in one amber family (#FFB341, spill 2.2/7 mm); live parts follow the light: highlights upper left, 1 px shadow lower right (§6, §8) | Key lamps take cartridge accents (petrol, sage …) and red for bypass; knob shadow is 3 px blurred | Lamps amber. Cartridge accents can stay as plate paint, not as light. Live pointer and arc shadows to 1 px. |
| B6 | **Units in real spelling, true minus** (PANEL_TYPOGRAPHY §3) | Hyphen-minus in "−2 st", "+0.00 ms"; "Off" | Use U+2212 in print and readouts. |

## C. Face layout (LAYOUT_SPEC, face_check F8/F9: must change)

- **F8:** the mark and the wordmark reach into the bar zone.
- **F9 grid:** almost every box is off the 1 mm (4 px) grid. The §13 coordinates (e.g. 371, 194, 106, 437, 812) are not multiples of 4.
- **F9 size steps:** controls cluster at 52/56/66/70/76/78/86/98/112/118 px. Many pairs sit within 1.2× of each other (Time 118 vs Feedback/Mix 112; tone row 76 vs plate knobs 86; FREE 70 vs keys 66/78). The kit wants a short series of clearly different sizes tied to importance, with Time as the single main control (P2).
- **F9 rhythm:** gaps of 4/8/16 px plus irregular ones; top space vs bottom margin out of balance.
- **Weight:** the delay panel (left 57 %) and slot (right 37 %) are not balanced around the centre. That may be deliberate, but then it needs a stated reason.
- **Readouts:** free per product (READOUT_SPEC). The current amber-on-dark windows match study R1 in spirit, but must use IBM Plex Mono (shipped), not a system font, and must fit their 11-character worst case.

## D. Control behaviour (CONTROL_BEHAVIOUR_SPEC v1.0.1, `generated/ControlTokens.h`)

| Rule | Kit | NINAIVU | Status |
|---|---|---|---|
| Drag distance | 250 px full range, **up or right** increases | 180 px, vertical only | ✗ |
| Shift fine | ×0.1 | ×0.1 | ✓ |
| Reset | double-click **and Ctrl+click** | double-click only | ✗ |
| Wheel | 1 %/notch, Shift 0.1 % | 1 %/notch, Shift 0.1 % | ✓ |
| Wheel gesture | one automation gesture per burst (400 ms idle) | begin/perform/end per notch | ✗ |
| Right-click | host parameter menu, always | not handled (no `IComponentHandler3` context menu) | ✗ |
| Bipolar detent | 6 px at default, Shift skips | none (Nudge, Grain Pitch, Pitch Shift/Fine are bipolar) | ✗ |
| Stepped controls | click next / Shift+click previous; drag 24 px per step; wheel one step | stepped knobs (Division, Shift) use the 180 px continuous drag quantised | ✗ |
| Keys | arrows ±1 % (Shift 0.1 %), **PgUp/PgDn ±10 %**, Home/**Delete/Backspace** default | arrows and Home only | ✗ (partial) |
| Typed entry | Return or double-click readout; Return/click-outside accepts; Esc cancels; unit optional; **`k` = ×1000**; clamp | all except a bare `2k` (only "kHz" multiplies) | ✗ (one case) |
| Focus ring | bar's outline: a second outline 2 px outside, ink at 70 % | amber circle 11 px outside | ✗ |
| Tab order | top bar first, then the face left-to-right, top-to-bottom | face only, in creation order | ✗ |
| Pointer | visible while dragging, no warping | ✓ | ✓ |

The kit's behaviour test (`reference/controls/behaviour_test.js`) is browser-only; NINAIVU needs its own port and test.

## E. Metadata (products/METADATA.md, tokens/brand.json)

| Item | Kit | NINAIVU | Status |
|---|---|---|---|
| Vendor | "4 Audio" | "4 Audio" | ✓ |
| Product in `plugin_metadata.json` | every plugin listed (code, categories, FL type) | **not listed** (the kit knows 10 products, not NINAIVU) | needs a kit entry (a kit change, owner's call) |
| VST3 category | official list | `Fx\|Delay` | ✓ plausible; not yet generated/checked by `gen_metadata.py` |
| Copyright | "© 4 Audio" | "(c) 2026 4 Audio" | ✗ minor |
| Bundle ID / paths | `com.fouraudio.*`, `Documents/4 Audio/{product}/Presets` | none (no presets) | open |

## F. Where the NINAIVU master prompt (§13) and the kit disagree

The master prompt itself says "Use the owner's mark and available 4 UI KIT". Under P1, product-specific choices (layout,
plate colour, controls, wordmark, cartridge accents and motifs, the animated exchange) stay NINAIVU's. Family rules override §13 where they collide:

| §13 proposal | Kit rule that wins |
|---|---|
| Header with "owner 4 at left" | B8: the 4 is in the top bar only |
| "Use 4 UI KIT typography if present, otherwise a licensed condensed sans" | Kit present → Archivo Expanded |
| Live vector rendering, "VST3EditorDelegate custom views, cached static material layers" | Rendered face + print-response maps |
| Header with version / scale access | The bar's settings key or ⋯ menu; the face's top 40 px stays clear |
| 1200 × 560 window, fixed aspect, 900…2100 wide | Compatible (≥ 460 wide; one-row bar from 842 px) |

## G. What can stay

The plate exchange concept and motion timeline, the five accents and motifs (as plate paint), the dark plate (ink
choice measured: light), the fixed delay panel, the window size range and readouts as a product choice.

## H. Owner decisions needed before conformance work

1. **Preset system scope.** The bar needs presets, A/B and copy/paste; NINAIVU v0.1.0 deferred a style library. Build a minimal one (factory + user, NNV1 chunks) so the bar works?
2. **P6** (proposed): remove BYPASS from the face, so it lives in the bar only?
3. **Wear level** 0, 1 or 2 for NINAIVU.
4. **Render pipeline:** Blender 4.2 scene (as Cry) or the height-field renderer (as Anbu)?
5. **Kit entry:** may `products/plugin_metadata.json` and `PRODUCT_NOTES.md` in the kit gain a NINAIVU row (a kit change)?
