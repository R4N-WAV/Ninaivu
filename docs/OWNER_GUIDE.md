# Owner evaluation — a few minutes, in FL Studio on the Windows machine

Nothing here has been heard by you yet; the sound is **not** owner-approved. Use your own raw vocal
(melodic rap / R&B line with breaths) and the beat it belongs to. Keep FL's master free of limiting.

1. **140 BPM, 1/32.** Insert NINAIVU on the vocal. Mode SINGLE, SYNC, TIME 1/32 (display 53.57 ms),
   Feedback 0, Saturation ≈ 12 %, Mix 15–25 %. Play with the drums, then solo the vocal.
2. **Tune Nudge.** Move NUDGE ±5 ms (display 58.57 ms at +5). The dry vocal must not move; only the
   double sits earlier/later in the pocket. Note the setting you like for this take.
3. **Switch the project to 120 BPM.** The double becomes 62.50 ms. Listen for the tape bend while it
   glides; it should settle without a click.
4. **Single low-drive echo.** Mix 100 % for a moment (wet only), Feedback 0: one coloured repeat. Is the
   front of each word still focused? Return Mix to taste.
5. **Turn up Saturation** slowly to 100 %. Loud syllables compress strongly at the top of the travel
   (by design ≈ −11 dB on a −6 dBFS tone): judge whether the upper travel is useful.
6. **Width.** Raise WIDTH to 100 %, then fold FL's master to mono: the double should not disappear.
7. **Ducking.** Speak/sing through DUCK 60–80 %: repeats should drop under words and return in gaps.
8. **Cartridges.** Set TIME 1/4, Feedback 40 %, turn ON, Amount 70 %, send one phrase through
   Ripple, Resonance, Fold, Grain and Pitch (watch the plate exchange). Resonance can ring louder than
   the voice on in-tune held notes (L-05).
9. **Pitch POST vs LOOP** on an isolated throw: Shift −2. POST: every repeat −2. LOOP: −2, −4, −6 …
   Try Formant 0 % vs 100 % on a held vowel (Formant is conditional, L-04).

If anything fails or sounds wrong, note **the phrase, the tempo, and the exact settings** (or save the
FL project) — those reproduce exactly through the NNV1 state chunk. Synthetic stand-in renders of the
same steps can be regenerated with `tools/scripts/render_listening.py` (see docs/BUILD.md).
