#!/bin/bash
cd ~/.cache
(cd ~/.cache/bw && cmake --build . -j1 > build5.log 2>&1; echo "BW_EXIT=$?" >> build5.log) &
export CQSPOTS=south; bash z12.sh south
export CQSPOTS=west; bash z12.sh west
unset CQSPOTS; bash z12.sh final
bash wine584.sh
bash /home/user/ShopSim/tools/regress.sh $HOME/.cache/bl/game $HOME/.cache/regress584.log > $HOME/.cache/regress584.out 2>&1
echo CHAIN_DONE >> $HOME/.cache/chain584.log
