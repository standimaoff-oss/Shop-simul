#!/bin/bash
# Живой прогон игры под Xvfb с нажатиями клавиш и мыши (для проверки управления).
# tools/live.sh "<флаги игры>" "<команда;команда;...>"
# команды: hold <клавиша> <сек> | key <клавиша> | click x y | rclick x y | move x y | rel dx dy | wheel up|down | sleep s | shot <имя>
# снимки: $PV/l_<имя>.jpg (по умолчанию ~/.cache/pv), журнал игры: /tmp/live.log
BIN=${BIN:-/tmp/bl/game}
PV=${PV:-/home/user/.cache/pv}
LOADWAIT=${LOADWAIT:-9}
mkdir -p "$PV"
export DISPLAY=:97
Xvfb :97 -screen 0 1600x900x24 >/dev/null 2>&1 &
XP=$!
sleep 1
cd "$BIN" || exit 1
./ShopSim --noshadows --nomsaa --size 1280 720 $1 > /tmp/live.log 2>&1 &
GP=$!
sleep "$LOADWAIT"
W=$(xdotool search --name ShopSim | head -1)
xdotool windowmove "$W" 0 0 2>/dev/null
sleep 0.5
IFS=';' read -ra CMDS <<< "$2"
for c in "${CMDS[@]}"; do
  set -- $c
  case "$1" in
    hold) xdotool keydown "$2"; sleep "$3"; xdotool keyup "$2";;
    key) xdotool keydown "$2"; sleep 0.5; xdotool keyup "$2";;
    click) xdotool mousemove "$2" "$3"; sleep 0.3; xdotool mousedown 1; sleep 0.6; xdotool mouseup 1;;
    rclick) xdotool mousemove "$2" "$3"; sleep 0.3; xdotool mousedown 3; sleep 0.6; xdotool mouseup 3;;
    lmb) xdotool mousedown 1; sleep 0.6; xdotool mouseup 1;;
    rmb) xdotool mousedown 3; sleep 0.6; xdotool mouseup 3;;
    move) xdotool mousemove "$2" "$3";;
    rel) xdotool mousemove_relative -- "$2" "$3";;
    wheel) if [ "$2" = up ]; then xdotool click 4; else xdotool click 5; fi;;
    sleep) sleep "$2";;
    shot) import -window root /tmp/live_shot.png 2>/dev/null && convert /tmp/live_shot.png -crop 1280x720+0+0 +repage -quality 85 "$PV/l_$2.jpg";;
  esac
  sleep 0.4
done
kill $GP 2>/dev/null; sleep 0.5; kill $XP 2>/dev/null
wait 2>/dev/null
