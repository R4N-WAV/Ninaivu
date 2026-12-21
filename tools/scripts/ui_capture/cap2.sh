#!/bin/bash
S=/tmp/claude-0/s/607509215743/scratchpad; O=/home/user/Ninaivu/evidence/current/ui; mkdir -p $O/exchange
$S/atom & APID=$!; sleep 0.5
/home/user/Ninaivu/build/plugin/bin/Release/editorhost /home/user/Ninaivu/build/plugin/VST3/Release/NINAIVU.vst3 > $S/eh.log 2>&1 &
PID=$!; sleep 4
WID=$(xdotool search --name "Editor" | tail -1)
shot() { sleep ${2:-0.6}; eval $(xdotool getwindowgeometry --shell $WID); import -window root -crop ${WIDTH}x${HEIGHT}+${X}+${Y} $O/$1.png; echo "$1 ${WIDTH}x${HEIGHT}"; }
click() { xdotool mousemove --window $WID $1 $2 click 1; }
shot 01_default_ripple_processor_off
click 789 477; shot 02_ripple_on
click 867 134; shot 03_resonance
click 949 134; shot 04_fold
click 1031 134; shot 05_grain
click 1113 134; shot 06_pitch
# exchange recording Pitch -> Ripple (raw frames, converted afterwards)
click 785 134; for i in $(seq -w 1 14); do xwd -root -silent > $S/ex_$i.xwd; done
sleep 0.5
click 205 130; shot 07_dual
click 319 130; shot 08_pingpong
click 101 130; click 1116 477; shot 09_single_loop
click 506 130; shot 10_free_nudge_disabled
click 557 130
xdotool mousemove --window $WID 600 300; xdotool key Tab Tab Tab Tab Tab Tab Tab Tab Tab Tab; shot 11_keyboard_focus
xdotool key Right Right Right Right Right; shot 11b_keyboard_arrow_step
xdotool mousemove --window $WID 594 365 click --repeat 2 --delay 80 1; sleep 0.2; xdotool type "25"; shot 12_typing 0.3
xdotool key Return; shot 13_typed_mix_25
click 1129 58; shot 14_reduced_motion_on 0.3
click 867 134; shot 15_reduced_motion_immediate_seat 0.05
click 1129 58
click 655 130; shot 16_bypass_on
click 655 130
for i in 1 2 3 4; do eval $(xdotool getwindowgeometry --shell $WID); Z=$(echo "$WIDTH/1200" | bc -l); xdotool mousemove --window $WID $(printf "%.0f" $(echo "1025*$Z"|bc -l)) $(printf "%.0f" $(echo "58*$Z"|bc -l)) click 1; sleep 0.6; done; shot 17_min_size 1.0
for i in 1 2 3 4 5 6 7; do eval $(xdotool getwindowgeometry --shell $WID); Z=$(echo "$WIDTH/1200" | bc -l); xdotool mousemove --window $WID $(printf "%.0f" $(echo "1059*$Z"|bc -l)) $(printf "%.0f" $(echo "58*$Z"|bc -l)) click 1; sleep 0.5; done
shot 18_max_size 1.0
kill $PID; kill $APID
