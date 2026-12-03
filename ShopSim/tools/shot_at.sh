#!/bin/bash
# Снимок точки города: bash tools/shot_at.sh x z расстояние угол_град высота имя [доп. ключи]
# камера встаёт на расстоянии от точки (угол отсчитывается в плоскости XZ) и смотрит на неё. Нужна сборка в /tmp/bl.
X=$1; Z=$2; D=$3; A=$4; H=$5; N=$6; shift 6
read PX PZ YAW PITCH <<<$(python3 -c "
import math
x,z,d,a,h=$X,$Z,$D,math.radians($A),$H
px,pz=x+d*math.cos(a),z+d*math.sin(a)
print(round(px,2),round(pz,2),round(math.degrees(math.atan2(x-px,-(z-pz))),1),round(-math.degrees(math.atan2(h-1.3,d)),1))")
cd /tmp/bl/game && rm -rf save && timeout 250 xvfb-run -a -s "-screen 0 1280x720x24" ./ShopSim --newgame --size 1280 720 --nomsaa --mode 1 --pos $PX $H $PZ --look $YAW $PITCH --shot /tmp/sa.png --frames 6 "$@" 2>&1 | grep -E "PERF|ошибка|error" | head -5
convert /tmp/sa.png -quality 85 /home/user/.cache/pv/$N.jpg
