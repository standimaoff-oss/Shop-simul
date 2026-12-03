#!/bin/bash
# мастер-набор assets -> сборки и папка упаковки
M=$HOME/.cache/as/ShopSim/assets
for d in $HOME/.cache/bl/game $HOME/.cache/bw/game $HOME/.cache/stage/ShopSim; do [ -d $d ] && rsync -a --delete $M/ $d/assets/; done
echo "SYNC_OK $(ls $M/models | grep -c '^cq_')"
