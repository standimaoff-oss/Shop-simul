#!/usr/bin/env python3
"""Правки карт городов прямо в файлах игры (шаг 5.35).

С шага 5.35 карты хранятся только в assets/*.txt и правятся руками или этим скриптом:
исходные выгрузки больше не используются и заново не скачиваются.

  python3 tools/edit_map.py beijing      # озеро у ворот Синьхуа: газон больше не накрывает воду
  python3 tools/edit_map.py samara       # река с набережными и мостами за банком, два новых дома у банка
  python3 tools/edit_map.py rename       # новые (придуманные) названия всех магазинов и заведений
"""
import sys
from shapely.geometry import Polygon
from shapely.ops import unary_union


def rings(tok):
    n = int(tok[0]); i = 1; rs = []
    for _ in range(n):
        m = int(tok[i]); i += 1
        rs.append([(float(tok[i + 2 * j]), float(tok[i + 2 * j + 1])) for j in range(m)]); i += 2 * m
    return rs


def area2(p):
    return sum(p[i][0] * p[(i + 1) % len(p)][1] - p[(i + 1) % len(p)][0] * p[i][1] for i in range(len(p)))


def fmt(p):
    return " ".join("%.2f %.2f" % q for q in p)


def poly_lines(kind, surf, g):
    out = []
    for q in (list(g.geoms) if hasattr(g, "geoms") else [g]):
        if q.geom_type != "Polygon" or q.area < 4.0:
            continue
        rs = [list(q.exterior.coords)[:-1]] + [list(i.coords)[:-1] for i in q.interiors]
        rs = [r if (area2(r) > 0) == (i == 0) else r[::-1] for i, r in enumerate(rs)]
        out.append("A %d %d %d %s\n" % (kind, surf, len(rs), " ".join("%d %s" % (len(r), fmt(r)) for r in rs)))
    return out


def beijing(path="assets/beijing.txt"):
    lines = open(path, encoding="utf-8").readlines()
    water = []
    for ln in lines:
        t = ln.split()
        if t and t[0] == "A" and t[1] == "2" and t[2] == "9":
            rs = rings(t[3:]); water.append(Polygon(rs[0], rs[1:]).buffer(0))
    water = unary_union(water)
    out, cut = [], 0
    for ln in lines:
        t = ln.split()
        if t and t[0] == "A" and t[1] in ("0", "1", "3", "4", "5", "7", "8"):
            rs = rings(t[3:]); g = Polygon(rs[0], rs[1:]).buffer(0)
            if g.intersects(water) and g.intersection(water).area > 20.0:
                out += poly_lines(int(t[1]), int(t[2]), g.difference(water.buffer(0.6)))
                cut += 1
                continue
        out.append(ln)
    open(path, "w", encoding="utf-8").writelines(out)
    print("beijing: areas cut by water:", cut)


