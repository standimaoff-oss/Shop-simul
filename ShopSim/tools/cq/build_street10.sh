#!/bin/bash
# ShopSim, шаг 5.76. Чунцин: пять зданий-моделей внутри готового города (联合国际 287 м, 万豪行政公寓, 国贸格兰维大酒店, 国贸中心, 烟草大厦)
# и храмовый зал 大雄宝殿 (tools/cq/cq_temple.py) - вся сборка города.
#   bash tools/cq/build_street10.sh [рабочая папка зданий] [assets]
# Нужны: Blender 4.x, python3 (numpy, Pillow, opencv, shapely >= 2.1), ImageMagick, jpegoptim, шрифты Noto CJK; assets - папка игры
# шага 5.75 (из архива ShopSim-win64.zip): сценарий работает поверх готового города. Данные OpenStreetMap - tools/cq/osm6.json.gz
# (та же выгрузка, что в шаге 5.75; новых запросов к Overpass в этом шаге не было).
set -e
W=${1:-$HOME/.cache/cqh}; A=${2:-assets}
cd "$(dirname "$0")/../.."
[ -f tools/cq/osm6.json ] || gunzip -k tools/cq/osm6.json.gz                     # выгрузка хранится сжатой (место в рабочей папке)
python3 tools/cq/hero_fp.py tools/cq/osm6.json                                    # контуры пяти зданий -> hero_footprints.json
bash tools/cq/build_heroes.sh "$W" united marriott glenview guomao yancao         # сетка, развёртка, атлас (tools/cq/src_tex/hero_*.jpg), карты, комнаты, glb/blend, рендеры
python3 tools/cq/make_street5.py tools/cq/osm6.json "$A" "$W"                     # дома (храм - cq_temple.py), дороги, суша и вода, мосты, канатная дорога, chongqing.txt
python3 tools/pack_ssm.py "$A/models"
(cd "$A/models" && jpegoptim -q --strip-all --all-progressive -m80 cq_h_*.jpg cq_water*.jpg)
rm -f tools/cq/osm6.json
