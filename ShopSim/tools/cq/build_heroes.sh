#!/bin/bash
# ShopSim, шаг 5.71. Здания-модели Чунцина: сетка, развёртка, атлас, карты PBR, экспорт и рендеры по регламенту - для перечисленных имён
# (без имён - для всех). Рабочая папка не хранится между сеансами, поэтому после сброса песочницы всё собирается этим файлом заново.
#   bash tools/cq/build_heroes.sh <рабочая папка> [имя ...]
# Нужны: Blender 4.x, python3 (numpy, Pillow, opencv), ImageMagick, шрифт Noto Serif CJK. В конце журнала <папка>/<имя>/finish.log - пик памяти Blender.
W=${1:-$HOME/.cache/cqh}; shift
NAMES="$@"; [ -z "$NAMES" ] && NAMES="wfc times jinyu ochre wtc guotai cbest book hyatt south westin metro yangtze t145 comm zr hongya guotaiart fosun life fanhua bandao raffles jiliang shidai qinglong t249 haiyun suodao theatre riyue hengda united marriott glenview guomao yancao diwang baixiang qiansi jialing"
cd "$(dirname "$0")/../.."
export TMPDIR=${TMPDIR:-/tmp}
for n in $NAMES; do
  mkdir -p "$W/$n"
  blender -b --factory-startup --python tools/cq/hero_build.py -- $n "$W/$n" > "$W/$n/build.log" 2>&1         # этапы 1-3: сетка по контуру OSM, развёртка, uv_layout / uv_mask / edge_guide
  grep -a "BUILD_OK" "$W/$n/build.log" || { echo "BUILD_FAIL $n"; tail -5 "$W/$n/build.log"; continue; }
  python3 tools/cq/hero_tex.py blockout $n "$W/$n" | tail -1                                                  # разметка атласа для нейросети
  [ -f tools/cq/src_tex/hero_$n.jpg ] || { echo "NO_ATLAS $n (нужен рисунок по $W/$n/guides/blockout.png)"; continue; }
  python3 tools/cq/hero_tex.py final $n "$W/$n" tools/cq/src_tex/hero_$n.jpg | tail -1                        # этапы 5-6: вывески и экран, bleed, карты PBR
  python3 tools/cq/rooms_mask.py "$W/$n/textures/base_color.png" $n "$W/$n/textures/base_color.png" "$W/$n/textures/rooms_mask.png" "$W/$n/textures/night_mask.png" | tail -1   # шаг 5.72: стеклянные витрины и маска комнат
  blender -b --factory-startup "$W/$n/export/${n}_base.blend" --python tools/cq/hero_finish.py -- $n "$W/$n" 24 > "$W/$n/finish.log" 2>&1 & pid=$!
  peak=0; while kill -0 $pid 2>/dev/null; do r=$(awk '/VmHWM/{print $2}' /proc/$pid/status 2>/dev/null); [ -n "$r" ] && peak=$r; sleep 1; done
  wait $pid; echo "FIN_EXIT=$? PEAK_RSS_KB=$peak" >> "$W/$n/finish.log"; echo "$n $(tail -1 "$W/$n/finish.log")"
  (cd "$W/$n/renders" && montage v1_front.png v2_right.png v3_back.png v4_left.png v5_top.png v6_base.png -tile 3x2 -geometry 420x525+4+4 -background '#222' qa_contact_sheet.png)
done
echo HEROES_DONE