def samara(path="assets/city.txt"):
    import math, random
    from shapely.geometry import LineString, Point, box
    lines = open(path, encoding="utf-8").readlines()
    if any(ln.startswith("# river") for ln in lines):
        print("samara: река уже есть"); return
    rnd = random.Random(535)
    A, B = (158.59, 263.72), (685.49, -139.73)                 # длинная сторона пустыря, у которой стоит банк
    L = math.hypot(B[0] - A[0], B[1] - A[1])
    u = ((B[0] - A[0]) / L, (B[1] - A[1]) / L); n = (-u[1], u[0])
    C, HW = 33.35, 20.0                                        # ось реки (от стороны пустыря) и половина ширины
    def P(t, d): return (A[0] + u[0] * t + n[0] * d, A[1] + u[1] * t + n[1] * d)
    river = LineString([P(95 + HW, C), P(3400, C)]).buffer(HW, resolution=8)
    quay = river.buffer(8.0)
    houses = [(3, 3, [P(6, 42), P(36, 42), P(36, 60), P(6, 60)]), (7, 14, [P(46, 40), P(74, 40), P(74, 60), P(46, 60)])]
    hpoly = unary_union([Polygon(h[2]) for h in houses])
    out, strip = [], None
    bsign = None
    for ln in lines:
        t = ln.split("|")[0].split()
        if t and t[0] == "B" and bsign is None:
            bsign = area2(rings(t[5:])[0]) > 0
        if t and t[0] == "A":
            rs = rings(t[3:]); g = Polygon(rs[0], rs[1:]).buffer(0)
            if t[1] == "8" and g.area > 40000:                 # пустырь: набережные в плитке, остальное - газон
                strip = g
                out += poly_lines(9, 0, g.intersection(quay).difference(river))
                out += poly_lines(0, 0, g.difference(quay))
                continue
            if g.intersects(river):
                out += [x.replace("A %s 0 " % t[1], "A %s %s " % (t[1], t[2]), 1) for x in poly_lines(int(t[1]), 0, g.difference(river))]
                continue
        if t and t[0] == "O":
            pt = Point(float(t[2]), float(t[3]))
            if river.buffer(2.5).contains(pt) or hpoly.buffer(2.5).contains(pt):
                continue
        if t and t[0] == "R":
            k = int(t[6]); pts = [(float(t[7 + 2 * j]), float(t[8 + 2 * j])) for j in range(k)]
            g = LineString(pts)
            if g.intersects(river) and g.intersection(river).length < 14.0 and t[1] in ("4", "5", "6", "7"):
                keep = g.difference(river.buffer(6.0))          # тупиковый проезд обрезан у набережной
                parts = [q for q in (list(keep.geoms) if hasattr(keep, "geoms") else [keep]) if q.geom_type == "LineString" and q.length > 3.0]
                name = (" |" + ln.split("|", 1)[1].rstrip("\n")) if "|" in ln else ""
                for q in parts:
                    out.append("R %s %d %s%s\n" % (" ".join(t[1:6]), len(q.coords), fmt(list(q.coords)), name))
                continue
        out.append(ln)
    out.append("# river 5.35: река, набережные, мосты и дома у банка (tools/edit_map.py samara)\n")
    rs = [list(river.exterior.coords)[:-1]]
    out.append("A 10 0 1 %d %s\n" % (len(rs[0]), fmt(rs[0] if area2(rs[0]) > 0 else rs[0][::-1])))
    # земля: плитки 400 м с вырезом под русло (сетка та же, что в buildGround)
    bx0, bz0, bx1, bz1 = [float(v) for v in next(ln for ln in lines if ln.startswith("BOUNDS")).split()[1:5]]
    E, step = 2500.0, 400.0
    z = bz0 - E
    while z < bz1 + E:
        x = bx0 - E
        while x < bx1 + E:
            b = box(x, z, x + step, z + step)
            if b.intersects(river):
                out.append("GH %.2f %.2f\n" % (x, z))
                land = b.difference(river)
                for q in (list(land.geoms) if hasattr(land, "geoms") else [land]):
                    if q.geom_type == "Polygon" and q.area > 0.05:
                        r = list(q.exterior.coords)[:-1]
                        out.append("GP 1 %d %s\n" % (len(r), fmt(r if area2(r) > 0 else r[::-1])))
            x += step
        z += step
    # дорожки набережных и два пешеходных моста
    FB = (175.0, 390.0)
    for sg in (-1, 1):
        ts = [80.0] + list(FB) + [548.0]
        out.append("R 5 3.00 0 0 0 %d %s\n" % (len(ts), fmt([P(t, C + sg * 24.5) for t in ts])))
    out.append("R 5 3.00 0 0 0 2 %s\n" % fmt([P(80, C - 24.5), P(80, C + 24.5)]))
    out.append("R 5 3.00 0 0 0 2 %s\n" % fmt([P(80, 1.0), P(80, C - 24.5)]))
    for t in FB:
        out.append("R 5 4.00 0 0 0 2 %s | Пешеходный мост\n" % fmt([P(t, C - 24.5), P(t, C + 24.5)]))
    # фонари, скамейки, деревья
    ang = math.atan2(u[1], u[0])
    t = 104.0
    while t < 545.0:
        for sg in (-1, 1):
            if all(abs(t - f) > 5 for f in FB):
                out.append("O lamp_park %.2f %.2f 0.0000 0.00 0\n" % P(t, C + sg * (HW + 1.5)))
            if all(abs(t + 12 - f) > 5 for f in FB):
                out.append("O bench %.2f %.2f %.4f 0.00 0\n" % (P(t + 12, C + sg * (HW + 2.2)) + (ang + (0 if sg > 0 else math.pi),)))
        t += 24.0
    t = 86.0
    while t < 548.0:
        for sg in (-1, 1):
            q = P(t + rnd.uniform(-1.5, 1.5), C + sg * (29.5 + rnd.uniform(-0.8, 1.6)))
            if all(abs(t - f) > 6 for f in FB) and strip.buffer(-1.5).contains(Point(q)):
                out.append("O tree %.2f %.2f %.4f %.2f 0\n" % (q + (rnd.uniform(0, 6.28), rnd.uniform(1.05, 1.4))))
        t += 11.0
    for kind, lev, ring in houses:
        r = ring if (area2(ring) > 0) == bsign else ring[::-1]
        out.append("B %d %d 0.0 %d 1 %d %s\n" % (kind, lev, rnd.randint(1000, 60000), len(r), fmt(r)))
    open(path, "w", encoding="utf-8").writelines(out)
    print("samara: river %.0f m2, lines %d -> %d" % (river.area, len(lines), len(out)))


