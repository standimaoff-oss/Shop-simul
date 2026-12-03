#!/bin/bash
# ShopSim, шаг 5.87. Остров 渝中 достроен целиком: западная оконечность и южная
# кромка, где в OSM есть дороги, но почти нет контуров зданий.
#
# Запуск поверх уже собранных assets (например, из ShopSim-win64-0.5.86.zip):
#   bash tools/cq/build_street20.sh <папка assets>
#
# Сценарий повторяет сборку шага 5.86, но вместо пустой полосы x < -2450 м
# вызывает cq_infill.py: кварталы вдоль улиц OSM, дворы, набережная, а затем
# штатные деревья, лавочки, ограждения, номера домов, стоянки и прохожие.
# Чужие модели и текстуры не скачиваются. Если в системе нет Noto CJK, уже
# собранные cq_luohan.png и cq_dress.png сохраняются (иначе нужен fonts-noto-cjk).
set -euo pipefail
A=${1:?нужна папка assets}; cd "$(dirname "$0")/../.."
[ -f tools/cq/osm9.json ] || zcat tools/cq/osm9.json.gz > tools/cq/osm9.json
E=$(mktemp -d)
python3 tools/cq/make_street5.py tools/cq/osm9.json "$A" "$E" > "$E/gen.log"
python3 tools/pack_ssm.py "$A/models"
python3 tools/cq/cq_mapcheck.py "$A/chongqing.txt"
grep -a "INFILL" "$E/gen.log" || true
grep -a -o "STREET5_OK" "$E/gen.log"
rm -rf "$E" tools/cq/osm9.json