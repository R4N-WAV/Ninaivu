# Known limitations and pending items (v0.1.0 development)

| ID | Item | Status |
|---|---|---|
| L-01 | No Windows x64 build, FL Studio session, SDK validator on Windows, or reference i5-11600K timing has been run. | **Blocked** in this environment. Commands supplied in docs/BUILD.md. |
| L-02 | CPU figures come from a 2.1 GHz Xeon container with background noise; they are not certification numbers. | Pending on the reference machine (T18). |
| L-03 | Pitch output can diverge (≤ 0.035 peak in T15-B) when equivalent automation curves differ by ~1e−16 in normalized value (host block re-encoding); discrete peak/track decisions amplify ulp differences. Bit-identical curves are block-independent (T15-A residual 0). | Open. Candidate mitigations: hysteresis on peak/region decisions. |
| L-04 | Formant passes T13 on synthetic vowels (4/4 clips improved, level −1.5…−3.1 dB) but has not been confirmed on real vowels. | **Conditional**: owner material needed. |
| L-05 | Resonance on an in-tune sustained note rings ≈9 dB above the input (bounded by the 1.25 knee). | Owner listening decision. |
| L-06 | All listening renders use deterministic synthetic voice/drum stand-ins. No owner vocal, EchoBoy bounce or blind test exists. | T19 pending. |
| L-07 | The 4 Audio mark and 4 UI KIT were not supplied. | Any editor uses a labelled temporary wordmark. |
| L-08 | Full model vs 16× oracle differs by ≈ −60 dBr at 1 kHz, dominated by linear discretisation of the 55 µs memory pole (not aliasing; non-harmonic residual ≤ −75 dBr gate passes). | Accepted; reported in T04. |
