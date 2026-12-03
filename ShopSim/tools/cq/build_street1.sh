#!/bin/bash
# ShopSim, шаг 5.67. Чунцин, улица 1: вся сборка по порядку (регламент TZ_SKILL_Blender_UV_Texturing_ArenaAI.md, v3.0).
#   bash tools/cq/build_street1.sh <рабочая папка> <osm3.json> <assets>
# Нужны: blender 4.3 (apt install blender), python3 с numpy, opencv, Pillow; шрифт Noto Serif CJK.
# osm3.json - ответ Overpass API на запрос tools/cq/overpass_street1.txt (здания и улицы вокруг памятника).
set -e
W=${1:-$HOME/.cache/cqm}; OSM=${2:-$HOME/.cache/cq/osm3.json}; A=${3:-assets}
mkdir -p "$W"/{guides,textures,renders,export}
blender -b --factory-startup --python tools/cq/mon_build.py -- "$W"                 # этапы 1-3: сетка, развёртка, uv_layout / uv_mask / edge_guide
# этап 4: по картам guides/ ИИ рисует атлас; готовые четверти лежат в tools/cq/src_tex/mon_q1..3.jpg
python3 tools/cq/mon_tex.py "$W"                                                     # этапы 5-6: сборка атласа, детали, зачистка, bleed, PBR-карты
RELIEF_GRID=110 blender -b --factory-startup "$W/export/monument_base.blend" --python tools/cq/mon_finish.py -- "$W" 24      # этапы 7-9: рельеф, материал, glb/blend, рендеры
convert "$W/textures/base_color.png" -quality 80 "$A/models/cq_monument.jpg"
python3 tools/cq/make_textures.py tools/cq/src_tex "$A/models"                       # текстуры улицы
python3 tools/cq/make_street1.py "$OSM" "$W/export/cq_monument.glb" "$A"             # здания, мостовая, площадка, фонари, памятник -> .ssm, chongqing.txt
python3 tools/pack_ssm.py "$A/models"
