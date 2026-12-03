#!/bin/bash
# ShopSim, шаг 5.75. Чунцин: канатная дорога 长江索道 через Янцзы (кабины ходят, на ней можно прокатиться туда и обратно),
# четыре здания-модели (станция 新华路 长江索道, 重庆大剧院, 日月光中心, 解放碑中心 / 恒大), город шире на юг и запад - вся сборка.
#   bash tools/cq/build_street9.sh [рабочая папка зданий] [assets]
# Нужны: Blender 4.x, python3 (numpy, Pillow, opencv, shapely >= 2.1), ImageMagick, jpegoptim, шрифты Noto CJK; assets - папка игры
# шага 5.74 (из архива ShopSim-win64.zip): сценарий работает поверх готового города.
# Данные OpenStreetMap: tools/cq/osm6.json.gz = выгрузка шага 5.74 (osm5.json) + ответ Overpass на запрос overpass_street9_cable.txt
# (линии канатной дороги 129498052 и 1499802147, станция 上新街 584370215, полный контур театра 486221629), собрано сценарием
# tools/cq/make_osm6.py. ВНИМАНИЕ: самой выгрузки osm5.json в папке больше нет (место), поэтому make_osm6.py заново не запустить -
# для сборки он и не нужен, готовая osm6.json.gz лежит рядом.
set -e
W=${1:-$HOME/.cache/cqh}; A=${2:-assets}
cd "$(dirname "$0")/../.."
[ -f tools/cq/osm6.json ] || gunzip -k tools/cq/osm6.json.gz                     # выгрузка хранится сжатой (место в рабочей папке)
python3 tools/cq/hero_fp.py tools/cq/osm6.json                                    # контуры четырёх зданий -> hero_footprints.json
bash tools/cq/build_heroes.sh "$W" suodao theatre riyue hengda                    # сетка, развёртка, атлас (tools/cq/src_tex/hero_*.jpg), карты, комнаты, glb/blend, рендеры
python3 tools/cq/make_street5.py tools/cq/osm6.json "$A" "$W"                     # дома, дороги, суша и вода, мосты, канатная дорога (cq_cable.py), дальние берега, chongqing.txt
python3 tools/pack_ssm.py "$A/models"
(cd "$A/models" && jpegoptim -q --strip-all --all-progressive -m80 cq_h_*.jpg cq_water*.jpg)
rm -f tools/cq/osm6.json
