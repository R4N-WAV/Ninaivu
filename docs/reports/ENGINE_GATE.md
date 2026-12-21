# Engine acceptance gate (generated, revision 62bbf34d2361)

Environment: Linux x86_64 container, Intel Xeon @ 2.10 GHz (4 vCPU), gcc 13.3 -O3, float32 I/O. **Not** the reference Windows machine.

| Test | Title | Verdict | Selected measurements |
|---|---|---|---|
| P01_registry | Parameter registry mappings, ties upward, divisions and sync arithmetic (§03.1) | **PASS** | geometric_roundtrip_max_err=1.11e-16; time_u0=5; time_u1=4000; ms_140_1_32=53.57; ms_120_1_32=62.5; ms_140_1_32_nudge5=58.57 |
| P02_sinc_table | 48-tap Kaiser table vs double reference, unity DC, exact integral read, cutoff law (§04.2) | **PASS** | phase_interp_max_abs_c1=3.177e-07; cutoff_grid_interp_max_abs=0.0002472; passband_response_dev_db=0.006714; dc_gain_err=8.728e-08; cut_1.0=1; cut_1.001=1 |
| P03_history | Mirrored ring: wrap seams, invalid history zero, O(1) invalidation, cubic exactness | **PASS** | cubic_rel_err=3.284e-08 |
| P04_oversampling_fir | 257-tap Kaiser(9) FIR equals scipy.signal.firwin(257,.94/4) (§05.2) | **PASS** | h128_err=0; h0_err=0; h100_err=1.735e-18; h127_err=2.776e-17; dc_sum_err=1.11e-15; symmetry_err=0 |
| P05_prng | xorshift32 <<13 >>17 <<5 from 0x4E494E41 matches the reference sequence (§08.2) | **PASS** |  |
| P06_fft | In-house radix-2 FFT: impulse, scale, DFT agreement, sliced execution equals monolithic | **PASS** | impulse_flat_err_M64=0; impulse_flat_err_M4096=0; impulse_flat_err_M16384=0; float_fft_rel_err=4.874e-08 |
| P07_smoother | One-pole smoother time constant and exact endpoint snap (§03.2) | **PASS** | after_tau=0.6321; samples_to_exact=3869 |
| P08_transport_law | Bounded retiming law: settle times vs §17, speed bound, drift bounds (§04.1) | **PASS** | settle_ms_-5=162.3; settle_ms_5=162.3; settle_ms_-50=257.7; settle_ms_50=257.7; settle_ms_-500=1158; settle_ms_500=1158 |
| P09_state_chunk | NNV1 chunk: round trip, fixtures, transactional rejection (§12.2) | **PASS** | chunk_bytes=436; truncations_rejected_or_valid_prefix=436 |
| P10_scalar_regression | Optimised (8-lane) dot products vs strict scalar reference on full renders (§14.2) | **PASS** | base_residual_dbr=-132.7; base_peak_abs_diff=4.098e-08; Ripple_residual_dbr=-133.8; Ripple_peak_abs_diff=2.98e-08; Resonance_residual_dbr=-133; Resonance_peak_abs_diff=2.887e-08 |
| S01_modes | Single preserves stereo; Ping Pong mono starts left and alternates; Dual independent; antiphase | **PASS** | pingpong_first_L=0.1994; pingpong_second_R=0.09508; dual_L_echo_ms=100; dual_R_echo_ms=150; pingpong_antiphase_peak=0; pingpong_antiphase=documented: injected mid of an antiphase stereo source vanishes |
| S02_bank_recall | §03.1 bank example: Grain Pitch +7 survives Pitch edit and save/restore; 132 never edits 140 | **PASS** | grain_pitch_after_recall=7; pitch_shift_after_recall=-2 |
| S03_exchange | Exchange: 12 ms out, warm-up, 18 ms in; coalescing; reversal; smooth; editor-free | **PASS** | sounding_after_coalesce=2; exchanges_count=1; exchanges_after_reversal=1; sounding_after_reversal=2; pitch_exchange_total_samples=4704; exchange_max_step=0.06159 |
| S04_tempo | Tempo fallback (last valid, then 120), Free ignores Nudge, limit indicator, host tempo change bends | **PASS** | first_use_fallback_ms=72.5; valid_140_nudge10_ms=63.57; last_valid_after_invalid_ms=63.57; free_ignores_nudge_ms=80 |
| S05_pitch_timing | Pitch timing ledger: P per rate (§10.1), 10 ms fully wet -> 38 ms, dry never acquires P | **PASS** | P_44100=1728; min_ms_44100=41.36; P_48000=1728; min_ms_48000=38; P_88200=3456; min_ms_88200=40.27 |
| S06_memory_lifecycle | Private memory <= 8 MiB @48k, shared table counted once, 0/1-frame and cold start | **PASS** | private_bytes_48k=2.093e+06; shared_bytes=1.28e+07; private_bytes_192k=8.215e+06; tail_samples_48k=4.421e+07 |
| T01_timing | Impulse centre error <= .05 sample at 5, 53.571429, 62.5, 4000 ms, +5 ms nudge (§15 T01) | **PASS** | free_5ms_err_samples=-1.432e-09; sync140_1_32_err_samples=4.371e-07; sync120_1_32_err_samples=-1.432e-09; sync140_1_32_nudge+5_err_samples=4.371e-07; free_4000ms_err_samples=-1.426e-09; sync140_1_32_44k1_err_samples=-5.561e-08 |
| T02_retiming | Delay ramps of +-.1 samples/sample bend a 1 kHz tone to 900/1100 Hz; hold returns within 1 cent | **PASS** | ramp_freq_plus=900; hold_cents_plus=-6.606e-07; ramp_freq_minus=1100; hold_cents_minus=-5.223e-07; jump_speed_min=0.4997; jump_speed_max=1 |
| T03_tape_fixture | Frozen §17.2 tape fixture: gain within .05 dB, H3 within 1 dB above -90 dBc; IMD and DC | **PASS** | sat0_in-36_gain_db=-0.08367; sat0_in-36_h3_dbc=-96.83; sat0_in-18_gain_db=-0.1165; sat0_in-18_h3_dbc=-60.89; sat0_in-6_gain_db=-0.5846; sat0_in-6_h3_dbc=-37.48 |
| T04_oversampling | 7013 Hz stress: isolated 4x tanh residual < -90 dBr; full model vs 16x oracle | **PASS** | tanh3_L4_nonharmonic_dbr=-118; tanh3_L2_nonharmonic_dbr=-51.92; f1013_sat12_prod_nonharmonic_dbr=-141.1; f1013_sat12_prod_vs_16x_total_diff_dbr=-60.09; f1013_sat100_prod_nonharmonic_dbr=-108.2; f1013_sat100_prod_vs_16x_total_diff_dbr=-56.27 |
| T05_feedback | Linear returns 1,.5,.25 within .001; f=.94 every mode finite, decaying, no emergency cut | **PASS** | ratio_2_1=0.5; ratio_3_1=0.25; ratio_4_1=0.125; peak_ratio_2_1=0.4927; peak_ratio_3_1=0.2445; mode0_50ms_first_window_peak=0.008085 |
| T06_identities | Mix 0 and settled bypass copy dry bit-exactly; processor off == Amount 0; POST==LOOP at f=0 | **PASS** |  |
| T07_width_duck | Width mono fold null <= 2e-6; duck ~18 dB and < 1 dB after .8 s silence; tape unaffected | **PASS** | mono_null_noise=2.98e-08; side_peak_full_width_noise=0.2673; mono_null_sine=2.98e-08; side_peak_full_width_sine=0.3481; mono_null_click=2.98e-08; side_peak_full_width_click=0.1393 |
| T08_ripple | Ripple anchor .2, weights .8 +-1e-5, sorted lags, smooth last-tap birth (§07.1) | **PASS** | d3.00_weight_sum=0.8; d3.00_first_lag_ms=24.69; d3.00_last_active_lag_ms=110; d5.25_weight_sum=0.8; d5.25_first_lag_ms=12.11; d5.25_last_active_lag_ms=110 |
| T09_resonance | Modal fundamental within 1 cent, T60 within 1%, no mode above .45 Nyquist (§07.2) | **PASS** | F48000_n36_m0_T0.12_cents=0; F48000_n36_m0_T0.12_t60_drop_db=-60; F48000_n36_m0_T1.00_cents=3.844e-13; F48000_n36_m0_T1.00_t60_drop_db=-60; F48000_n36_m0_T4.00_cents=0; F48000_n36_m0_T4.00_t60_drop_db=-60 |
| T10_fold | Fold full depth reverses for h=.3,.4,.5; fractions match §17 within 2 samples; depth 0 identity | **PASS** | h30_reverse_fraction=0.154; h30_min_speed=-0.4451; h30_max_speed=1.619; h30_max_lag_step_samples=1.445; h40_reverse_fraction=0.2052; h40_min_speed=-0.4451 |
| T11_grain | Grain: no future reads, weight sum 2 +-1e-5, deterministic, exact unison null | **PASS** | p-12_s0_wsum_min=2; p-12_s0_wsum_max=2; p-12_s0_min_lag_ok=1568; p-12_s100_wsum_min=2; p-12_s100_wsum_max=2; p-12_s100_min_lag_ok=9938 |
| T12_pitch | Steady monophonic target <= 3 cents; identity OLA residual < -100 dBr; no deadline miss | **PASS** | f110_st-12_cents=3.421e-05; f110_st-12_level_db=1.597; f110_st-2_cents=-6.729e-06; f110_st-2_level_db=0.2458; f110_st7_cents=2.272e-05; f110_st7_level_db=-3.277 |
| T13_formant | Formant 100% reduces median envelope error vs 0% on >= 3 of 4 synthetic vowel clips | **PASS** | f0_100_st-5_err_formant0_db=15.07; f0_100_st-5_err_formant100_db=10.62; f0_100_st-5_clamp_hits=1.788e+05; f0_100_st-5_level_change_db=-1.502; f0_100_st5_err_formant0_db=15.69; f0_100_st5_err_formant100_db=11.44 |
| T14_post_loop | 120 BPM 1/4, -2 st, f=.65: POST 392 Hz each; LOOP 392/349.23/311.13 within 8 cents | **PASS** | post_echo1_cents_vs_392=0.2209; loop_echo1_cents=0.2209; post_echo1_hz=392.1; loop_echo1_hz=392.1; post_echo2_cents_vs_392=0.2289; loop_echo2_cents=0.1362 |
| T15_partitions | Identical output across host partitions 1,7,32,127,512,1024,random (peak residual <= 1e-5) | **PASS** | cart4_voice_A_exact_curves_peak_residual=0; cart4_voice_B_partition0_first_diverging_sample=4.501e+04; cart4_voice_B_partition2_first_diverging_sample=4.501e+04; cart4_voice_B_reencoded_curves_peak_residual=0.05872; cart4_silent_A_exact_curves_peak_residual=0; cart4_silent_B_reencoded_curves_peak_residual=0 |
| T16_stress | 10,000 selector transitions, 1,000 presets, nonfinite/invalid input, zero frames: no alloc, finite | **PASS** | transitions=1e+04; presets=1000; allocations_in_process=0; nonfinite_inputs_sanitized=391; exchanges=882; sounding_after_settle=2 |

