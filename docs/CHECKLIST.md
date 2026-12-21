# Requirement checklist (generated, revision 62bbf34d2361)

|Requirement|Module|Test|Pass condition|Status|
|---|---|---|---|---|
|Independent engine builds without SDK; repeatable renders|engine/*|P01-P10,T15,T16|core configure/build/test with NNV_BUILD_PLUGIN=OFF; T15-A residual 0|verified|
|Studio tape signature: frozen §17.2 fixture|engine/src/tape.cpp|T03|gain ±.05 dB, H3 ±1 dB|verified|
|Oversampling / alias control|tape.cpp|T04|4x tanh < −90 dBr; full model non-harmonic < −75 dBr|verified|
|Timing: 53.57 / 62.50 / 58.57 ms, 5 and 4000 ms|transport, sinc|T01|\|err\| ≤ .05 sample|verified|
|Time moves bend pitch; bounded speed; drift|transport.hpp|T02,P08|900/1100 Hz ±1; hold ±1 ct; speed .4997–1.5003|verified|
|Modes, dry integrity, send use|engine.cpp|T06,S01|bit-exact dry; L,R,L,R ping pong; Dual independent|verified|
|Feedback bounded, POST/LOOP|engine.cpp guard|T05,T14|returns .5/.25 ±.001; all cartridges LOOP f=.94 reach quiet|verified|
|Width mono invariant, Ducking|spatial.hpp|T07|mono err ≤ 2e−6; 18 dB duck; <1 dB after .8 s|verified|
|Ripple|cartridges.cpp|T08|anchor .2, Σw .8±1e−5|verified|
|Resonance tuned ringing|cartridges.cpp|T09|±1 cent, T60 ±1%|verified|
|Fold backward motion at full depth|cartridges.cpp|T10|fractions .1542/.2054/.2567 ±2 samples|verified|
|Grain|cartridges.cpp|T11|Σw 2±1e−5, lag ≥ 32, deterministic, unison null|verified|
|Clean Pitch|pitch.cpp|T12,S05|≤3 cents; identity < −100 dBr; P table; 38 ms floor|verified|
|Formant (conditional)|pitch.cpp|T13|≥3/4 clips improved, no boost — real vowels pending|verified|
|State, recall, bank independence|state.cpp|P09,S02|NNV1 fixtures, transactional reject, §03.1 example|verified|
|Exchange / automation during exchange|engine.cpp slot|S03,T16|12/warm/18 ms, coalescing, reversal, no clicks|verified|
|Tempo fallback, limits|engine.cpp|S04|last valid then 120; limit flag|verified|
|No audio-thread allocation; sanitizers|all|T16 + ASan/UBSan run|0 allocations; ASan/UBSan clean|verified|
|Memory ≤ 8 MiB private @48k|engine|S06|privateBytes|verified|
|VST3 adapter, Linux development bundle|plugin/|validator -e, nnv_hosttest|0 validator failures; host == harness; malformed chunks rejected|verified|
|Windows VST3 + FL Studio|plugin/|T17|validator on Windows, FL sequence|blocked|
|Hardware timing budgets|bench|T18|p99 ≤ 2% base / 8% heavy @48k/512 on i5-11600K|blocked|
|Cartridge faceplate UI (Linux/X11 captures)|plugin/source/faceplate.cpp|UI captures|every plate, Dual, Ping Pong, focus, typing, min/max, exchange; panel static|implemented|
|4 UI KIT 1.5.2: rendered face (rig L1, wear 0)|ui/face_scene.py, plugin/resource/face|kit face_check|F1–F9 PASS on 10 face+plate images|implemented|
|4 UI KIT top bar + preset menu (VSTGUI port)|plugin/source/four|ui/four_compare.py|19 kit cases, layout ≤ 1 px|implemented (0.05 px)|
|Presets: factory + user, A/B, copy/paste, save/rename/delete/folder|presets/, controller.cpp|U01, U02, captures 13–16|round trip, bypass never stored|implemented|
|Faceplate on Windows/FL, DPI, UI stress|plugin/|T18|captures and timing on target|pending|
|Owner listening / blind test|—|T19|owner decision|pending|
|Windows x64 release zip|packaging|§14.3|4_Audio_NINAIVU_v0.1.0_Windows_x64.zip|blocked|
