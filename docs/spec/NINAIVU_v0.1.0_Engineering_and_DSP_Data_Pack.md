# NINAIVU · Engineering and DSP Data Pack

**4 Audio / நினைவு / v0.1.0 / Windows x64 VST3 effect**  
Technical counterpart to [Claude Code Master Prompt](NINAIVU_v0.1.0_Claude_Code_Master_Prompt.md). The product brief is approved. This document specifies a build and the evidence needed to accept it. It contains isolated numerical experiments, no measurements of a finished plug-in.

## Contents

- [01. Product contract and evidence](#sec-01)
- [02. Causal graph and invariants](#sec-02)
- [03. Stable parameter and automation contract](#sec-03)
- [04. Tape transport and fractional history](#sec-04)
- [05. The studio tape voice](#sec-05)
- [06. Feedback, width and ducking](#sec-06)
- [07. Ripple and Resonance](#sec-07)
- [08. Fold and Grain](#sec-08)
- [09. Pitch analysis and resynthesis](#sec-09)
- [10. Pitch timing and Formant](#sec-10)
- [11. Real-time engine and state ownership](#sec-11)
- [12. VST3 and FL Studio](#sec-12)
- [13. Faceplate and interaction](#sec-13)
- [14. Performance and build engineering](#sec-14)
- [15. Verification procedures and gates](#sec-15)
- [16. Traceability and diagnosis](#sec-16)
- [17. Numerical notebook and measured limits](#sec-17)
- [18. Research and implementation sources](#sec-18)

<a id="sec-01"></a>

## 01. Product contract and evidence

### 01.1 The sound to protect

A producer inserts NINAIVU on a melodic rap lead, sets a single short echo and turns the return up until the syllable gains body. The front of the word must stay in focus. A small timing move should move the double into the pocket without moving the singer. The same device can turn the last word into spreading waves, a ringing chord-like spectrum, folded time, pitched fragments or a clear transposition. Test the first use before building the five transformations. A great effect with a weak ordinary slap fails the central requirement.

**Owner decisions.** One original studio tape voice. Subtle embedded transport irregularity. No motion control. Width and automatic ducking. Free and sync times with a fine offset. Single, Dual, Ping Pong. One animated physical cartridge at a time. POST and LOOP. Both clean Pitch and pitch inside Grain. Time moves always bend pitch. Main target is FL Studio on Windows x64. Owner judges the sound. Defer a style library, independent reverse slot, tap tempo, external sidechain, MIDI, modulation editor, cartridge stacking, reverb and multiband modes.

**Design choices.** Numbers below are initial engineering selections unless identified as arithmetic, observed data or test limits. Preserve the behavior when calibrating. Record before/after renders and rationale for changes. Research pointers [R01–R25] resolve in §18. The equations marked as designs are combinations for this instrument. They make no claim of scientific novelty.

### 01.2 Reference ledger

|Evidence|What it controls|Limits|
|---|---|---|
|Owner's EchoBoy image, image(2).webp|Studio Tape, Single Echo, 1/32, 120.0 displayed. Visually modest Mix, little added Saturation and Feedback|No exact potentiometer readings, audio, phase response or verified host sync. No faceplate copying.|
|Owner account of the session|140 BPM. Slap is adjusted for each take.|Test both tempi. Never overwrite one with the other.|
|Soundtoys manual [R01]|Vocabulary and normal workflow for time, style and feedback|No inference about proprietary tape equations.|
|Timeless 3 [R02]|Creative use of the echo while main controls remain accessible|Do not reproduce its editing surface.|
|4 Audio mark and 4 UI KIT|Use owner-provided vector and shared components if available in the build environment.|No authenticated vector or existing repository was measured for this specification. Report missing assets.|
|This pack, §17|Numerical feasibility and reproducible test fixtures|No owner audio, commercial render, Windows benchmark or listening panel was available.|

At 140 BPM, 1/32 = 7500/140 = 53.571429 ms. At 120 BPM it is 62.500 ms. At 48 kHz that is 2571.428571 or 3000 samples. A displayed +5.00 ms at 140 must yield **58.57 ms**, before the transient transport trajectory. Compare a whole phrase, isolated consonants, an open vowel, a breath and the pocket against the drums. Do not optimize solely against a sweep.

<a id="sec-02"></a>

## 02. Causal graph and invariants

### 02.1 Signal flow

```mermaid
flowchart TD
  X[Input] --> U[Input routing and sum]
  U --> T[Record circuit and memory]
  T --> B[Tape ring]
  B --> D[Normal read and playback EQ]
  D --> C[Selected cartridge]
  B --> E[Early read for Pitch only]
  E --> C
  D --> A[Amount blend]
  C --> A
  D --> R[POST or LOOP return]
  A --> R
  R --> G[Matrix and protected feedback]
  G --> U
  A --> W[Width and duck gain]
  X --> K[Linked detector]
  K --> W
  W --> M[Mix]
  X --> M
```

When Pitch is selected its only audio input is E. Other cartridges take D. E has its own matching playback EQ. The diagram's two edges to C indicate alternatives. POST takes D, LOOP takes A. Injection is audible only after tape transit. The feedback edge is causal because every main head reads committed history. A cartridge may use the current colored read. No extra host block or accidental one-sample delay.

### 02.2 Sample contract

Let F be base samples/s. n is a monotonic sample index. Normalized digital peak 1 means 0 dBFS peak. Stereo pairs operate independently unless explicitly linked. All sums are floating point, all histories start at zero. D here denotes delay in base samples, b denotes the normal colored read. Keep memory intact across ordinary process calls.

```cpp
// Conceptual scalar order. Delay and stage indices are explicit.
const auto x = finiteInput(readBothBeforeWriting());
const auto t = controls.advance(n, host);
const auto path = transport.tick(t);              // L/R, includes small drift
const auto b = playback.normal(readPast(path.D - 64), t);
auto c = b;
if (slot.running()) {
    auto src = b;
    if (slot.isPitch())
        src = playback.early(readPast(max(path.D - 64 - P, 32)), t);
    c = slot.tick(src, t, n);
}
auto a = lerp(b, c, slot.effectiveAmount());
auto r = lerp(b, a, routeLoopWeight);
auto ret = returnGuard(matrix(t.mode, r), t.feedback, t, x);
auto u = inject(t.mode, x) + ret;
tape.write(n, record.tick(u, t.saturation));
auto wet = width.tick(wetSafety(a), t.width) * duck.tick(x, t.duck);
auto out = mixAndBypass(x, wet, t);
writeOutputs(out);
```

Here 64 is the round trip FIR center delay from §05. P is the scheduled Pitch offset from §10, not a plug-in latency. Normal reads use a minimum delay of 5 ms at F ≥ 44100. Tape memory stores the downsampled record output. Playback includes the fixed bandwidth shaping and user cuts. Time-varying read compensation is exact for fixed linear delay centers only. Report remaining group delay and any transient spread separately.

**Modes.** Single has linked times, identity injection and identity feedback, preserving stereo. Dual uses independent L and R times with identity routing. Ping Pong injects ((L+R)/2,0) and swaps the return channels each pass. A mono source then starts left and alternates. For antiphase stereo the injected mid can vanish. Document this behavior and test it. No dry downmix. When switching modes interpolate injection and return matrices with a 15 ms raised cosine, taking the current effective matrix as the next start if interrupted. Slew the right time to the appropriate target. Width follows the spatial pattern outside feedback.

**Invariants.** From equal reset state and Feedback 0, POST and LOOP null. With processor bypassed or Amount exactly 0 after smoothing, route is irrelevant and future base operation matches a processor-off clone with identical tape history. Previously printed LOOP content cannot be unprinted. Do not clear tape to fake a null. Mix 0 and settled host bypass copy the finite dry input exactly. Mix 1 contains only wet. Use linear crossfade (1−m)x + m·wet so correlated content does not receive automatic center gain. Never include the dry source in a wet limiter or saturator.

<a id="sec-03"></a>

## 03. Stable parameter and automation contract

### 03.1 Registry version 1

IDs are decimal VST3 ParamIDs. Never remap cartridge knobs to shared host IDs. All listed controls are automatable. Persist every value including hidden controls. C means continuous linear in displayed unit, G geometric, I integer, E ordered list, B binary. For normalized u in [0,1], G = lo·(hi/lo)^u. Inverse log(v/lo)/log(hi/lo). For E or I round u·stepCount to nearest, ties upward. Percentages divide by 100 for DSP. All times below in ms except Decay. Defaults are a tuning start, never certified preset values.

|ID|Host name|Domain|Initial|Action|
|---:|---|---|---|---|
|1|Bypass|B|off|VST bypass flag, 8 ms transition|
|10|Mode|E Single, Dual, Ping Pong|Single|§02|
|11|Time source|E Free, Sync|Sync|select stored targets|
|12,13|Time L, Time R|G 5–4000|55, 82|free targets|
|14,15|Division L, Division R|E below|1/32, 1/16|sync targets|
|16|Nudge|C −25…25|0|common signed offset in Sync|
|17|Feedback|C 0–94%|0|return fraction before protection|
|18|Saturation|C 0–100%|12|drive s|
|19|Low Cut|G 20–1500 Hz|85|20 bypasses user HP|
|20|High Cut|G 1800–20000 Hz|11500|20000 bypasses user LP|
|21|Width|C 0–100%|0|0 preserves input image|
|22|Ducking|C 0–100%|0|depth|
|23|Mix|C 0–100%|16|global wet fraction|
|30|Processor On|B|off|base path when off|
|31|Cartridge|E Ripple, Resonance, Fold, Grain, Pitch|Ripple|§11 exchange|
|32|Amount|C 0–100%|35|blend into wet and LOOP|
|33|Route|E POST, LOOP|POST|15 ms interpolation|
|100|Ripple Radius|G 12–480|110|spread|
|101|Ripple Density|C 0–100%|42|3–12 taps|
|102|Ripple Damping|C 0–100%|55|time and tone|
|110|Resonance Tune|C MIDI note 36–81|57|name plus cents, fractional|
|111|Resonance Decay|G 0.12–4 s|1|fundamental T60|
|112|Resonance Material|C 0–100%|35|inharmonicity|
|120|Fold Depth|C 0–100%|85|time warp|
|121|Fold Scale|G 20–500|145|cycle length|
|122|Fold Symmetry|C 0–100%|50|turning region|
|130|Grain Size|G 12–160|64|duration|
|131|Grain Scatter|C 0–100%|38|offset and stereo|
|132|Grain Pitch|C −12…12 st|0|read ratio|
|140|Pitch Shift|I −12…12 st|−2|transposition|
|141|Pitch Fine|C −100…100 ct|0|continuous trim|
|142|Pitch Formant|C 0–100%|50|envelope retention, qualification §10|

Division order is 1/64, 1/32, 1/16, 1/8, 1/4, 1/2, 1/1, each in triplet, straight, dotted order. Step count 20. Straight 1/32 index 4, 1/16 index 7. For denominator d and modifier k∈{2/3,1,3/2}, target ms = clamp(240000k/(d·BPM)+Nudge,5,4000). Show a limit indicator rather than wrapping. Free ignores stored Nudge. On Free/Sync transitions recall the destination values and bend toward them. Right targets remain stored while hidden. Fall back to last valid finite positive tempo, then 120 on first use. Show fallback status. Saturate arithmetic before integer conversion.

Display Time and Nudge with two decimals in ms, percentages with one decimal, frequencies as whole Hz or kHz with two decimals, Decay with two decimals in seconds, semitones and cents signed with up to two decimals. Match saved precision independently of display rounding. Update the target state per sample. Update actual biquad-free playback coefficients per sample during moves or interpolate from the 8-sample grid with verified matching. Slot-specific hop, birth and cycle latching supersede generic smoothing. At startup initialize active controls directly at restored values.

**Bank recall example.** Edit Grain Pitch to +7, choose Pitch and set Shift to −2, save in POST. Reopen and switch back to Grain. Its +7 must still be present. An automation clip addressed to 132 must never edit 140. Shared Amount and Route intentionally travel with the selection. A bank switch alone never writes automation to the three newly visible controls.

### 03.2 Time bases and interpolation

Translate host points in normalized space before physical mapping. Discrete steps change at their offset. For continuous curves use the previous normalized value at −1, linearly interpolate to each point, then hold the final value [R15]. Resolve simultaneous targets before computing derived coefficients. Preserve a global timeline across internal chunks. Coalesce duplicate offsets last-valid-wins, skip invalid IDs, reject NaNs, clamp finite overrange. Zero-sample flush updates state without advancing time. Keep UI writes on the host edit path.

Use sample-rate independent one-poles q += (1−exp(−1/(Fτ)))·(target−q), initialized to target on clean start. Smooth in dB or log Hz for positive frequencies, semitones for pitch. Defaults τ = 5 ms for Mix, Feedback and Amount, 12 ms for drive, Width, Duck and cuts, 20 ms for timbral parameters except latched grains/cycles. Snap normalized errors below 1e−7 to exact target for endpoint nulls. Time uses §04 alone. Switch bypasses and endpoint cut filters with 8 ms complementary raised cosines, maintain warm filter states while bypassed. An interrupted fade starts at the actual coefficient. Automation arrives on time even where the physical circuit has a response time.

<a id="sec-04"></a>

## 04. Tape transport and fractional history

### 04.1 Retiming law

From r[n]=n−D[n] the local read speed is 1−ΔD. A sinusoid of frequency f therefore has instantaneous frequency f(1−ΔD) under ideal reconstruction [R03–R05]. Positive delay change bends downward. An unbounded ramp can freeze or reverse. A tap crossfade would suppress the desired bend. Use this bounded first-order trajectory in samples for the main head.

```text
target = ms * F / 1000
err = target - base
step = 0.5 * tanh(err / (0.5 * F * 0.016))
base += step
if abs(target-base) < 1e-6: base = target
D = base + F*(0.000038*sin(phi1) + 0.000004*sin(phi2))
phi1 += 2π*0.63/F
phi2 += 2π*5.71/F
```

Wrap phases into [0,2π). Start at 0 and π/3, common to both channels. Maximum drift 42 μs. Derivative bound 2π(38e−6·0.63+4e−6·5.71) < 0.000295, approximately 0.51 cent combined. Treat this as an initial understated color, blind-test at 0×, 1× and 2× internally. No front-panel toggle. Bound main speed near 0.4997–1.5003. The controller moves by less than the gap for supported F, so a constant target converges without overshoot. Extreme moves take seconds (§17). Show the target immediately and a moving tick for actual time. Do not confuse that travel with GUI lag. A large live gesture intentionally bends. Hard reinitialization and session restore initialize at target. For continuous host tempo changes use the supplied tempo for each block and the same law. Never infer future ramp values.

### 04.2 Interpolator

Use double absolute positions with an integer base and local fractional component to preserve precision. Ring history C ≥ ceil(4.01F)+128 per channel. For source coordinate r choose i=floor(r), μ=r−i, offsets j=1−T/2 through T/2. Fetch sample i+j, invalid history is zero. Sinc(t)=sin(πt)/(πt), sinc(0)=1. With z=j−μ,

```text
b[j] = sinc(c*z) I0(8.6 sqrt(max(0,1−(2z/T)^2)))
h[j] = b[j] / sum(b)
y = sum_j h[j] x[i+j]
```

T=48. c is cutoff relative to Nyquist. Normal steady head c=1. At fixed integral delay use the exact center sample if no rate filtering is required. Prepare 1025 phases per cutoff off-thread, float coefficients generated in double. Linear blend adjacent phase outputs or interpolated coefficients. Do not read unwritten samples. With zeroed histories at initialization use signed local offsets before forming wrap indices. A 32-sample past margin covers +24 taps. Mirror ring edges or use two contiguous spans. Avoid per-tap modulo.

When reading faster than recorded, output Nyquist maps to input Nyquist/|v|. Use c=1/|v|−5/T above |v|=1.04. From 1.001 to 1.04 smoothly blend c from unity to that law with smoothstep. Below 1.001 keep unity. This transition deliberately allows a narrow high-frequency alias risk. Measure it including the playback LP. Use a shared immutable grid of 65 cutoff levels from 0.28 to 1 and interpolate across adjacent levels. For |v|≤2.446 this covers the design. Prefer a narrower transition or longer kernel if sweeps fail. Static grid tests in §17 do not promise attenuation during abrupt speed changes. The 48-tap choice improves the high-speed passband over 16/32, with less work than 64. Linear interpolation would add fraction-dependent high loss on every repeat. Recursive allpass interpolation requires managing internal state during random head changes. FIR cost buys well-defined arbitrary reads.

### 04.3 Timing ledger

A pulse written at input index 0 has the linear FIR center at 64. Normal center time = 64+(D−64)=D. For Pitch, use an additional, earlier read of the same recorded history and duplicate playback filters. This is possible because a delay already stores past audio. P=N+H includes computation scheduling. Center time for the processed branch = max(D,P+96). At 48 kHz with P=1728 the minimum is 38.00 ms. When fully wet Pitch is set to 10 ms, display **10.00 ms · Pitch 38.00 ms**. At partial Amount the normal branch remains at 10 ms. In LOOP this becomes a two-time feedback network. The base branch, POST feedback and dry path never acquire P. No silent global minimum, dry PDC or timing mode switch.

This compensates nominal steady delay only. The pitch output reflects the earlier control history during a bend. At the minimum the early read cannot travel farther forward. Log that boundary, show it and test crossing it. Window reconstruction, nonlinear filtering and phase can spread energy around the center. Measure onset, peak and centroid separately. Grain, Fold and Ripple deliberately add time structure. Describe those offsets in the tooltips.

<a id="sec-05"></a>

## 05. The studio tape voice

### 05.1 Engineering choice and competing models

Chowdhury [R06] models a specific tape machine from physical components. Mikkonen et al. [R07] separate nonlinear filtering, transport and noise in a learned system. The owner supplied a style selection and no calibrated machine data. Fit neither fictitious head dimensions nor a neural network to a screenshot. Choose a record emphasis pair around a nonlinear state with two time scales, followed by bounded transport and reproduction losses. Every repeat re-enters this circuit. The fast state changes high-frequency excitation and the slow one reduces drive during sustained peaks. This is an original **behavioral** model. It has dynamic memory, no physical coercivity calibration, no permanent remanence and no claim to solve Jiles–Atherton hysteresis.

Build three bench variants. A is an aligned linear delay. B uses the same linear sections and memoryless tanh. C is the design below. Compare equal-level consonants, high-frequency IM products, loud-to-quiet recovery and repeated words. If C loses detail, isolate fast memory versus compression with ablations. A physical hysteresis challenger is worthwhile only if it improves blinded results at practical cost. A head bump, probabilistic hiss, crosstalk and dropout are intentionally absent. Treat any added resonance as loop gain.

### 05.2 Oversampling and compensation

Use L=4 at every supported rate for the first reference. Design a symmetric odd-length FIR with 64L+1 taps, center 32L, cutoff .94/L relative to oversampled Nyquist, Kaiser β=9, DC sum 1. Generate once. For tap offset j use sinc(.94j/L) times the symmetric Kaiser window, then normalize. Insert L−1 zeros and multiply by L before filtering, run the record core at Fh=LF, apply the same unity filter, take phase 0 every L. Each FIR contributes 32 base samples. Validate against §17 before SIMD. Use interpolation polyphases and compute decimation at output phases only. Both high-rate filters matter [R08]. Aliasing produced inside a stateful system cannot simply be deleted later. Compare 2×, 4× and 8× on the whole circuit, including quiet input, full drive and transients. Do not infer production quality from an isolated waveshaper.

Reference at 44.1 kHz rolls off sooner in absolute Hz than at 96 kHz. Calibrate the playback circuit across rates. For a higher-quality offline candidate L=8 with identical time constants and 64-sample center, require reproducible artifact reduction, timing parity and owner acceptance. Ship the same validated mode online and offline until that evidence exists. Never auto-switch under load.

### 05.3 Record and playback equations

For each channel let u be an oversampled input. s is smoothed Saturation 0…1. Zero lp, e, m, prev and out at reset. The scalar prototype in §17 is normative for the isolated transfer. Compute coefficients outside inner loops when constant.

```text
p = exp(−2π·3200/Fh)                 a = 0.55
lp = p·lp + (1−p)·u
v = (1+a)·u − a·lp
g = 0.85·8^s                          c = 0.08 + 0.25·s
alpha = exp(−1/(Fh·(v²>e ? .003 : .090)))
e = alpha·e + (1−alpha)·v²
z = g·v / sqrt(1 + c·g²·e)
b = exp(−1/(Fh·.000055))
m = b·m + (1−b)·tanh(z)
y = tanh(.915·z + .085·m)/g
out = (y − p·prev + (1+a)·p·out) / (1+a·p)
prev = y
```

Here e tracks squared emphasized amplitude, g changes drive eightfold, c controls soft level dependence. The derivative at tiny input remains near unity because we divide by g. The 3/90 ms detector targets sharp peaks without following every bass cycle. The 55 μs pole corresponds to about 2.89 kHz. The 8.5% mixture retains brightness on a single pass. These are listening seeds. The state m is a convex combination of bounded samples. e≥0 prevents division by zero. Input pre-emphasis H(z)=[1+ap−(1+a)p z⁻¹]/[1−p z⁻¹] yields the inverse recurrence above. Its pole (1+a)p/(1+ap) lies inside the unit circle. Test the linearized pair with nonlinear and memory components bypassed. Implement the two channels separately initially. If loud off-center transients pull the image, compare linked e=max(eL,eR) for the gain term while keeping magnetic states separate.

Downsample, write to tape, then on read apply a 15200 Hz one-pole LP and 25 Hz DC-removing HP at F followed by the two user filters. For each, k=tan(πf/F), denominator [1+k,k−1], numerator [k,k] for low-pass or [1,−1] for high-pass. Implement y=(b0·x+b1·xPrev−(k−1)·yPrev)/(1+k). Use separate states. User filters are also first-order so repeated echoes steepen progressively. The endpoints bypass only the user section. Bound f<.49F. Verify monotonic high loss with the fixed settings and investigate rate-dependent differences against an analog-matched alternative. Minimum drive still has the emphasis interaction, memory, filters and movement. Do not add automatic makeup inside the return. A level advantage invalidates listening comparisons.

### 05.4 Calibration experiments

1. Trim the input so a steady −18 dBFS **peak** sine means 0.125893 linear amplitude. Also test −36 and −6 peak. Save both peak and RMS. PluginDoctor source settings and input trim must be recorded.
2. Render 60 ms of strong 6 kHz followed by an immediate 1 kHz probe at −36 dBFS. Compare with a probe after silence at 0, 10, 50, 100, 250 and 500 ms. This reveals the slow state. Use positive and negative pulses and a polarity-inverted pair to check unintended DC.
3. Separate transport sidebands with an internal diagnostic drift-off build. Use a long 3150 Hz tone with movement enabled, unwrap phase, report frequency deviation and time series. Do not call all modulation products distortion.
4. Match loudness outside the plug-in before comparing drive. If high drive loses too much perceived level, evaluate bounded post-return compensation on the audible wet branch only. Changing feedback gain just to match volume changes the instrument.

<a id="sec-06"></a>

## 06. Feedback, width and ducking

### 06.1 Stability envelope

Feedback knob f∈[0,.94]. POST recirculates the normal read, LOOP the blended cartridge. Identity and swap matrices have induced infinity norm 1. At a static uncolored scalar gain f, kth return is f^k and −60 dB requires ln(.001)/ln(f) traversals. At .94 that is about 112. A maximum four-second delay can therefore outlive a conventional short host tail by several minutes.

For static linearized paths calculate max over frequency of the largest singular value of f·M·H(ω). A value below 1 suffices for contraction in the linear time-invariant energy norm. Include the tape small-signal path, filters and interpolation. Target ≤.97 for the base at maximum feedback. FFT samples alone are a screening test. Refine peaks. State changes, spectral shifts, overlap and resonance invalidate a blanket LTI proof. Even a bounded clipper can sustain an unwanted tone. Use layered controls.

- Normalize Ripple and Grain as below. For LOOP return only use weight w = routeLoopWeight × effectiveAmount. Set gR=f·(1−w+w·kC). Start kC = 1 Ripple, .72 Resonance, .84 Fold, .88 Grain, .82 Pitch. POST always uses f. These are conservative tuneable trims. Log them and test repeat counts. Exact unity cartridge states should use kC=1 with a 10 ms transition.
- Track linked squared peaks of b and r using identical 5 ms attack and 180 ms release. For active LOOP use additional factor min(1,sqrt((Eb+1e−8)/(Er+1e−8))) interpolated from 1 by w, smoothed at 2 ms attack and 200 ms recovery. This catches excess sustained energy. It can shorten ringing tails in gaps, so compare against the unprotected bench version with a hard emergency ceiling. Do not apply it to audible POST.
- Apply a linked knee to the feedback vector after multiplication. With peak p≤.9 leave unchanged. Above it scale by (.9+.6·tanh((p−.9)/.6))/p. Thus peak <1.5. Sanitize exceptional wet-path input beyond ±16 before recording. The record core and finite kernels bound stored values. Add a separate emergency linked knee on the audible wet path only above 2, asymptote 3. It must stay dormant on nominal material. Count interventions. Floating-point DAW output may exceed unity.
- Guarantee eventual silence for a stopped input. Let t be seconds since both dry channels last exceeded 1e−7 absolute. Estimate T=max(.005,DmaxSeconds)+extra, with extra 0.55 s for a creative LOOP, zero otherwise. DmaxSeconds uses the larger of actual and target active head times. Hold the largest T and f seen since silence began. Set B=12+T·(2+ceil(log(1e−5)/log(max(.01,f)))). After B seconds fade feedback to zero over 250 ms, then allow one more T and 12 s for resonators, fade residual wet over 100 ms and logically clear. Resume smoothly if new input arrives. Keep the counter monotone and clamp B to 900 s. This is fault containment, not ordinary tail design. A normal test requiring emergency fade is a failed stability test.
- Expose diagnostics for finite errors, repeated growth, guard activity, max state and silent-tail termination. If any state becomes nonfinite, quarantine wet, invalidate histories by generation, continue dry at the chosen dry gain and ramp wet back only after clean reinitialization. Capture a bounded error code. Do not log from audio.

### 06.2 Width without sacrificing the center

Following the decorrelation tradeoffs in [R09], synthesize side information from wet mid rather than delaying one entire speaker. With M=(L+R)/2 and S=(L−R)/2, high-pass M at 180 Hz. Feed two allpass cascades. For each cell use y[n]=a·x[n]+x[n−d]−a·y[n−d]. Choose integer d=round(ms·F/1000)≥1.

|Branch|Stage (ms, a)|Stage|Stage|
|---|---|---|---|
|A|(1.13,.47)|(2.71,−.53)|(4.37,.39)|
|B|(1.79,−.42)|(3.19,.51)|(5.03,−.36)|

Each fixed cell has unit magnitude and poles of radius |a|^(1/d). Let Z=(A−B)/2. Output M±(S+.65·Width·Z). At Width zero return original stereo input directly for exact identity. At every width the arithmetic mono sum divided by two equals M before any subsequent nonlinear protection. Place linked wet safety **before** Width to preserve this invariant. Width can raise stereo energy and shift narrow tones. Measure peak increase, correlation by octave, image stability and mono null. If a lead pulls sideways, tune the decorrelators and reduce .65. Do not normalize each channel independently.

### 06.3 Duck detector

Use the dry input before Ping Pong injection. Filter each channel at 110 Hz HP then 6 kHz LP to de-emphasize rumble and isolated esses. d=max(Lf²,Rf²). Follow d with an asymmetric one-pole at 4 ms attack and 55 ms release [R10]. Level ℓ=10log10(max(e,1e−12)). Map u=clamp((ℓ+45)/27,0,1), presence=u²(3−2u). Hold the current maximum for 25 ms after a new peak, then follow presence. Avoid permanently renewing the hold on lower input. Target reduction in dB =18·Duck·held. Smooth reduction with 3 ms attack and release τ=.085+.115·held seconds. Wet multiplier =10^(−reduction/20). At Duck=0 bypass gain exactly as the control settles. Keep detector running. Check recovery after breath, sibilance, kick bleed and compressed sustained vowels. The detector sees input on sends as well. Duck gain never enters the loop.

<a id="sec-07"></a>

## 07. Ripple and Resonance

### 07.1 Ripple, a causal family of dispersed copies

Choose one finite family per pass over a second feedback network. A filtered delay tap naturally applies to every syllable without event detection. Use stereo b history with ≥.49F+128 frames, input written before reading. For j=1…12, density d=3+9·Density, ρ=j/d, a=clamp(d−j+1,0,1), λ=.6+3.4·Damping.

```text
t_j = Radius · (.36·min(ρ,1) + .64·min(ρ,1)^1.65)
raw_j = a · exp(−λ·ρ)
w_j = .80 · raw_j / sum(raw)
fc_j = min(.43F, 16500 · exp(−1.8·Damping·ρ))
C = .20 b + sum_j w_j LP_j(read_j(b,t_j))
```

Spacing expands as ρ grows. The fixed .20 anchor protects the onset even at Amount 100%. At DC, coherent gain is one. For uncorrelated events energy falls as density grows, an intentional trade for feedback headroom. Test level-matched. Earliest active tap at the shortest Radius and largest d can be under 32 samples. Use a four-point cubic reader there and for the other Ripple taps. For μ∈[0,1] interpolate offsets −1,0,1,2 with Lagrange weights ∏(μ−k)/(j−k) over the other offsets k. Assert lag≥3 and test HF droop. Per-tap LP uses §05.3. Keep all taps warm. For large Radius or Density changes slew tap lag with the bounded law of §04 without drift. Normalize weights every update. To avoid twelve transcendental evaluations per sample update targets every 16 samples and linearly interpolate normalized weights and filter k, maintaining constant sum. Derive the exponent from an expanding interval aesthetic, not a water PDE. Compare equal spacing in a blind percussion test.

### 07.2 Resonance, an excited modal bank

Use 12 complex modes per channel. The dry signal never directly drives them. Use b. Unlike a narrow EQ this bank has independent decay and geometry [R11]. For j=1…12 with material m in [0,1],

```text
f0 = 440 · 2^((Tune−69)/12)
f_j = f0 · j · sqrt((1+.014 m² j²)/(1+.014 m²))
T_j = Decay / (1+(.035+.12m)(j−1))
r_j = exp(−ln(1000)/(F T_j))
p_j = r_j exp(i 2π f_j/F)
z_j = p_j z_j + sqrt(1−r_j²) b
v_j = j^(−1.15+.45m) · taper(f_j/F)
C = 1.4 · sum_j v_j Re(z_j) / sqrt(sum_j v_j²)
```

Taper is 1 through .38, then half-cosine to zero at .45. Skip and reset modes above .45 once inaudible. The first mode always remains. All states start at zero. The modal amplitude after F·T_j samples is .001. The injection factor normalizes the squared complex impulse sum to 1, since geometric energy is 1/(1−r²). It does **not** normalize a resonant sinusoid. For a long sustained note use a linked soft knee on C with threshold .65 and asymptote 1.25 as in §06.1 **before** Amount. Sweep sustained tones around every mode. If the knee engages frequently on ordinary vocals, compare a smaller injection and a transient-sensitive drive. Verify that an impulse remains musical and long notes do not flatten. Guard changes must respect the measured pitch and T60 at low amplitude.

Update smoothed coefficients every 8 samples, ramp complex components linearly between endpoint poles inside the unit circle. Convexity bounds the radius, though rapid pitch moves can add damping. Benchmark per-sample rotation for extreme glissandi. Use double states. No detuned stereo copies at Width zero. Tune displays A3 at MIDI 57, A4 at 69. Compare material endpoints on a dry rim shot for a stable fundamental and progressively stretched upper modes.

<a id="sec-08"></a>

## 08. Fold and Grain

### 08.1 Fold, reversal inside a syllable

Use a continuous, causal lag over a repeating time cell. Scale sets integer cycle length L=round(F·ms/1000). Latch Scale, Depth a and Symmetry s at the next cycle start. Show a pending mark if a control is waiting. With u=age/L and h=.30+.20s, define A=.92ah and

```text
g(u) = A sin²(πu/(2h))                    for u < h
     = A sin²(π(1−u)/(2(1−h)))           otherwise
r[n] = n − 32 − L g(u)
C[n] = read48(b_history, r[n])
```

g and its derivative agree at h, and lag slope vanishes at the wrap. Read speed is 1−g′(u). Its minimum is 1−.46πa, so reversal starts around a=.692. Maximum is 1+.46πa h/(1−h) ≤2.446. Compute the analytic speed for the cutoff rule in §04. At full depth the reversal region lasts approximately 51.35% of h·L. Keep at least .25F+128 stereo history. At depth zero the 32-sample guard would create a second comb at partial Amount. Bypass it with a continuous blend from b to C over Depth 0…0.05 using smoothstep. The guard consumes about .67 ms at 48 kHz. Keep the phase clock deterministic and independent of block size. Listen for a periodic vowel buzz at 20 ms. For each cycle compute lag from age and latched controls, with previous-sample history addressed relative to the same n as the main read. Keep a true internal backward region across all symmetry settings. A fully backwards entire buffer is outside v0.1.0.

### 08.2 Grain, time-domain texture

Following the grain population principle [R25], use one stereo history, independent of pitch analysis, length ≥.55F+128 frames. Grain length L rounded up to a multiple of four samples. Launch a pair-linked grain every L/4 with duration and rate frozen at birth. For abrupt Size changes, maintain two cohorts, each four overlapping grains. Crossfade old to new over max(oldL,newL) samples after the new windows have filled. Coalesce newer requests while exchanging. To avoid endless churn, relaunch only when rounded target changes by ≥2% or a gesture settles. At reset pre-roll the first four grains at ages 0,L/4,L/2,3L/4 with invalid input read as zero. Keep the PRNG tied to launch index.

```text
r = 2^(Pitch/12)
S = Scatter
lag0 = 32 + ceil(max(0,r−1)·L) + round(.175 F S² random01)
position = birth − lag0 + age·r
w = .5 − .5 cos(2π age/L)
pan = .55 S randomSigned
gl, gr = sqrt(1−pan), sqrt(1+pan)
C = sum(w · [gl,gr] · read48(position,r)) / sum(w)
```

At any age the distance from current time is lag0+(1−r)age≥32. Maximum age-adjusted lag ≤32+.175F+.160F plus rounding. Input is the same stereo stream for both channels and every grain uses the same source time on L and R. Use the speed-aware filtering of §04. Four periodic Hann windows at quarter hops sum to two. Normalize actual weights and protect a zero denominator by returning silence. At S=0 and r=1, return b exactly by blending back toward b as max(S,|Pitch|/12) approaches 0 across .01. Otherwise unison includes the guard offset. Grain lag is an artistic offset and must not be hidden by shifting dry. Keep the full Pitch cartridge independent.

For a newly primed cohort, avoid drawing the same numbers as the outgoing one by deriving a start seed from the outgoing state XOR 0x9E3779B9, replacing zero with 1. Use a fixed 32-bit unsigned generator. Initialize state 0x4E494E41 on reset. For each draw apply XOR shifts left 13, right 17, left 5 in that order, modulo 32 bits. Divide unsigned output by 2^32. Signed draw is 2u−1. Consume two draws per launch, even at zero Scatter. Keep the two states separate. No wall clock or editor randomness. Listen for stepped pitch when automating long grains, loudness buildup from correlated grains and holes on Size changes.

<a id="sec-09"></a>

## 09. Pitch analysis and resynthesis

### 09.1 Why a separate engine

Grain changes read speed within finite windows. A clean vocal transposer needs continuity across those windows. Use a stereo-linked, peak-region phase vocoder building on Laroche and Dolson [R12]. Transient handling takes inspiration from [R13]. A two-head time-domain shifter provides a useful low-cost comparison but its periodic splices are a risk on held vocals. A monophonic pitch tracker alone can fail on layered doubles. The following fixed-grid design is a project-specific starting implementation. §17 verifies a single-peak subcase only.

### 09.2 Frames, phases and peak ownership

For rates 44.1/48, 88.2/96, 176.4/192 kHz choose scale q=1,2,4 respectively. Use N=1536q, H=N/8 and M=4096q. Use a periodic Hann w[j]=.5−.5cos(2πj/N), j∈[0,N). Analyze frames starting at integer multiples of H, including negative starts that overlap time zero, unavailable history zero. Put w[j]x[start+j] at FFT index (j−N/2) mod M, zero the rest. Real FFT forward unscaled, inverse divided by M. This centering matters for fractional translation.

1. Set A[k]=sqrt((|XL[k]|²+|XR[k]|²)/2). Magnitude linkage prevents antiphase cancellation. Identify local maxima above max(1e−8·N, .0003·max A) over positive bins excluding DC and Nyquist. Collapse flat tops to the lower bin. Merge peaks closer than ceil(M/N) bins by magnitude. Bound tracks to 128 per frame via a fixed heap. Assign bins to nearest retained peak by midpoint in ascending order. Keep a deterministic tie break toward lower k.
2. At peak p let ωp=2πp/M and Z=Σc Xc[p]·conj(Xprev,c[p]). For a stable sinusoid a phase advance is ωH modulo 2π. Subtract the expected advance and unwrap the residual near zero, giving ωhat=ωp+arg(Z exp(−iωpH))/H. If either frame lacks local energy use a quadratic fit to log magnitude at p±1, clipped to ±.5 bin. Limit estimates to [0,π]. Store the complete previous spectrum, including both channels.
3. Match tracks by nearest predicted frequency within max(2F/N,.04·peakHz) using a sorted sweep with deterministic one-to-one ownership, strongest priority on conflicts. Accept a fresh track when uncertain. Carry its correction phase ψ, separate from analysis phase. For shift r=2^((Shift+Fine/100)/12), translate by δ=(r−1)ωhat radians/sample. Integrate ψ += H(δprev+δ)/2, wrap to ±π. Fresh tracks begin at zero. Source phase is already in X. Adding the full destination phase again is a bug.
4. For each source bin k in the region, destination t=k+δM/(2π). Multiply Xc[k] by exp(iψ) and the bounded envelope gain of §10. Scatter to floor(t) and floor(t)+1 with complementary linear weights based on frac(t). Sum overlapping complex contributions. Use a cosine skirt to zero over the last .02F before Nyquist in the transposed path. Reject destinations ≤0 or ≥M/2. Do not fold them into the audible band. For quiet frames without peaks fade the previous OLA contributions normally. Test low-level fricatives. Treat unassigned broadband material as transient residual with unchanged spectrum if it has no stable tracks.
5. Inverse real transform. Extract the same centered indices, apply w again and divide by 3. Since H=N/8, the sum of eight periodic Hann squares is 8·3/8=3. Accumulate into an output ring at start+P+j. Clear consumed samples. A truly unmodified spectrum must reconstruct the P-delayed input including the first nonzero sample. Check this separately from the production zero-shift fast path.

**Onsets.** Let flux=Σmax(0,A−Aprev)/(ΣA+1e−12). Start a bounded transient blend at flux>.48 with frame energy above −65 dBFS RMS. For this frame mix 65% of the original high-frequency complex bins above 2.5 kHz into the shifted spectrum, then 32.5% next hop, then zero. Use a 1 kHz crossover ramp and reset correction phase only on newly established attacks with >12 dB local rise. Enforce a three-hop refractory period. This may retain unwanted original pitch on percussive notes. Compare on plosives, hats and a repeated synth line with the blend disabled. Reduce or refine on evidence. Critical tests are vowel continuity, avoidance of phasey doubles and stereo center stability.

<a id="sec-10"></a>

## 10. Pitch timing and Formant

### 10.1 Scheduling

The last input for frame start s arrives at s+N−1. Schedule its first contribution at s+N+H, allowing one hop of computation before the first required sample. P=N+H. At 48 kHz the frame lasts 32 ms, hop 4 ms, scheduled delay 36 ms. Use fixed work slices per audio sample or per contiguous interval ending before an output deadline. A monolithic FFT inside a 32-sample block can fail despite low average load.

|F|P samples|Early lag at 140 BPM 1/32|Minimum nominal Pitch time|
|---:|---:|---:|---:|
|44100|1728|570.50|41.361 ms|
|48000|1728|779.43|38.000 ms|
|88200|3456|1205.00|40.272 ms|
|96000|3456|1622.86|37.000 ms|
|192000|6912|3309.71|36.500 ms|

Use a preplanned real FFT or an iterative radix-2 complex transform with twiddles allocated during prepare. For bounded work split stages into fixed butterfly intervals. A job stores frame index, stage, span and cursor. Reserve input history N+2H and OLA P+N+2H plus guards. An illustrative H-budget split is 10% windowing, 23% forward transforms, 12% peak matching, 20% envelope, 12% scatter, 23% inverse and OLA. Repartition by worst-case measurements, count actual butterflies and include spectrum initialization. Ensure even the final slice finishes by deadline for every possible host partition. Never wait for a worker thread. Treat deadline overrun as an engineering failure, count it and crossfade toward base to protect the session.

At Shift=Fine=0 use the matched b path for exact unison and keep analysis warm while active. Crossfade over 12 ms on entry or departure from exact zero. Do not turn a sweep through zero into a long bypass. On cartridge activation start muted and accumulate P+N samples before exposing a full window of processed audio. On a clean cold start with Pitch already selected use the negative-start frame schedule directly with zero history. When time falls below the minimum, keep a visible min-time badge until both channels clear it. No change to the host latency.

### 10.2 Envelope control and falsification

Formant controls **how much of the original broad spectral shape is restored**. At zero, shape travels with the notes. At 100%, target the original envelope at each destination frequency. This is approximate on breathy voices, chords and wide shifts. Use the cepstral idea of [R14] as a reference. For the real-time baseline use a bounded two-pass frequency smoother to avoid repeated full transforms.

- Let L[k]=ln(max(A[k],max(A)·1e−5,1e−12)). Pad endpoints by reflection. Smooth L by two consecutive normalized box filters of half-width round(110M/F) bins, producing a triangular kernel. Use double prefix sums. Then smooth max(L, first result) the same way to lift harmonic valleys. Interpolate this log envelope E at fractional destination t. Temporal smoothing across hops uses 20 ms except on attacks.
- Gain exp(Formant·clamp(E[t]−E[k],−ln(2),ln(2))). The ±6.02 dB bound protects sparse bins and collisions. The ratio follows from target amplitude divided by original amplitude. Use one shared gain for L and R. Reduce confidence on new tracks during the first two frames. When magnitudes vanish, output zero. Monitor how many bins hit the clamp.
- Bench challenger: inverse transform mirrored log magnitudes, apply a symmetric raised-cosine low-quefrency lifter through 2.5 ms with taper from 1.5 ms, transform back and repeat on the pointwise maximum twice. Compare runtime and spectral error with the smoother and the untouched transposition. These are engineering alternatives, no assertion of equivalence to the published estimator.
- Test synthetic vowels, sustained high voices, layered harmony, distorted guitar and a mono synth at ±2, ±5 and ±12. Require improvement over Formant 0 on the vowel fixture in §15 without violating time or level gates. If both methods fail, document examples and escalate the conditional Formant decision. Preserve dedicated Pitch and Grain. Do not substitute a static EQ or ship a dead knob.

<a id="sec-11"></a>

## 11. Real-time engine and state ownership

### 11.1 Component boundaries

|Unit|Owned state|Lifetime and responsibility|
|---|---|---|
|ParameterRegistry|constexpr IDs, mappings, defaults|shared immutable descriptions used by CLI, host and UI|
|Engine|clock, reset generation, delay pair, output scratch|one instance per processor, audio-thread mutation only after prepare|
|RecordPair|polyphase histories, lp, e, m, inverse, FIR indices|persists across modes and cartridge changes|
|TapeStore|stereo ring and valid interval|one writer, two possible stereo heads|
|PlaybackPair|four filter states per channel per head|normal and early kept separate|
|Slot|five parameter banks, one sounding cartridge, exchange state|preallocate all resources, recycle inactive histories|
|PitchJob|spectra, OLA, track arrays, phase, envelope prefix, slices|no plan creation or heap use from callback|
|ReturnGuard|linked detectors, tail clock, counters|never connected to dry output|
|Adapter|queue cursors, bus and host context translation|VST3 boundary only|
|Controller and editor|UI state, textures, animation, gestures|editor destruction has no audio effects|

```cpp
struct PrepareSpec { double rate; int maxFrames; int inChannels; int outChannels; };
struct Clock { double bpm; int64_t projectSample; bool tempoValid, playing, discontinuity; };
struct Engine {
    bool prepare(const PrepareSpec&);       // allocate, touch, precompute, validate
    void reset(ResetReason) noexcept;       // O(1) history invalidation
    void process(AudioSpan, CurveReader&, Clock) noexcept;
    Diagnostics readOnAudioThread() const noexcept;
};
```

Use double coefficient calculations, accumulators for sensitive recurrences, read positions and phase. Float32 history is the minimum for the reference float path. If implementing native float64, allocate matching storage at setup, test it independently and only advertise formats actually processed. Never silently cast an entire double stream to float. Use uint64 logical indices, bounded modulo addressing and local fractional offsets. Negative history is invalid even on wrap. Track valid length to avoid clearing a four-second buffer at reset. For overlap-add use generation-tagged pages or sample stamps so stale samples cannot return. Pre-touch pages. Denormal protection is scoped and restores the host FP environment. No fast-math that invalidates finite checks.

### 11.2 Exchange and recall

Single sounding slot. A cartridge swap from A to B fades the effective Amount to zero over 12 ms, then disconnects A. Retain all bank values. Invalidate only the slot histories and early-read filters. Prime B from live b at zero Amount for the relevant warm-up, then fade in over 18 ms. Ripple and Resonance can start with zero history, Grain pre-rolls, Fold starts at phase zero with the guard, Pitch follows §10. Route uses its own 15 ms ramp. Repeated requests coalesce to the latest target. If returning to A before its fade ends, reverse from the current factor. Ramp the loop guard trim toward the new cartridge target while effective Amount is zero. For Fold, Grain and Pitch at exact unity, interpolate the guard trim to one using the same bypass envelope as the processor so its neutral setting cannot shorten the tail. Do not clear the main tape. Temporary loss of the old cartridge's independent tail is a deliberate exchange behavior. Old LOOP prints remain on tape.

Processor Off ramps Amount down and suspends cartridge work afterward. At settled Amount 0 use the same path. On reactivation warm the selected slot. Host bypass fades to untouched input while feeding zero new input into the wet graph after fade. Existing tails may decay internally when the host continues calling. Do not rely on callbacks while host bypassed. On reset, reset time to target, quiet states, deterministic phases and grain seed. A preset load during playback fades wet down, applies a validated snapshot, logically invalidates histories and fades back up after the new graph has signal. Host project open initializes immediately, no two-second glide from defaults.

### 11.3 Hard callback rules

No heap ownership changes, locks, file access, waits, logging, editor calls, UI invalidation, disk reads, lazy plans, unbounded retry, synchronous dispatch, exception propagation, or reference-count last releases on audio. [R21] is general real-time guidance. Initialize plan tables on a non-audio lifecycle path. Keep snapshot interchange fixed size. Use a bounded SPSC channel for completed presets with one serialized non-audio producer, one audio consumer. If full coalesce off-thread. Audio publishes telemetry through a separate lock-free SPSC or verified lock-free atomic words with drop-on-full semantics. Never use a seqlock over non-atomic racing C++ data. Controller/processor must work when separated by the host. Use a host-supported data exchange or processor-owned non-audio relay to bridge telemetry. If unavailable derive only target readouts from controller parameters and mark unavailable measured values. No raw pointer to an editor from the engine.

<a id="sec-12"></a>

## 12. VST3 and FL Studio

### 12.1 Integration decision

Use the official Steinberg SDK with a native AudioEffect and separate EditController, plus VSTGUI via vstgui_support [R15–R20]. This exposes normalized queues and sample offsets directly. JUCE AudioProcessor [R22] is viable infrastructure but an ordinary block snapshot would need extra work to meet this queue contract. Preserve a pre-existing compatible adapter only with passing sample-curve tests. Pin the chosen SDK commit, all submodules, compiler, CMake, VSTGUI and supporting library licenses in the build manifest. No third-party delay, pitch, tape or grain implementations. A tested primitive FFT is acceptable. Write the DSP against the standalone interfaces first.

Register category Fx|Delay, product NINAIVU, vendor 4 Audio, version 0.1.0, Windows resource 0,1,0,0. Mint permanent distinct processor/controller FUIDs once and commit them, first inspect the repo for issued IDs. Keep a stable bundle name NINAIVU.vst3. Support stereo→stereo, mono→stereo and mono→mono when negotiated. Duplicate a mono input internally. For mono output collapse wet by (L+R)/2 and keep original mono dry. Reject unsupported layouts before playback. No events, sidechain or MIDI buses. Report 0 samples of global latency because dry is immediate and the wet timing belongs to the effect. Reassess only if that invariant changes.

Tail reporting: return a conservative finite ceil(921F) samples for supported rates, covering the 900 s hard cap plus 0.25+4.55+12+0.1 seconds. Check all integer conversions. This is a conservative declaration, not a request to render silence. Publish output silence flags only for channels actually silent. After settled decay, use measured quiet conditions to avoid wasting CPU: require input and internal peak below 1e−7, no pending events, and no live tape or OLA content above threshold over a complete maximum recurrence interval plus cartridge history. Track the last above-threshold write, including modal states. Then invalidate, report silence, keep parameter/timing clocks valid. Measure FL tail export length and smart-disable behavior. If the host appends excessive silence, investigate tighter state-aware reporting and host notification semantics with the pinned SDK. Never truncate normal echoes for faster export.

### 12.2 Host interactions

- Read ProcessContext only if present. Request tempo and transport information. Check kTempoValid and range, tempo fallback §03. A host may provide one tempo per block. Test host ramps with recorded contexts. Distinguish block-boundary BPM quantization from event accuracy.
- Maintain normalized queue cursors per known ID. Process all valid host-provided points in time order, in place, bounded by delivered queue sizes. Never truncate to the last point. Zero audio buses or numSamples=0 can be parameter-only calls. Handle absent buffers and silent-channel hints without dereferencing null. Process silence into live tails. Read both inputs before any in-place write. For oversized calls chunk to the prepared limit and retain original offset coordinates.
- On active playback compare projectTimeSamples with the expected next sample when valid. For a recognized cycle boundary preserve the tape to let phrases spill across the loop. For a genuine seek invalidate history and snap transport, with a short wet restart fade. Avoid repeated resets when stopped and the host reports a static location. A host-issued processing reset wins. Test reset-on-transport both ways in FL. No dependency on fixed-size buffers [R23].
- Persist a little-endian chunk with magic NNV1, schema u32=1, count u32, then ID u32 and normalized IEEE float64 pairs, plus a bounded size-prefixed optional UI section (scale and last bank focus). Cap count at 256 and payload at 64 KiB. Reject truncated or nonfinite snapshots transactionally. Ignore unknown IDs, default missing known fields, last valid duplicate wins. Never serialize transient ring/FFT buffers. Keep controller setComponentState aligned with processor restoration. Unit-test byte fixtures before publishing version 1.
- Each GUI gesture calls beginEdit, performEdit and endEdit with the genuine ParamID. Preserve gestures over rapid movement, end on capture loss. Host automation always addresses the stored bank even when hidden. No controller feedback loop. Send no edits during mere repaint or restore.
- In FL Studio test scan, insert on a vocal, send with 100% wet, two instances in series, automation clips, independent L/R division recall, stop, loop, scrub, reopen, export WAV, smart disable, high DPI and repeated editor open/close. Record wrapper settings, sample rate, buffer, host build and actual delivered block distribution. Run with normal variable processing first, then optional wrapper variations. Never require a fixed-buffer workaround to pass.

<a id="sec-13"></a>

## 13. Faceplate and interaction

### 13.1 Geometry

Design a worn-in but maintained high-end studio device. Use material shading to reveal physical controls. Avoid illegible faux engraving, continuous noise animation or baked-in readouts. Work at 1200×560 logical pixels with a fixed aspect. Minimum 900×420, default 1200×560, maximum 2100×980 subject to host work area. Negotiate host size, support Windows DPI changes and redraw text/vector marks at actual scale. Coordinates below are proposed centers or rectangles in the 1200 grid. The reference is the workflow in §01, not measured hardware dimensions.

|Element|Placement|Details|
|---|---|---|
|Case, panel|outer 0,0,1200,560. inner 16,16,1168,528|12 px case radius, 4 px face corners, 1 px bevel|
|Header|40,32 to 1160,86|owner 4 at left, NINAIVU wordmark, small TAPE DELAY. Right version / scale access|
|Delay panel|32,98,680,430|anchored throughout exchanges|
|Mode, time source|52,112 to 688,148|three latching mode keys, Free/Sync, Nudge value|
|Timing display|54,160,278,68|two aligned rows in Dual, subdivision, actual target ms, fallback and limit badges|
|Time L/R|single center (148,304) Ø118 or dual (105,303),(223,303) Ø86|mark L/R, shift drag for fine control|
|Nudge|(371,194) Ø52|disabled in Free, signed readout, double-click resets|
|Feedback, Mix|(425,300),(592,300) Ø112|high priority values|
|Saturation, Low Cut, High Cut, Width, Duck|x=106,237,368,499,630 at y=437 Ø76|legends above, values below. Keep text clear of screws|
|Slot frame|728,98,440,430|recessed rail with fixed black inner shadow|
|Selection strip|744,112,408,44|five labeled selectors with keyboard navigation|
|Moving plate|746,166,404,265|name centered near y=194, motif above three rotary centers x=812,948,1084 y=323 Ø86|
|Fixed rail|746,438,404,78|Processor On at x=800, Amount Ø54 at x=938, POST/LOOP at x=1082|

For dual display values including min-time status, shorten units consistently and show the exact pair in a tooltip. Do not overlap. Enlarge click regions within rows. Test at minimum size with the longest strings. Hold Shift for 10× fine rotary drag. Baseline vertical travel 180 logical px over 270° from −135° to +135° around twelve o'clock. Double click readout for typed value, double click knob for default. Ctrl or Shift may be grabbed by hosts, provide text entry regardless. Clamp with visible feedback. Arrow key changes and Escape cancel. Give accessible names, visible focus and value units. Continuous values update during gestures. Do not hide Mix, routing or timing behind menus.

### 13.2 Materials and animation

Color seeds in sRGB: outer enamel #211F1D, panel #393836, shallow grooves #161718, edges #706D64, legends #F4E7C8, numeric amber #FFBD67 on #191915. Knobs have a dark radial body, beveled rim, thin bright pointer, cream scale marks every 27° and a shadow offset (0,3) with 5 px blur. Keep a common upper-left light direction. Generate a stable fine brushed texture once, approximately ±2 code values. Use the 4 UI KIT typography if present, otherwise a licensed condensed sans with tabular figures. At design size use 30 px product title, 20 px panel names, 15–16 px controls and ≥14 px readouts. Test contrast on real renders and under simulated color vision differences. No interactive meaning by hue alone.

|Cartridge|Accent|Physical mark|Persistent control order|
|---|---|---|---|
|Ripple|#33878D petrol|expanding engraved rings|Radius, Density, Damping|
|Resonance|#D89F4E amber|tuned bars|Tune, Decay, Material|
|Fold|#B55C48 oxide|doubled-back line|Fold, Scale, Symmetry|
|Grain|#8BA284 sage|scattered brass dots|Size, Scatter, Pitch|
|Pitch|#A18CCB violet|stepped interval cuts|Shift, Fine, Formant|

Animate the clipped plate only. At 0–35 ms move latch down 2 px and dim lamp. At 35–130 ms withdraw old plate down 270 px with cubic ease-in. At 130–250 ms translate new plate from −270 px to seated with 1−(1−t)^3. At 250–290 ms return latch and light lamp. Repeated choices replace the pending plate from its current pose. Active target label updates immediately. Disable edits on the moving surface until it agrees with the target bank. A host automation burst coalesces visually to the newest state. Reduced-motion mode seats immediately. Audio switching has its own sample clock (§11).

Use VST3EditorDelegate custom views, cached static material layers per scale, vector dynamic pointers and native text. Invalidate only changed rectangles, stop timers on editor close and avoid continuous GPU repaint at rest. Animation clock uses elapsed monotonic time, targets a 60 Hz display, telemetry ≤30 Hz. No timing dependence in DSP. Measure missed frames and input lag under maximum audio load. Capture every cartridge in Single and Dual, both routes, disabled states, min/max size and fractional Windows scaling. Verify no moving delay panel by differencing untouched regions. Deliver a short exchange capture plus a screenshot matrix. Label stand-in brand assets explicitly.

<a id="sec-14"></a>

## 14. Performance and build engineering

### 14.1 Resource model

Reference machine i5-11600K, 16 GB DDR4, RTX 3060 Ti, SSL 2 MKII, Windows x64, FL Studio. Record exact OS, actual DAW and driver build, power plan, sample precision and background workload. No timing from a different machine counts as certification. The callback deadline in microseconds is 10^6·B/F. At 48 kHz 32 samples gives 666.67 μs, 128 gives 2666.67 μs, 512 gives 10666.67 μs. At 192 kHz 32 gives only 166.67 μs.

**Provisional budgets.** A practical working mix should have space for eight base delays plus two creative ones and other plug-ins. Allocate 16% of a single callback interval for the eight base instances and 16% for the two heavy ones at 48 kHz/512, leaving 68% for the rest and variability. Targets per instance at p99 are 2% (213 μs) base, 8% (853 μs) heaviest cartridge. At 48 kHz/128 target p99 under 4% and 14% respectively. These are scheduling allocations, not benchmark claims. Test combined aligned bursts rather than assuming p99 sums. Require zero isolated deadline misses in a controlled ten-minute run at reference settings, repeat three times and investigate outliers with OS traces. If impractical, report measured tradeoffs before changing requirements. Do not advertise unsupported combinations. At other sizes record p99.9 and worst-case callback fraction with no unreported overruns.

**Cost breakdown.** A length 257 interpolation/decimation pair at L=4 costs approximately 514 multiply-accumulates per channel per base sample without exploiting symmetry. At 48 kHz stereo this is about 49.3 million MAC/s plus eight high-rate nonlinear updates per stereo sample. One 48-tap stereo read with two phase dots costs 192 MAC per sample, twice that while blending cutoff grids. Ripple has up to 24 cubic taps per stereo frame with 24 LP updates. Resonance has 24 complex rotations. Fold has one extra stereo read, Grain four, up to eight across cohort changes. Pitch performs two forward and two inverse transforms per hop, about 1000 transforms/s at 48 kHz. A full complex M=4096 radix-2 transform has 24576 butterflies. Avoid doing all work in the last sample. Compare analytic counts with profiler hotspots.

**Memory.** At 48 kHz float, 4.01 s stereo ring plus 128 frames is 1,540,864 bytes. Shared sinc table 65×1025×48×4=12,792,000 bytes, initialized once off callback and shared per process. Avoid duplicated per-instance tables. Cartridge histories can reuse storage sized to max(.55F+128 frames, job scratch equivalent) when lifetimes exclude overlap. Preallocate separate FFT arrays for safe job slicing. Target ≤8 MiB private audio storage per instance at 48 kHz float32, scale by rate and precision. Report actual committed bytes, UI memory and shared resources separately. Cache a 1200×560 RGBA surface at about 2.56 MiB, cap retained scales. Use 64-byte aligned contiguous arrays, frames for time-local state and structure-of-arrays modal/SIMD lanes. Avoid cache line sharing across threads.

### 14.2 Benchmark protocol

1. Generate deterministic fixtures in §15. Warm 10 seconds. Time callback boundaries in an external harness with QueryPerformanceCounter [R24], measure empty instrumentation overhead, store preallocated ticks, convert after processing. Profile release with symbols separately. Never write measurements to disk on audio.
2. Sweep F=44.1,48,88.2,96,176.4,192 kHz, B=32,64,128,256,512,1024 plus alternating 1,7,31,127,3,511 and 0-frame flushes. Test silence, nominal vocal chain, full nonlinear drive, all cartridges in both routes, steady and extreme timing sweeps, preset activity, many instances, editor on/off, offline. Cover the matrix in short runs, then long-run worst and typical cases. Log actual frame counts and skip dividing by zero. Vary FFT hop alignment and initial tape write position.
3. Report mean, median, p95, p99, p99.9, maximum, standard deviation, deadline misses, allocations, peak memory, CPU scaling at 1/4/8/16 instances and typical ten-instance session. Separate the harness, FL host meter and dropout reports. Simulate an hour of continuous automation and switching including elapsed memory deltas after warm-up.
4. Optimize in order of measured cost. Skip dormant cartridges. Vectorize FIR dot products, prepare polyphase views, reuse link computations, fuse identical head coefficients, vectorize independent mode states and use scheduler slicing. Evaluate compiler vectorization and scalar fallback. Dispatch at setup, never assume AVX2. Preserve a precise regression build. Evaluate rational tanh only after a dense sweep against libm, monotonicity and harmonic checks. Keep the reference when improvement is negligible. Report before/after on the same input, precision, configuration and revision. Compare time alignment, spectra, noise and blind renders after each change.

### 14.3 Repository and build contract

Recommended tree: engine/include/ninaivu, engine/src/{transport,tape,slots,control}, tests/{unit,signals,stress,fixtures}, tools/{render,bench}, plugin/{processor,controller,resources}, ui, cmake, docs, artifacts. Use the repo's established equivalents when present. Pure C++20 static library, no GUI, filesystem, VST or platform SDK dependency in the audio kernel. Instrument allocations in tests. Preserve debug symbols for profiling. Plan separate Debug, RelWithDebInfo and Release builds plus compatible sanitizers. Reference fixtures run from the CLI on an available native platform. Windows x64 remains the delivery target.

Create presets or equivalent commands producing the following workflow on a Visual Studio 2022 machine with C++ tools and pinned SDK. Define the named options and targets if absent. The first configure must not fetch or require the VST SDK.

```powershell
cmake -S . -B build/core -G "Visual Studio 17 2022" -A x64 -DNNV_BUILD_PLUGIN=OFF
cmake --build build/core --config Release --target nnv_tests nnv_render nnv_bench
ctest --test-dir build/core -C Release --output-on-failure
# Enable only after the independent engine passes.
cmake -S . -B build/win -G "Visual Studio 17 2022" -A x64 -DNNV_BUILD_PLUGIN=ON -DNNV_SDK_ROOT="$env:VST3_SDK_ROOT"
cmake --build build/win --config Release
ctest --test-dir build/win -C Release --output-on-failure
```

Add SDK as a pinned checkout including submodules [R18,R19]. Use smtg_add_vst3plugin, link sdk and vstgui_support, attach the .uidesc and assets via SDK resource helpers and supply version info. Use the pinned release's sample CMake for exact flag spellings. Disable automatic copying or symlinking to a user's system locations during development. Locate the built validator via CMake target path. Run it against the staged bundle and record the complete result. Package the whole bundle with module metadata and resources. Smoke test it after unpacking into a clean host scan location. Do not test a cached previous build.

<a id="sec-15"></a>

## 15. Verification procedures and gates

### 15.0 Harness interface and evidence files

Define the following CLI contract or supply a stable adapter. These are commands to implement. A fixture can run without consumer plug-ins. Keep diagnostic switches inaccessible to the VST3 parameter tree.

```text
nnv_render --case fixtures/slap140.json --out evidence/slap140.wav --trace evidence/slap140.csv
nnv_bench --case fixtures/loop_pitch.json --seconds 600 --instances 1 --out evidence/loop_pitch.json
```

Example input for the linear timing check follows. Events use absolute sample indices and physical units. Convert to normalized host curves in a separate adapter for host-equivalence testing. The trace records sample index, source channel, tempo validity, target and actual delay, read speed, effective pitch floor, return peak, control state and guard counters. Dump from a non-real-time harness only.

```json
{
  "schema": 1,
  "rate": 48000,
  "frames": 48000,
  "blocks": [127, 31, 512, 1],
  "channels": 2,
  "tempo": [{"sample": 0, "bpm": 140}],
  "stimulus": {"kind": "impulse", "sample": 4096, "peak": 0.25},
  "parameters": {"10": "Single", "11": "Sync", "14": "1/32", "16": 0, "17": 0, "23": 100, "30": false},
  "events": [],
  "diagnostic": {"linearFirPairOnly": true, "movement": false}
}
```

The fixture intentionally overrides the default pre-roll. Initialize parameters at sample zero before any transport tick. Expected center at sample 6667.428571. The integer maximum alone cannot verify a sub-sample target. Store evidence in a revision-specific directory with case description, full active parameters, build fingerprint, pass/fail reasons and a relative path to each raw result. Where audible failures occur, retain the smallest reproducing input and an aligned difference render.


### 15.1 Reproducible inputs

Unless varied use 48 kHz stereo, 512 frames, cold reset, known seed, 1/32 at 140, all defaults except Mix=100%, 2 s silence before, record sufficient tail. Generate signals in double. Use a time-aligned dry copy and retain untouched renders. For harmonic measurements use exactly coherent bins and a rectangular steady segment, remove settling. Otherwise use a calibrated Hann with coherent gain correction and integrate the main lobe. Define dBc relative to measured fundamental amplitude, dBFS relative to 1 peak, residual dBr as 20log10(RMS(error)/RMS(reference)). Protect zero denominators and report the floor. Use explicit sample units. Numeric limits below are project gates chosen to catch integration errors, small relative timing changes or obvious artifacts. They are not universal audibility thresholds.

|ID|Run and expected result|Gate and failure action|
|---|---|---|
|T01|Impulse at sample 4096, diagnostic linear tape with FIR pair retained, motion off. Use at least 5 s for the 4000 ms case. Test 5, 53.571429, 62.5, 4000 ms. Fit unwrapped phase slope over 200–5000 Hz or correlate against oversampled template.|Error ≤.05 sample for static target. Check 64 compensation, queue offsets, μ sign and read-before-write. Report production onset separately.|
|T02|Generate a 1 kHz analytic tone, time ramps with ΔD=.1 and −.1 samples/sample, no drift. Track phase far from edges.|Expect 900 and 1100 Hz within 1 Hz. Held time returns within 1 cent when drift off. Bound read speed under full jumps. Check discontinuities and wrap seams.|
|T03|Independent FIR and playbacks, §17 drive test. Sweep response and IMD at −36/−18/−6/0. Two equal tones 8 and 9 kHz at −15 each, then 18 and 19 kHz at 48 kHz.|Frozen scalar fixture gain within .05 dB, H3 within 1 dB above −90 dBc. Inspect sidebands and DC. Re-baseline only with approved sonic rationale.|
|T04|Repeat 7013 Hz stress §17. Compare full record output against 16× converged reference after delay alignment. Sweep 1–18 kHz at high drive.|Isolated 4× tanh residual below −90 dBr at that point. Full model aim below −75 dBr on typical −18 dBFS tones. Separate legitimate in-band harmonics and fast-state discretization from aliasing. If failed, compare filter lengths and L, publish tradeoff.|
|T05|Linear harness f=.5 with one impulse. Verify relative return 1,.5,.25. Run high drive, tonal sweeps, DC, impulses and near-resonant sustained input at f=.94 in every mode, with 4 s delay included.|Linear peak ratios within .001. Finite states always. No stuck note or repeated growth after input stops. Require no emergency cut on ordinary tests. Inspect gain screen, detector, knee and silent horizon separately.|
|T06|Dry Mix=0 and settled bypass with random input; Mix=1 with feedback 0 and impulse. Compare processor-off against Amount=0 from identical reset.|Dry and base identities bit exact for ordinary finite float32. No direct dry leak before the permitted FIR support. Detect pre-ringing separately.|
|T07|Width sweep on mono noise, sine, click and vocal. Null folded wet mid against Width=0. Duck a steady wet test bus with dry gated speech and −12 dBFS sustained 1 kHz.|Mono error peak ≤2e−6 at normal levels with protection inactive. At full Duck expect near 18 dB after settling and <1 dB remaining after .8 s silence. Confirm identical pre-output tape states.|
|T08|Ripple impulse with d=3,5.25,12 and λ=2. Extract delays before LP then evaluate audible return.|Anchor .2, weights sum .8±1e−5, sorted time centers, smooth last-tap birth. Check LP state and fractional delay on failures.|
|T09|Isolate each resonator, excite at −60 dBFS impulse. Fit analytic exponential envelope before knee and feedback. Repeat at notes 36,57,81 and materials 0,.5,1.|Fundamental within 1 cent and T60 within 1% in static double reference. No mode reappearing above Nyquist. Check signs, sample rate and energy normalization.|
|T10|Fold timestamps or rising chirp, 100 ms Scale and h=.3,.4,.5, a=0,.5,1.|At full depth negative read velocity for all three. Match §17 duration within two samples. Depth zero identity. No jump at wrap; inspect first difference and filter cutoff changes.|
|T11|Grain with Size automation, Scatter endpoints, Pitch −12/0/+12 and deterministic grain log.|No future reads. Weight sum 2±1e−5 for settled cohort. Same seed and curve timeline repeat. Null at unison with zero scatter after settling.|
|T12|Pitch isolated 110,220,440,930.5 Hz then chords, sustained vowels, drums. Test ±12, −2, +7. Inspect central second and identity OLA.|Full engine steady monophonic target ≤3 cents, unshifted OLA residual below −100 dBr in float32 diagnostic. Track attacks and low-level phase noise. Debug centering, normalization and bin collisions.|
|T13|Use 100 Hz and 180 Hz harmonic pulse trains through three parallel resonators centered at 700/1220/2600 Hz with 90/110/180 Hz bandwidth. Formant 0 versus 100%, shifts ±5. Compare 1/6-octave smoothed log spectra after level matching, 300–3500 Hz.|Require reduced median absolute spectral-envelope error on at least three of four clips with no unstable boost. Confirm with real vowels. Escalate weak results before locking Formant.|
|T14|120 BPM 1/4 gives 500 ms. Use a 300 ms 440 Hz burst. Shift −2, Amount 100%, f=.65. Analyze inner portions of first three isolated echoes.|POST ≈392 Hz each. LOOP ≈392,349.23,311.13 Hz, tolerance 8 cents after three passes. At f=0 both routes null. Check return source first.|
|T15|Same automation at host partitions 1,7,32,127,512,1024 and random. Re-encode exactly equivalent normalized curves with boundary values. Repeat with silence, seeks and loops.|Same seed, constant tempo and precision: peak residual ≤1e−5, identical discrete transitions and frame starts. If host tempo delivery differs log context before comparing.|
|T16|10,000 selector transitions, 1,000 preset transactions, invalid states, nonfinite controls, denormals and zero-size blocks under sanitizers.|No race, leak, invalid read, nonfinite propagation or allocation in process. Fault flags on injected exceptions only. No stale cartridge label.|
|T17|Windows validator and FL sequence §12. Compare realtime and offline with matched timeline and quality, reopen project from same transport point.|Clean validation, correct module/version, restored values and aligned renders within T15 tolerance where deterministic. No stale UI or lost tail. Record host exceptions.|
|T18|Hardware session, timing/memory matrix §14, visual captures §13. Run with editor closed, idle and switching.|Meet declared budgets or flag shortfall. No new audio instability from UI. No clipped labels. Compare screenshots and motion against actual reference inventory.|
|T19|Blind listening §15.2 and owner review.|Provide randomized renders and key, dates and decisions. Mark pending until heard. Do not convert objective passage to endorsement.|

### 15.2 Owner listening and PluginDoctor protocol

Use owned or authorized recordings. Ask for a dry 10–20 s melodic rap line with breaths, a sustained sung line, a fast delivery, optional processed doubles and a dense beat when available. Keep raw assets local to approved test storage. If unavailable, complete synthetic tests and mark real-vocal and commercial comparisons pending. Match sample rates, channel layout, input trim and project tempo. Disable downstream limiting, normalization and dither. Export float WAV with pre-roll and tails.

1. Record an actual reference screenshot and settings log for each authorized EchoBoy bounce, including style, BPM source, division, cuts, saturation, Mix and feedback. Render dry, wet-only one repeat, wet-only repeating and real insert. Confirm 120/140 via impulse, never infer from the old image alone.
2. In PluginDoctor use wet-only Single, zero Feedback, no processor, Width and Duck zero. Compare low-level linear/phase sweeps with the bulk delay de-rotated, harmonic plots over input level and frequency, two-tone IM, oscilloscope bursts and performance. If impulse windows truncate the echo use the standalone harness. Hammerstein separation on a moving, memory-bearing system is diagnostic only. Repeat with deterministic drift off internally, then on for the actual sound.
3. Save three conditions A aligned linear, B NINAIVU, C commercial reference if available. First compare matched delay and wet loudness, then independently tune by ear for each phrase to test workflow. Record time to a usable setting. Align for analysis only. Preserve timing differences in musical audition. Match active-window wet RMS to ±0.1 dB with a static trim, record subjective loudness and recheck the combined dry mix. Use the same headphones and monitors at stable level.
4. Randomize order with recorded seed, conceal filenames and give repeated pairs including hidden duplicates. Score lyric clarity, body, depth, harshness, mono collapse, rhythmic fit, artifact distraction and preference. Include “no preference”. Distinguish ABX discrimination from preference. Use repeated sessions rather than claiming significance from a few clips. If the owner still reaches for EchoBoy for the ordinary slap, isolate the problem before claiming parity.
5. Give a compact sequence for feedback: raw vocal 1/32 at 140, move ±5 ms, match 120, increase Saturation, compare Width folded down, bring Duck up, then 1/4 throw through each cartridge. Preserve rough settings and comments per source. Label anonymous files by trial, maintain a separate answer key.

<a id="sec-16"></a>

## 16. Traceability and diagnosis

|Requirement|Specification|Phase|Verification and acceptance|
|---|---|---|---|
|Independent engine and repeatability|02,11,14|0–4|CLI builds without SDK. T01–16 and objective engine gate|
|Studio tape signature and slap|01,04,05|1–4|T01–04,T19. Tone and dynamics measured, owner preference pending until heard|
|Time, sync, Nudge and tape glide|03,04|2–5|T01–02,T15. Both example tempos and smooth rate bounds|
|Modes and dry integrity|02,03|3–5|T05–07. Ping Pong alternate, Dual independent, stereo preserved|
|Feedback and two routes|02,06|3–4|T05,T14. Bounded output and distinct return trajectories|
|Width and duck|06|3–4|T07. Mono null and independent tape history|
|Ripple, Resonance|07|3–4|T08–09. Tap distribution and modal pitch/decay|
|Fold, Grain|08|3–4|T10–11. Interior reversal and safe cloud|
|Clean Pitch plus granular pitch|08–10|3–4|T11–14. Coherence, formant qualification and timing display|
|State, bypass, automation, automation during exchange|03,11,12|3–7|T06,T15–17. Stable IDs, recalled hidden values and no discontinuities|
|Windows VST3 and FL Studio|12,14|5,7,8|T17, clean scan and full bundle from current revision|
|Vintage plates, motion, 4 Audio identity|13|6–7|T18. Every plate, scale and exchange captured|
|Performance and stability|11,14|4,7|T16,T18. Budgets and defect status documented|
|Delivery and evidence|14–17|8|Rebuild, test staged product, version and reports reconciled|

**Diagnostic order.** If a slap flams, inspect dry leakage, duplicated returns, latency compensation and FIR center first. If it sounds dull, compare LP stages at the same wet level before increasing drive. If repeats pump with Duck off, isolate the loop guard versus record detector. If high Feedback rings indefinitely, inspect impulse gain and resonator excitation before raising the safety threshold. If a click occurs only on preset selection, capture transition state and generation tags. If Pitch sounds hollow in parallel, inspect early-head timing, WOLA offset and unison handling. If CPU spikes recur at a precise interval, plot frame slices and coefficient updates against the callback timeline. Never hide a failure by suppressing its test.

<a id="sec-17"></a>

## 17. Numerical notebook and measured limits

### 17.1 What was run

With NumPy 2.3.5 and SciPy 1.17.0, the following Python probes were executed during specification development. They are executable research fixtures embedded in this document, not shipped DSP. Copy each fenced Python block to a separate file. No microphone recording, commercial plug-in or GPU is required. Recompute on the target machine and retain the output. Small rounding differences are expected.

|Probe|Observed result|Consequence|
|---|---|---|
|Kaiser interpolation, 129 fractional phases, 4096 real FFT|At unit speed 16 taps worst at 18 kHz/48 kHz ≈−0.190 dB. For 48 taps the minimum rounded to 0.000 dB and maximum over grid +.00095 dB. At 1.5× and 2×, 48-tap fold-band maxima −61.655 and −61.169 dB.|Use 48 as baseline. These are frozen kernels. Validate runtime LUT and modulation separately.|
|7013 Hz, .9 peak, tanh(3x)/3|After removing the fundamental and third, residual dBr at 1×,2×,4×,8× was −23.01, −51.92, −117.98, −122.89.|4× is the first candidate clearing −90 on this narrow probe. No blanket alias rejection claim.|
|Time controller without drift|5/50/500/2000 ms jumps to within .01 sample at 48 kHz took 162.312/257.708/1157.708/4157.708 ms in either direction.|Large tape bends have real travel time. Measure owner tolerance.|
|Complex modes|MIDI 36,57,81 at .12/1/4 s reached −60.000 dB at T60 in scalar double.|Tests the pole mapping alone.|
|Fold revision|Early design h=.68, A=.92·min(h,1−h) failed to reverse at full depth, minimum speed +.3199. Revised h=.30,.40,.50 and A=.92h gave reversal fractions .1542,.2054,.2567 with minimum −.4451.|Retain a backward portion at every full-depth setting.|
|Pitch single-region oracle|Four tones × five shifts. Largest estimated deviation .64 cent with .125 Hz bins. Worst fitted residual −60.9 dBr and largest fitted magnitude loss .120 dB.|Supports centered fractional scatter on steady sinusoids. Does not test polyphony, attacks, Formant or job deadlines.|
|Linearized loop and spread|At f=.94 the approximate fixed-path frequency screen peaked from .93644 to .93674 across five rates. Mono reconstruction error 5.56e−17 or lower at full spread, stereo correlation .6181 on the test noise.|No general nonlinear stability proof. Noise correlation does not predict vocal preference.|

### 17.2 Tape fixture readings

1 kHz coherent sine, 48 kHz, one second, last .5 s analyzed. The fixture includes the inverse, 4× FIR pair, fixed LP and HP, omits user EQ, delay, drift, external feedback and all processors. Input in peak dBFS. Entries are fundamental gain dB / H3 dBc / H5 dBc.

|Input|Saturation 0|Saturation .5|Saturation 1|
|---|---|---|---|
|−36|−.084 / −96.850 / −178.049|−.088 / −78.794 / −151.160|−.130 / −60.792 / −119.177|
|−18|−.116 / −60.891 / −119.166|−.390 / −43.210 / −83.683|−2.339 / −28.157 / −53.421|
|−6|−.585 / −37.484 / −72.165|−3.454 / −23.734 / −44.451|−10.860 / −19.279 / −35.293|

The top drive compresses loud notes strongly. At −6 dBFS the 10.86 dB fundamental reduction calls for a listening check of the upper travel. This is the proposed model's behavior, not an EchoBoy reading. The very low fifth harmonics are double-precision fixture results, not physical noise-floor claims.

**Reproduction details.** Use the NumPy default FFT normalization. The zero-phase resample_poly test isolates alias risk and does not measure causal latency. The causal lfilter tape probe tests a different question. The Pitch oracle isolates one region, uses the current-hop correction and omits the extra scheduling hop. It is intentionally simpler than the stereo tracker with trapezoidal correction. In the final linear screen the FIR response is the direct baseband term, excluding rate-conversion image paths. These limitations explain why the full T01–19 suite remains required.

### 17.3 Fractional read, oversampling, retiming and modes

```python
import numpy as np
from scipy.signal import firwin, freqz, resample_poly
db=lambda x:20*np.log10(np.maximum(np.abs(x),1e-15))
for T in (16,32,48,64):
 for v in (1,1.5,2):
  u=np.arange(129)[:,None]/128
  z=np.arange(1-T//2,T//2+1)-u
  c=1 if v==1 else 1/v-5/T
  b=np.sinc(c*z)*np.i0(8.6*np.sqrt(np.maximum(0,1-(2*z/T)**2)))
  b/=b.sum(1,keepdims=True)
  B=db(np.fft.rfft(b,4096))
  print('read',T,v,round(c,4),'max dB',round(B.max(),5),'at 18k/48k',round(B[:,1536].min(),3),'at .8c',round(B[:,round(2048*.8*c)].min(),3),'fold band max',round(B[:,int(np.ceil(2048/v)):].max(),3) if v>1 else '-')
fs=48000
x=.9*np.sin(2*np.pi*7013*np.arange(fs+2048)/fs)
for L in (1,2,4,8,16,32):
 if L>1:
  h=firwin(64*L+1, .94/L,window=('kaiser',9))
  w,H=freqz(h,worN=65536,fs=fs*L)
  y=resample_poly(np.tanh(3*resample_poly(x,L,1,window=h))/3,1,L,window=h)
  print('FIR',L,'pass dB',round(db(H[w<=20000]).min(),5),'stop dB',round(db(H[w>=26000]).max(),3))
 else:y=np.tanh(3*x)/3
 y=y[1024:-1024]
 Y=np.fft.rfft(y)
 Y[[7013,21039]]=0
 print('OS',L,'non harmonic dBr',round(db(np.linalg.norm(np.fft.irfft(Y))/np.linalg.norm(y)),2))
for delta in (5,50,500,2000):
 for sign in (-1,1):
  e=sign*delta*fs/1000
  i=0
  while abs(e)>.01:
   e-=.5*np.tanh(e/(.5*fs*.016))
   i+=1
  print('settle',sign*delta,round(i*1000/fs,3))
for m in [36,57,81]:
 f=440*2**((m-69)/12)
 for T in (.12,1,4):
  z=np.exp((-np.log(1000)/T+2j*np.pi*f)/fs)
  print('mode',m,T,round(db(z**round(fs*T)),5),round(np.angle(z)*fs/(2*np.pi),3))
```

### 17.4 Record circuit scalar reference

```python
import numpy as np
from scipy.signal import firwin,lfilter
fs=48000
def tape(x,s,L=4,mem=.085):
    F=fs*L
    h=firwin(64*L+1,.94/L,window=('kaiser',9))
    u=np.zeros(len(x)*L)
    u[::L]=x*L
    u=lfilter(h,[1],u)
    p=np.exp(-2*np.pi*3200/F)
    a=.55
    u=(1+a)*u-a*lfilter([1-p],[1,-p],u)
    g=.85*8**s
    e=0.; m=0.
    at=np.exp(-1/(.003*F))
    rel=np.exp(-1/(.09*F))
    b=np.exp(-1/(.000055*F))
    y=np.empty_like(u)
    for i,v in enumerate(u):
        c=at if v*v>e else rel
        e=c*e+(1-c)*v*v
        z=g*v/np.sqrt(1+(.08+.25*s)*g*g*e)
        m=b*m+(1-b)*np.tanh(z)
        y[i]=np.tanh(z+mem*(m-z))/g
    y=lfilter([1,-p],[1+a*p,-(1+a)*p],y)
    y=lfilter(h,[1],y)[::L]
    for f,hp in [(15200,False),(25,True)]:
        k=np.tan(np.pi*f/fs)
        y=lfilter(([1,-1] if hp else [k,k]),[1+k,k-1],y)
    return y
t=np.arange(48000)/fs
for s in (0,.5,1):
 for amp in (-36,-18,-6):
    x=10**(amp/20)*np.sin(2*np.pi*1000*t)
    y=tape(x,s)
    A=2*abs(np.fft.rfft(y[-24000:]))/24000
    print('sat',s,amp,'gain, H3,H5 relative',np.round([20*np.log10(A[500])-amp,*20*np.log10(A[[1500,2500]]/A[500])],3))
```

### 17.5 Single-peak transposition oracle

```python
import numpy as np
F,N=48000,1536
M,H=4096,N//8
w=.5-.5*np.cos(2*np.pi*np.arange(N)/N)
j=np.arange(-N//2,N//2)%M
def render(x,st):
    ratio=2**(st/12)
    y=np.zeros(len(x)+N)
    prev=None
    phase=0.
    for start in range(0,len(x)-N+1,H):
        buf=np.zeros(M)
        buf[j]=x[start:start+N]*w
        X=np.fft.rfft(buf)
        p=np.argmax(abs(X))
        omega=2*np.pi*p/M
        if prev is not None:
            omega+=np.angle(X[p]*prev[p].conjugate()*np.exp(-1j*omega*H))/H
            phase+=H*(ratio-1)*omega
        d=(ratio-1)*omega*M/(2*np.pi)
        k=int(np.floor(d))
        f=d-k
        Y=np.zeros_like(X)
        a=np.arange(1,len(X)-1)
        for q,g in enumerate([1-f,f]):
            b=a+k+q
            ok=(b>0)&(b<len(X)-1)
            Y[b[ok]]+=X[a[ok]]*g*np.exp(1j*phase)
        y[start+N:start+2*N]+=w*np.fft.irfft(Y)[j]/3
        prev=X
    return y[N:]
t=np.arange(2*F)/F
for f in (110,220,440,930.5):
 for st in (-12,-2,0,7,12):
    y=render(np.cos(2*np.pi*f*t),st)[F//2:-F//2]
    Y=abs(np.fft.rfft(y*np.hanning(F),8*F))
    fo=np.argmax(Y)/8
    target=f*2**(st/12)
    a=np.exp(2j*np.pi*target*np.arange(F)/F)
    fit=2*np.mean(a.conjugate()*y)
    print(f,st, 'Hz',fo,'cents',round(1200*np.log2(fo/target),2),'dB',round(20*np.log10(abs(fit)),3),'residual',round(20*np.log10(np.linalg.norm(y-(fit*a).real)/np.linalg.norm(y)),1))
```

### 17.6 Fold, pitch timing and Ripple checks

```python
import numpy as np
F=48000
for a in (0,.25,.5,1):
    sp=[]
    for h in (.30,.4,.5):
        u=np.arange(0,1,1/4800)
        dep=.92*a*h
        lag=np.where(u<h,dep*np.sin(np.pi*u/(2*h))**2,dep*np.sin(np.pi*(1-u)/(2*(1-h)))**2)
        v=1-4800*np.diff(np.r_[lag,0])
        sp.append((round(v.min(),4),round(v.max(),4),round((v<0).mean(),4)))
    print(a,sp)
for F in (44100,48000,88200,96000,192000):
    N=1536*(1 if F<=48000 else 2 if F<=96000 else 4)
    P=N+N//8
    D=F*60/1120
    print(F,D,P,round(D-P-64,3),round((P+64+32)*1000/F,3))
for den in (0,.11,.25,.9,1.):
    d=3+9*den
    j=np.arange(1,13)
    w=np.clip(d-j+1,0,1)*np.exp(-2*j/d)
    w*=.8/w.sum()
    print('ripple',d,round(sum(w),6),round(np.linalg.norm(w),4))
```

### 17.7 Linearized screen and mono invariant

```python
import numpy as np
from scipy.signal import freqz,firwin,lfilter
for F in (44100,48000,88200,96000,192000):
    w=np.linspace(0,np.pi,8193)
    fir=freqz(firwin(257,.94/4,window=('kaiser',9)),worN=w/4)[1]
    b=np.exp(-1/(.000055*F*4))
    y=fir**2*(.915+.085*(1-b)/(1-b*np.exp(-1j*w/4)))
    for f,hp in ((25,True),(15200,False)):
        k=np.tan(np.pi*f/F)
        y*=freqz(([1,-1] if hp else [k,k]),[1+k,k-1],worN=w)[1]
    print(F, 'linear screen',round(.94*max(abs(y)),7),'20/80/1k/8k/15k dB',np.round(np.interp([20,80,1000,8000,15000],w*F/(2*np.pi),20*np.log10(abs(y)+1e-15)),2))
F=48000
x=np.random.default_rng(42).normal(0,.1,F)
k=np.tan(np.pi*180/F)
z=lfilter([1,-1],[1+k,k-1],x)
def ap(x,pairs):
    for ms,a in pairs:
        c=np.zeros(round(F*ms/1000)+1)
        c[0]=1
        c[-1]=a
        x=lfilter(c[::-1],c,x)
    return x
s=.325*(ap(z,[(1.13,.47),(2.71,-.53),(4.37,.39)])-ap(z,[(1.79,-.42),(3.19,.51),(5.03,-.36)]))
print('mono max error',abs((x+s+x-s)*.5-x).max(),'correlation',np.corrcoef(x+s,x-s)[0,1])
```



<a id="sec-18"></a>

## 18. Research and implementation sources

Links identify the technical basis and the limits of what each item supports. Published work informs method choice. All parameter ranges, numerical gates, cartridge voicings, timing law and workflow decisions are specific engineering proposals unless explicitly identified as owner decisions. Vendor documentation is version-dependent. Record the pinned SDK and host build in every report.

|ID|Primary source or reference|Application|
|---|---|---|
|R01|Soundtoys, [EchoBoy user manual, v5](https://www.soundtoys.com/wp-content/uploads/EchoBoy-Manual.pdf), control panel and Single Echo sections|Reference terminology and operator workflow. No transfer-function inference.|
|R02|FabFilter, [Timeless 3 Help — Delay controls](https://www.fabfilter.com/help/timeless/using/delaycontrols)|Keep essential time, feedback, width and blend easy to reach.|
|R03|T. I. Laakso, V. Välimäki, M. Karjalainen and U. K. Laine, 1996, [Splitting the Unit Delay — Tools for Fractional Delay Filter Design](https://doi.org/10.1109/79.482137), IEEE Signal Processing Magazine|FIR and allpass tradeoff.|
|R04|Julius O. Smith III, [Doppler Simulation](https://www.dsprelated.com/freebooks/pasp/Doppler_Simulation.html), Physical Audio Signal Processing, online edition|Rate and pitch relationship.|
|R05|Julius O. Smith III, [Windowed Sinc Interpolation](https://dsprelated.com/freebooks/pasp/Windowed_Sinc_Interpolation.html), same online text|Arbitrary delay reconstruction and finite support.|
|R06|Jatin Chowdhury, 2019, [Real-Time Physical Modelling for Analog Tape Machines](https://dafx.de/paper-archive/2019/DAFx2019_paper_3.pdf), DAFx-19|Physical benchmark for selecting record, magnetic and playback stages.|
|R07|O. Mikkonen, A. Wright, E. Moliner, V. Välimäki, 2023, [Neural Modeling of Magnetic Tape Recorders](https://dafx.de/paper-archive/details/Wr-4rh7sj7ksIHvBvB6h4g), DAFx23|Separate nonlinear color from transport and noise when measuring.|
|R08|J. Kahles, F. Esqueda, V. Välimäki, 2019, [Oversampling for Nonlinear Waveshaping: Choosing the Right Filters](https://doi.org/10.17743/jaes.2019.0012), JAES 67(6)|Measure filters along with oversampling factor.|
|R09|Orchisama Das, 2024, [An Open-Source Stereo Widening Plugin](https://dafx.de/paper-archive/2024/papers/DAFx24_paper_92.pdf), DAFx24|Allpass versus velvet-noise decorrelation. NINAIVU uses a side-only difference for a simple mono invariant.|
|R10|D. Giannoulis, M. Massberg, J. D. Reiss, 2012, [Digital Dynamic Range Compressor Design — A Tutorial and Analysis](https://aes.org/publications/elibrary-page/?id=16354), JAES 60(6)|Detector and smoothing distinctions.|
|R11|Julius O. Smith III, [Transfer Function Models](https://www.dsprelated.com/freebooks/pasp/Transfer_Function_Models.html) and [Damping and Tuning Parameters](https://www.dsprelated.com/freebooks/pasp/Damping_Tuning_Parameters.html), Physical Audio Signal Processing|Modal decomposition and pole interpretation.|
|R12|J. Laroche, M. Dolson, 1999, [New Phase-Vocoder Techniques for Pitch-Shifting, Harmonizing and Other Exotic Effects](https://doi.org/10.1109/ASPAA.1999.810857), IEEE WASPAA|Shift spectral regions together to preserve within-peak phase.|
|R13|E. S. Ottosen, M. Dörfler, 2016 preprint, [A Phase Vocoder Based on Nonstationary Gabor Frames](https://arxiv.org/abs/1612.05156)|Transient and phase-coherence considerations. Our fixed frame scheme differs.|
|R14|A. Röbel, X. Rodet, 2005, [Efficient Spectral Envelope Estimation and Its Application to Pitch Shifting and Envelope Preservation](https://dafx.de/paper-archive/details/EDSTSaO17Gd_0LV03iwDfw), DAFx|Envelope estimation challenger and ringing concerns.|
|R15|Steinberg, [IParamValueQueue](https://steinbergmedia.github.io/vst3_doc/vstinterfaces/classSteinberg_1_1Vst_1_1IParamValueQueue.html) and [IParameterChanges](https://steinbergmedia.github.io/vst3_doc/vstinterfaces/classSteinberg_1_1Vst_1_1IParameterChanges.html)|Normalized ramps, offsets and prior value at −1.|
|R16|Steinberg, [ProcessContext](https://steinbergmedia.github.io/vst3_doc/vstinterfaces/structSteinberg_1_1Vst_1_1ProcessContext.html) and [AudioBusBuffers](https://steinbergmedia.github.io/vst3_doc/vstinterfaces/structSteinberg_1_1Vst_1_1AudioBusBuffers.html)|Tempo validity flags and channel buffers.|
|R17|Steinberg, [IAudioProcessor](https://steinbergmedia.github.io/vst3_doc/vstinterfaces/classSteinberg_1_1Vst_1_1IAudioProcessor.html) and [Processing FAQ](https://steinbergmedia.github.io/vst3_dev_portal/pages/FAQ/Processing.html)|Host latency, tails and processing lifecycle.|
|R18|Steinberg, [VST 3 SDK repository](https://github.com/steinbergmedia/vst3sdk)|SDK provenance, submodule pinning, sample hosts and validator.|
|R19|Steinberg, [Creating a CMake plug-in project from scratch](https://steinbergmedia.github.io/vst3_dev_portal/pages/Tutorials/Creating%2Ba%2Bplug-in%2Bfrom%2Bscratch.html)|Native CMake integration and resource packaging.|
|R20|Steinberg, [VST3EditorDelegate](https://steinbergmedia.github.io/vst3_doc/vstgui/html/class_v_s_t_g_u_i_1_1_v_s_t3_editor_delegate.html)|Custom VSTGUI views and editor lifetime.|
|R21|PortAudio, [V19 API callback contract](https://files.portaudio.com/docs/v19-doxydocs/portaudio_8h.html)|Real-time engineering guidance, no PortAudio dependency.|
|R22|JUCE, [AudioProcessor reference](https://docs.juce.com/master/classjuce_1_1AudioProcessor.html)|Alternative adapter and block lifecycle comparison.|
|R23|Image-Line, [FL Studio Plugin Wrapper manual](https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/plugins/wrapper.htm)|Variable blocks, reset and wrapper-specific host checks.|
|R24|Microsoft, [QueryPerformanceCounter](https://learn.microsoft.com/en-us/windows/win32/api/profileapi/nf-profileapi-queryperformancecounter)|Windows interval measurement.|
|R25|Barry Truax, 1988, [Real-Time Granular Synthesis with a Digital Signal Processor](https://doi.org/10.2307/3679938), Computer Music Journal 12(2), and [Granulation of Sampled Sound](https://www.sfu.ca/~truax/gsample.html)|Windowed grain populations, duration and density as independent design dimensions.|

