#!/bin/bash
# ShopSim, шаг 5.71. Чунцин, улица 5 (восточная 邹容路): два здания-модели и дороги с тротуарами - вся сборка по порядку.
#   bash tools/cq/build_street5.sh [рабочая папка зданий] [assets]
# Нужны: Blender 4.x, python3 (numpy, Pillow, opencv, shapely >= 2.1), ImageMagick, шрифты Noto CJK; assets - папка игры шага 5.70
# (из архива ShopSim-win64.zip): сценарий работает поверх готового города и ничего в нём, кроме асфальта, не пересобирает.
# Данные OpenStreetMap лежат рядом: tools/cq/osm3.json.gz (ответ Overpass на запрос tools/cq/overpass_street1.txt от 30.11.2026).
set -e
W=${1:-$HOME/.cache/cqh}; A=${2:-assets}
cd "$(dirname "$0")/../.."
[ -f tools/cq/osm3.json ] || gunzip -k tools/cq/osm3.json.gz                    # шаг 5.73: выгрузка хранится сжатой
python3 tools/cq/hero_fp.py tools/cq/osm3.json                                   # контуры двух зданий -> hero_footprints.json
bash tools/cq/build_heroes.sh "$W" hyatt south                                   # сетка, развёртка, атлас (tools/cq/src_tex/hero_*.jpg), карты, glb/blend, рендеры
python3 tools/cq/make_street_tex.py "$A"                                         # текстуры тротуара, борта, тактильной плитки и атлас декора
python3 tools/cq/make_street5.py tools/cq/osm3.json "$A" "$W"                    # дороги, тротуары, декор, высота пола, chongqing.txt
python3 tools/pack_ssm.py "$A/models"
