# Trying 0.4.0 in FL Studio

**Keep a way back.** Save copies of the songs you use. Close FL, run the 0.4.0 setup, rescan. 0.3.0 does not open anything saved on the new sound, and every new instance is on it. Before going back: ⋯, switch *Use new sound (0.4)* off in each instance, save, then run the 0.3.0 setup.

1. **An old song first.** It should sound the same.
2. **The slap, 140 BPM.** Dry centered vocal, preset *Vocal Slap Open*, then *Vocal Slap Center*. Only the split differs. Listen for doubled consonants.
3. **The eighth.** *Vocal Eighth Open* and *Vocal Eighth Center*. Then your Studio Tape at the same note, matched in level. Raise FEEDBACK: every repeat should keep the same distance.
4. **In mono.** Fold the master. If the echo gets thin, try 4 ms or *Center* in ⋯ > *Space*.
5. **Grain.** *Grain Held Vowel* on a held note: it should stay whole. *Grain Moving Vowel* is the same with movement.
6. **As a send.** *Vocal Send Open*.
7. **Right-click** any knob, type, Enter. Shift+right-click: FL's own menu.

**Blind comparison.** Six dry excerpts of 8 to 12 s (rap, held vowel, lead with s-sounds, sparse slap line, doubled hook, stereo keys; 48 kHz WAV), and the same six through Studio Tape. `tools/space/audition.py` makes the set and keeps the key apart. Init changes only if the open echo wins there.
