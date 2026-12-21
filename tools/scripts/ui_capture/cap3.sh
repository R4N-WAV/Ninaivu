#!/bin/bash
S=/tmp/claude-0/s/607509215743/scratchpad; O=/home/user/Ninaivu/evidence/current/ui
$S/atom & APID=$!; sleep 0.5
/home/user/Ninaivu/build/plugin/bin/Release/editorhost /home/user/Ninaivu/build/plugin/VST3/Release/NINAIVU.vst3 > $S/eh.log 2>&1 &
PID=$!; sleep 4
WID=$(xdotool search --name "Editor" | tail -1)
geo() { eval $(xdotool getwindowgeometry --shell $WID); echo "$1 ${WIDTH}x${HEIGHT}"; }
clk() { eval $(xdotool getwindowgeometry --shell $WID); Z=$(echo "$WIDTH/1200" | bc -l); xdotool mousemove --window $WID $(printf "%.0f" $(echo "$1*$Z"|bc -l)) $(printf "%.0f" $(echo "$2*$Z"|bc -l)) click 1; sleep 0.8; }
geo start; clk 1059 58; clk 1059 58; clk 1059 58; geo plus3
eval $(xdotool getwindowgeometry --shell $WID); import -window root -crop ${WIDTH}x${HEIGHT}+${X}+${Y} $O/18_max_size.png
kill $PID; kill $APID