CHAINS = {
    "Ozon": "Посылторг", "Wildberries": "Вишня Маркет", "Яндекс.Маркет": "Маркет-Экспресс", "Авито": "Барахолка", "Avito": "Барахолка",
    "Пятёрочка": "Копеечка", "Магнит": "Притяжение", "Магнит косметик": "Притяжение Косметик", "Красное&Белое": "Гранат и Лёд",
    "Сбербанк": "Волжский кредит", "Вита Экспресс": "Здравница", "Фабрика качества": "Мясной двор", "Горилка": "Бочонок",
    "Апрель": "Майский", "Хлебовед": "Каравай", "Эконом": "Выгода", "Фармленд": "Подорожник", "Здравсити": "Доктор Плюс",
}
FIXED = {   # учреждения: без названий и фамилий
    "amenity:school": "Школа искусств", "amenity:post_office": "Почта", "amenity:police": "Отделение полиции", "amenity:clinic": "Поликлиника",
    "office:politician": "Общественная приёмная", "office:government": "Администрация района", "amenity:library": "Библиотека",
    "amenity:atm": "Банкомат", "amenity:bank": "Волжский кредит", "amenity:kindergarten": "Детский сад", "amenity:dentist": "Стоматология",
    "amenity:veterinary": "Ветклиника",
}
NOUN = {
    "amenity:pharmacy": "Аптека", "shop:supermarket": "Супермаркет", "shop:convenience": "Продукты", "shop:bakery": "Пекарня", "shop:hairdresser": "Парикмахерская",
    "shop:clothes": "Одежда", "shop:alcohol": "Напитки", "shop:hardware": "Хозтовары", "shop:beauty": "Салон красоты", "shop:beverages": "Напитки",
    "shop:tailor": "Ателье", "shop:chemist": "Бытовая химия", "shop:car_parts": "Автозапчасти", "shop:shoe_repair": "Ремонт обуви", "shop:florist": "Цветы",
    "shop:optician": "Оптика", "shop:furniture": "Мебель", "shop:butcher": "Мясная лавка", "amenity:fast_food": "Закусочная", "amenity:cafe": "Кафе",
    "shop:stationery": "Канцтовары", "shop:shoes": "Обувь", "shop:seafood": "Рыбная лавка", "shop:pawnbroker": "Ломбард", "shop:newsagent": "Пресса",
    "shop:mall": "Торговый центр", "shop:houseware": "Посуда", "shop:hookah": "Кальянная", "shop:greengrocer": "Овощи и фрукты", "shop:fabric": "Ткани",
    "shop:doityourself": "Стройматериалы", "shop:curtain": "Шторы", "shop:copyshop": "Фото и копии", "amenity:bar": "Бар", "shop:outpost": "Пункт выдачи",
    "amenity:restaurant": "Ресторан", "shop:electronics": "Электроника", "shop:pet": "Зоотовары", "shop:toys": "Игрушки", "shop:mobile_phone": "Связь",
    "shop:jewelry": "Ювелирный", "shop:books": "Книги", "shop:cosmetics": "Косметика", "shop:kiosk": "Киоск", "shop:tobacco": "Табак",
}
WORDS = ["Ромашка", "Лотос", "Берёзка", "Волна", "Радуга", "Заря", "Уют", "Маяк", "Орион", "Вега", "Парус", "Жемчуг", "Янтарь", "Сокол", "Ласточка",
         "Калина", "Рябина", "Астра", "Ирис", "Фиалка", "Клевер", "Мята", "Шалфей", "Василёк", "Колос", "Нива", "Родник", "Исток", "Утёс", "Простор",
         "Снегирь", "Журавль", "Аист", "Синица", "Олимп", "Атлант", "Меридиан", "Зенит", "Комета", "Спутник", "Алтай", "Байкал", "Селигер", "Ладога",
         "Онега", "Кама", "Ока", "Десна", "Тайга", "Кедр", "Тополь", "Клён", "Дубрава", "Сирень", "Жасмин", "Малина", "Вишня", "Гранат", "Лимон",
         "Мандарин", "Абрикос", "Каштан", "Медведица", "Полюс", "Бриз", "Прибой", "Лагуна", "Гавань", "Фрегат", "Каравелла", "Корвет", "Компас",
         "Глобус", "Вояж", "Караван", "Оазис", "Мираж", "Эдельвейс", "Горизонт", "Рассвет", "Полдень", "Вечер", "Теремок", "Лукошко", "Самовар",
         "Матрёшка", "Колобок", "Жар-птица", "Золотая рыбка", "Конёк", "Сказка", "Былина", "Лада", "Веста", "Аврора", "Диана", "Флора", "Юнона",
         "Престиж", "Стиль", "Гармония", "Комфорт", "Мастер", "Умелец", "Хозяин", "Купец", "Ярмарка", "Базар", "Пассаж", "Кристалл", "Алмаз",
         "Рубин", "Сапфир", "Топаз", "Агат", "Малахит", "Оникс", "Гранит", "Кварц", "Импульс", "Вектор", "Квант", "Сигнал", "Формула", "Апогей"]


