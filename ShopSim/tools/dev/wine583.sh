#!/bin/bash
unset TMPDIR; cd $HOME/.cache/bw/game
for t in cqtest airtest; do
  rm -rf save; s=$(date +%s)
  timeout 900 xvfb-run -a -s "-screen 0 1280x720x24" wine ShopSim.exe --newgame --nosound --maxtex 64 --$t --frames 6 --shot wt.png > $HOME/.cache/${t}_wine583.txt 2>&1
  echo "$t rc=$? $(( $(date +%s) - s )) s" >> $HOME/.cache/wine583.log
done
echo WINE_DONE >> $HOME/.cache/wine583.log
