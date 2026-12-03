#!/bin/bash
cd ~/.cache/bl/game
shot() { rm -rf save; s=$(date +%s); TMPDIR=$HOME/.cache/tmp timeout 400 xvfb-run -a -s "-screen 0 1280x720x24" ./ShopSim --newgame --nosound --maxtex 512 --weather 0 --cq $2 $3 $4 $5 --frames ${6:-6} --shot $HOME/.cache/x83/$1.png > $HOME/.cache/x83/$1.log 2>&1; echo "$1 rc=$? $(( $(date +%s) - s )) s $(grep -a -o 'PERF ms=[0-9.]* tris=[0-9]*' $HOME/.cache/x83/$1.log | tail -n 1)" >> $HOME/.cache/x83/shots.log; }
: > $HOME/.cache/x83/shots.log
"$@"
echo SHOTS_DONE >> $HOME/.cache/x83/shots.log