## ASan + UBSan (RelWithDebInfo)

```
100% tests passed, 0 tests failed out of 32

Total Test time (real) = 352.77 sec
exit=0
```

## Callback timing (this container; NOT certification)

|Case|F|p99 µs|p99 % of deadline|max µs|misses|
|---|---|---|---|---|---|
|silence/B32|48000|2.8|0.42|24.1|0|
|silence/B128|48000|21.4|0.80|35.5|0|
|silence/B512|48000|49.1|0.46|72.7|0|
|base/B32|48000|34.4|5.17|300.9|0|
|base/B128|48000|107.9|4.04|1096.3|0|
|base/B512|48000|386.3|3.62|737.1|0|
|fulldrive/B32|48000|35.5|5.32|141.0|0|
|fulldrive/B128|48000|107.9|4.05|146.5|0|
|fulldrive/B512|48000|398.0|3.73|716.5|0|
|dualwide/B32|48000|35.7|5.36|79.8|0|
|dualwide/B128|48000|104.7|3.93|168.1|0|
|dualwide/B512|48000|396.5|3.72|405.1|0|
|Ripple/B32|48000|43.4|6.51|86.3|0|
|Ripple/B128|48000|141.8|5.32|186.4|0|
|Ripple/B512|48000|530.8|4.98|547.2|0|
|Resonance/B32|48000|40.7|6.10|127.2|0|
|Resonance/B128|48000|128.5|4.82|229.6|0|
|Resonance/B512|48000|455.1|4.27|459.0|0|
|Fold/B32|48000|49.2|7.38|154.5|0|
|Fold/B128|48000|141.3|5.30|171.1|0|
|Fold/B512|48000|529.3|4.96|589.0|0|
|Grain/B32|48000|40.9|6.14|137.6|0|
|Grain/B128|48000|133.9|5.02|206.9|0|
|Grain/B512|48000|546.5|5.12|649.4|0|
|Pitch/B32|48000|83.6|12.54|229.3|0|
|Pitch/B128|48000|259.6|9.73|314.3|0|
|Pitch/B512|48000|915.0|8.58|1000.8|0|
|Ripple_loop/B32|48000|45.9|6.88|111.6|0|
|Ripple_loop/B128|48000|142.2|5.33|205.5|0|
|Ripple_loop/B512|48000|511.6|4.80|577.0|0|
|Resonance_loop/B32|48000|43.1|6.47|109.8|0|
|Resonance_loop/B128|48000|136.8|5.13|188.7|0|
|Resonance_loop/B512|48000|491.3|4.61|506.7|0|
|Fold_loop/B32|48000|49.0|7.35|146.6|0|
|Fold_loop/B128|48000|143.0|5.36|205.9|0|
|Fold_loop/B512|48000|530.9|4.98|538.1|0|
|Grain_loop/B32|48000|81.2|12.17|255.2|0|
|Grain_loop/B128|48000|132.6|4.97|190.4|0|
|Grain_loop/B512|48000|478.1|4.48|523.7|0|
|Pitch_loop/B32|48000|86.6|12.98|120.1|0|
|Pitch_loop/B128|48000|255.1|9.57|298.1|0|
|Pitch_loop/B512|48000|921.8|8.64|2674.7|0|
|base/B512|44100|385.2|3.32|760.2|0|
|Pitch/B512|44100|942.7|8.13|1088.4|0|
|base/B512|88200|388.5|6.71|404.2|0|
|Pitch/B512|88200|962.5|16.61|1094.2|0|
|base/B512|96000|367.7|6.89|441.7|0|
|Pitch/B512|96000|949.8|17.81|1010.6|0|
|base/B512|176400|394.9|13.62|422.2|0|
|Pitch/B512|176400|1075.0|37.07|1401.2|0|
|base/B512|192000|388.7|14.58|660.2|0|
|Pitch/B512|192000|1042.1|39.08|1794.6|0|
|Pitch/irregular|48000|895.6|38.05|2036.1|0|
|base/irregular|48000|343.1|14.57|384.2|0|

Remaining gates: T17 (Windows/FL), T18 (reference hardware, UI captures), T19 (owner listening) — see docs/LIMITATIONS.md.
