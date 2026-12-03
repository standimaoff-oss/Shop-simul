#!/bin/bash
# Снимок автобуса: bash tools/bus_shot.sh <номер остановки> <1 снаружи | 2 в салоне на остановке | 3 в салоне в пути> <имя> [доп. ключи]
K=$1; M=$2; N=$3; shift 3
cd /tmp/bl/game && rm -rf save && timeout 280 stdbuf -oL xvfb-run -a -s "-screen 0 1280x720x24" stdbuf -oL ./ShopSim --newgame --size 1280 720 --nomsaa --busstop $K --busshot $M --shot /tmp/bs_$N.png --frames 9000 "$@" 2>&1 | grep --line-buffered -E "^BUSRIDE|PERF|BUSSTOP" | head -5
convert /tmp/bs_$N.png -quality 85 /home/user/.cache/pv/$N.jpg
