#!/bin/bash
set -e
cd "$HOME/.cache/bl/game"
shot(){ name=$1; shift; rm -rf save; TMPDIR=$HOME/.cache/tmp timeout 400 xvfb-run -a -s "-screen 0 1280x720x24" ./ShopSim --newgame --nosound --maxtex 512 --weather 0 --cq "$1" "$2" "$3" "$4" --frames 6 --shot "$HOME/.cache/x85/$name.png" > "$HOME/.cache/x85/$name.log" 2>&1; echo "$name rc=$? $(grep -a -o 'PERF ms=[0-9.]* tris=[0-9]*' "$HOME/.cache/x85/$name.log" | tail -n 1)" >> "$HOME/.cache/x85/shots.log"; }
: > "$HOME/.cache/x85/shots.log"
shot west_a -2425 718 -2366 720
shot west_b -2195 613 -2208 710
shot west_c -1990 -398 -1802 -563
shot west_d -1758 136 -1516 387
echo SHOTS_DONE >> "$HOME/.cache/x85/shots.log"
