#!/bin/bash
# ShopSim, шаг 5.77. Чунцин: монастырь 罗汉寺 (двор, ворота, боковые залы, курильница; в главный зал можно войти) и четыре здания-модели
# внутри готового города (地王广场, башни 白象街, 千厮门, 嘉陵江) - вся сборка города. Монастырь - tools/cq/cq_temple.py.
#   bash tools/cq/build_street11.sh [рабочая папка зданий] [assets]
# Нужны: Blender 4.x, python3 (numpy, Pillow, opencv, shapely >= 2.1), ImageMagick, jpegoptim, шрифты Noto CJK; assets - папка игры
# шага 5.76 (из архива ShopSim-win64.zip): сценарий работает поверх готового города. Данные OpenStreetMap - tools/cq/osm6.json.gz
# (та же выгрузка, что в шагах 5.75-5.76; новых запросов к Overpass в этом шаге не было).
set -e
W=${1:-$HOME/.cache/cqh}; A=${2:-assets}
cd "$(dirname "$0")/../.."
[ -f tools/cq/osm6.json ] || gunzip -k tools/cq/osm6.json.gz                     # выгрузка хранится сжатой (место в рабочей папке)
python3 tools/cq/hero_fp.py tools/cq/osm6.json                                    # контуры четырёх зданий -> hero_footprints.json
bash tools/cq/build_heroes.sh "$W" diwang baixiang qiansi jialing       # сетка, развёртка, атлас (tools/cq/src_tex/hero_*.jpg), карты, комнаты, glb/blend, рендеры
python3 tools/cq/make_street5.py tools/cq/osm6.json "$A" "$W"                     # дома, монастырь (cq_temple.py), дороги, суша и вода, мосты, канатная дорога, chongqing.txt
python3 tools/pack_ssm.py "$A/models"
(cd "$A/models" && jpegoptim -q --strip-all --all-progressive -m80 cq_h_*.jpg cq_water*.jpg)
rm -f tools/cq/osm6.json
