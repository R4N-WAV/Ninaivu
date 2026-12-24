# Building, testing and packaging NINAIVU v0.4.0

## 1. Core engine (no SDK; any platform)

```bash
cmake -S . -B build/core -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/core
ctest --test-dir build/core --output-on-failure
```

Windows (Visual Studio 2022, x64), as required by §14.3:

```powershell
cmake -S . -B build/core -G "Visual Studio 17 2022" -A x64 -DNNV_BUILD_PLUGIN=OFF
cmake --build build/core --config Release --target nnv_tests nnv_render nnv_bench
ctest --test-dir build/core -C Release --output-on-failure
```

Sanitizers (GCC/Clang): add `-DNNV_SANITIZE=ON -DCMAKE_BUILD_TYPE=RelWithDebInfo` in a separate build dir.

Tools:

```bash
build/core/tools/nnv_render --case tests/fixtures/t01_linear_140.json --out out.wav --trace out.csv
build/core/tools/nnv_bench --matrix --seconds 10 --out bench.json
python3 tools/scripts/render_listening.py build/core/tools/nnv_render tests/fixtures/listening renders/
python3 tools/scripts/gate_report.py
```

## 2. Pinned VST3 SDK

```bash
git clone --branch v3.8.1_build_84 --recurse-submodules https://github.com/steinbergmedia/vst3sdk vst3sdk
git -C vst3sdk rev-parse HEAD   # must print 3cdf9ca5d1f5b1b21e0a86832aa4abe55607bd96
```

Submodules at that tag: base fcf9da0b, cmake 054c9143, pluginterfaces 4f547e8e, public.sdk 586dc5e6, vstgui4 5db27222.

## 3. Plug-in

Linux (development bundle; this is what was built and validated in the development container):

```bash
cmake -S . -B build/plugin -G Ninja -DCMAKE_BUILD_TYPE=Release -DNNV_BUILD_PLUGIN=ON -DNNV_SDK_ROOT=$PWD/../vst3sdk
cmake --build build/plugin --target NINAIVU nnv_validate nnv_hosttest
build/plugin/bin/Release/nnv_hosttest build/plugin/VST3/Release/NINAIVU.vst3 hosttest.json
cmake --build build/plugin --target nnv_facetest && build/plugin/bin/Release/nnv_facetest facetest.json   # value entry, gestures, hit regions
```

Linux VSTGUI needs: libx11-xcb-dev libxcb-util-dev libxcb-cursor-dev libxcb-xkb-dev libxcb-keysyms1-dev
libxkbcommon-dev libxkbcommon-x11-dev libfontconfig1-dev libcairo2-dev libgtkmm-3.0-dev libsqlite3-dev libpango1.0-dev.

Windows x64 (**not yet built or run anywhere** — see docs/LIMITATIONS.md L-01):

```powershell
cmake -S . -B build/win -G "Visual Studio 17 2022" -A x64 -DNNV_BUILD_PLUGIN=ON -DNNV_SDK_ROOT="$env:VST3_SDK_ROOT"
cmake --build build/win --config Release
ctest --test-dir build/win -C Release --output-on-failure
cmake --build build/win --config Release --target nnv_validate
```

The plug-in CMake forces `SMTG_CREATE_PLUGIN_LINK=OFF` and `SMTG_PLUGIN_TARGET_USER_PROGRAM_FILES_COMMON=OFF`:
nothing is copied or linked into system VST3 folders. The SDK runs its validator after each build.

## 4. Packaging (Phase 8, Windows only)

`tools/scripts/package_windows.ps1` stages the **whole** `NINAIVU.vst3` bundle from a clean Release build,
checks that plug-in metadata, Windows file version and archive name agree on 0.4.0, zips it as
`4_Audio_NINAIVU_v0.4.0_Windows_x64.zip`, extracts it into a clean folder, runs the validator against
that extracted bundle and writes a fingerprint (SHA-256, size, timestamp, commit). It has not been run.

```powershell
pwsh tools/scripts/package_windows.ps1 -BuildDir build/win -Out artifacts
```

## 5. Installing for a host test (Windows)

Copy the extracted `NINAIVU.vst3` folder (not the inner .vst3 module file) to
`C:\Program Files\Common Files\VST3\`, rescan in FL Studio, keep the bundle name unchanged so projects recall.

## 6. The face (only when the design changes)

Python 3.11 with `bpy==4.2.0 numpy==1.26.4 pillow scipy scikit-image`, and a 4-UI-KIT checkout in `NNV_KIT_ROOT`.

```bash
bash ui/fetch_fonts.sh
python ui/studio/production.py face patches keys lip nudge tone big0 big1 cartknobs cart0 cart1 cart2 cart3 cart4 strip layout   # about 15 min on 4 cores
python ui/studio/pack.py                                    # plugin/resource/face + plugin/source/generated/NinaivuLayout.h
python3 ui/studio/face_check.py $NNV_KIT_ROOT               # reports; F5 and F9 are recorded exceptions (D-045)
python3 tools/space/face_gaps.py face.png                    # empty rows of a 1x render
BUILD=build/plugin xvfb-run -a -s "-screen 0 2300x1100x24" tools/scripts/ui_capture/cap_kit.sh out
```
