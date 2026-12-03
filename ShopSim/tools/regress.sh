#!/bin/bash
# Регрессия: прогоняет встроенные проверки игры по одной (под xvfb, программная отрисовка - по одной, иначе не успевают).
# Использование: tools/regress.sh [папка с ShopSim] [журнал]
G=${1:-$HOME/.cache/bl/game}; LOG=${2:-$HOME/.cache/regress.log}; : > "$LOG"
cd "$G" || exit 2
run() { n=$1; shift
  timeout ${TMO:-240} xvfb-run -a -s "-screen 0 1280x720x24" ./ShopSim --newgame --nosound --maxtex 64 "$@" > $HOME/.cache/rg_$n.log 2>&1; rc=$?
  # шаг 5.62: сначала итоговые строки (PASS/FAIL) - у hometest их четыре, и длинный список домов их больше не вытесняет
  { echo "== $n: $* rc=$rc"; grep -a -E "PASS|FAIL" $HOME/.cache/rg_$n.log | tail -6 | sed -E 's/^(.{180}).+(.{16})$/\1 ... \2/'; grep -a -q -E "PASS|FAIL" $HOME/.cache/rg_$n.log || grep -a -E "TEST" $HOME/.cache/rg_$n.log | tail -3 | cut -c1-200; } >> "$LOG"
  echo "$n rc=$rc"; }
S="--frames 6 --shot $HOME/.cache/rg.png"
run swtest --swtest $S
run isltest --isltest $S
run bertest --bertest $S
run bjtest --bjtest $S
run cqtest --cqtest $S
run lowtest --lowtest $S
run airtest --airtest $S
run proptest --proptest $S
run shoptest --shoptest $S
run tilltest --tilltest $S
run apptest --apptest $S
run jobtest --jobtest $S
run mgrtest --mgrtest $S
run halltest --halltest 40 $S
run baketest --baketest $S
run hometest --hometest $S
run choretest --homein 0 --home own --home chores $S
run choretest3 --homein 3 --home own --home chores $S
run guesttest --homein 0 --home own --home party $S        # шаг 5.63: гости
run guesttest3 --homein 3 --home own --home party $S
run guesttest6 --homein 6 --home own --home party $S
run guesttestf --hall 0 --home own --home party $S        # квартира
SHOPSIM_WEARTEST=1 run weartest $S        # шаг 5.64: следы времени - надписи, провода, тень у стен, шейдер
SHOPSIM_WEARTEST=1 SHOPSIM_F9SIM=1 run oldtest1 --frames 24 --shot $HOME/.cache/rg.png        # шаг 5.66: F9 «как было» - всё выключилось
SHOPSIM_WEARTEST=1 SHOPSIM_F9SIM=2 run oldtest2 --frames 24 --shot $HOME/.cache/rg.png        # шаг 5.66: второе F9 - всё вернулось
run holdtest --demo --enter --open --holdtest      # игра после проверки не закрывается: rc=124 (время вышло) - норма, смотреть на строку HOLDTEST ... PASS
run bustest --bustest $S
run trailtest --trailtest $S
run plantest1 --demo --enter --plantest 1
run plantest2 --demo --enter --plantest 2
run plantest6 --demo --enter --plantest 6
run loadtest --demo --enter --loadtest 20
run simtest --simtest 1 $S
run svctest --svctest 1 20
run plowtest --plowtest 20
# шаг 5.64: длинные строки больше не обрезаются до слова PASS/FAIL (так пряталось FAIL у loadtest); в конце - список несдавших
echo "FAILED: $(cd $HOME/.cache && grep -a -l FAIL rg_*.log 2>/dev/null | sed 's/rg_//; s/.log//' | tr '\n' ' ')"
echo REGRESS_DONE
