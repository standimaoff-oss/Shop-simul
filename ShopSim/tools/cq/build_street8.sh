#!/bin/bash
# ShopSim, шаг 5.74. Чунцин, мыс 朝天门: суша по берегам рек из OpenStreetMap, две реки, вантовые мосты 千厮门大桥 и 东水门大桥,
# шесть зданий-моделей (来福士 с восемью башнями и галереей, 庆隆海客瀛洲, 基良广场, 时代天骄, 海韵大厦, башня 249 м), типовые дома - вся сборка.
#   bash tools/cq/build_street8.sh [рабочая папка зданий] [assets]
# Нужны: Blender 4.x, python3 (numpy, Pillow, opencv, shapely >= 2.1), ImageMagick, шрифты Noto CJK; assets - папка игры шага 5.73
# (из архива ShopSim-win64.zip): сценарий работает поверх готового города.
# Данные OpenStreetMap: tools/cq/osm5.json.gz - ответы Overpass на запросы overpass_street7.txt и overpass_street8_far.txt от 30.11.2026,
# сокращённые сценарием tools/cq/make_osm5.py (берега рек - одним многоугольником, дома дальних берегов - упрощённые контуры).
# Шаг 5.75: выгрузка osm5.json.gz из папки удалена (место) - её данные целиком входят в tools/cq/osm6.json.gz; город теперь собирает
# tools/cq/build_street9.sh, этот сценарий оставлен как запись о шаге 5.74 и без osm5.json не запустится.
set -e
W=${1:-$HOME/.cache/cqh}; A=${2:-assets}
cd "$(dirname "$0")/../.."
[ -f tools/cq/osm5.json ] || gunzip -k tools/cq/osm5.json.gz                    # выгрузка хранится сжатой (место в рабочей папке)
python3 tools/cq/hero_fp.py tools/cq/osm5.json                                   # контуры шести зданий и их башен -> hero_footprints.json
bash tools/cq/build_heroes.sh "$W" raffles jiliang shidai qinglong t249 haiyun   # сетка, развёртка, атлас (tools/cq/src_tex/hero_*.jpg), карты, комнаты, glb/blend, рендеры
python3 tools/cq/make_street5.py tools/cq/osm5.json "$A" "$W"                    # типовые дома, дороги, суша и вода, мосты (cq_bridge.py), дальние берега, высота пола, chongqing.txt
python3 tools/pack_ssm.py "$A/models"
