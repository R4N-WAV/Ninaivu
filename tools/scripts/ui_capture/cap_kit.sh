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
"$ROOT/build/plugin/bin/Release/editorhost" "$ROOT/build/plugin/VST3/Release/NINAIVU.vst3" > "$T/eh.log" 2>&1 &
PID=$!; sleep 4
WID=$(xdotool search --name "Editor" | tail -1)
zoom() { eval $(xdotool getwindowgeometry --shell $WID); echo "$WIDTH/1200" | bc -l; }
at() { local Z; Z=$(zoom); printf "%.0f %.0f" "$(echo "$1*$Z" | bc -l)" "$(echo "$2*$Z" | bc -l)"; }
clk() { xdotool mousemove --window $WID $(at $1 $2) click ${3:-1}; sleep ${4:-0.6}; }
key() { xdotool key "$@"; sleep 0.4; }
typ() { xdotool type --delay 60 "$1"; sleep 0.4; }
shot() { eval $(xdotool getwindowgeometry --shell $WID); import -window root -crop ${WIDTH}x${HEIGHT}+${X}+${Y} "$O/$1.png"; echo "$1 ${WIDTH}x${HEIGHT}"; }
shot 01_default
clk 348 20; shot 02_preset_menu                     # the preset window opens the menu
key Down; key Down; shot 03_menu_arrows             # arrows load and keep it open
key Return; shot 04_after_menu
clk 1041 20; shot 05_settings_sheet                 # settings: the window size
key Escape
clk 1083 20; shot 06_more_sheet                     # the product's own functions
key Escape
clk 212 120; clk 648 120; shot 07_dual_sync         # DUAL, SYNC: dual face, division readouts
clk 768 120 1 0.05; shot 08_exchange_mid; sleep 0.6; shot 09_ripple
clk 1104 120; shot 10_pitch
clk 112 120; clk 580 120
clk 900 540; key Tab; key Tab; key Tab; shot 11_focus_bar        # keyboard focus in the bar
for i in $(seq 1 12); do key Tab; done; shot 12_focus_face
key Escape
clk 507 20; typ "My Throw"; shot 13_save_as
key Return; shot 14_saved
clk 348 20; clk 1048 100; shot 15_menu_user_tab
key Return
clk 636 20; clk 1149 20; shot 16_slotB_bypass
clk 1149 20; clk 603 20
xdotool mousemove --window $WID $(at 424 312); sleep 0.2; xdotool mousedown 1; sleep 0.1
for y in 300 285 270 252; do xdotool mousemove --window $WID $(at 424 $y); sleep 0.05; done   # 60 px up = 24 %
xdotool mouseup 1; sleep 0.4
shot 17_feedback_dragged
clk 1041 20; clk 1100 158 1 1.5; shot 18_size_125        # settings: Size 125 %
clk 1041 20; clk 1100 182 1 1.5; shot 19_size_150        # Size 150 %
clk 348 20; shot 20_menu_150
clk 1041 20; clk 1100 134 1 1.5; shot 21_size_100
kill $PID; kill $APID; rm -rf "$T"
