# Phase 1 numerical reference environment

- Python 3.13.18 (`python3 -I`), NumPy 2.3.5, SciPy 1.17.0 (pinned exactly as §17.1)
- Container: Linux 6.18 x86_64, Intel Xeon @ 2.10 GHz, 4 vCPU (NOT the reference i5-11600K)
- Fixtures extracted verbatim from the data pack fenced blocks (sha256 of pack: b3c3417a…cdad0)

## Comparison with §17

| Probe | §17 claim | Reproduced | Verdict |
|---|---|---|---|
| p1 Kaiser read 16 taps @18k unit speed | ≈ −0.190 dB | −0.190 dB | match |
| p1 48 taps max over grid | +0.00095 dB | +0.00095 dB | match |
| p1 48 taps fold-band 1.5×/2× | −61.655 / −61.169 dB | −61.655 / −61.169 dB | match |
| p1 7013 Hz tanh OS 1/2/4/8× | −23.01/−51.92/−117.98/−122.89 dBr | identical | match |
| p1 controller settle 5/50/500/2000 ms | 162.312/257.708/1157.708/4157.708 ms | identical, symmetric | match |
| p1 complex modes 36/57/81 @ .12/1/4 s | −60.000 dB at T60 | −60.0 all nine | match |
| p2 tape table (9 cells) | §17.2 table | identical to 3 decimals | match |
| p3 pitch oracle worst residual / cents / loss | −60.9 dBr / .64 ct / .120 dB | −60.9 (110 Hz +7) / .64 ct / .120 dB | match |
| p4 fold reversal fractions h=.3/.4/.5 | .1542/.2054/.2567, min −.4451 | identical | match |
| p4 pitch timing table | §10.1 table | identical | match |
| p4 ripple weight sums | .8 | .8 all | match |
| p5 linear screen peak | .93644–.93674 | .9364445–.9367343 | match |
| p5 mono error / correlation | ≤5.56e−17 / .6181 | 5.55e−17 / .6181 | match |

## Notes on scope (no discrepancy, recorded for traceability)

- §08.1 "reversal region ≈51.35% of h·L": .1542/.30=.514, .2054/.40=.5135, .2567/.50=.5134. Consistent.
- p1 uses zero-phase `resample_poly`; it says nothing about causal latency (as §17.2 notes).
- p3 is a single-peak oracle using current-hop correction; it does not exercise the stereo tracker,
  trapezoidal correction, onsets, Formant or job slicing. The C++ T12–T14 tests cover those.
- p5 screen excludes rate-conversion image paths; it is a screen, not a nonlinear stability proof.
