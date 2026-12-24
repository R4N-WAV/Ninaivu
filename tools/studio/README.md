# Measurements behind the Studio sound (v0.3.0)

Not part of the product or of CTest. `capi.cpp` drives the shipping engine library, so candidates are measured in place. The scripts read the reference tables from the v0.3.0 data pack, which is not in this repository (`PACK` below is its path).

```bash
cmake -S . -B build/core -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build/core --target nnv_engine
g++ -std=c++20 -O3 -DNNV_STUDIO -ffp-contract=off -shared -fPIC -Iengine/include tools/studio/capi.cpp build/core/engine/libnnv_engine.a -o build/studio.so
g++ -std=c++20 -O3 -ffp-contract=off -Iengine/include tools/studio/cpu.cpp build/core/engine/libnnv_engine.a -o build/cpu
pip install numpy scipy; export NNV_LIB=$PWD/build/studio.so; cd tools/studio
```

| Script | Answers |
|---|---|
| `baseline.py PACK` | does the engine reproduce the archive (build `capi.cpp` against tag v0.2.0, without `-DNNV_STUDIO`, for the untouched one) |
| `law_fit.py PACK` | record curve: pack law, one knee, two knees, held-out rows |
| `studio_check.py PACK` | the same rows on the real engine (T02), timing |
| `alias.py` | folded lines per factor and rate (T05) |
| `loop_fit.py PACK [fit]` | tone and gain of the repeats (T07) |
| `tone.py PACK` | first repeat, impulse tone (T06) |
| `finish_trial.py PACK` | the rejected moving treble finish |
| `stages.py PACK C_pads D_top T04 B_space T09 T11` | padded controls, drive end point, intermodulation, width and offsets, movement, loop gain |
| `cpu <block> <callbacks> <case> [rate]` | callback times, Updated and Studio interleaved (T14) |
| `audition.py OUT CLIPS...` | the blind listening set (T16) |

Measurement conventions are the archive's: 100.4 ms, wet only, 131072-point four-term Blackman-Harris, lines summed over +-14 bins with the local background removed, repeats gated from 5 ms before each tap over 80 ms.
