#!/bin/bash
# ShopSim, шаг 5.68 -> 5.69. Улицы 2 и 3 Чунцина собираются вместе (make_street1.py пишет весь город сразу): см. build_street3.sh.
exec bash "$(dirname "$0")/build_street3.sh" "$@"
