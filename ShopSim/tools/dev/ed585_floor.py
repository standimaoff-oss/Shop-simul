#!/usr/bin/env python3
# Шаг 5.85: разрешить загрузку расширенной сетки пола (ширина нового города > 8192).
p = "/home/user/ShopSim/src/chongqing.cpp"; s = open(p, encoding="utf-8").read()
a = "if (w <= 0 || h <= 0 || w > 8192 || h > 8192 || v[2] <= 0.0f) return;"
b = "if (w <= 0 || h <= 0 || w > 12000 || h > 8192 || v[2] <= 0.0f) return;"
assert s.count(a) == 1
open(p, "w", encoding="utf-8").write(s.replace(a, b))
print("FLOOR_GRID_LIMIT_OK width <= 12000, height <= 8192")
