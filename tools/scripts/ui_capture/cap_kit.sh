#!/bin/bash
# Captures of the 4 UI KIT editor (top bar, preset menu, sheets, face states, focus, sizes) from the SDK editorhost
# under Xvfb. usage: xvfb-run -a -s "-screen 0 2300x1100x24" tools/scripts/ui_capture/cap_kit.sh <out dir>
# Needs: the built bundle (build/plugin), atom (gcc atom.c -o atom -lX11, see README), xdotool, ImageMagick.
# HOME is pointed at a scratch folder so user presets are written there, not to a real Documents folder.
set -u
ROOT=$(cd "$(dirname "$0")/../../.." && pwd)
O=${1:-$ROOT/evidence/current/ui_kit}; mkdir -p "$O"
T=$(mktemp -d); export HOME=$T/home; mkdir -p "$HOME"
ATOM=${ATOM:-$T/atom}; [ -x "$ATOM" ] || gcc "$ROOT/tools/scripts/ui_capture/atom.c" -o "$ATOM" -lX11
"$ATOM" & APID=$!; sleep 0.5
"${BUILD:-$ROOT/build/plugin}/bin/Release/editorhost" "${BUILD:-$ROOT/build/plugin}/VST3/Release/NINAIVU.vst3" > "$T/eh.log" 2>&1 &
PID=$!; sleep 4
WID=$(xdotool search --name "Editor" | tail -1)
zoom() { eval $(xdotool getwindowgeometry --shell $WID); echo "$WIDTH/1200" | bc -l; }
at() { local Z; Z=$(zoom); printf "%.0f %.0f" "$(echo "$1*$Z" | bc -l)" "$(echo "$2*$Z" | bc -l)"; }
clk() { xdotool mousemove --window $WID $(at $1 $2) click ${3:-1}; sleep ${4:-0.6}; }
key() { xdotool key "$@"; sleep 0.4; }
typ() { xdotool type --delay 60 "$1"; sleep 0.4; }
shot() { eval $(xdotool getwindowgeometry --shell $WID); import -window root -crop ${WIDTH}x${HEIGHT}+${X}+${Y} "$O/$1.png"; echo "$1 ${WIDTH}x${HEIGHT}"; }
shot 01_default                                      # Single, Sync, slot empty
clk 348 20; shot 02_preset_menu
key Down; key Down; shot 03_menu_arrows
key Return
clk 1041 20; shot 04_settings_sheet; key Escape
clk 1083 20; shot 05_more_sheet; key Escape
clk 1083 20; clk 1000 ${SPACE_ROW:-166}; shot 05b_space_sheet; key Escape
clk 166 76; shot 06_dual_sync                        # DUAL
clk 760 76 1 0.02; shot 07_insert_mid; sleep 0.5; shot 08_ripple
clk 874 76; shot 09_resonance
clk 980 76; shot 10_fold
clk 1060 76; shot 11_grain
clk 1143 76; shot 12_pitch
clk 388 76; shot 13_dual_free                        # FREE
clk 80 76; shot 14_single_free
clk 270 76; clk 466 76; shot 15_pingpong_sync
xdotool mousemove --window $WID $(at 616 218); sleep 0.8; shot 16_hover_mix
xdotool mousemove --window $WID $(at 448 218); sleep 0.2; xdotool mousedown 1; sleep 0.1
for y in 202 182 162 142 118; do xdotool mousemove --window $WID $(at 448 $y); sleep 0.05; done; shot 17_dragging_feedback   # 100 px up = 40 %
xdotool mouseup 1; sleep 0.3
xdotool mousemove --window $WID $(at 212 218); sleep 0.2; xdotool mousedown 1; sleep 0.1
for y in 206 194 182 170; do xdotool mousemove --window $WID $(at 212 $y); sleep 0.05; done; xdotool mouseup 1; sleep 0.3     # 48 px = two stops
clk 243 297; shot 18_time_two_stops_dotted           # D
clk 874 76; xdotool mousemove --window $WID $(at 804 302); sleep 0.2; xdotool mousedown 1; sleep 0.1
for y in 290 270 250 230; do xdotool mousemove --window $WID $(at 804 $y); sleep 0.05; done; xdotool mouseup 1; sleep 0.3; shot 19_tune_turned
xdotool mousemove --window $WID $(at 804 236); xdotool click --repeat 2 --delay 60 1; sleep 0.3; typ "c4"; shot 20_typing_note; key Return; shot 21_typed_c4
xdotool mousemove --window $WID $(at 616 218) click 3; sleep 0.4; shot 21a_right_click_mix; typ "37,5%"; shot 21b_typed_mix; key Return; shot 21c_mix_37_5
xdotool mousemove --window $WID $(at 448 218) click 3; sleep 0.4; typ "99"; shot 21d_feedback_clamp; key Escape
xdotool mousemove --window $WID $(at 238 448) click 3; sleep 0.4; typ "2kgarbage and a very long text that has to scroll"; key Return; shot 21e_invalid_long; key Escape
clk 1076 455; shot 22_route_output                   # OUTPUT ONLY, then hover help
xdotool mousemove --window $WID $(at 1076 495); sleep 0.8; shot 23_route_help
clk 770 479; sleep 0.4; shot 24_ejected
clk 330 330; for i in $(seq 1 1); do key Tab; done; shot 25_focus_face
for i in $(seq 1 13); do key Tab; done; shot 26_focus_later
key Escape
clk 507 20; typ "My Throw"; shot 27_save_as; key Return; shot 28_saved
clk 1149 20; shot 29_bypass; clk 1149 20
clk 874 76
for z in "75 86" "125 158" "150 182" "175 206"; do set -- $z; clk 1041 20; clk 1100 $2 1 1.2; shot 3x_size_$1; done
kill $PID; kill $APID; rm -rf "$T"
