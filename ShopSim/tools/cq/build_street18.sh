#!/bin/bash
# ShopSim, шаг 5.84. Чунцин, «весь остров»: запад полуострова от прежней кромки (x = -560 м) до x = -1500 м.
#   bash tools/cq/build_street18.sh <assets> [папка с ответами Overpass]
# 1) данные: tools/cq/osm8.json.gz хранится готовым. Собрать его заново из osm7.json.gz можно, если в папке ответов лежат
#    bld.json, hw.json, water.json, far.json - ответы на запросы overpass_street18_bld.txt, _hw.txt, _water.txt, _far.txt
#    (curl -A "<кто вы>" --data-urlencode data@<запрос> https://overpass-api.de/api/interpreter; между запросами пауза;
#    сервер иногда отвечает текстом «502 Gateway Timeout» вместо JSON - тогда повторить позже);
# 2) город: make_street5.py (площадка игрока x -1500..1750, z -1400..1130 м; около 10 минут, 1,4 ГБ памяти), затем упаковка сеток.
# Здания-модели не пересобираются: третьим параметром make_street5.py идёт пустая папка, готовые файлы cq_h_* остаются.
set -e
A=${1:?нужна папка assets}; ANS=${2:-}; cd "$(dirname "$0")/../.."
if [ -n "$ANS" ] && [ -f "$ANS/bld.json" ]; then
  zcat tools/cq/osm7.json.gz > tools/cq/osm7.json
  python3 tools/cq/make_osm8.py tools/cq/osm7.json "$ANS/bld.json" "$ANS/hw.json" "$ANS/water.json" "$ANS/far.json" tools/cq/osm8.json
  gzip -9 -n -c tools/cq/osm8.json > tools/cq/osm8.json.gz; rm -f tools/cq/osm7.json
fi
[ -f tools/cq/osm8.json ] || zcat tools/cq/osm8.json.gz > tools/cq/osm8.json
E=$(mktemp -d)
python3 tools/cq/make_street5.py tools/cq/osm8.json "$A" "$E" > "$E/gen.log"
python3 tools/pack_ssm.py "$A/models"
python3 tools/cq/cq_mapcheck.py "$A/chongqing.txt"
grep -o "STREET5_OK" "$E/gen.log"; rm -rf "$E" tools/cq/osm8.json
