#!/bin/bash
# Оба бинарника собраны до запуска; четыре набора мест × 12 seeds, затем Wine и регрессия.
# Не запускать игру отдельно, пока цепочка идёт.
cd "$HOME/.cache"
: > chain585.log
export CQSPOTS=south; bash z12.sh south
export CQSPOTS=west2; bash z12.sh west2
export CQSPOTS=west; bash z12.sh west
unset CQSPOTS; bash z12.sh final
bash /home/user/ShopSim/tools/dev/wine585.sh
bash /home/user/ShopSim/tools/regress.sh "$HOME/.cache/bl/game" "$HOME/.cache/regress585.log" > "$HOME/.cache/regress585.out" 2>&1
echo CHAIN_DONE >> "$HOME/.cache/chain585.log"
