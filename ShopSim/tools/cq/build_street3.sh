#!/bin/bash
# ShopSim, шаг 5.69. Чунцин, улицы 2 и 3 (пешеходные 民族路 и 邹容路): восемь зданий-моделей по регламенту UV / PBR и пересборка города.
#   bash tools/cq/build_street3.sh [рабочая папка] [osm3.json] [assets] [папка памятника]
# Нужны: Blender 4.x, python3 (numpy, Pillow, opencv), ImageMagick. Сначала должен быть собран памятник (tools/cq/build_street1.sh).
# Этап 4 (рисование атласа нейросетью по разметке guides/blockout.png) уже выполнен: tools/cq/src_tex/hero_<имя>.jpg.
# Контуры зданий (tools/cq/hero_footprints.json) для улицы 3 получены так: python3 tools/cq/hero_fp.py <osm3.json>
set -e
W=${1:-$HOME/.cache/cqh}; OSM=${2:-$HOME/.cache/cq/osm3.json}; A=${3:-assets}; MON=${4:-$HOME/.cache/cqm}
for n in wfc times jinyu ochre wtc guotai cbest book; do
  mkdir -p "$W/$n"
  blender -b --factory-startup --python tools/cq/hero_build.py -- $n "$W/$n"          # этапы 1-3: сетка по контуру OSM, развёртка, uv_layout / uv_mask / edge_guide
  python3 tools/cq/hero_tex.py blockout $n "$W/$n"                                    # разметка атласа для нейросети (окна и швы на своих местах)
  python3 tools/cq/hero_tex.py final $n "$W/$n" tools/cq/src_tex/hero_$n.jpg          # этапы 5-6: вывески и экран, bleed, height / normal / roughness / gloss, маска ночных окон
  blender -b --factory-startup "$W/$n/export/${n}_base.blend" --python tools/cq/hero_finish.py -- $n "$W/$n" 24      # этапы 7-9: материал PBR, glb / blend, рендеры
  (cd "$W/$n/renders" && montage v1_front.png v2_right.png v3_back.png v4_left.png v5_top.png v6_base.png -tile 3x2 -geometry 420x525+4+4 -background '#222' qa_contact_sheet.png)
done
python3 tools/cq/make_street1.py "$OSM" "$MON/export/cq_monument.glb" "$A" "$W"      # улицы 1-3: здания, мостовая, фонари, деревья -> .ssm, chongqing.txt
# типовые блоки прежних шагов на месте моделей
for w in 1314075403 412612144 439938678 846586995 1423606094 1430534886 64902246 809713447 412612153 704026255; do rm -f "$A/models/cq_b$w.ssm"; done
python3 tools/pack_ssm.py "$A/models"
