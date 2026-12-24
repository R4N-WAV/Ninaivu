Ninaivu 0.4.0 for Windows (VST3, 64-bit): the first echo can open around the voice, held notes stay whole in Grain, and right-click types a value. Songs you already saved keep the sound they have.

**Sound**
- *Vocal Space* is a new preset bank: an eighth and a slap, each open and centered, a send, and Grain on held notes.
- ⋯ > *Space*: split between the ears (0 to 25 ms), wet level, a Mix that keeps the voice up, and movement for Grain. The split works with SINGLE and OUTPUT ONLY.
- Grain no longer drops out on held notes.
- Init and the older presets are unchanged.

**Panel**
- Right-click a knob to type its value: `37,5%`, `1.2 kHz`, `1/8D`, `A3 +25 ct`. Shift+right-click opens your host's menu.
- The window is a little lower.

**Your old projects**
- They sound exactly as before. To move one to the new sound (or back): ⋯, *Use new sound (0.4)*.
- **Going back to 0.3.0:** 0.3.0 does not open a project saved on the new sound. Switch it off in each instance and save a copy first.

**Install**
- **Ninaivu-0.4.0-Windows-x64-Setup.exe**: close your DAW, run it, then rescan plug-ins. Windows may say *Windows protected your PC*: click *More info* > *Run anyway* (the installer is not code-signed).
- **Ninaivu-0.4.0-VST3-Windows-x64.zip**: portable; copy NINAIVU.vst3 into C:\Program Files\Common Files\VST3.
- **r4n-manifest.json**: used by the launcher to install, verify and repair this exact build.

Not checked before release: FL Studio and other hosts on Windows, and listening by ear.
