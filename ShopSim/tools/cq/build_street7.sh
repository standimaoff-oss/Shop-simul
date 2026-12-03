#!/bin/bash
# (шаг 5.74: этот сценарий заменён tools/cq/build_street8.sh - он собирает и районы шага 5.73, и мыс 朝天门; hero_fp.py теперь описывает здания шага 5.74)
# ShopSim, шаг 5.73. Чунцин, новые районы (набережная 洪崖洞 и 小什字): шесть зданий-моделей, типовые дома, дороги, река - вся сборка.
#   bash tools/cq/build_street7.sh [рабочая папка зданий] [assets]
# Нужны: Blender 4.x, python3 (numpy, Pillow, opencv, shapely >= 2.1), ImageMagick, шрифты Noto CJK; assets - папка игры шага 5.72
# (из архива ShopSim-win64.zip): сценарий работает поверх готового города.
# Данные OpenStreetMap: tools/cq/osm5.json.gz (ответ Overpass на запрос tools/cq/overpass_street7.txt от 30.11.2026, сокращённый).
set -e
W=${1:-$HOME/.cache/cqh}; A=${2:-assets}
cd "$(dirname "$0")/../.."
[ -f tools/cq/osm5.json ] || gunzip -k tools/cq/osm5.json.gz                    # выгрузка хранится сжатой (место в рабочей папке)
python3 tools/cq/hero_fp.py tools/cq/osm5.json                                   # контуры шести зданий -> hero_footprints.json
bash tools/cq/build_heroes.sh "$W" hongya guotaiart fosun life fanhua bandao     # сетка, развёртка, атлас (tools/cq/src_tex/hero_*.jpg), карты, комнаты, glb/blend, рендеры
python3 tools/cq/make_street5.py tools/cq/osm5.json "$A" "$W"                    # типовые дома, дороги, тротуары, декор, река, высота пола, chongqing.txt
python3 tools/pack_ssm.py "$A/models"
python3 tools/make_airport.py patch "$A/textures/airport_atlas.jpg"              # табло и экраны стоек: Чунцин и Швейцария
