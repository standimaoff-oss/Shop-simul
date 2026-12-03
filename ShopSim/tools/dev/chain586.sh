#!/bin/bash
# Шаг 5.86: ждёт генерацию карты, пересобирает Linux и Windows, синхронизирует assets,
# затем 5 наборов мест × 12 seeds (south, west, west2, west3, final), Wine, регрессия.
cd "$HOME/.cache"
until grep -q "GEN_EXIT=" gen586.log 2>/dev/null; do sleep 10; done
grep -q "GEN_EXIT=0" gen586.log || { echo "GEN_FAILED" >> chain586.log; exit 1; }
: > chain586.log
mkdir -p x86 && cp -n z12_*.log x86/ 2>/dev/null
(cd "$HOME/.cache/bl" && cmake --build . -j1 > build586l.log 2>&1; echo "BL_EXIT=$?" >> build586l.log)
(cd "$HOME/.cache/bw" && cmake --build . -j1 > build586w.log 2>&1; echo "BW_EXIT=$?" >> build586w.log)
bash "$HOME/ShopSim/tools/dev/sync.sh" >> chain586.log 2>&1
export CQSPOTS=south; bash z12.sh south
export CQSPOTS=west; bash z12.sh west
export CQSPOTS=west2; bash z12.sh west2
export CQSPOTS=west3; bash z12.sh west3
unset CQSPOTS; bash z12.sh final
bash "$HOME/ShopSim/tools/dev/wine586.sh"
bash "$HOME/ShopSim/tools/regress.sh" "$HOME/.cache/bl/game" "$HOME/.cache/regress586.log" > "$HOME/.cache/regress586.out" 2>&1
echo CHAIN_DONE >> "$HOME/.cache/chain586.log"