def rename(path="assets/city.txt"):
    import hashlib
    lines = open(path, encoding="utf-8").readlines()
    if any(ln.startswith("# renamed") for ln in lines):
        print("rename: названия уже новые"); return
    kinds = {}
    for ln in lines:
        if ln.startswith("P ") and "|" in ln:
            nm = ln.split("|", 1)[1].strip()
            if nm:
                kinds.setdefault(nm, ln.split()[1])
    used, new = set(CHAINS.values()), {}
    for nm in sorted(kinds):
        k = kinds[nm]
        if nm in CHAINS:
            new[nm] = CHAINS[nm]
        elif k in FIXED:
            new[nm] = FIXED[k]
        else:
            noun = NOUN.get(k, "Контора" if k.startswith("office") else "Магазин" if k.startswith("shop") else "Салон")
            i = int(hashlib.md5(nm.encode("utf-8")).hexdigest(), 16)
            for step in range(len(WORDS)):
                cand = "%s «%s»" % (noun, WORDS[(i + step) % len(WORDS)])
                if cand not in used:
                    break
            used.add(cand); new[nm] = cand
    out, n = [], 0
    for ln in lines:
        if (ln.startswith("P ") or ln.startswith("S ")) and "|" in ln:
            head, nm = ln.split("|", 1)
            nm = nm.strip()
            if nm:
                if nm not in new:                         # вывеска без точки на карте
                    i = int(hashlib.md5(nm.encode("utf-8")).hexdigest(), 16)
                    for step in range(len(WORDS)):
                        cand = "Магазин «%s»" % WORDS[(i + step) % len(WORDS)]
                        if cand not in used:
                            break
                    used.add(cand); new[nm] = cand
                ln = "%s| %s\n" % (head, new[nm]); n += 1
        out.append(ln)
    out.append("# renamed 5.35: названия магазинов и заведений придуманы заново (tools/edit_map.py rename)\n")
    open(path, "w", encoding="utf-8").writelines(out)
    print("rename: %d names, %d lines" % (len(new), n))


if __name__ == "__main__":
    if len(sys.argv) > 1 and sys.argv[1] == "beijing":
        beijing(*sys.argv[2:3])
    elif len(sys.argv) > 1 and sys.argv[1] == "samara":
        samara(*sys.argv[2:3])
    elif len(sys.argv) > 1 and sys.argv[1] == "rename":
        rename(*sys.argv[2:3])
    else:
        print(__doc__)
