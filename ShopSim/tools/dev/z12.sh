#!/bin/bash
# 12 прогонов --cqtest с разным CQSEED -> z12_<метка>.log
T=${1:-x}; L=$HOME/.cache/z12_$T.log; D=$HOME/.cache/z12_$T; mkdir -p $D; : > $L; cd $HOME/.cache/bl/game
for s in none 0 11 222 3333 555555 7 98765 13 4242 31337 2026; do
  rm -rf save; t0=$(date +%s)
  if [ $s = none ]; then unset CQSEED; else export CQSEED=$s; fi
  TMPDIR=$HOME/.cache/tmp timeout 400 xvfb-run -a -s "-screen 0 1280x720x24" ./ShopSim --newgame --nosound --maxtex 64 --cqtest --frames 6 --shot $HOME/.cache/z12.png > $D/$s.log 2>&1; rc=$?
  echo "== seed $s rc=$rc $(( $(date +%s) - t0 )) s" >> $L; grep -a "CQTEST" $D/$s.log >> $L
done
echo Z12_DONE >> $L
