#!/usr/bin/env python3
"""Генератор 3D модели трактора для ShopSim.

Трактор: зелёный корпус, чёрные колёса, серая кабина с окнами.
Координаты: центр в (0,0,0), y — вверх, x — вперёд (восток), z — вбок (юг).
"""
import sys
import os
import math
import numpy as np

sys.path.insert(0, os.path.dirname(__file__))
from cq_common import Mesh, write_ssm

# Материалы: (текстура, флаги)
# Все цвета палитры используют одну текстуру cq_pal.png с разными UV
MATS = {
    "pal": ("cq_pal.png", 0),
    "green": ("cq_pal.png", 0),
    "dark": ("cq_pal.png", 0),
    "grey": ("cq_pal.png", 0),
    "black": ("cq_pal.png", 0),
    "steel": ("cq_pal.png", 0),
    "white": ("cq_pal.png", 0),
    "red": ("cq_pal.png", 0),
    "cream": ("cq_pal.png", 0),
}

# Цвета палитры (индексы в cq_pal.png 4x4)
PAL = {
    "green": 9,    # зелёный для корпуса
    "dark": 1,     # тёмный для деталей
    "grey": 3,     # серый для кабины
    "black": 6,    # чёрный
    "steel": 5,    # стальной
    "white": 0,    # белый для фар
    "red": 4,      # красный для задних фонарей
    "cream": 8,    # кремовый для салона
}

