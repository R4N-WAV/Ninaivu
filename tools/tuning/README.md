# Tuning bench for the Updated voice

Not part of the product or of CTest. Everything here drives the shipping engine library through its bench hooks
(`Engine::setVoicing`), so a candidate is measured in place, never in a copy.

```bash
cmake -S . -B build/core -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build/core --target nnv_engine
mkdir -p build/tuning && cd build/tuning && cp ../../tools/tuning/*.py .
for t in rend pack_section5 alias; do g++ -std=c++20 -O3 -I../../engine/include ../../tools/tuning/$t.cpp ../core/engine/libnnv_engine.a -o $t; done
pip install numpy scipy praat-parselmouth; pip download --no-deps --no-binary :all: praat-parselmouth==0.4.7 && tar xzf praat*0.4.7.tar.gz
python3 fixtures.py praat_parselmouth-0.4.7/docs/examples/audio    # voxA (tuning), voxB (held out), drums, gtr, bass
python3 tape_candidates.py; python3 cartridge_levels.py; python3 resonance.py
./pack_section5 > y && python3 pack_section5.py y                   # the v0.2.0 data pack's section 5 stress case
./alias > al && python3 alias.py
```

The voice is recorded speech (44.1 kHz words from the praat-parselmouth documentation, GPL, not redistributed here)
set to a melody and a 140 BPM rhythm. It is not the owner's vocal. No listening result is claimed anywhere.
