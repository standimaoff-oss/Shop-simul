#!/bin/bash
# ShopSim, шаг 5.85. Запад полуострова от прежней кромки x=-1500 м до x=-2450 м.
#   bash tools/cq/build_street19.sh <assets> [папка с ответами Overpass]
# Ожидаемые ответы: bld.json, hw.json, water.json, far.json (запросы overpass_street19_*.txt).
# Make_osm9.py сохраняет старые дороги/дома, добавляет район, продолжает воду до x=-3000 м и силуэты за новой кромкой.
# В этой песочнице полная сборка заняла около 18 минут (процесс 2 ГБ RAM + swap); модели зданий и AI-текстуры не перерисовываются.
set -euo pipefail
A=${1:?нужна папка assets}; ANS=${2:-}; cd "$(dirname "$0")/../.."
if [ -n "$ANS" ] && [ -f "$ANS/bld.json" ]; then
  zcat tools/cq/osm8.json.gz > tools/cq/osm8.json
  python3 tools/cq/make_osm9.py tools/cq/osm8.json "$ANS/bld.json" "$ANS/hw.json" "$ANS/water.json" "$ANS/far.json" tools/cq/osm9.json
  gzip -9 -n -c tools/cq/osm9.json > tools/cq/osm9.json.gz
  rm -f tools/cq/osm8.json
fi
[ -f tools/cq/osm9.json ] || zcat tools/cq/osm9.json.gz > tools/cq/osm9.json
E=$(mktemp -d)
python3 tools/cq/make_street5.py tools/cq/osm9.json "$A" "$E" > "$E/gen.log"
python3 tools/pack_ssm.py "$A/models"
python3 tools/cq/cq_mapcheck.py "$A/chongqing.txt"
grep -o "STREET5_OK" "$E/gen.log"
rm -rf "$E" tools/cq/osm9.json
