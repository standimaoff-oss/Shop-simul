#!/bin/bash
cd ~/.cache/bl/game
shot() { rm -rf save; s=$(date +%s); TMPDIR=$HOME/.cache/tmp timeout 400 xvfb-run -a -s "-screen 0 1280x720x24" ./ShopSim --newgame --nosound --maxtex 512 --weather 0 --cq $2 $3 $4 $5 --frames ${6:-6} --shot $HOME/.cache/x84/$1.png > $HOME/.cache/x84/$1.log 2>&1; echo "$1 rc=$? $(( $(date +%s) - s )) s $(grep -a -o 'PERF ms=[0-9.]* tris=[0-9]*' $HOME/.cache/x84/$1.log | tail -n 1)" >> $HOME/.cache/x84/shots.log; }
: > $HOME/.cache/x84/shots.log
shot g1 -949.0 -560.1 -1020.0 -960.0 6
shot g2 -1333.4 862.7 -1345.0 1400.0 6
shot g3 -947.7 -142.5 -981.0 -170.0 6
shot g4 -827.2 381.6 -778.0 377.0 6
shot g5 -1289.3 118.2 -1292.0 183.0 6
shot g6 -1495.3 4.6 -1800.0 0.0 6
shot g7 -619.6 956.0 -666.0 957.0 6
shot g8 -1315.4 -559.8 -1351.0 -592.0 6
echo SHOTS_DONE >> $HOME/.cache/x84/shots.log