def pal_uv(color_idx):
    """UV координаты для цвета палитры (индекс 0-15 в сетке 4x4)."""
    u = (color_idx % 4 + 0.5) / 4.0
    v = (color_idx // 4 + 0.5) / 4.0
    # Небольшой отступ от краёв
    d = 0.06
    return [(u - d, v - d), (u + d, v - d), (u + d, v + d), (u - d, v + d)]

def box(m, mat, cx, cy, cz, sx, sy, sz):
    """Параллелепипед: центр (cx,cy,cz), размеры (sx,sy,sz)."""
    hx, hy, hz = sx / 2, sy / 2, sz / 2
    # 6 граней
    # Верх
    m.poly(mat, [
        (cx - hx, cy + hy, cz - hz),
        (cx + hx, cy + hy, cz - hz),
        (cx + hx, cy + hy, cz + hz),
        (cx - hx, cy + hy, cz + hz),
    ], pal_uv(PAL[mat]) if mat in PAL else [(0, 0)] * 4, np.array([0, 1, 0]))
    # Низ
    m.poly(mat, [
        (cx - hx, cy - hy, cz + hz),
        (cx + hx, cy - hy, cz + hz),
        (cx + hx, cy - hy, cz - hz),
        (cx - hx, cy - hy, cz - hz),
    ], pal_uv(PAL[mat]) if mat in PAL else [(0, 0)] * 4, np.array([0, -1, 0]))
    # Перед (x+)
    m.poly(mat, [
        (cx + hx, cy - hy, cz - hz),
        (cx + hx, cy + hy, cz - hz),
        (cx + hx, cy + hy, cz + hz),
        (cx + hx, cy - hy, cz + hz),
    ], pal_uv(PAL[mat]) if mat in PAL else [(0, 0)] * 4, np.array([1, 0, 0]))
    # Зад (x-)
    m.poly(mat, [
        (cx - hx, cy - hy, cz + hz),
        (cx - hx, cy + hy, cz + hz),
        (cx - hx, cy + hy, cz - hz),
        (cx - hx, cy - hy, cz - hz),
    ], pal_uv(PAL[mat]) if mat in PAL else [(0, 0)] * 4, np.array([-1, 0, 0]))
    # Право (z+)
    m.poly(mat, [
        (cx - hx, cy - hy, cz + hz),
        (cx + hx, cy - hy, cz + hz),
        (cx + hx, cy + hy, cz + hz),
        (cx - hx, cy + hy, cz + hz),
    ], pal_uv(PAL[mat]) if mat in PAL else [(0, 0)] * 4, np.array([0, 0, 1]))
    # Лево (z-)
    m.poly(mat, [
        (cx + hx, cy - hy, cz - hz),
        (cx - hx, cy - hy, cz - hz),
        (cx - hx, cy + hy, cz - hz),
        (cx + hx, cy + hy, cz - hz),
    ], pal_uv(PAL[mat]) if mat in PAL else [(0, 0)] * 4, np.array([0, 0, -1]))

def cylinder(m, mat, cx, cy, cz, axis, r, h, seg=12):
    """Цилиндр: центр (cx,cy,cz), ось (axis), радиус r, высота h."""
    axis = np.array(axis, float)
    axis = axis / np.linalg.norm(axis)
    
    # Находим перпендикулярные векторы
    if abs(axis[0]) < 0.9:
        perp1 = np.cross(axis, [1, 0, 0])
    else:
        perp1 = np.cross(axis, [0, 1, 0])
    perp1 = perp1 / np.linalg.norm(perp1)
    perp2 = np.cross(axis, perp1)
    
    # Создаём круги на торцах
    top_pts = []
    bot_pts = []
    for i in range(seg):
        angle = 2 * math.pi * i / seg
        offset = math.cos(angle) * r * perp1 + math.sin(angle) * r * perp2
        top = np.array([cx, cy, cz]) + axis * (h / 2) + offset
        bot = np.array([cx, cy, cz]) - axis * (h / 2) + offset
        top_pts.append(tuple(top))
        bot_pts.append(tuple(bot))
    
    # Боковая поверхность
    uv = pal_uv(PAL[mat]) if mat in PAL else [(0, 0)] * 4
    for i in range(seg):
        j = (i + 1) % seg
        # Нормаль — среднее направление от оси
        mid_angle = 2 * math.pi * (i + 0.5) / seg
        normal = math.cos(mid_angle) * perp1 + math.sin(mid_angle) * perp2
        m.poly(mat, [top_pts[i], top_pts[j], bot_pts[j], bot_pts[i]], uv, normal)
    
    # Торцы
    top_center = (cx + axis[0] * h / 2, cy + axis[1] * h / 2, cz + axis[2] * h / 2)
    bot_center = (cx - axis[0] * h / 2, cy - axis[1] * h / 2, cz - axis[2] * h / 2)
    for i in range(seg):
        j = (i + 1) % seg
        m.poly(mat, [top_center, top_pts[i], top_pts[j]], uv[:3], axis)
        m.poly(mat, [bot_center, bot_pts[j], bot_pts[i]], uv[:3], -axis)

def wheel(m, cx, cy, cz, r, w, seg=16):
    """Колесо: центр, радиус r, ширина w."""
    # Шина (чёрная)
    cylinder(m, "black", cx, cy, cz, [0, 0, 1], r, w, seg)
    # Диск (стальной, меньше)
    cylinder(m, "steel", cx, cy, cz, [0, 0, 1], r * 0.6, w * 0.8, seg)
    # Протектор (выступы на шине)
    for i in range(12):
        angle = 2 * math.pi * i / 12
        px = cx + math.cos(angle) * r
        py = cy + math.sin(angle) * r
        box(m, "black", px, py, cz, 0.08, 0.08, w * 1.1)

def build_tractor():
    """Строит модель трактора."""
    m = Mesh()
    
    # Размеры трактора (метры)
    # Корпус: длина 2.5м, ширина 1.8м, высота 1.2м (от 0.4м до 1.6м)
    # Кабина: длина 1.2м, ширина 1.6м, высота 1.4м (от 1.6м до 3.0м)
    # Задние колёса: радиус 0.7м, центр y=0.7м, x=-0.8м
    # Передние колёса: радиус 0.4м, центр y=0.4м, x=1.2м
    
    # === КОРПУС (капот и база) ===
    # Основная база
    box(m, "green", 0, 0.9, 0, 2.5, 0.8, 1.8)
    
    # Капот (передняя часть, выше)
    box(m, "green", 0.8, 1.5, 0, 1.2, 0.4, 1.6)
    
    # Решётка радиатора (передняя стенка капота)
    box(m, "dark", 1.41, 1.5, 0, 0.02, 0.35, 1.4)
    
    # === КАБИНА ===
    # Основа кабины
    box(m, "grey", -0.4, 2.2, 0, 1.2, 1.0, 1.6)
    
    # Крыша кабины
    box(m, "grey", -0.4, 2.75, 0, 1.3, 0.1, 1.7)
    
    # Окна кабины (тёмные, имитация стекла)
    # Лобовое
    box(m, "dark", 0.21, 2.2, 0, 0.02, 0.7, 1.3)
    # Заднее
    box(m, "dark", -1.01, 2.2, 0, 0.02, 0.7, 1.3)
    # Боковые
    box(m, "dark", -0.4, 2.2, 0.81, 1.0, 0.7, 0.02)
    box(m, "dark", -0.4, 2.2, -0.81, 1.0, 0.7, 0.02)
    
    # === КОЛЁСА ===
    # Задние (большие)
    wheel(m, -0.8, 0.7, 1.1, 0.7, 0.4)
    wheel(m, -0.8, 0.7, -1.1, 0.7, 0.4)
    
    # Передние (маленькие)
    wheel(m, 1.2, 0.4, 0.9, 0.4, 0.25)
    wheel(m, 1.2, 0.4, -0.9, 0.4, 0.25)
    
    # === ДЕТАЛИ ===
    # Выхлопная труба (слева от капота)
    cylinder(m, "steel", 0.5, 2.0, -0.7, [0, 1, 0], 0.06, 0.8, 8)
    
    # Фары (спереди)
    box(m, "white", 1.42, 1.5, 0.5, 0.02, 0.15, 0.15)
    box(m, "white", 1.42, 1.5, -0.5, 0.02, 0.15, 0.15)
    
    # Задние фонари
    box(m, "red", -1.26, 1.2, 0.7, 0.02, 0.12, 0.12)
    box(m, "red", -1.26, 1.2, -0.7, 0.02, 0.12, 0.12)
    
    # Крылья над задними колёсами
    box(m, "green", -0.8, 1.3, 1.1, 0.8, 0.1, 0.5)
    box(m, "green", -0.8, 1.3, -1.1, 0.8, 0.1, 0.5)
    
    # Подножки
    box(m, "dark", 0.2, 0.5, 0.95, 0.6, 0.05, 0.3)
    box(m, "dark", 0.2, 0.5, -0.95, 0.6, 0.05, 0.3)
    
    return m

if __name__ == "__main__":
    print("Генерация модели трактора...")
    m = build_tractor()
    
    out_path = sys.argv[1] if len(sys.argv) > 1 else "tractor.ssm"
    tris, chunks = write_ssm(out_path, m, MATS)
    
    print(f"Модель: {out_path}")
    print(f"Треугольников: {tris}")
    print(f"Чанков: {chunks}")
    print(f"Размер: {os.path.getsize(out_path)} байт")
