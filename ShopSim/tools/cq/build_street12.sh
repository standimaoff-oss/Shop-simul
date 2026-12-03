#!/bin/bash
# ShopSim, шаг 5.78. Чунцин: проходы, дворы, стоянки, уличная мебель и перестроенный монастырь 罗汉寺.
#   bash tools/cq/build_street12.sh <assets> [папка исходников моделей]
# 1) готовые модели монастыря: скачать (18 МБ) и упростить в Blender - нужно только если нет tools/cq/lh_models/*.npz
#    или картинок <assets>/models/cq_lh_*.jpg (в архиве игры они есть);
# 2) город: make_street5.py (проходы, дворы, стоянки, переходы, номера домов, монастырь), затем упаковка сеток.
# Здания-модели не пересобираются: третьим параметром make_street5.py идёт пустая папка, готовые файлы cq_h_* остаются.
set -e
A=${1:?нужна папка assets}; SRC=${2:-$HOME/.cache/lhsrc}; cd "$(dirname "$0")/../.."
if ! ls "$A"/models/cq_lh_cosmic.jpg tools/cq/lh_models/cosmic.npz > /dev/null 2>&1; then
  python3 tools/cq/lh_fetch.py "$SRC"
  blender -b -P tools/cq/lh_import.py -- "$SRC" "$A/models"
  rm -f "$A"/models/cq_lh_diya_1.jpg "$A"/models/cq_lh_diya_2.jpg      # три одинаковые картинки лампы: в игре одна
fi
[ -f tools/cq/osm6.json ] || zcat tools/cq/osm6.json.gz > tools/cq/osm6.json
E=$(mktemp -d)
python3 tools/cq/make_street5.py tools/cq/osm6.json "$A" "$E" > "$E/gen.log"
python3 tools/pack_ssm.py "$A/models"
grep -o "STREET5_OK" "$E/gen.log"; rm -rf "$E" tools/cq/osm6.json
