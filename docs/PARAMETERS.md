# Parameter table (registry version 1, generated from engine/include/ninaivu/params.hpp)

IDs are permanent decimal VST3 ParamIDs. All parameters are automatable and persisted (NNV1 chunk).

|ID|Host name|Domain|Range|Initial|Unit|Smoothing|
|---:|---|---|---|---|---|---|
|1|Bypass|B|off/on|off||— (discrete / §04 law)|
|10|Mode|E|Single, Dual, Ping Pong|Single||— (discrete / §04 law)|
|11|Time source|E|Free, Sync|Sync||— (discrete / §04 law)|
|12|Time L|G|5 … 4000|55|ms|— (discrete / §04 law)|
|13|Time R|G|5 … 4000|82|ms|— (discrete / §04 law)|
|14|Division L|E|1/64T … 1/1D (21)|1/32||— (discrete / §04 law)|
|15|Division R|E|1/64T … 1/1D (21)|1/16||— (discrete / §04 law)|
|16|Nudge|C|-25 … 25|0|ms|— (discrete / §04 law)|
|17|Feedback|C|0 … 94|0|%|5 ms|
|18|Saturation|C|0 … 100|12|%|12 ms|
|19|Low Cut|G|20 … 1500|85|Hz|12 ms|
|20|High Cut|G|1800 … 20000|11500|Hz|12 ms|
|21|Width|C|0 … 100|0|%|12 ms|
|22|Ducking|C|0 … 100|0|%|12 ms|
|23|Mix|C|0 … 100|16|%|5 ms|
|30|Processor On|B|off/on|off||— (discrete / §04 law)|
|31|Cartridge|E|Ripple, Resonance, Fold, Grain, Pitch|Ripple||— (discrete / §04 law)|
|32|Amount|C|0 … 100|35|%|5 ms|
|33|Route|E|POST, LOOP|POST||— (discrete / §04 law)|
|100|Ripple Radius|G|12 … 480|110|ms|20 ms|
|101|Ripple Density|C|0 … 100|42|%|20 ms|
|102|Ripple Damping|C|0 … 100|55|%|20 ms|
|110|Resonance Tune|C|36 … 81|57||20 ms|
|111|Resonance Decay|G|0.12 … 4|1|s|20 ms|
|112|Resonance Material|C|0 … 100|35|%|20 ms|
|120|Fold Depth|C|0 … 100|85|%|20 ms|
|121|Fold Scale|G|20 … 500|145|ms|20 ms|
|122|Fold Symmetry|C|0 … 100|50|%|20 ms|
|130|Grain Size|G|12 … 160|64|ms|20 ms|
|131|Grain Scatter|C|0 … 100|38|%|20 ms|
|132|Grain Pitch|C|-12 … 12|0|st|20 ms|
|140|Pitch Shift|I|-12 … 12|-2|st|20 ms|
|141|Pitch Fine|C|-100 … 100|0|ct|20 ms|
|142|Pitch Formant|C|0 … 100|50|%|20 ms|

Division order: 1/64, 1/32, 1/16, 1/8, 1/4, 1/2, 1/1, each triplet / straight / dotted (index 4 = 1/32, 7 = 1/16). Sync time = clamp(240000·k/(d·BPM) + Nudge, 5, 4000) ms. Geometric controls are smoothed in log units, pitch in semitones.

## Settings that are not parameters (v0.4.0, sound 3 only)

Written into the same chunk after the sound record, never exposed to the host. Missing: neutral. Anything outside the range: the whole chunk is refused.

|Record|Setting|Range|Neutral|
|---|---|---|---|
|4E4E5603|Split, R minus L|0 … 25 ms|0|
|4E4E5604|Wet level|-6 … 0 dB|0|
|4E4E5605|Mix law|0 linear, 1 cos/sin|0|
|4E4E5606|Grain movement|0 off, 1 on|0|
