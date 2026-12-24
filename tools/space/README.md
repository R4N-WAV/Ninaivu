# Measurements behind 0.4.0

Not part of the product or of CTest. `capi.cpp` drives the shipping engine with every switch open; the probes and estimators are the campaign's (reference p. 4).

```bash
cmake -S . -B build/core -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build/core --target nnv_engine
g++ -std=c++20 -O3 -ffp-contract=off -shared -fPIC -Iengine/include -Ibuild/core/generated tools/space/capi.cpp build/core/engine/libnnv_engine.a -o build/space.so
g++ -std=c++20 -O3 -ffp-contract=off -Iengine/include tools/space/cpu.cpp build/core/engine/libnnv_engine.a -o build/cpu
g++ -std=c++20 -O3 -ffp-contract=off -Iengine/include tools/space/pitch_pair.cpp build/core/engine/libnnv_engine.a -o build/pitch_pair
pip install numpy scipy pillow; export NNV_LIB=$PWD/build/space.so; cd tools/space
```

| Script | Answers |
|---|---|
| `t01.py`, `t01_timing.py` | split, law and trim apart and together; arrivals, leakage, blocks, Mix sweep, mono nulls (T01) |
| `t02.py diagnose` | why held notes dip: window sum, cancellation (T02) |
| `t02.py arms`, `blend`, `sizes`, `pitch`, `rates`, `seeds`, `clicks`, `whistle`, `exact` | search arms and their guards (T02) |
| `motion.py grain`, `families`, `stereo`, `resonance`, `clicks`; `pitch_pair` | movement and the four other cartridges (T04) |
| `parity.py` | alternating repeats, linear model only |
| `t08.py` | sidebands, harmonics, 7 + 8 kHz, first-echo response (T08) |
| `cpu CASE BLOCK SECONDS [RATE] [INSTANCES]` | callback time against the 0.3 sound (T08) |
| `audition.py OUT CLIPS... --set eighth\|slap\|init\|grain [--ref DIR]` | blind sets from the owner's clips (T03) |
| `face_gaps.py` | empty rows of a face render (T07) |
