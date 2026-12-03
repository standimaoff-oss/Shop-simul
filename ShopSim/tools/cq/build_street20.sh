#!/bin/bash
# ShopSim, шаг 5.89. Западнее x = -560 м удалено; в 70 м от края карты
# (x = -490 м) стоит сплошной барьер. Восточная часть острова сохранена,
# а большие пустоши между её кварталами достроены (шаг 5.89).
#
# Запуск поверх уже собранных assets (например, из ShopSim-win64-0.5.86.zip):
#   bash tools/cq/build_street20.sh <папка assets>
#
# Сценарий повторяет сборку карты, но ограничивает PLAY/CLIP линией x = -560 м,
# не ставит объекты западнее барьера x = -490 м и строит барьер по суше.
# Пустоши внутри острова застраиваются домами cq_b-9200001... в китайском
# стиле; площади Цзефанбэй, Чаотяньмэнь, Хунъядун, монастырь и Raffles не
# трогаются. Затем добавляются штатные деревья, лавочки, ограждения, номера
# домов, стоянки и прохожие.
# Чужие модели и текстуры не скачиваются. Если в системе нет Noto CJK, уже
# собранные cq_luohan.png и cq_dress.png сохраняются (иначе нужен fonts-noto-cjk).
set -euo pipefail
A=${1:?нужна папка assets}; cd "$(dirname "$0")/../.."
[ -f tools/cq/osm9.json ] || zcat tools/cq/osm9.json.gz > tools/cq/osm9.json
E=$(mktemp -d)
python3 tools/cq/make_street5.py tools/cq/osm9.json "$A" "$E" > "$E/gen.log"
python3 tools/pack_ssm.py "$A/models"
python3 tools/cq/cq_mapcheck.py "$A/chongqing.txt"
python3 tools/cq/check_finish.py "$A"
grep -a "INFILL" "$E/gen.log" || true
grep -a "FINISH" "$E/gen.log" || true
grep -a -o "STREET5_OK" "$E/gen.log"
rm -rf "$E" tools/cq/osm9.json