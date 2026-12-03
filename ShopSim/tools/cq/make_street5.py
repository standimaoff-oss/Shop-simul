# Шаг 5.85: «весь остров», третий район - запад полуострова от прежней кромки (x = -1500 м) до x = -2450 м, от Цзялин до Янцзы:
# площадка игрока x -2450..1750, z -1400..1130 м; данные - tools/cq/osm9.json (osm8 + дома и дороги следующего района,
# вода до x = -3000 м, силуэты за новой кромкой; см. tools/cq/make_osm9.py). Два моста «только вид» шага 5.84 сохраняются.
# Большие стоянки: до семи в прежнем центре, до четырёх на юге, до пяти в районе x=-560..-1500 и до пяти на западе.
#   сборка: bash tools/cq/build_street19.sh <assets>
#   сборка: bash tools/cq/build_street18.sh <assets>
# Шаг 5.83: «весь остров» - юг полуострова от прежней кромки (z = 480 м) до берега Янцзы: площадка игрока x -560..1750, z -1400..1130 м;
# данные - tools/cq/osm7.json (osm6 + дома и дороги юга, вода до z = 2000 м, см. tools/cq/make_osm7.py). Дальние берега - только вид:
# строка BE карты (ось и дальний конец каждого моста) нужна проверке игры «с моста на тот берег не сойти».
# Большие стоянки: до семи в прежних районах и до четырёх на юге (раньше - семь на весь город).
#   сборка: bash tools/cq/build_street17.sh <assets>
# Шаг 5.77: монастырь 罗汉寺 вокруг зала 大雄宝殿 (ворота, двор за стеной, боковые залы, курильница; в зал можно войти - tools/cq/cq_temple.py)
# и четыре здания-модели: 地王广场 (вместо типового дома шага 5.70) и три жилые башни (NEWH11); рамка и данные прежние.
# Шаг 5.76: пять зданий-моделей внутри готового города (NEWH10) и храмовый зал 大雄宝殿 (tools/cq/cq_temple.py); рамка и данные прежние.
# Шаг 5.75: канатная дорога 长江索道 (tools/cq/cq_cable.py), четыре здания-модели, площадка игрока x -560..1750, z -1400..480 м;
# данные - tools/cq/osm6.json (выгрузка шага 5.74 + линии канатной дороги, см. tools/cq/make_osm6.py). Ниже - заметки прежних шагов:
# выгрузки osm4.json и osm5.json, которые в них названы, в папке не хранятся.
# Шаг 5.74: мыс 朝天门 и обе реки. Площадка игрока x -300..1750, z -1400..230 м; данные - tools/cq/osm5.json (в нём же берега рек
# "water" и дома дальних берегов "far"). Земля теперь не квадрат, а суша по берегам OSM с откосом к воде (вода на 14 м ниже улиц);
# строятся вантовые мосты 千厮门大桥 и 东水门大桥 (tools/cq/cq_bridge.py), по ним можно пройти; шесть новых зданий-моделей.
# Шаг 5.73: тем же сценарием достраиваются два новых района - набережная 洪崖洞 / 临江门 (север) и 小什字 / 新华路 (восток): площадка
# игрока теперь x -300..640, z -650..230 м. Данные - tools/cq/osm4.json (рамка шире прежней). Каждое здание OSM в этой площадке,
# которого ещё нет в городе, получает типовую модель cq_b<номер> (tools/cq/cq_blocks.py); шесть зданий - модели из Blender.
# Дороги режутся рамкой CLIP; мост 千厮门大桥 (4-й ярус) не строится; река Цзялин - плоскость воды к северу от набережной.
# Если рабочей папки здания-модели нет (она не хранится между сеансами), его готовые файлы в assets остаются как есть.
# ShopSim, шаг 5.71. Чунцин, улица 5 (восточная 邹容路) и первые настоящие дороги: проезжая часть, бортовой камень, тротуары,
# разметка, переходы, светофоры, ограждения, фонари, деревья в лунках, остановка, люки и знаки - отдельными моделями.
#   python3 tools/cq/make_street5.py <osm3.json> <assets> <папка зданий-моделей>
# Работает ПОВЕРХ готового города шага 5.70: читает tools/cq/chongqing_570.txt (копия assets/chongqing.txt шага 5.70) и дописывает
# к ней новое, поэтому запускать можно сколько угодно раз. Так сделано потому, что сценарии шага 5.70 (улица 4, комнаты за стеклом)
# не сохранились в рабочей папке - остались только их результаты в архиве игры.
# Пишет: models/cq_s5_road.ssm (дорога, борт, тротуар, разметка), models/cq_s5_decor.ssm (всё, что стоит на улице),
#        models/cq_h_hyatt.*, cq_h_south.* (два здания из Blender), cq_floor.bin (высота пола по клеткам 0,5 м), chongqing.txt.
# Из models/cq_s1_ground.ssm убирает прежние плоские полосы асфальта. Текстуры - tools/cq/make_street_tex.py (запустить раньше).
# Ширина дорог: число полос из OSM (нет - по классу дороги) x 3,3 м + 0,8 м. Ширина тротуаров, место светофоров, ограждений, деревьев,
# фонарей, остановки, люков и знаков - оценка: в OSM их нет.
import json, math, os, struct, sys
import numpy as np
import shapely
from shapely.geometry import LineString, Point, Polygon, box as sbox
from shapely.geometry.polygon import orient as sh_orient
from shapely.ops import unary_union, substring
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE); sys.path.insert(0, os.path.join(HERE, ".."))
from cq_common import Mesh, write_ssm
from make_street_tex import REG
import glbmini, ssmread

OSM, ASSETS, HERO_DIR = sys.argv[1], sys.argv[2], sys.argv[3]
MODELS = os.path.join(ASSETS, "models")
LAT0, LON0 = 29.56010, 106.57336
def xy(lat, lon): return ((lon - LON0) * math.cos(math.radians(LAT0)) * 111320.0, -(lat - LAT0) * 110540.0)
PLAY_BASE = (-560.0, -1400.0, 1750.0, 1130.0)  # шаг 5.83: город до удаления западной части
# Шаг 5.88: по отметке пользователя удалено всё западнее x = -560 м.
# PLAY - границы карты; в 70 м от западного края (x = -490 м) стоит сплошной
# барьер. Между краем карты и барьером остаётся пустая полоса 70 м.
PLAY = (-560.0, -1400.0, 1750.0, 1400.0)
CLIP_BASE = (-560.0, -1450.0, 1800.0, 1180.0)
CLIP = (-560.0, -1450.0, 1800.0, 1400.0)
BARRIER_X = -490.0                                             # 70 м от западного края карты
ACTIVE_POLY = None
_ACTIVE_BUFS = {}
WY = -14.0                                    # уровень воды: набережные Чунцина высокие (оценка; в жизни 30-60 м)
def ina(p, m=15.0):
    if p[0] < BARRIER_X: return False                          # за барьером - пустая полоса до края карты
    if PLAY_BASE[0] - m <= p[0] <= PLAY_BASE[2] + m and PLAY_BASE[1] - m <= p[1] <= PLAY_BASE[3] + m: return True
    if ACTIVE_POLY is None: return False
    k = round(float(m), 2)
    if k not in _ACTIVE_BUFS: _ACTIVE_BUFS[k] = ACTIVE_POLY if k == 0 else ACTIVE_POLY.buffer(k, quad_segs=2)
    return _ACTIVE_BUFS[k].contains(Point(p))
def inclip(p):
    if p[0] < BARRIER_X: return False                          # дороги заканчиваются у барьера
    if CLIP_BASE[0] <= p[0] <= CLIP_BASE[2] and CLIP_BASE[1] <= p[1] <= CLIP_BASE[3]: return True
    if ACTIVE_POLY is None: return False
    if "clip" not in _ACTIVE_BUFS: _ACTIVE_BUFS["clip"] = ACTIVE_POLY.buffer(20.0, quad_segs=2)
    return _ACTIVE_BUFS["clip"].contains(Point(p))
PED_OLD = (59146715, 59146729, 59146772, 59146776, 176482881, 589450449, 804790937, 804790938, 1358370847, 1484644598)      # пешеходные улицы с мостовой шагов 5.67-5.70
RY, SWY, PAVE_Y = 0.06, 0.20, 0.08            # высота асфальта, тротуара и прежней пешеходной мостовой
UP = np.array([0.0, 1.0, 0.0])
PALN = ["white", "dark", "gold", "grey", "red", "steel", "black", "stone", "cream", "green", "soil", "brown", "glow", "neon", "amber", "roof"]
MATS = {"water": ("cq_water.jpg", 0), "road": ("cq_road.jpg", 0), "walk": ("cq_walk.jpg", 0), "curb": ("cq_curb.jpg", 0), "tact": ("cq_tact.jpg", 0), "pal": ("cq_pal.png", 0), "pal_e": ("cq_pal.png", 8),
        "decor": ("cq_decor.png", 1), "rail": ("cq_decor.png", 1), "decor_e": ("cq_decor.png", 9),
        "pave": ("cq_pave.jpg", 0), "grass": ("cq_grass.jpg", 0), "dress": ("cq_dress.png", 1)}      # шаг 5.78: проходы и дворы, газон, забор и таблички
TILE = 180.0
class Tiles:
    """Грани раскладываются по квадратам 180 м - каждый квадрат отдельная модель со своим началом в центре квадрата:
    игра не рисует квадраты за спиной и дальше заданного расстояния (строка G в chongqing.txt)."""
    def __init__(self): self.t = {}
    def poly(self, mat, p, uv, out=None):
        # Шаг 5.88: в полосе между западным краем карты и барьером ничего
        # не рисуем. Обрезаем именно геометрию тайла, поэтому дороги,
        # бордюры, ограждения и декор не продолжаются за барьер даже там,
        # где исходный полигон OSM пересекал линию x = BARRIER_X.
        if min(q[0] for q in p) < BARRIER_X - 1e-6:
            if max(q[0] for q in p) < BARRIER_X - 1e-6: return
            pp = []; uu = []
            for j in range(len(p)):
                a = np.asarray(p[j - 1], dtype=float); b = np.asarray(p[j], dtype=float)
                ua = np.asarray(uv[j - 1], dtype=float).reshape(-1); ub = np.asarray(uv[j], dtype=float).reshape(-1)
                ina_ = a[0] >= BARRIER_X - 1e-6; inb_ = b[0] >= BARRIER_X - 1e-6
                if inb_:
                    if not ina_:
                        t = (BARRIER_X - a[0]) / (b[0] - a[0])
                        pp.append(a + (b - a) * t); uu.append(tuple(ua + (ub - ua) * t))
                    pp.append(b); uu.append(tuple(ub))
                elif ina_:
                    t = (BARRIER_X - a[0]) / (b[0] - a[0])
                    pp.append(a + (b - a) * t); uu.append(tuple(ua + (ub - ua) * t))
            if len(pp) < 3: return
            p, uv = pp, uu
        k = (math.floor(p[0][0] / TILE), math.floor(p[0][2] / TILE)); cx, cz = (k[0] + 0.5) * TILE, (k[1] + 0.5) * TILE
        self.t.setdefault(k, Mesh()).poly(mat, [(q[0] - cx, q[1], q[2] - cz) for q in p], uv, out)
    def write(self, prefix, far):
        out = []; tris = 0; parts = 0
        for (i, j), m in sorted(self.t.items()):
            name = "%s_%s_%s" % (prefix, str(i).replace("-", "m"), str(j).replace("-", "m")); tris += write_ssm(os.path.join(MODELS, name + ".ssm"), m, MATS)[0]; parts += len(m.parts)
            out.append("G %s %.1f %.1f %d" % (name, (i + 0.5) * TILE, (j + 0.5) * TILE, far))
        return out, tris, parts
for f in os.listdir(MODELS):
    if f.startswith("cq_s5_"): os.remove(os.path.join(MODELS, f))
def pal_uv(name, n=4):
    k = PALN.index(name); u, v = (k % 4 + 0.5) / 4.0, (k // 4 + 0.5) / 4.0
    return [(u - 0.06, v - 0.06), (u + 0.06, v - 0.06), (u + 0.06, v + 0.06), (u - 0.06, v + 0.06)][:n]
def reg_uv(name, u0=0.0, u1=1.0):
    a, b, c, d = REG[name] if name in REG else REG2[name]; return [(a + (c - a) * u0, d), (a + (c - a) * u1, d), (a + (c - a) * u1, b), (a + (c - a) * u0, b)]
def P3(p, y): return (float(p[0]), float(y), float(p[1]))
def right(d): return np.array([-d[1], d[0]])                              # вправо по ходу (x - восток, z - юг)

# ---------------------------------------------------------------- исходный город шага 5.70
BASE = open(os.path.join(HERE, "chongqing_570.txt"), encoding="utf-8").read().split("\n")
while BASE and not BASE[-1].strip(): BASE.pop()
HFP = json.load(open(os.path.join(HERE, "hero_footprints.json"), encoding="utf-8"))
# шаг 5.72: ещё шесть зданий-моделей вместо простых коробок (все - с комнатами за стеклом)
NEWH = {230583760: "hyatt", 923829979: "south", 412612151: "westin", 412612147: "metro", 412612146: "yangtze", 1479516695: "t145", 412612145: "comm", 1446707827: "zr",
        809713487: "diwang"}                    # шаг 5.77: 地王广场 стояла типовым домом ещё в городе шага 5.70 - заменяется здесь же
# шаг 5.73: шесть зданий новых районов; в прежней карте их контуров нет - строки M / P добавляются ниже
NEWH7 = {939578294: "hongya", 412612156: "guotaiart", 1309512033: "fosun", 923828983: "life", 923828996: "fanhua", 412612148: "bandao"}
lines = []; i = 0
while i < len(BASE):
    ln = BASE[i]; k = ln.split()
    if k and k[0] == "M" and k[1].startswith("cq_b") and int(k[1][4:]) in NEWH:
        hn = NEWH[int(k[1][4:])]; fp = HFP[hn]; c = fp["c"]; pp = [(c[0] + x, c[1] + z) for x, z in fp["poly"]]
        lines.append(f"M cq_h_{hn} {c[0]:.2f} {c[1]:.2f}"); lines.append("P %d %s" % (len(pp), " ".join(f"{x:.1f} {z:.1f}" for x, z in pp)))
        old = os.path.join(MODELS, k[1] + ".ssm")
        if os.path.exists(old): os.remove(old)
        i += 2 if BASE[i + 1].startswith("P ") else 1; continue
    lines.append(ln); i += 1
from hero_defs import HEROES
for wid7, hn in NEWH7.items():
    fp = HFP[hn]; c = fp["c"]; pp = [(c[0] + x, c[1] + z) for x, z in fp["poly"]]
    lines.append(f"M cq_h_{hn} {c[0]:.2f} {c[1]:.2f}"); lines.append("P %d %s" % (len(pp), " ".join(f"{x:.1f} {z:.1f}" for x, z in pp)))
    lines.append(f"N {c[0]:.1f} {c[1]:.1f} {HEROES[hn]['sign1']}")
# шаг 5.74: шесть зданий мыса 朝天门
NEWH8 = {1307164454: "raffles", 748910914: "jiliang", 950181639: "shidai", 748940001: "qinglong", 810032680: "t249", 486221616: "haiyun"}
for wid8, hn in NEWH8.items():
    fp = HFP[hn]; c = fp["c"]; pp = [(c[0] + x, c[1] + z) for x, z in fp["poly"]]
    lines.append(f"M cq_h_{hn} {c[0]:.2f} {c[1]:.2f}"); lines.append("P %d %s" % (len(pp), " ".join(f"{x:.1f} {z:.1f}" for x, z in pp)))
    lines.append(f"N {c[0]:.1f} {c[1]:.1f} {HEROES[hn]['sign1']}")
    for part in fp.get("parts", []):                     # башня, выступающая за контур подиума, - отдельная стена
        qq = Polygon([(c[0] + x, c[1] + z) for x, z in part["poly"]])
        if part["kind"] != "c" and not Polygon(pp).buffer(0).contains(qq.buffer(-1.5)):
            lines.append("P %d %s" % (len(part["poly"]), " ".join(f"{c[0] + x:.1f} {c[1] + z:.1f}" for x, z in part["poly"])))
# шаг 5.75: станция канатной дороги, Большой театр (на северном берегу Цзялин - туда не дойти, виден с мыса и моста), 日月光 и 恒大
NEWH9 = {584370214: "suodao", 486221629: "theatre", 176283803: "riyue", 809271290: "hengda"}
for wid9, hn in NEWH9.items():
    fp = HFP[hn]; c = fp["c"]; pp = [(c[0] + x, c[1] + z) for x, z in fp["poly"]]
    if c[0] < BARRIER_X: continue                                    # шаг 5.88: здание в удалённой/забарьерной части не ставим
    lines.append(f"M cq_h_{hn} {c[0]:.2f} {c[1]:.2f}"); lines.append("P %d %s" % (len(pp), " ".join(f"{x:.1f} {z:.1f}" for x, z in pp)))
    lines.append(f"N {c[0]:.1f} {c[1]:.1f} {HEROES[hn]['sign1']}")
# шаг 5.76: пять зданий внутри готового города - 联合国际 (287 м, башня на подиуме), 万豪行政公寓, 国贸格兰维大酒店, 国贸中心, 烟草大厦
NEWH10 = {464928512: "united", 704024913: "marriott", 1548338129: "glenview", 704026252: "guomao", 950180120: "yancao"}
for wid10, hn in NEWH10.items():
    fp = HFP[hn]; c = fp["c"]; pp = [(c[0] + x, c[1] + z) for x, z in fp["poly"]]
    lines.append(f"M cq_h_{hn} {c[0]:.2f} {c[1]:.2f}"); lines.append("P %d %s" % (len(pp), " ".join(f"{x:.1f} {z:.1f}" for x, z in pp)))
    lines.append(f"N {c[0]:.1f} {c[1]:.1f} {HEROES[hn]['sign1']}")
# шаг 5.77: три жилые башни без названия в OSM (36, 35 и 32 этажа) - у улицы 白象街, у моста 千厮门大桥 и у набережной 嘉陵江滨江路
NEWH11 = {870022298: "baixiang", 748940003: "qiansi", 1128462224: "jialing"}
for wid11, hn in NEWH11.items():
    fp = HFP[hn]; c = fp["c"]; pp = [(c[0] + x, c[1] + z) for x, z in fp["poly"]]
    lines.append(f"M cq_h_{hn} {c[0]:.2f} {c[1]:.2f}"); lines.append("P %d %s" % (len(pp), " ".join(f"{x:.1f} {z:.1f}" for x, z in pp)))
NEWH = dict(NEWH); NEWH.update(NEWH7); NEWH.update(NEWH8); NEWH.update(NEWH9); NEWH.update(NEWH10); NEWH.update(NEWH11)
walls = []; circles = []; props = []; old_paths = []
for ln in lines:
    k = ln.split()
    if not k: continue
    if k[0] == "P": v = list(map(float, k[2:])); walls.append(Polygon(list(zip(v[0::2], v[1::2]))).buffer(0))
    elif k[0] == "C": circles.append((float(k[1]), float(k[2]), float(k[3])))
    elif k[0] == "T": props.append((float(k[2]), float(k[3])))
    elif k[0] == "W": old_paths.append(tuple(map(float, k[1:7])))
# ---------------------------------------------------------------- шаг 5.73: типовые здания новых районов (и пропущенные раньше в старом)
import re, cq_blocks, cq_common, cq_temple, cq_infill
TEMPLE = 1309512032
d = json.load(open(OSM)); nodes = {e["id"]: xy(e["lat"], e["lon"]) for e in d["elements"] if e["type"] == "node"}
base_ids = {int(m) for m in re.findall(r"^M cq_b(\d+)", "\n".join(BASE), re.M)}
skip_ids = set(NEWH) | {v["id"] for v in HFP.values()} | {v["pod_way"] for v in HFP.values() if "pod_way" in v} | base_ids | {589752618}
skip_ids |= {q["way"] for v in HFP.values() for q in v.get("parts", [])}             # шаг 5.74: башни на общем подиуме - часть модели
WATER = Polygon(d["water"]["ext"], d["water"]["holes"]).buffer(0)                   # берега рек из OSM (tools/cq/make_osm5.py)
# Главный остров - суша, на которой стоит памятник. Только она достраивается
# за прежней рамкой; северный и южный берега остаются дальним силуэтом.
ACTIVE_POLY = cq_infill._main_land(WATER).intersection(sbox(PLAY[0], PLAY[1], PLAY[2], PLAY[3])).buffer(0)
BARRIER_LINE = LineString([(BARRIER_X, PLAY[1] - 100.0), (BARRIER_X, PLAY[3] + 100.0)])
for f in os.listdir(MODELS):
    if f.startswith("cq_b") and int(f[4:-4]) not in base_ids: os.remove(os.path.join(MODELS, f))
OLD_W = list(walls); OLD = unary_union(walls)
H_OVER = {923828982: 24.0, 230583762: 9.0}    # подиум 中国人寿大厦: башня-модель начинается с этой высоты; 朝天门广场 - площадь-терраса на стрелке мыса (9 м - оценка)
cand = []
for w in d["elements"]:
    if w["type"] != "way" or "building" not in w.get("tags", {}) or w["id"] in skip_ids: continue
    pts = [nodes[n] for n in w["nodes"] if n in nodes]
    if len(pts) < 4: continue
    pg = Polygon(pts).buffer(0)
    if pg.geom_type != "Polygon": pg = max(pg.geoms, key=lambda q: q.area)
    c = pg.centroid
    if pg.area < 80.0 or not ina((c.x, c.y), 0.0) or WATER.intersection(pg).area > 0.5 * pg.area: continue
    if pg.intersects(BARRIER_LINE.buffer(1.5)): continue                    # вдоль барьера остаётся свободный проход
    if w["id"] not in H_OVER and (pg.intersection(OLD).area > 0.05 * pg.area or any(pg.contains(q.centroid) for q in OLD_W)): continue
    cand.append((pg.area, w["id"], pg, w["tags"]))
new_b = []; new_stats = []; new_tris = 0; LH = None
# шаг 5.78: монастырь 罗汉寺 повёрнут входом к ближней улице (линия 1413835644) и увеличен в 1,5 раза. Участок 73 х 68 м с центром в LH_YARD_C -
# самый большой, что помещается между улицей и соседними домами (перебор в шаге 5.78); ось входа - перпендикуляр к улице в ближайшей точке.
import shapely.affinity
LH_ROAD = 1413835644; LH_YARD_C = np.array([450.0, -242.0])
_ll = LineString([nodes[n] for n in next(w for w in d["elements"] if w["type"] == "way" and w["id"] == LH_ROAD)["nodes"] if n in nodes]); _s = _ll.project(Point(LH_YARD_C))
_a = _ll.interpolate(max(0.0, _s - 4.0)); _b = _ll.interpolate(min(_ll.length, _s + 4.0)); _t = np.array([_b.x - _a.x, _b.y - _a.y]); _t /= np.linalg.norm(_t)
LH_V = np.array([-_t[1], _t[0]]); LH_V = LH_V if LH_V @ (np.array(_ll.interpolate(_s).coords[0]) - LH_YARD_C) > 0 else -LH_V; LH_U = np.array([LH_V[1], -LH_V[0]])
LH_HALL_C = LH_YARD_C - LH_V * 13.0; _rc = []
for w in d["elements"]:                                                # дороги с тротуарами рядом с монастырём: площадь перед воротами их не занимает
    tg = w.get("tags", {}) if w["type"] == "way" else {}; hw = tg.get("highway")
    if hw not in ("primary", "primary_link", "trunk_link", "tertiary_link", "secondary", "tertiary", "secondary_link", "unclassified", "residential", "living_street", "service") or tg.get("tunnel"): continue
    pts = [nodes[n] for n in w["nodes"] if n in nodes]
    if len(pts) < 2 or LineString(pts).distance(Point(LH_YARD_C)) > 150.0: continue
    one = tg.get("oneway") == "yes"; n = int(tg["lanes"]) if "lanes" in tg else {"primary": 2 if one else 4, "secondary": 2, "secondary_link": 1, "primary_link": 1, "trunk_link": 1, "tertiary": 2, "service": 1}.get(hw, 1 if one else 2)
    _rc.append(LineString(pts).buffer(max(4.2, min(n, 6) * 3.3 + 0.8) / 2 + 0.2 + {"primary": 4.0, "secondary": 4.0, "tertiary": 3.5, "service": 0.0}.get(hw, 2.5) + 0.6))
LH_CLIP = unary_union(_rc)
LH_SITE = Polygon([tuple(LH_YARD_C + LH_U * a + LH_V * b) for a, b in ((-37.5, -35.0), (37.5, -35.0), (37.5, 40.0), (-37.5, 40.0))]); lh_skipped = []
for ar, wid, pg, tg in sorted(cand, key=lambda t: -t[0]):
    if wid != TEMPLE and pg.intersects(LH_SITE): lh_skipped.append(wid); continue          # шаг 5.78: на участке монастыря других домов нет
    dist = math.hypot(pg.centroid.x, pg.centroid.y); cfg = cq_blocks.auto_cfg(wid, tg, ar, max(dist, 151.0))
    if wid in H_OVER: cfg = dict(name=tg.get("name", "без названия"), kind="mall", h=H_OVER[wid], wall="clad", screens=[], est=True, far=True)
    inside = [b for b in new_b if b[1].contains(pg.centroid) and b[1].intersection(pg).area > 0.6 * ar]
    if inside and cfg["h"] <= max(b[2] for b in inside) + 6.0: continue              # тот же дом, обведённый дважды; башня на подиуме остаётся
    poly = cq_common.simplify(cq_common.orient(list(pg.exterior.coords)[:-1]), 4.0, 14.0)
    try:
        c = cq_common.centroid(poly)
        if wid == TEMPLE:                                                                # шаг 5.76: зал 大雄宝殿 монастыря 罗汉寺 - своя сетка (tools/cq/cq_temple.py)
            LH = cq_temple.monastery([(x - c[0], z - c[1]) for x, z in poly], centre=(LH_HALL_C[0] - c[0], LH_HALL_C[1] - c[1]), face_dir=LH_V, clip=shapely.affinity.translate(LH_CLIP, -c[0], -c[1])); LH["c"] = c
            assert all(os.path.exists(os.path.join(MODELS, t)) for t in cq_temple.LH_TEX), "нет картинок cq_lh_*.jpg (tools/cq/lh_import.py)"
            m = LH["hall"]; cfg = dict(cfg, kind="temple", h=round(LH["h"], 1), est=True)
        else: m = cq_blocks.build(wid, [(x - c[0], z - c[1]) for x, z in poly], cfg, (-c[0], -c[1]))
    except Exception as ex:                                                              # сложный контур: строим по описанному прямоугольнику
        if wid == TEMPLE: raise                                                          # монастырь без своей сетки не строится
        poly = cq_common.orient(list(pg.minimum_rotated_rectangle.exterior.coords)[:-1]); c = cq_common.centroid(poly)
        m = cq_blocks.build(wid, [(x - c[0], z - c[1]) for x, z in poly], cfg, (-c[0], -c[1]))
    tris = write_ssm(os.path.join(MODELS, f"cq_b{wid}.ssm"), m, dict(cq_blocks.MATS, pal=MATS["pal"], **cq_temple.MATS))[0]; new_tris += tris
    lines.append(f"M cq_b{wid} {c[0]:.2f} {c[1]:.2f}")
    if wid == TEMPLE and LH is not None:                                                 # шаг 5.77: в зал можно войти - преграды только стены, ограждение и то, что стоит во дворе
        cq_temple.make_tex(os.path.join(MODELS, "cq_luohan.png")); yt_ = write_ssm(os.path.join(MODELS, "cq_luohan.ssm"), LH["yard"], cq_temple.MATS)[0]; tris += yt_; new_tris += yt_
        lines.append(f"M cq_luohan {c[0]:.2f} {c[1]:.2f}")
        for wq in LH["walls"]:
            lines.append("P %d %s" % (len(wq), " ".join(f"{c[0] + x:.2f} {c[1] + z:.2f}" for x, z in wq))); walls.append(Polygon([(c[0] + x, c[1] + z) for x, z in wq]).buffer(0))
    else:
        lines.append("P %d %s" % (len(poly), " ".join(f"{x:.1f} {z:.1f}" for x, z in poly))); walls.append(Polygon(poly).buffer(0))
    if "name" in tg: lines.append(f"N {c[0]:.1f} {c[1]:.1f} {tg['name']}")
    new_b.append((wid, pg, cfg["h"]))
    new_stats.append((wid, tg.get("name", ""), cfg["kind"], round(cfg["h"], 1), "оценка" if cfg.get("est") else "OSM", round(c[0]), round(c[1]), tris))

# ---------------------------------------------------------------- шаг 5.87: оставшаяся суша острова
# В OSM на западной оконечности и южной кромке есть дороги, но почти нет контуров
# зданий. Не оставляем там пустое место или размытие: строим кварталы по тем же
# правилам, что и город, а детали (дворы, деревья, лавочки, номера) добавит общий
# сценарий ниже. Граница участка - прежняя рамка PLAY_BASE плюс полоса x < -2450.
_old_play_box = sbox(*PLAY_BASE)
_target = unary_union([
    ACTIVE_POLY.intersection(sbox(*PLAY)).difference(_old_play_box),
    ACTIVE_POLY.intersection(sbox(-3000.0, -1400.0, -2450.0, 1400.0)),
]).buffer(0)
_road_ob, _road_axes = cq_infill.osm_obstacles(d, nodes, _target)
_target = _target.intersection(sbox(BARRIER_X, PLAY[1], PLAY[2], PLAY[3])).buffer(0)
_road_ob.append(BARRIER_LINE.buffer(2.0))
_placed = cq_infill.plan(_target, unary_union(walls), _road_ob, _road_axes)
_infill_n, _infill_tris = cq_infill.build(MODELS, MATS, _placed, lines, walls, new_b, new_stats)
new_tris += _infill_tris
print("INFILL", _infill_n, "buildings", _infill_tris, "tris", flush=True)
# ---------------------------------------------------------------- шаг 5.89: недостроенные места внутри оставшегося острова
# После удаления запада прежняя достройка шага 5.87 здесь не работает: пустоши
# остались между уже существующими кварталами. Ищем только большие участки
# суши вдали от домов, дорог и дорожек и застраиваем их тем же генератором.
# Площадь Цзефанбэй, Хунъядун, монастырь, Чаотяньмэнь и подиум Raffles остаются
# открытыми. Маленькие дворы и набережные не застраиваются.
_road_ob_all, _ = cq_infill.osm_obstacles(d, nodes, ACTIVE_POLY)
_path_ob_all = [LineString([(a, b), (c, e)]).buffer(2.0, quad_segs=1) for a, b, c, e, _, _ in old_paths]
for _ln in lines:
    _q = _ln.split()
    if len(_q) == 5 and _q[0] == "L":
        _path_ob_all.append(LineString([(float(_q[1]), float(_q[2])), (float(_q[3]), float(_q[4]))]).buffer(0.8, quad_segs=1))
_circ_ob_all = [Point(x, z).buffer(r + 1.0, quad_segs=2) for x, z, r in circles]
_circ_ob_all += [Point(x, z).buffer(1.5, quad_segs=1) for x, z in props]
_finish_play = ACTIVE_POLY.intersection(sbox(BARRIER_X, PLAY[1], PLAY[2], PLAY[3])).buffer(0)       # в полосе 70 м до края не строим
_rem_placed, _rem_info = cq_infill.remaining(d, nodes, _finish_play, walls, _road_ob_all, _path_ob_all, _circ_ob_all, BARRIER_LINE)
_rem_n, _rem_tris = cq_infill.build(MODELS, MATS, _rem_placed, lines, walls, new_b, new_stats, seed=589, id0=-9200001, src="достройка острова")
new_tris += _rem_tris
_rem_info.update(buildings=_rem_n, tris=_rem_tris)
print("FINISH", json.dumps(_rem_info, ensure_ascii=False), flush=True)
BUILD = unary_union(walls)

# ---------------------------------------------------------------- здания-модели: glb из Blender -> .ssm, атлас и маска ночных окон
SF_EMISSIVE, SF_NIGHTWIN, SF_ROOMS = 8, 64, 128
def hero_ssm(name):
    from PIL import Image
    w = os.path.join(HERO_DIR, name); tex = f"cq_h_{name}.jpg"
    if not os.path.isdir(w):                               # шаг 5.73: рабочей папки нет - остаются готовые файлы игры
        return sum(len(q["idx"]) // 3 for q in ssmread.read(os.path.join(MODELS, f"cq_h_{name}.ssm")))
    Image.open(f"{w}/textures/base_color.png").convert("RGB").save(os.path.join(MODELS, tex), quality=80, optimize=True, progressive=True)
    rm = f"{w}/textures/rooms_mask.png"                    # шаг 5.72: маска комнат (tools/cq/rooms_mask.py); без неё - прежняя маска ночных окон
    if os.path.exists(rm): Image.open(rm).convert("RGB").save(os.path.join(MODELS, f"cq_h_{name}_m.png"), optimize=True)
    else: Image.open(f"{w}/textures/night_mask.png").convert("RGB").resize((512, 512), Image.NEAREST).save(os.path.join(MODELS, f"cq_h_{name}_m.png"), optimize=True)
    mats = {"wall": (tex, SF_ROOMS if os.path.exists(rm) else SF_NIGHTWIN), "trim": (tex, 0), "sign": (tex, SF_EMISSIVE)}; hm = Mesh()
    for (nm, P, N, U, I, mi) in glbmini.load(f"{w}/export/cq_h_{name}.glb")[1]:
        kind = "sign" if nm.endswith("_Signs") else ("trim" if nm.endswith("_Trim") else "wall")
        dd = hm._part(kind); b = len(dd["P"]); dd["P"].extend(P); dd["N"].extend(N); dd["U"].extend([tuple(u) for u in U]); dd["I"].extend((I + b).tolist())
    return write_ssm(os.path.join(MODELS, f"cq_h_{name}.ssm"), hm, mats)[0]
hero_tris = {hn: hero_ssm(hn) for hn in NEWH.values()}

# ---------------------------------------------------------------- дороги OSM
d = json.load(open(OSM)); nodes = {e["id"]: xy(e["lat"], e["lon"]) for e in d["elements"] if e["type"] == "node"}
CLS_SW = {"primary": 4.0, "primary_link": 2.5, "trunk_link": 2.5, "tertiary_link": 2.5, "secondary": 4.0, "tertiary": 3.5, "secondary_link": 2.5, "unclassified": 2.5, "residential": 2.5, "living_street": 2.5, "service": 0.0}
veh = []; ped = []
for w in d["elements"]:
    if w["type"] != "way": continue
    tg = w.get("tags", {}); hw = tg.get("highway")
    if not hw or tg.get("tunnel") or tg.get("area") == "yes" or str(tg.get("layer", "0")).startswith("-"): continue
    if tg.get("bridge") and str(tg.get("layer", "1")) >= "3": continue                 # шаг 5.73: высокий мост через реку (千厮门大桥) не строится
    ns = [n for n in w["nodes"] if n in nodes]; pts = [nodes[n] for n in ns]
    if len(pts) < 2: continue
    if hw == "pedestrian":
        if w["id"] in PED_OLD and min(math.hypot(*p) for p in pts) < 400.0: ped.append(dict(id=w["id"], name=tg.get("name", ""), pts=pts, w=24.0 if tg.get("name") in ("邹容路", "民族路", "民权路") else 13.0))
    elif hw in CLS_SW:
        one = tg.get("oneway") == "yes"
        n = int(tg["lanes"]) if "lanes" in tg else {"primary": 2 if one else 4, "secondary": 2, "secondary_link": 1, "primary_link": 1, "trunk_link": 1, "tertiary": 2, "service": 1}.get(hw, 1 if one else 2)
        n = min(n, 6); run = []                                                        # шаг 5.73: в дело идут только куски внутри рамки CLIP
        for nd, pt in list(zip(ns, pts)) + [(None, None)]:
            if nd is not None and inclip(pt): run.append((nd, pt)); continue
            if len(run) >= 2:
                rp = [q[1] for q in run]; ln_ = LineString(rp)
                if not (tg.get("bridge") and ln_.intersection(BUILD).length > 3.0):    # эстакада над домами - не строится
                    veh.append(dict(id=w["id"], name=tg.get("name", ""), hw=hw, pts=rp, ns=[q[0] for q in run], one=one, lanes=n, w=max(4.2, n * 3.3 + 0.8), sw=CLS_SW[hw], line=ln_))
            run = []
deg = {}
for v in veh:
    for k, n in enumerate(v["ns"]): deg[n] = deg.get(n, 0) + (1 if k in (0, len(v["ns"]) - 1) else 2)

def ext(pts, e):
    a = np.array(pts[0]); b = np.array(pts[1]); c = np.array(pts[-2]); dd = np.array(pts[-1])
    return [tuple(a - (b - a) / np.linalg.norm(b - a) * e)] + list(pts[1:-1]) + [tuple(dd + (dd - c) / np.linalg.norm(dd - c) * e)]
MOUTH = unary_union([LineString(ext(p["pts"], p["w"] * 0.25)).buffer(p["w"] / 2, cap_style="flat") for p in ped])       # прежняя мостовая пешеходных улиц
ROAD = unary_union([v["line"].buffer(v["w"] / 2, quad_segs=3) for v in veh]).simplify(0.06)
SIDE0 = unary_union([v["line"].buffer(v["w"] / 2 + 0.2 + v["sw"], quad_segs=3) for v in veh if v["sw"] > 0]).simplify(0.06)
ROADK = ROAD.buffer(0.2, quad_segs=2).simplify(0.03)
# тротуар доходит до стен: щели уже 6 м между тротуаром и домом закрываются плиткой
CLOSE = unary_union([SIDE0, BUILD]).buffer(3.0, quad_segs=2).buffer(-3.0, quad_segs=2).intersection(SIDE0.buffer(6.0, quad_segs=2))
SIDE = unary_union([SIDE0, CLOSE]).difference(unary_union([ROADK, BUILD.buffer(0.02), MOUTH])).buffer(0)
SIDE = unary_union([g for g in getattr(SIDE, "geoms", [SIDE]) if g.area > 1.5])
KERB = ROADK.difference(ROAD).intersection(SIDE0).difference(BUILD)
KERB_TOP = KERB.difference(MOUTH); KERB_LOW = KERB.intersection(MOUTH)
TACT = ROAD.buffer(2.2, quad_segs=2).simplify(0.05).difference(ROAD.buffer(1.8, quad_segs=2).simplify(0.05)).intersection(SIDE)
WALK = SIDE.difference(TACT)
RAISED = unary_union([KERB_TOP, SIDE]).buffer(0)

g = Tiles()
def polys(geom):
    if geom.is_empty: return []
    if geom.geom_type == "Polygon": return [geom]
    return [q for q in getattr(geom, "geoms", []) if q.geom_type == "Polygon" and q.area > 1e-4]
def fill(mat, geom, y, tile):
    for q in polys(geom):
        for t in shapely.constrained_delaunay_triangles(q).geoms:
            c = list(t.exterior.coords)[:3]
            if t.area < 1e-5: continue
            g.poly(mat, [P3(p, y) for p in c], [(p[0] / tile, p[1] / tile) for p in c], UP)
def skirt(mat, geom, y0, y1, tile=1.2):
    for q in polys(geom):
        q = sh_orient(q, 1.0)
        for ring in [q.exterior] + list(q.interiors):
            c = list(ring.coords); s = 0.0
            for a, b in zip(c, c[1:]):
                L = math.hypot(b[0] - a[0], b[1] - a[1])
                if L < 0.01: continue
                n = np.array([(b[1] - a[1]) / L, 0.0, -(b[0] - a[0]) / L])
                g.poly(mat, [P3(a, y0), P3(b, y0), P3(b, y1), P3(a, y1)], [(s / tile, 0.0), ((s + L) / tile, 0.0), ((s + L) / tile, (y1 - y0) / tile), (s / tile, (y1 - y0) / tile)], n); s += L
fill("road", ROAD, RY, 3.0); fill("curb", KERB_TOP, SWY, 1.2); fill("curb", KERB_LOW, PAVE_Y + 0.006, 1.2)
fill("walk", WALK, SWY, 2.4); fill("tact", TACT, SWY, 0.4); skirt("curb", RAISED, 0.0, SWY)

# ---------------------------------------------------------------- шаг 5.78: проходы между домами (пешеходные линии OSM: footway, pedestrian, steps, path)
# Линии и их класс - из OSM; ширина (3 м, пешеходная улица 6 м) - оценка. Лестницы (steps) лежат плоской дорожкой: рельефа в городе пока нет.
from shapely.geometry import box as sbox
import cq_dress_tex
from cq_dress_tex import REG2
from PIL import Image as _Im
cq_dress_tex.make(os.path.join(MODELS, "cq_dress.png"))
_Im.open(os.path.join(ASSETS, "textures", "grass.jpg")).convert("RGB").resize((256, 256), _Im.LANCZOS).save(os.path.join(MODELS, "cq_grass.jpg"), quality=82, optimize=True, progressive=True)
dstat = dict(lanes=0, lanes_m=0, lanes_m2=0, yards=0, yards_m2=0, lawns_m2=0, yard_trees=0, bushes=0, benches=0, bins=0, fences_m=0, lots=0, bays=0, cars=0, plates=0, xings=0, xings_signal=0, xings_junction=0, road_signs=0, lane_paths=0)
PLAYBOX = sbox(*PLAY)
# Прежняя игровая область сохраняет все прежние детали; новая суша - только
# главный остров, а не дальние берега внутри прямоугольника PLAY.
LAND0 = unary_union([sbox(*PLAY_BASE).difference(WATER.buffer(4.0)), ACTIVE_POLY.intersection(PLAYBOX)]).buffer(0)
LHP = shapely.affinity.translate(LH["plot"], LH["c"][0], LH["c"][1]) if LH is not None else Polygon()
LANE_W = {"footway": 3.0, "path": 2.4, "steps": 3.0, "pedestrian": 6.0}
lane_g = []; lane_axes = []; BRIDGES = []
for w in d["elements"]:
    if w["type"] != "way": continue
    tg = w.get("tags", {}); hw = tg.get("highway"); pts = [nodes[n] for n in w["nodes"] if n in nodes]
    if len(pts) < 2: continue
    if tg.get("bridge") and hw: BRIDGES.append(LineString(pts).buffer(14.0 if hw in CLS_SW else 4.0, quad_segs=1))
    if hw not in LANE_W or tg.get("tunnel") or tg.get("bridge") or tg.get("indoor") or tg.get("covered") or tg.get("area") == "yes" or str(tg.get("layer", "0")) != "0" or str(tg.get("level", "0")) != "0": continue
    if hw == "pedestrian" and w["id"] in PED_OLD: continue
    ln_ = LineString(pts)
    if not ln_.intersects(PLAYBOX): continue
    lane_g.append(ln_.buffer(LANE_W[hw] / 2, quad_segs=2)); lane_axes.append((ln_, LANE_W[hw]))
BRIDGES = unary_union(BRIDGES) if BRIDGES else Polygon()
BLOCK = unary_union([RAISED, ROADK, MOUTH, BUILD.buffer(0.5, quad_segs=1), LHP.buffer(1.0)]).buffer(0)
OLDC = unary_union([Point(x, z).buffer(r + 1.0, quad_segs=2) for x, z, r in circles] + [Point(x, z).buffer(1.5, quad_segs=2) for x, z in props])
LANE = unary_union(lane_g).intersection(LAND0).difference(unary_union([BLOCK, BRIDGES])).simplify(0.2)        # под мостами проходов нет: там ограждения моста
LANE = unary_union([q for q in polys(LANE) if q.area > 14.0])
LANE_Y = 0.05
fill("pave", LANE.buffer(-0.22, quad_segs=1), LANE_Y, 2.4); fill("curb", LANE.difference(LANE.buffer(-0.22, quad_segs=1)), LANE_Y, 1.2)
dstat["lanes"] = len(polys(LANE)); dstat["lanes_m2"] = round(LANE.area); dstat["lanes_m"] = round(sum(a.intersection(LANE).length for a, _ in lane_axes))

# ---------------------------------------------------------------- перекрёстки
def cls_rank(hw): return {"primary": 3, "primary_link": 2, "trunk_link": 2, "tertiary_link": 2, "secondary": 3, "tertiary": 3, "secondary_link": 2, "unclassified": 1, "residential": 1, "living_street": 1, "service": 0}[hw]
arms_at = {}
for v in veh:
    for k, n in enumerate(v["ns"]):
        if deg.get(n, 0) < 3: continue
        if k < len(v["ns"]) - 1: arms_at.setdefault(n, []).append(dict(v=v, pts=v["pts"][k:], out=1, k=k))
        if k > 0: arms_at.setdefault(n, []).append(dict(v=v, pts=v["pts"][k::-1], out=-1, k=k))
JUNC = []; MAJOR = []
for n, arms in arms_at.items():
    J = np.array(nodes[n]); rj = max(a["v"]["w"] for a in arms) / 2 + 1.5
    for a in arms: a["line"] = LineString(a["pts"]); a["len"] = a["line"].length
    big = [a for a in arms if a["len"] >= rj + 9.0 and cls_rank(a["v"]["hw"]) >= 1]
    major = (len(big) >= 3 and max(cls_rank(a["v"]["hw"]) for a in arms) == 3 and ina(J) and not MOUTH.buffer(1.0).contains(Point(J))
             and all(np.linalg.norm(J - m["J"]) > 34.0 for m in MAJOR))
    j = dict(n=n, J=J, r=rj, arms=arms, big=big, major=major); JUNC.append(j)
    if major: MAJOR.append(j)
# у главного перекрёстка улицы 5 (邹容路 / 八一路) мостовая пешеходной улицы выходит на проезжую часть - светофор там тоже нужен
for j in JUNC:
    if not j["major"] and np.linalg.norm(j["J"] - np.array([92.0, 53.0])) < 3.0: j["major"] = True; MAJOR.append(j)
# переход на каждом плече главного перекрёстка: в s0 метрах от узла; если там лежит мостовая пешеходной улицы - сразу за ней
XM = []; XR = []; MB = MOUTH.buffer(0.5)
for j in MAJOR:
    for a in j["big"]:
        s0 = j["r"] + 1.0
        while s0 < j["r"] + 18.0 and a["len"] > s0 + 4.0 and MB.intersects(substring(a["line"], s0, s0 + 4.0)): s0 += 1.0
        a["s0"] = s0 if a["len"] >= s0 + 9.0 and not MB.intersects(substring(a["line"], s0, s0 + 4.0)) else None
        if a["s0"] and s0 > j["r"] + 1.5:
            XM.append(substring(a["line"], 0.0, s0 + 5.4).buffer(a["v"]["w"] / 2 + 0.6, cap_style="flat")); XR.append(substring(a["line"], 0.0, s0 + 7.0).buffer(a["v"]["w"] / 2 + 2.0, cap_style="flat"))
# шаг 5.78: переходы у остальных перекрёстков (на плечах с тротуарами) и посреди длинных кварталов; на улицах в три полосы и шире - со светофором.
# В OSM этой рамки нет ни переходов, ни светофоров - все места выбраны по правилу, а не по карте.
XING = []; XC = [a["line"].interpolate(a["s0"] + 2.0) for j in MAJOR for a in j["big"] if a.get("s0")]
WATERB = WATER.buffer(6.0)
for j in JUNC:
    if j["major"] or not ina(j["J"], 0.0) or any(np.linalg.norm(j["J"] - m["J"]) < m["r"] + 26.0 for m in MAJOR): continue
    for a in j["arms"]:
        v = a["v"]; s0 = j["r"] + 1.0
        if cls_rank(v["hw"]) < 1 or v["sw"] <= 0 or a["len"] < s0 + 13.0 or MB.intersects(substring(a["line"], s0, s0 + 4.0)): continue
        c = a["line"].interpolate(s0 + 2.0)
        if WATERB.contains(c) or any(c.distance(q) < 24.0 for q in XC): continue
        XING.append(dict(v=v, line=a["line"], s=s0, sig=False, junc=True)); XC.append(c)
        XM.append(substring(a["line"], 0.0, s0 + 4.6).buffer(v["w"] / 2 + 0.6, cap_style="flat")); XR.append(substring(a["line"], 0.0, s0 + 5.5).buffer(v["w"] / 2 + 2.0, cap_style="flat"))
for v in veh:
    if cls_rank(v["hw"]) < 1 or v["sw"] <= 0 or v["line"].length < 150.0: continue
    s = 75.0
    while s < v["line"].length - 60.0:
        c = v["line"].interpolate(s + 2.0); cp = np.array([c.x, c.y])
        if ina(cp, 0.0) and not WATERB.contains(c) and all(c.distance(q) > 60.0 for q in XC) and all(np.linalg.norm(cp - j["J"]) > j["r"] + 22.0 for j in JUNC) and not MB.intersects(c.buffer(9.0)):
            sig = v["lanes"] >= 3 or (v["lanes"] >= 2 and cls_rank(v["hw"]) == 3 and v["sw"] >= 3.5); XING.append(dict(v=v, line=v["line"], s=s, sig=sig, junc=False)); XC.append(c)
            XM.append(substring(v["line"], s - (2.4 if sig else 0.6), s + (6.4 if sig else 4.6)).buffer(v["w"] / 2 + 0.6, cap_style="flat")); XR.append(substring(v["line"], s - 1.6, s + 5.6).buffer(v["w"] / 2 + 2.0, cap_style="flat"))
        s += 130.0
# ---------------------------------------------------------------- шаг 5.79: граф дорог для машин и светофоры, которые переключаются
# Дорога графа - кусок линии OSM между перекрёстками (узел с тремя и более плечами) или концами линии. Для каждого конца дороги - где стоп-линия
# и какой светофор ею управляет. Светофор перекрёстка ведёт две группы плеч (вдоль первой улицы и поперёк), светофор перехода - одну.
# Огни в моделях декора теперь все погашены: горящий огонь рисует игра (строки SV / SP карты, модели cq_sig_*).
node_ix = {}; EDGES = []; emapA = {}; emapB = {}; SIGC = []; SIG_V = []; SIG_P = []
def nix(n): return node_ix.setdefault(n, len(node_ix))
for v in veh:
    ns_ = v["ns"]; brk = [0] + [k for k in range(1, len(ns_) - 1) if deg.get(ns_[k], 0) >= 3] + [len(ns_) - 1]; cum = [0.0]
    for a_, b_ in zip(v["pts"], v["pts"][1:]): cum.append(cum[-1] + math.hypot(b_[0] - a_[0], b_[1] - a_[1]))
    v["cum"] = cum; v["edges"] = []
    for i0, i1 in zip(brk, brk[1:]):
        if cum[i1] - cum[i0] < 0.5: continue
        e = dict(v=v, i0=i0, i1=i1, a=nix(ns_[i0]), b=nix(ns_[i1]), pts=v["pts"][i0:i1 + 1], len=cum[i1] - cum[i0], stop=[0.0, 0.0], ctl=[-1, -1], grp=[0, 0], xs=[], ix=len(EDGES))
        emapA[(id(v), i0)] = e; emapB[(id(v), i1)] = e; EDGES.append(e); v["edges"].append(e)
def sig_ctl(key, kind):
    for k, c in enumerate(SIGC):
        if c[0] == key: return k
    SIGC.append((key, kind, (len(SIGC) * 17) % (60 if kind == 0 else 50))); return len(SIGC) - 1
CLIP_MARK = unary_union([Point(j["J"]).buffer(j["r"] + (6.6 if j["major"] else 1.5)) for j in JUNC] + [MOUTH] + XM)
CLIP_RAIL = unary_union([Point(j["J"]).buffer(j["r"] + (8.0 if j["major"] else 4.0)) for j in JUNC] + [MOUTH.buffer(1.2)] + XR)

def stripe(col, geom, wdt, y, dash=None, mat="pal"):
    for ls in ([geom] if geom.geom_type == "LineString" else [q for q in getattr(geom, "geoms", []) if q.geom_type == "LineString"]):
        if ls.length < 0.6: continue
        parts = [ls] if not dash else [substring(ls, s, min(ls.length, s + dash[0])) for s in np.arange(0.0, ls.length, dash[0] + dash[1])]
        for q in parts:
            c = list(q.coords)
            for a, b in zip(c, c[1:]):
                a = np.array(a); b = np.array(b); L = np.linalg.norm(b - a)
                if L < 0.05: continue
                n = right((b - a) / L) * (wdt / 2)
                g.poly(mat, [P3(a - n, y), P3(b - n, y), P3(b + n, y), P3(a + n, y)], pal_uv(col), UP)
MY = RY + 0.012
for v in veh:
    if v["hw"] == "service" or v["line"].length < 6.0: continue
    n = v["lanes"]; offs = []
    if v["one"]: offs = [((k - n / 2.0) * 3.3, "white", (2.0, 4.0)) for k in range(1, n)]
    else:
        offs = [(-0.16, "amber", None), (0.16, "amber", None)] if n >= 4 else [(0.0, "amber", None)]
        for k in range(1, n // 2): offs += [(k * 3.3, "white", (2.0, 4.0)), (-k * 3.3, "white", (2.0, 4.0))]
    for off, col, dash in offs:
        ls = v["line"] if abs(off) < 1e-6 else v["line"].offset_curve(off)
        stripe(col, ls.difference(CLIP_MARK), 0.15, MY, dash)

# ---------------------------------------------------------------- то, что стоит на улице
ZEB = []
dm = Tiles(); new_circ = []; new_L = []; new_T = []; stat = dict(lights=0, ped_heads=0, zebras=0, rails_m=0.0, lamps=0, trees=0, signs=0, manholes=0, grates=0, stops=0, names=0)
if LH is not None:                                                    # шаг 5.77: монастырь 罗汉寺 - столбы, статуя, курильница, фонари, львы, деревья
    new_circ += [(LH["c"][0] + x, LH["c"][1] + z, r) for x, z, r in LH["circles"]]; lh_props = [(k, LH["c"][0] + x, LH["c"][1] + z, fx, fz, sc) for k, x, z, fx, fz, sc in LH["props"]]
def box3(col, c, ax, sx, sz, y0, y1, mat="pal", bottom=False):
    ax = np.array(ax, float); ax /= np.linalg.norm(ax); pz = right(ax); c = np.array(c, float); uv = pal_uv(col)
    q = [c - ax * sx / 2 - pz * sz / 2, c + ax * sx / 2 - pz * sz / 2, c + ax * sx / 2 + pz * sz / 2, c - ax * sx / 2 + pz * sz / 2]
    for k in range(4):
        a, b = q[k], q[(k + 1) % 4]; mid = (a + b) / 2 - c
        dm.poly(mat, [P3(a, y0), P3(b, y0), P3(b, y1), P3(a, y1)], uv, np.array([mid[0], 0.0, mid[1]]))
    dm.poly(mat, [P3(p, y1) for p in q], uv, UP)
    if bottom: dm.poly(mat, [P3(p, y0) for p in q], uv, -UP)
def plate(mat, region, c, f, wdt, y0, y1, back="grey", u0=0.0, u1=1.0):
    """Вертикальная табличка: c - середина, f - куда смотрит лицо; с обратной стороны - серый лист."""
    f = np.array(f, float); f /= np.linalg.norm(f); r = np.array([f[1], -f[0]]); c = np.array(c, float); a = c - r * wdt / 2; b = c + r * wdt / 2
    dm.poly(mat, [P3(a, y0), P3(b, y0), P3(b, y1), P3(a, y1)], reg_uv(region, u0, u1), np.array([f[0], 0.0, f[1]]))
    if back: a2 = a - f * 0.02; b2 = b - f * 0.02; dm.poly("pal", [P3(a2, y0), P3(b2, y0), P3(b2, y1), P3(a2, y1)], pal_uv(back), np.array([-f[0], 0.0, -f[1]]))
def decal(region, c, ax, sx, sz, y):
    ax = np.array(ax, float); ax /= np.linalg.norm(ax); pz = right(ax); c = np.array(c, float)
    q = [c - ax * sx / 2 + pz * sz / 2, c + ax * sx / 2 + pz * sz / 2, c + ax * sx / 2 - pz * sz / 2, c - ax * sx / 2 - pz * sz / 2]
    dm.poly("decor", [P3(p, y) for p in q], reg_uv(region), UP)
def post(c, h, col="steel", t=0.14, r=0.2, y0=SWY):
    box3(col, c, (1, 0), t, t, y0, y0 + h); new_circ.append((float(c[0]), float(c[1]), r))
def at(line, s):
    s = max(0.0, min(line.length - 0.6, s)); a = line.interpolate(s); b = line.interpolate(s + 0.5); p = np.array([a.x, a.y]); t = np.array([b.x - a.x, b.y - a.y])
    return p, t / max(np.linalg.norm(t), 1e-9)
def on_walk(p, m=0.25): return SIDE.contains(Point(p).buffer(m))
_XMAX = 11.0                                                              # шаг 5.81: за краем своей проезжей части переход идёт не дальше 11 м
def _zside(p, r, h, sgn):
    """Где за краем проезжей части (в сторону sgn) начинается тротуар: расстояния от края, все начала в пределах _XMAX."""
    ins = [SIDE.contains(Point(p + r * sgn * (h + m_ * 0.25))) for m_ in range(0, int(_XMAX * 4) + 3)]
    return [m_ * 0.25 for m_ in range(len(ins)) if ins[m_] and (m_ == 0 or not ins[m_ - 1])]

for j in MAJOR:
    base = None
    for a in j["big"]:
        v = a["v"]; hwid = v["w"] / 2; s0 = a["s0"]
        if s0 is None: continue
        p, t = at(a["line"], s0 + 2.0); r = right(t)
        ang = math.atan2(t[1], t[0]); base = ang if base is None else base
        green = abs(math.cos(ang - base)) > 0.7
        grp = 0 if green else 1; ci = sig_ctl(("j", j["n"]), 0)                # шаг 5.79: группа плеча и светофор перекрёстка; стоп-линия - в s0 + 4,75 м от узла
        e_ = emapA.get((id(v), a["k"])) if a["out"] == 1 else emapB.get((id(v), a["k"])); en_ = 0 if a["out"] == 1 else 1
        if e_ is not None: e_["stop"][en_] = min(s0 + 4.75, e_["len"] * 0.8); e_["ctl"][en_] = ci; e_["grp"][en_] = grp
        # шаг 5.81: короткая перемычка внутри большого перекрёстка - с обеих сторон от неё асфальт, а не тротуар: «зебра» там никуда не ведёт
        lone_ = not _zside(p, r, hwid, -1) and not _zside(p, r, hwid, 1)
        if lone_: stat["zebras_dropped"] = stat.get("zebras_dropped", 0) + 1
        else: ZEB.append((p.copy(), r.copy(), hwid, ci, grp))             # шаг 5.80: переход для прохожих (строка WX)
        off = -hwid + 0.5                                                 # «зебра»: полосы вдоль дороги
        while off < hwid - 0.3 and not lone_:
            c = p + r * off; dm.poly("pal", [P3(c - t * 2 - r * 0.225, MY), P3(c + t * 2 - r * 0.225, MY), P3(c + t * 2 + r * 0.225, MY), P3(c - t * 2 + r * 0.225, MY)], pal_uv("white"), UP); off += 0.9
        stat["zebras"] += int(not lone_)
        incoming = (a["out"] == -1) or not v["one"]
        rin = -r                                                          # правая сторона для едущих к перекрёстку
        ps, ts = at(a["line"], s0 + 4.75)
        if incoming:                                                      # стоп-линия и светофор на мачте с выносом над полосами
            o0, o1 = ((-hwid + 0.3, hwid - 0.3) if v["one"] else (0.25, hwid - 0.3)); q0 = ps + rin * o0 if not v["one"] else ps + r * o0; q1 = ps + rin * o1 if not v["one"] else ps + r * o1
            dm.poly("pal", [P3(q0 - ts * 0.15, MY), P3(q1 - ts * 0.15, MY), P3(q1 + ts * 0.15, MY), P3(q0 + ts * 0.15, MY)], pal_uv("white"), UP)
            pp, tp = at(a["line"], s0 + 5.6); c = pp + rin * (hwid + 0.75)
            if on_walk(c, 0.15):
                post(c, 6.4, "grey", 0.2); reach = min(hwid * 0.95, 4.6); m = c - rin * (reach / 2)
                box3("grey", m, rin, reach, 0.12, SWY + 6.0, SWY + 6.12, bottom=True)
                hc = c - rin * reach; box3("black", hc, tp, 0.3, 0.44, SWY + 4.86, SWY + 6.1, bottom=True)
                for k, nm in enumerate(("l_grn_off", "l_yel_off", "l_red_off")):
                    plate("decor", nm, hc + tp * 0.16, tp, 0.36, SWY + 4.92 + k * 0.38, SWY + 5.28 + k * 0.38, back=None)
                hq_ = hc + tp * 0.172; SIG_V.append((float(hq_[0]), SWY + 4.92, float(hq_[1]), float(tp[0]), float(tp[1]), ci, grp))
                stat["lights"] += 1
                if v["name"] and ("name_" + v["name"]) in REG:
                    plate("decor", "name_" + v["name"], c + tp * 0.12 - rin * 0.9, tp, 1.6, SWY + 3.3, SWY + 3.7); stat["names"] += 1
        pc, tc = at(a["line"], s0 + 4.5)
        for sgn in (-1, 1):                                               # пешеходные светофоры у обоих концов перехода
            c = pc + r * sgn * (hwid + 0.7)
            if not on_walk(c, 0.15): continue
            post(c, 3.0, "grey", 0.12); box3("black", c - r * sgn * 0.14, r, 0.12, 0.36, SWY + 2.2, SWY + 2.94, bottom=True)
            hq_ = c - r * sgn * 0.212; SIG_P.append((float(hq_[0]), SWY + 2.25, float(hq_[1]), float(-r[0] * sgn), float(-r[1] * sgn), ci, grp)); stat["ped_heads"] += 1
            if sgn == 1: plate("decor", "cross", c + tc * 0.08, tc, 0.6, SWY + 3.0, SWY + 3.6); stat["signs"] += 1
        pq, tq = at(a["line"], s0 + 13.0); c = pq + r * (hwid + 0.75)     # знак за переходом
        if a["len"] > s0 + 20 and on_walk(c, 0.15):
            post(c, 2.5, "steel", 0.08, 0.15); plate("decor", "limit" if stat["signs"] % 2 else "nopark", c - tq * 0.06, -tq, 0.6, SWY + 2.5, SWY + 3.1); stat["signs"] += 1
        new_T.append(("bin", float((pc + r * (hwid + 1.5) + tc * 1.2)[0]), float((pc + r * (hwid + 1.5) + tc * 1.2)[1]), ang, 1.0)) if on_walk(pc + r * (hwid + 1.5) + tc * 1.2, 0.4) else None

# шаг 5.78: переходы у малых перекрёстков и посреди кварталов - «зебра», знаки с обеих сторон; на широких улицах - светофор и стоп-линии
for x in XING:
    v = x["v"]; hwid = v["w"] / 2; p, t = at(x["line"], x["s"] + 2.0); r = right(t); off = -hwid + 0.5
    while off < hwid - 0.3:
        c = p + r * off; dm.poly("pal", [P3(c - t * 2 - r * 0.225, MY), P3(c + t * 2 - r * 0.225, MY), P3(c + t * 2 + r * 0.225, MY), P3(c - t * 2 + r * 0.225, MY)], pal_uv("white"), UP); off += 0.9
    stat["zebras"] += 1; dstat["xings"] += 1; dstat["xings_signal"] += int(x["sig"]); dstat["xings_junction"] += int(x["junc"])
    if not x["sig"]: ZEB.append((p.copy(), r.copy(), hwid, -1, 0))
    if x["sig"]:                                                          # шаг 5.79: светофор перехода - одна группа; место перехода на дороге графа
        ci = sig_ctl(("x", len(SIGC)), 1); sc_ = x["s"] + 2.0; ZEB.append((p.copy(), r.copy(), hwid, ci, 0))
        for e_ in v["edges"]:
            if v["cum"][e_["i0"]] <= sc_ <= v["cum"][e_["i1"]]: e_["xs"].append((sc_ - v["cum"][e_["i0"]], ci)); break
    for sgn in (1, -1):                                                   # сторона sgn - правая для тех, кто едет по ходу линии (sgn = 1) или навстречу
        f = -t * sgn; c = p + r * sgn * (hwid + 0.7) - t * sgn * 2.7
        if not on_walk(c, 0.15): continue
        if not x["sig"]:
            post(c, 2.6, "steel", 0.08, 0.15); plate("decor", "cross", c + f * 0.06, f, 0.6, SWY + 2.6, SWY + 3.2); stat["signs"] += 1; continue
        post(c, 4.3, "grey", 0.16)
        box3("black", c - r * sgn * 0.14, r, 0.12, 0.36, SWY + 2.2, SWY + 2.94, bottom=True); hq_ = c - r * sgn * 0.212; SIG_P.append((float(hq_[0]), SWY + 2.25, float(hq_[1]), float(-r[0] * sgn), float(-r[1] * sgn), ci, 0)); stat["ped_heads"] += 1
        if v["one"] and sgn < 0: continue
        box3("black", c, f, 0.3, 0.44, SWY + 3.06, SWY + 4.3, bottom=True)
        for k, nm in enumerate(("l_grn_off", "l_yel_off", "l_red_off")): plate("decor", nm, c + f * 0.16, f, 0.36, SWY + 3.12 + k * 0.38, SWY + 3.48 + k * 0.38, back=None)
        hq_ = c + f * 0.172; SIG_V.append((float(hq_[0]), SWY + 3.12, float(hq_[1]), float(f[0]), float(f[1]), ci, 0))
        stat["lights"] += 1; ps = p - t * sgn * 3.4
        q0 = ps + r * sgn * (0.25 if not v["one"] else -hwid + 0.3); q1 = ps + r * sgn * (hwid - 0.3)
        dm.poly("pal", [P3(q0 - t * 0.15, MY), P3(q1 - t * 0.15, MY), P3(q1 + t * 0.15, MY), P3(q0 + t * 0.15, MY)][::sgn], pal_uv("white"), UP)

# остановка на 邹容路 напротив гостиницы: справа по ходу, в 46 м от перекрёстка
BUS = None
for v in veh:
    if v["id"] != 1413835647: continue
    p, t = at(v["line"], 46.0); r = right(t); c = p + r * (v["w"] / 2 + 2.3); BUS = c
    for s in (-1.9, 1.9): box3("dark", c + t * s + r * 0.55, t, 0.1, 0.1, SWY, SWY + 2.5)
    box3("dark", c + r * 0.05, t, 4.4, 1.6, SWY + 2.5, SWY + 2.58, bottom=True); box3("brown", c + r * 0.25, t, 2.4, 0.4, SWY + 0.42, SWY + 0.5, bottom=True)
    for s in (-1.0, 1.0): box3("dark", c + t * s + r * 0.25, t, 0.08, 0.34, SWY, SWY + 0.42)
    plate("decor_e", "bus", c + t * 1.2 + r * 0.56, -r, 1.3, SWY + 0.75, SWY + 2.05, back="dark"); box3("steel", c + t * (-0.65) + r * 0.6, t, 2.4, 0.04, SWY + 0.6, SWY + 2.2)
    sp = c - t * 3.2 - r * 1.5; post(sp, 2.6, "steel", 0.08, 0.15); plate("decor", "busstop", sp - t * 0.06, -t, 0.6, SWY + 2.6, SWY + 3.2)
    a = c - t * 2.1 + r * 0.62; b = c + t * 2.1 + r * 0.62; new_L.append((a[0], a[1], b[0], b[1])); stat["stops"] += 1; stat["signs"] += 1
    BUS_X = (c - r * 0.9, -t)                           # шаг 5.72: здесь выходят из автобуса из аэропорта (и садятся обратно); взгляд - к памятнику
    CLIP_RAIL = unary_union([CLIP_RAIL, Point(c - r * 1.8).buffer(4.5)])
BUSZ = Point(BUS).buffer(5.0) if BUS is not None else Point(1e6, 1e6).buffer(1)

# шаг 5.81: напротив «зебры» нет ни ограждения, ни фонаря, ни дерева - иначе с перехода не сойти на тротуар (так было у 65 концов переходов).
# Разрыв - полоса 5,2 м вдоль перехода: от оси своей проезжей части до тротуара за ней и, если улица из двух проезжих частей, до тротуара за второй.
def _zgap(p, r, h):
    res = []
    for sgn in (-1, 1):
        st = _zside(p, r, h, sgn)
        if st: res.append(LineString([p, p + r * sgn * (h + st[-1] + 2.5)]).buffer(2.6, cap_style="flat"))
    return res
ZGAP = unary_union([q for p, r, h, ci, grp in ZEB for q in _zgap(p, r, h)]); CLIP_RAIL = unary_union([CLIP_RAIL, ZGAP]); stat["zebra_gaps_m2"] = round(ZGAP.area)
# ограждения вдоль бортового камня (секции 3 м), фонари и деревья в лунках - в полосе у борта
SIDE_IN = SIDE.buffer(-0.22)
taken = [(x, z) for x, z in props] + [(x, z) for x, z, _ in circles]
def free(p, dist): return all(math.hypot(p[0] - q[0], p[1] - q[1]) > dist for q in taken)
for v in veh:
    if cls_rank(v["hw"]) < 3 or v["line"].length < 12.0 or not any(ina(p) for p in v["pts"]): continue
    hwid = v["w"] / 2
    for sgn in (-1, 1):
        ls = v["line"].offset_curve(sgn * (hwid + 0.55)).difference(CLIP_RAIL).intersection(SIDE_IN)
        for q in ([ls] if ls.geom_type == "LineString" else [x for x in getattr(ls, "geoms", []) if x.geom_type == "LineString"]):
            if q.length < 4.0: continue
            q = substring(q, 0.4, q.length - 0.4); c = list(q.coords); nsec = max(1, int(round(q.length / 3.0))); sec = q.length / nsec
            for k in range(nsec):
                a = q.interpolate(k * sec); b = q.interpolate((k + 1) * sec)
                nn = np.array([-(b.y - a.y), 0.0, b.x - a.x])            # две грани, каждая читается со своей стороны (надпись не зеркальная)
                dm.poly("rail", [(a.x, SWY, a.y), (b.x, SWY, b.y), (b.x, SWY + 1.05, b.y), (a.x, SWY + 1.05, a.y)], reg_uv("rail"), None)
                dm.poly("rail", [(b.x, SWY, b.y), (a.x, SWY, a.y), (a.x, SWY + 1.05, a.y), (b.x, SWY + 1.05, b.y)], reg_uv("rail"), None)
            for a, b in zip(c, c[1:]):
                if math.hypot(b[0] - a[0], b[1] - a[1]) > 0.3: new_L.append((a[0], a[1], b[0], b[1]))
            stat["rails_m"] += q.length
        ln = v["line"].offset_curve(sgn * (hwid + 1.05))
        for q in ([ln] if ln.geom_type == "LineString" else [x for x in getattr(ln, "geoms", []) if x.geom_type == "LineString"]):
            s = 5.0 if sgn > 0 else 13.0; k = 0
            while s < q.length - 3.0:
                p, t = at(q, s); pt = Point(p); k += 1; s += 8.0
                if CLIP_RAIL.contains(pt) or BUSZ.contains(pt) or not SIDE.contains(pt.buffer(0.75)) or not free(p, 3.5) or not ina(p): continue
                rr = right(t) * (1 if SIDE.contains(Point(p + right(t) * 1.2)) else -1)        # от дороги к домам
                if k % 4 == 1:                                            # фонарь: мачта 8 м, вынос к дороге, светящийся низ
                    post(p, 8.0, "steel", 0.16); m = p - rr * 0.9; box3("steel", m, rr, 1.8, 0.1, SWY + 7.9, SWY + 8.0, bottom=True)
                    hc = p - rr * 1.7; box3("grey", hc, rr, 0.8, 0.3, SWY + 7.8, SWY + 7.92)
                    dm.poly("pal_e", [P3(hc - rr * 0.36 - t * 0.12, SWY + 7.79), P3(hc + rr * 0.36 - t * 0.12, SWY + 7.79), P3(hc + rr * 0.36 + t * 0.12, SWY + 7.79), P3(hc - rr * 0.36 + t * 0.12, SWY + 7.79)], pal_uv("glow"), -UP)
                    stat["lamps"] += 1; taken.append((p[0], p[1]))
                elif k % 2 == 0 and ina(p, 0.0):                          # дерево: лунка 1,3 м в гранитной рамке
                    for (hs, col, yy) in ((0.65, "stone", SWY + 0.010), (0.5, "soil", SWY + 0.022)):
                        dm.poly("pal", [P3(p - t * hs - rr * hs, yy), P3(p + t * hs - rr * hs, yy), P3(p + t * hs + rr * hs, yy), P3(p - t * hs + rr * hs, yy)], pal_uv(col), UP)
                    new_T.append(("tree", float(p[0]), float(p[1]), (k * 1.7) % 6.28, 0.9 + 0.05 * (k % 5))); new_circ.append((float(p[0]), float(p[1]), 0.25))
                    stat["trees"] += 1; taken.append((p[0], p[1]))
    s = 9.0                                                               # люки и решётки на асфальте
    while s < v["line"].length - 6.0:
        p, t = at(v["line"], s); r = right(t)
        if not CLIP_MARK.contains(Point(p)) and ina(p):
            decal("manhole", p + r * 1.3, t, 0.8, 0.8, MY); stat["manholes"] += 1
            c = p + r * (hwid - 0.32)
            if not CLIP_MARK.contains(Point(c)): decal("grate", c, t, 0.7, 0.7, MY); stat["grates"] += 1
        s += 38.0

# ---------------------------------------------------------------- шаг 5.78: дворы, стоянки, скамейки, заборы, знаки, номера домов
# Ничего из этого в OSM нет (в рамке - ни одной стоянки и 12 номеров домов): места выбраны по правилу. Двор - свободное место между домами
# не уже 10 м; стоянка - прямоугольник не меньше 32 х 17 м рядом с дорогой, стоянок немного и они далеко друг от друга.
import hashlib
from shapely.prepared import prep
from shapely.ops import nearest_points
new_PK = []; new_P = []
def hsh(*a): return int(hashlib.md5(repr(a).encode()).hexdigest()[:8], 16)
def reg2_uv(name, u0=0.0, u1=1.0):
    a, b, c, e = REG2[name]; return [(a + (c - a) * u0, e), (a + (c - a) * u1, e), (a + (c - a) * u1, b), (a + (c - a) * u0, b)]
def face_ang(f): return math.atan2(f[0], f[1]) + BENCH_OFF            # угол строки T для скамейки, которая смотрит в сторону f
BENCH_OFF = math.pi / 2
def bench_at(c, f, bin_=False):
    f = np.array(f, float); f /= np.linalg.norm(f); rr = right(f)
    new_T.append(("bench", float(c[0]), float(c[1]), face_ang(f), 1.0)); new_L.append((float((c - rr * 0.9)[0]), float((c - rr * 0.9)[1]), float((c + rr * 0.9)[0]), float((c + rr * 0.9)[1])))
    taken.append((c[0], c[1])); dstat["benches"] += 1
    if bin_: b = c + rr * 1.6; new_T.append(("bin", float(b[0]), float(b[1]), 0.0, 1.0)); new_circ.append((float(b[0]), float(b[1]), 0.3)); dstat["bins"] += 1
def fence_run(ls, y0=0.0, gap_every=None, gap=3.5):
    """Забор по линии: секции 2,5 м высотой 1,6 м (картинка с прозрачностью, видна с обеих сторон), преграда - отрезки L."""
    if ls.length < 3.0: return
    s = 0.0; run = 0.0
    while s < ls.length - 1.2:
        e = min(ls.length, s + 2.5); a = np.array(ls.interpolate(s).coords[0]); b = np.array(ls.interpolate(e).coords[0]); L = np.linalg.norm(b - a)
        if L > 0.6:
            uu = min(1.0, L / 2.5)
            dm.poly("dress", [P3(a, y0), P3(b, y0), P3(b, y0 + 1.6), P3(a, y0 + 1.6)], reg2_uv("fence", 0.0, uu), None); dm.poly("dress", [P3(b, y0), P3(a, y0), P3(a, y0 + 1.6), P3(b, y0 + 1.6)], reg2_uv("fence", 0.0, uu), None)
            new_L.append((float(a[0]), float(a[1]), float(b[0]), float(b[1]))); dstat["fences_m"] += L
        s = e; run += 2.5
        if gap_every and run >= gap_every: s += gap; run = 0.0
def lines_of(gm): return [gm] if gm.geom_type == "LineString" else [q for q in getattr(gm, "geoms", []) if q.geom_type == "LineString"]
def lamp2(p, ax, y0):                                                  # фонарь стоянки: мачта 8 м и два светильника
    post(p, 8.0, "steel", 0.16, 0.2, y0); ax = np.array(ax, float); ax /= np.linalg.norm(ax); tt = right(ax)
    box3("steel", p, ax, 3.4, 0.1, y0 + 7.9, y0 + 8.0, bottom=True)
    for sg in (-1, 1):
        hc = p + ax * sg * 1.5; box3("grey", hc, ax, 0.8, 0.3, y0 + 7.8, y0 + 7.92)
        dm.poly("pal_e", [P3(hc - ax * 0.36 - tt * 0.12, y0 + 7.79), P3(hc + ax * 0.36 - tt * 0.12, y0 + 7.79), P3(hc + ax * 0.36 + tt * 0.12, y0 + 7.79), P3(hc - ax * 0.36 + tt * 0.12, y0 + 7.79)], pal_uv("glow"), -UP)
    stat["lamps"] += 1

# ---- свободная земля между домами
FREE = LAND0.difference(unary_union([BLOCK, LANE.buffer(0.6, quad_segs=1), OLDC, BRIDGES, Point(0.0, 0.0).buffer(60.0)])).intersection(sbox(BARRIER_X + 8, PLAY[1] + 8, PLAY[2] - 8, PLAY[3] - 8))
CORE = FREE.buffer(-5.0, quad_segs=2).buffer(4.0, quad_segs=2).simplify(0.4)
pieces = sorted([q for q in polys(CORE) if q.area >= 260.0], key=lambda q: -q.area)
ROADP = prep(ROAD); BUILDB = BUILD.buffer(3.0, quad_segs=1)
# ---- большие стоянки: до семи на прежний город и до четырёх на юг (шаг 5.83), не ближе 300 м друг к другу. Юг считается отдельно,
# иначе его большие пустыри отбирали бы места у стоянок прежних районов (предел общий).
LOTS = []; LOT_GEO = []; OLD_S = 480.0; OLD_W = -560.0; NEW_W = -1500.0      # шаг 5.85: запад (x < NEW_W) - четвёртый район со своим пределом
def _lot_pieces(z0_, z1_, x0_=None, x1_=None):
    c_ = FREE.intersection(sbox(OLD_W + 8 if x0_ is None else x0_, z0_, PLAY[2] - 8 if x1_ is None else x1_, z1_)).buffer(-5.0, quad_segs=2).buffer(4.0, quad_segs=2).simplify(0.4)
    return sorted([q for q in polys(c_) if q.area >= 260.0], key=lambda q: -q.area)
LOT_PASS = [(_lot_pieces(PLAY[1] + 8, min(PLAY[3], OLD_S) - 8), 7)] + ([(_lot_pieces(OLD_S - 8, PLAY[3] - 8), 4)] if PLAY[3] > OLD_S else []) \
           + ([(_lot_pieces(PLAY[1] + 8, PLAY[3] - 8, PLAY[0] + 8, OLD_W + 8), 5)] if PLAY[0] < OLD_W else []) \
           + ([(_lot_pieces(PLAY[1] + 8, PLAY[3] - 8, PLAY[0] + 8, NEW_W + 8), 5)] if PLAY[0] < NEW_W else []) \
           + ([(_lot_pieces(PLAY[1] + 8, PLAY[3] - 8, PLAY[0] + 8, -2442.0), 5)] if PLAY[0] < -2450.0 else []) \
           + ([(_lot_pieces(PLAY[1] + 8, PLAY[3] - 8, PLAY[0] + 8, -2792.0), 4)] if PLAY[0] < -2800.0 else [])
BAY_W, BAY_L, AISLE = 2.6, 5.3, 6.5; MODULE = 2 * BAY_L + AISLE
def lot_rect(c, e1, e2, W, D): return Polygon([tuple(c + e1 * a * W / 2 + e2 * b * D / 2) for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1))])
for pc, lot_cap, lot_base in [(pc_, cap_, k_) for k_, (pl_, cap_) in enumerate(LOT_PASS) for pc_ in pl_]:
    if sum(1 for q in LOTS if q[6] == lot_base) >= lot_cap: continue
    if pc.area < 900.0: continue
    inner = pc.buffer(-7.0)
    if inner.is_empty: continue
    pp = prep(pc); x0, z0, x1, z1 = inner.bounds; best = None
    for (W, D) in ((62.0, 2 * MODULE), (49.0, 2 * MODULE), (38.6, 2 * MODULE), (62.0, MODULE), (49.0, MODULE), (38.6, MODULE)):
        gx = x0
        while gx <= x1 and best is None:
            gz = z0
            while gz <= z1 and best is None:
                c = np.array([gx, gz]); gz += 5.0
                if not inner.contains(Point(c)): continue
                rp = nearest_points(ROAD, Point(c))[0]; dr = np.array([rp.x - c[0], rp.y - c[1]]); dist = np.linalg.norm(dr)
                if dist > 75.0 or dist < 1.0: continue
                for e1 in (dr / dist, right(dr / dist)):                # длинная сторона - к дороге или вдоль неё
                    e2 = right(e1); R_ = lot_rect(c, e1, e2, W, D)
                    if pp.contains(R_): best = (c, e1, e2, W, D, rp, lot_base); break
            gx += 5.0
        if best is not None: break
    if best is None or any(np.linalg.norm(best[0] - q[0]) < 300.0 for q in LOTS): continue
    LOTS.append(best); LOT_GEO.append(lot_rect(best[0], best[1], best[2], best[3] + 1.0, best[4] + 1.0))
LOTU = unary_union(LOT_GEO) if LOT_GEO else Polygon()
LOT_Y = 0.05
for li, (c, e1, e2, W, D, rp, _lb) in enumerate(LOTS):
    R_ = lot_rect(c, e1, e2, W, D); fill("road", R_, LOT_Y, 3.0); fill("curb", lot_rect(c, e1, e2, W + 0.8, D + 0.8).difference(R_), LOT_Y + 0.004, 1.2)
    ent = 1 if np.dot(np.array([rp.x, rp.y]) - c, e1) >= 0 else -1    # проезд между рядами - у того торца, что ближе к дороге; там же въезд
    if abs(np.dot(np.array([rp.x, rp.y]) - c, e2)) > abs(np.dot(np.array([rp.x, rp.y]) - c, e1)): ent = 1
    nb = int((W - AISLE) // BAY_W); a0 = -ent * W / 2                 # ряды начинаются от дальнего торца
    def L_(a, b): return c + e1 * a + e2 * b
    rows = []
    for m in range(int(round(D / MODULE))):
        b0 = -D / 2 + m * MODULE; rows += [(b0, b0 + BAY_L, 1), (b0 + BAY_L + AISLE, b0 + MODULE, -1)]
    for (b0, b1, look) in rows:
        for k in range(nb + 1): stripe("white", LineString([L_(a0 + ent * k * BAY_W, b0), L_(a0 + ent * k * BAY_W, b1)]), 0.12, LOT_Y + 0.012)
        for k in range(nb):
            dstat["bays"] += 1
            if hsh("car", li, round(b0), k) % 100 >= 66: continue
            pc_ = L_(a0 + ent * (k + 0.5) * BAY_W, (b0 + b1) / 2 + look * 0.25); dv = e2 * (look if hsh("dir", li, k, round(b0)) % 4 else -look)
            new_PK.append((float(pc_[0]), float(pc_[1]), math.atan2(dv[0], dv[1]))); dstat["cars"] += 1
            new_P.append([tuple(pc_ + e1 * sa * 0.95 + e2 * sb * 2.2) for sa, sb in ((-1, -1), (1, -1), (1, 1), (-1, 1))])
    for m in range(1, int(round(D / MODULE))): stripe("white", LineString([L_(a0, -D / 2 + m * MODULE), L_(a0 + ent * nb * BAY_W, -D / 2 + m * MODULE)]), 0.12, LOT_Y + 0.012)
    # въезд: асфальт от торца до дороги (тротуар не понижен), по сторонам - будка и шлагбаум, знак «P»
    em = L_(ent * W / 2, 0.0); rpt = np.array([rp.x, rp.y])
    if abs(np.dot(rpt - c, e2)) > abs(np.dot(rpt - c, e1)): sd = 1 if np.dot(rpt - c, e2) > 0 else -1; em = L_(ent * (W / 2 - AISLE / 2), sd * D / 2); out_ = e2 * sd; gate_ax = e1
    else: out_ = e1 * ent; gate_ax = e2
    drive = LineString([em - out_ * 0.5, rpt]).buffer(3.2, cap_style="flat").difference(unary_union([BLOCK, R_, LANE])).buffer(0)
    drive = unary_union([q for q in polys(drive) if q.distance(Point(em)) < 1.5])
    if not drive.is_empty: fill("road", drive, LOT_Y, 3.0)
    ring = lot_rect(c, e1, e2, W + 0.5, D + 0.5).exterior.difference(Point(em).buffer(4.2))
    for q in lines_of(ring): fence_run(q, 0.0)
    g0 = em + gate_ax * 3.6 + out_ * 0.6; g1 = em - gate_ax * 3.6 + out_ * 0.6
    box3("cream", g0 + gate_ax * 0.9, gate_ax, 1.6, 1.6, 0.0, 2.3); box3("dark", g0 + gate_ax * 0.9, gate_ax, 1.9, 1.9, 2.3, 2.42, bottom=True); new_circ.append((float((g0 + gate_ax * 0.9)[0]), float((g0 + gate_ax * 0.9)[1]), 1.0))
    dm.poly("pal", [P3(g0 + gate_ax * 0.4 + out_ * 0.81, 1.0), P3(g0 + gate_ax * 1.4 + out_ * 0.81, 1.0), P3(g0 + gate_ax * 1.4 + out_ * 0.81, 1.9), P3(g0 + gate_ax * 0.4 + out_ * 0.81, 1.9)], pal_uv("dark"), np.array([out_[0], 0.0, out_[1]]))
    post(g0, 1.1, "amber", 0.18, 0.2, 0.0); a_ = g0 - gate_ax * 0.1; b_ = g0 - gate_ax * 3.3
    for sg_ in (1, -1): dm.poly("dress", [P3(a_, 0.92), P3(b_, 0.92), P3(b_, 1.08), P3(a_, 1.08)][::sg_], reg2_uv("barrier", 0.0, 0.5), None)
    post(g1, 3.4, "steel", 0.1, 0.18, 0.0); plate("dress", "psign", g1 + out_ * 0.07, out_, 0.8, 2.5, 3.3); plate("dress", "ptext", g1 + out_ * 0.07, out_, 1.2, 2.05, 2.45); stat["signs"] += 1
    for q_ in (-W / 4, W / 4):
        for m in range(int(round(D / MODULE))): lamp2(L_(q_ - ent * AISLE / 2, -D / 2 + m * MODULE + BAY_L + 0.25), e1, LOT_Y)
    dstat["lots"] += 1
# ---- дворы: плитка, газон в каменном борту, деревья, кусты, скамейки; у части дворов - забор с проходами и табличка
YARDS = []; LANEB = LANE.buffer(2.0, quad_segs=1)
for pc in pieces:
    if pc.intersects(LOTU): pc = pc.difference(LOTU.buffer(4.0)).buffer(-3.0).buffer(3.0); pc = max(polys(pc), key=lambda q: q.area) if polys(pc) else None
    if pc is None or pc.area < 260.0 or pc.area > 9000.0: continue
    near = pc.exterior.intersection(BUILDB).length / max(pc.exterior.length, 1.0)
    if near < 0.3: continue                                           # не двор, а пустырь у берега или дороги
    YARDS.append(pc)
YARDU = unary_union(YARDS) if YARDS else Polygon()
for yi, pc in enumerate(YARDS):
    lawn = pc.buffer(-3.2, quad_segs=2).simplify(0.5); lawns = [q for q in polys(lawn) if q.area > 45.0]
    lawnu = unary_union(lawns) if lawns else Polygon(); fill("pave", pc.difference(lawnu.buffer(0.22)), 0.04, 2.4)
    dstat["yards"] += 1; dstat["yards_m2"] += pc.area
    for lw in lawns:
        fill("grass", lw, 0.08, 3.0); fill("curb", lw.buffer(0.22, quad_segs=1).difference(lw), 0.11, 1.2); dstat["lawns_m2"] += lw.area
        cen = np.array(lw.representative_point().coords[0]); inn = lw.buffer(-1.6); x0, z0, x1, z1 = lw.bounds; n = 0
        gx = x0 + 2.0 + (hsh("ox", yi) % 30) / 10.0
        while gx < x1 and n < 12:
            gz = z0 + 2.0 + (hsh("oz", yi, round(gx)) % 30) / 10.0
            while gz < z1 and n < 12:
                p = np.array([gx + (hsh("jx", yi, round(gx), round(gz)) % 20) / 10.0 - 1.0, gz + (hsh("jz", yi, round(gx), round(gz)) % 20) / 10.0 - 1.0]); gz += 7.0
                if not inn.contains(Point(p)): continue
                if hsh("kind", yi, n, round(gx)) % 4 == 3: new_T.append(("bush_" + "abcde"[hsh("b", yi, n) % 5], float(p[0]), float(p[1]), (hsh("a", yi, n) % 628) / 100.0, 0.55)); new_circ.append((float(p[0]), float(p[1]), 0.7)); dstat["bushes"] += 1
                else: new_T.append(("tree", float(p[0]), float(p[1]), (hsh("a", yi, n) % 628) / 100.0, 0.85 + 0.05 * (hsh("s", yi, n) % 6))); new_circ.append((float(p[0]), float(p[1]), 0.25)); dstat["yard_trees"] += 1
                n += 1; taken.append((p[0], p[1]))
            gx += 7.0
        ring = lw.buffer(1.1, quad_segs=2).exterior; s_ = 4.0 + hsh("bs", yi) % 8; nbn = 0
        while s_ < ring.length - 2.0 and nbn < 4:
            p = np.array(ring.interpolate(s_).coords[0]); q = np.array(nearest_points(lw, Point(p))[0].coords[0]); s_ += 21.0
            if np.linalg.norm(q - p) < 0.3 or not pc.contains(Point(p).buffer(1.0)): continue
            bench_at(p, q - p, bin_=(nbn == 0)); nbn += 1
    if hsh("fence", yi) % 100 < 42:                                   # забор - не у всех дворов: по открытым сторонам, с проходами
        openb = pc.exterior.difference(unary_union([BUILDB, LANEB]))
        for q in lines_of(openb):
            if q.length > 9.0: fence_run(substring(q, 1.5, q.length - 1.5), 0.0, gap_every=20.0)
        ep = np.array(pc.exterior.interpolate(hsh("sign", yi) % max(1, int(pc.exterior.length))).coords[0]); cc = np.array(pc.centroid.coords[0])
        if pc.buffer(-0.5).contains(Point(ep + (cc - ep) / np.linalg.norm(cc - ep) * 1.2)):
            sp = ep + (cc - ep) / np.linalg.norm(cc - ep) * 1.2; ff = (ep - cc) / np.linalg.norm(ep - cc); post(sp, 2.5, "steel", 0.08, 0.15, 0.0); plate("dress", "yard", sp + ff * 0.06, ff, 1.2, 2.1, 2.5); stat["signs"] += 1
# ---- скамейки на тротуарах (у стен, лицом к улице) и в проходах между домами; урна у каждой второй; знаки на небольших улицах
for v in veh:
    if v["sw"] <= 0 or v["line"].length < 40.0: continue
    hwid = v["w"] / 2
    for sgn in (-1, 1):
        s_ = 22.0 + (hsh("bn", v["id"], sgn) % 30); k = 0
        while s_ < v["line"].length - 10.0:
            p, t = at(v["line"], s_); r = right(t) * sgn; s_ += 64.0; k += 1
            c = p + r * (hwid + 0.2 + v["sw"] - 0.75)
            if ina(c, 0.0) and on_walk(c, 1.0) and free(c, 4.0) and not CLIP_RAIL.contains(Point(c)) and not BUSZ.contains(Point(c)): bench_at(c, -r, bin_=(k % 2 == 0))
            if cls_rank(v["hw"]) <= 2 and k % 2 == 1 and sgn == 1:
                c2 = p + t * 9.0 + right(t) * (hwid + 0.75)
                if ina(c2, 0.0) and on_walk(c2, 0.15) and free(c2, 3.0) and not CLIP_RAIL.contains(Point(c2)):
                    post(c2, 2.5, "steel", 0.08, 0.15); plate("decor", "limit" if (k // 2) % 2 else "nopark", c2 - t * 0.06, -t, 0.6, SWY + 2.5, SWY + 3.1); stat["signs"] += 1; dstat["road_signs"] += 1; taken.append((c2[0], c2[1]))
LANEP = prep(LANE)
for ln_, lw_ in lane_axes:
    s_ = 14.0 + hsh("lb", round(ln_.length, 1)) % 20
    while s_ < ln_.length - 8.0:
        p, t = at(ln_, s_); s_ += 58.0; sd = 1 if hsh("ls", round(p[0]), round(p[1])) % 2 else -1; c = p + right(t) * sd * (lw_ / 2 - 0.55)
        if ina(c, 0.0) and LANEP.contains(Point(c).buffer(0.5)) and free(c, 5.0): bench_at(c, -right(t) * sd)
# ---- номера домов: синяя табличка «N号» на стене, обращённой к ближайшей улице с названием; чётные - по одну сторону улицы, нечётные - по другую
NAMED = [v for v in veh if v["name"] and v["line"].length > 20.0]; used_no = set(); PLATE_AT = []
for bi, pg in enumerate(walls):
    if pg.is_empty or pg.geom_type != "Polygon" or pg.area < 90.0 or not ina(pg.centroid.coords[0], 0.0) or pg.intersects(LHP): continue
    cands = sorted(((v["line"].distance(pg), k) for k, v in enumerate(NAMED)))[:1]
    if not cands or cands[0][0] > 45.0: continue
    v = NAMED[cands[0][1]]; pb, pr = nearest_points(pg.exterior, v["line"]); co = list(pg.exterior.coords); bestk = None
    for k in range(len(co) - 1):
        dseg = LineString([co[k], co[k + 1]]).distance(pb)
        if LineString([co[k], co[k + 1]]).length >= 3.0 and (bestk is None or dseg < bestk[0]): bestk = (dseg, k)
    if bestk is None or bestk[0] > 2.0: continue
    a = np.array(co[bestk[1]]); b = np.array(co[bestk[1] + 1]); L = np.linalg.norm(b - a); e = (b - a) / L; u_ = min(L - 1.3, max(1.3, float(np.dot(np.array([pb.x, pb.y]) - a, e)))); m = a + e * u_
    f = right(e); f = f if not pg.contains(Point(m + f * 0.4)) else -f
    if pg.contains(Point(m + f * 0.4)) or BUILD.contains(Point(m + f * 0.6)): continue
    sv = v["line"].project(pr); pv, tv = at(v["line"], sv); side = 1 if np.dot(m - pv, right(tv)) > 0 else 0
    no = 2 * int(sv / 14.0) + 1 + side
    while (v["name"], no) in used_no: no += 2
    used_no.add((v["name"], no)); chars = ["d" + ch for ch in str(no)] + ["hao"]; cw = 0.19; tot = sum(0.3 if ch == "hao" else cw for ch in chars) + 0.08; rr_ = np.array([f[1], -f[0]]); x_ = -tot / 2
    mm = m + f * 0.07; y0, y1 = 2.3, 2.6
    def q4(xa, xb, reg): pa = mm + rr_ * xa; pb_ = mm + rr_ * xb; dm.poly("dress", [P3(pa, y0), P3(pb_, y0), P3(pb_, y1), P3(pa, y1)], reg2_uv(reg), np.array([f[0], 0.0, f[1]]))
    q4(x_, x_ + 0.04, "blue"); x_ += 0.04
    for ch in chars: wch = 0.3 if ch == "hao" else cw; q4(x_, x_ + wch, ch); x_ += wch
    q4(x_, x_ + 0.04, "blue"); dstat["plates"] += 1; PLATE_AT.append((round(float(mm[0]), 1), round(float(mm[1]), 1), round(float(f[0]), 2), round(float(f[1]), 2), no, v["name"]))
if LH is not None:                                                    # модели монастыря: деревья, скамейки, бамбук
    for k, x, z, fx, fz, sc in lh_props:
        if k == "bench": new_T.append(("bench", x, z, face_ang((fx, fz)), sc))
        else: new_T.append(({"bamboo": "bamboo_bush"}.get(k, k), x, z, (hsh("lh", round(x), round(z)) % 628) / 100.0, sc))
for k in dstat: dstat[k] = round(dstat[k]) if isinstance(dstat[k], float) else dstat[k]

# ---------------------------------------------------------------- дорожки прохожих по тротуарам улицы 5 (邹容路 к востоку и 八一路)
new_W = []
if LH is not None: new_W += [(LH["c"][0] + a, LH["c"][1] + b, LH["c"][0] + c, LH["c"][1] + e, l, r) for a, b, c, e, l, r in LH["paths"]]
OBST = unary_union([Point(x, z).buffer(r + 0.22) for x, z, r in new_circ + circles] + [LineString([(a, b), (c, e)]).buffer(0.3) for a, b, c, e in new_L] + [BUILD.buffer(0.25)])
for ln_, lw_ in sorted(lane_axes, key=lambda q: -q[0].length):                # шаг 5.78: прохожие ходят и по проходам между домами (прямые куски от 18 м)
    if dstat["lane_paths"] >= 260: break
    c = list(ln_.coords)
    for a0, b0 in zip(c, c[1:]):
        a0 = np.array(a0); b0 = np.array(b0); L = np.linalg.norm(b0 - a0)
        if L < 18.0: continue
        a = a0 + (b0 - a0) / L * 1.0; b = b0 - (b0 - a0) / L * 1.0; cor = LineString([a, b]).buffer(0.62, cap_style="flat")
        if ina(a, -6.0) and ina(b, -6.0) and LANEP.contains(cor) and not cor.intersects(OBST): new_W.append((a[0], a[1], b[0], b[1], 0.6, 0.6)); dstat["lane_paths"] += 1
for v in veh:
    big_ = v["id"] in (1413835647, 59146676, 589450447, 59146720) or cls_rank(v["hw"]) >= 3               # шаг 5.73: тротуары всех больших улиц
    if not big_ and (cls_rank(v["hw"]) < 1 or v["sw"] < 1.6): continue                                    # шаг 5.80: и остальных улиц с тротуаром - по его середине
    for sgn in (-1, 1):
        ls = v["line"].offset_curve(sgn * (v["w"] / 2 + 0.2 + (2.75 if big_ else min(2.75, v["sw"] / 2)))).difference(unary_union([Point(j["J"]).buffer(j["r"] + 3.0) for j in JUNC]))
        for q in ([ls] if ls.geom_type == "LineString" else [x for x in getattr(ls, "geoms", []) if x.geom_type == "LineString"]):
            c = list(q.coords)
            for a0, b0 in zip(c, c[1:]):                                  # отрезок оси режется на куски по ~10 м; годные соседние куски склеиваются
                a0 = np.array(a0); b0 = np.array(b0); L = np.linalg.norm(b0 - a0); nk = max(1, int(round(L / 5.0))); run = None
                for k in range(nk + 1):
                    ok = False
                    if k < nk:
                        a = a0 + (b0 - a0) * (k / nk); b = a0 + (b0 - a0) * ((k + 1) / nk); cor = LineString([a, b]).buffer(0.62, cap_style="flat")
                        ok = ina(a, -6.0) and ina(b, -6.0) and SIDE.contains(cor) and not cor.intersects(OBST) and not BUSZ.intersects(cor)
                    if ok and run is None: run = k
                    if not ok and run is not None:
                        a = a0 + (b0 - a0) * (run / nk); b = a0 + (b0 - a0) * (k / nk); run = None
                        if np.linalg.norm(b - a) > 8.0: new_W.append((a[0], a[1], b[0], b[1], 0.6, 0.6))

# ---------------------------------------------------------------- шаг 5.72: точки «в аэропорт» (строка X x z взгляд_x взгляд_z)
# Первая - остановка на 邹容路 (туда же привозит автобус из аэропорта), вторая - столб остановки «机场大巴» на краю площади у памятника.
EXITS = []
if BUS is not None:
    q0, look = BUS_X; EXITS.append((float(q0[0]), float(q0[1]), float(q0[0] + look[0] * 10), float(q0[1] + look[1] * 10)))
best = None
for k in range(72):
    for rad in (17.0, 19.0, 21.0, 23.0):
        aa = k * math.pi / 36; q = np.array([rad * math.cos(aa), rad * math.sin(aa)])
        if OBST.distance(Point(q)) < 1.6 or q[1] < 4.0: continue
        sc = abs(q[0] - 14.0) + abs(q[1] - 17.0)
        if best is None or sc < best[0]: best = (sc, q)
if best is not None:
    q = best[1]; d0 = -q / np.linalg.norm(q); tt = right(d0)
    post(q, 2.9, "steel", 0.09, 0.16, y0=0.0); plate("decor", "busstop", q + d0 * 0.07, d0, 0.66, 2.9, 3.56)
    plate("decor_e", "bus", q + d0 * 0.07, d0, 0.9, 1.1, 2.0, back="dark")
    stat["signs"] += 1
    q2 = q + d0 * 1.3; EXITS.append((float(q2[0]), float(q2[1]), 0.0, 0.0))

# ---------------------------------------------------------------- шаг 5.74: суша, вода, набережные, мосты, дальние берега
# Берега - из OSM (отношения 9087399 Янцзы и 12982622 Цзялин). Суша - рамка минус вода; от кромки берега к воде идёт откос 10 м;
# вдоль кромки полуострова - каменный парапет (преграда). Прежняя земля-квадрат и плоская река шага 5.73 убираются.
from shapely.geometry import box as sbox
import cq_bridge
FRAME = sbox(PLAY[0], -1750.0, 1850.0, 2000.0); LAND = FRAME.difference(WATER).buffer(0)
def water_tex(path, n=256, a=(38.0, 70.0, 68.0), b=(74.0, 104.0, 96.0), seed=73):
    """Вода Цзялин: зеленовато-серая, с мелкой рябью; плитка без швов (сумма синусов с целым числом периодов)."""
    from PIL import Image
    rng = np.random.default_rng(seed); yy, xx = np.mgrid[0:n, 0:n] / n * 2.0 * math.pi; v = np.zeros((n, n))
    for _ in range(26):
        kx = int(rng.integers(-5, 6)); ky = int(rng.integers(3, 22)); v += np.sin(kx * xx + ky * yy + rng.uniform(0, 6.28)) / (1.0 + 0.12 * ky)
    v = (v - v.min()) / (v.max() - v.min()); v = v[..., None]
    c = np.array(a) * (1 - v) + np.array(b) * v; c += (v > 0.88) * 16.0
    Image.fromarray(np.clip(c, 0, 255).astype(np.uint8)).save(path, quality=80)
water_tex(os.path.join(MODELS, "cq_water.jpg"))
for f in os.listdir(MODELS):
    if f.startswith("cq_s7_") or f.startswith("cq_s8_"): os.remove(os.path.join(MODELS, f))
MATS8 = MATS; MATS8.update({"pave2": ("cq_pave2.jpg", 0), "clad": ("cq_clad.jpg", 0), "glass_a": ("cq_glass_a.jpg", 0), "glass_b": ("cq_glass_b.jpg", 0), "glass_c": ("cq_glass_c.jpg", 0), "glass_d": ("cq_glass_d.jpg", 0)})
lm = Mesh(); river_m2 = WATER.area
# Вода двух цветов, как у стрелки 朝天门 в жизни: Цзялин зеленоватая, Янцзы жёлто-бурая; граница цветов - от стрелки на северо-восток
# (под сушей её не видно: ломаная идёт по полуострову). Где именно проходит граница на воде - оценка.
from shapely.ops import split as sh_split
tipc = max((c_ for c_ in max(polys(LAND), key=lambda q: q.contains(Point(0.0, 0.0))).exterior.coords if c_[0] > 900.0), key=lambda c_: c_[0] * 0.34 - c_[1] * 0.94)      # самая дальняя точка мыса
cut_ = LineString([(PLAY[0] - 100.0, 373.33), (300.0, -100.0), (900.0, -600.0), (tipc[0] - 20.0, tipc[1] + 50.0), tipc, (tipc[0] + 900.0, tipc[1] - 700.0)])
water_tex(os.path.join(MODELS, "cq_water2.jpg"), a=(76.0, 70.0, 52.0), b=(112.0, 102.0, 76.0), seed=74); MATS["water2"] = ("cq_water2.jpg", 0)
for part_ in sh_split(FRAME, cut_).geoms:
    mat_ = "water" if part_.centroid.y < -300.0 else "water2"
    for t_ in shapely.constrained_delaunay_triangles(part_).geoms:
        c_ = list(t_.exterior.coords)[:3]
        if t_.area > 1e-3: lm.poly(mat_, [P3(v_, WY) for v_ in c_], [(v_[0] / 24.0, v_[1] / 24.0) for v_ in c_], UP)
for q_ in polys(LAND):                                              # земля: та же плитка и тот же шаг, что у прежнего квадрата
    for t_ in shapely.constrained_delaunay_triangles(q_).geoms:
        c_ = list(t_.exterior.coords)[:3]
        if t_.area > 1e-3: lm.poly("pave2", [P3(v_, 0.0) for v_ in c_], [(v_[0] / 4.8, v_[1] / 4.8) for v_ in c_], UP)
SLOPE = LAND.buffer(10.0, quad_segs=2).difference(LAND).intersection(FRAME).buffer(0); lb_ = LAND.boundary; slope_tris = 0
for q_ in polys(SLOPE):                                             # откос: вершины на кромке берега - на уровне улиц, остальные - у воды
    for t_ in shapely.constrained_delaunay_triangles(q_).geoms:
        c_ = list(t_.exterior.coords)[:3]
        if t_.area < 1e-3: continue
        ys_ = [0.0 if lb_.distance(Point(v_)) < 0.05 else WY - 0.3 for v_ in c_]
        if max(ys_) < -1.0: continue                                # целиком у воды - не нужен
        lm.poly("curb", [P3(v_, y_) for v_, y_ in zip(c_, ys_)], [(v_[0] / 3.0, (v_[1] + y_) / 3.0) for v_, y_ in zip(c_, ys_)], UP); slope_tris += 1
# ---- мосты (ось - середина между двумя проезжими частями OSM)
BR = {"q": dict(name="千厮门大桥", ways=(345984427, 804790928), A=(297.5, -585.5), B=(-16.5, -1383.5), towers=[(0.56, 120.0)]),
      "d": dict(name="东水门大桥", ways=(804790926, 533423644), A=(1005.0, -163.0), B=(1736.0, 58.0), towers=[(35.0, 105.0), (-35.0, 105.0)])}
bridge_info = {}; DECKS = []; bm_ = Mesh()
for key, bd in BR.items():
    ax = LineString([bd["A"], bd["B"]]); iw = ax.intersection(WATER); iw = max(getattr(iw, "geoms", [iw]), key=lambda q: q.length)
    wa = ax.project(Point(iw.coords[0])); wb = ax.project(Point(iw.coords[-1])); wa, wb = min(wa, wb), max(wa, wb)
    tw = [((wa + f * (wb - wa)) if 0 < f < 1 else (wa + f if f > 0 else wb + f), h) for f, h in bd["towers"]]       # доля ширины реки или метры от берега
    bi = cq_bridge.build(bm_, bd["A"], bd["B"], wa - 10.0, wb + 40.0, tw, (wa, wb), WY); bi["name"] = bd["name"]; bridge_info[key] = bi
    DECKS.append(substring(ax, wa - 10.0, wb + 40.0).buffer(cq_bridge.HALF, cap_style="flat"))
    for x0, z0, x1, z1 in bi["rails"]: new_L.append((x0, z0, x1, z1))
    for x0, z0, x1, z1 in bi["walk"]: new_W.append((x0, z0, x1, z1, 0.6, 0.6))
    lines.append(f"N {ax.interpolate((wa + wb) / 2).x:.1f} {ax.interpolate((wa + wb) / 2).y:.1f} {bd['name']}")
    _bt = (np.array(bd["B"]) - np.array(bd["A"])) / ax.length                         # шаг 5.83: ось и дальний конец полотна - для проверки в игре
    lines.append("BE %.2f %.2f %.5f %.5f %.2f %.2f" % (bd["A"][0], bd["A"][1], _bt[0], _bt[1], wb + 40.0, cq_bridge.HALF))
DECK = unary_union(DECKS)
# ---- шаг 5.84: мосты «только вид» (黄花园大桥 через Цзялин, 重庆长江大桥 через Янцзы). Ось и ширина - OSM (см. make_osm8.py); балочный мост:
# полотно на уровне улиц, опоры в воде через 90 м, ограждение и фонари - оценка. Входа нет: парапет набережной у моста не разрывается.
import cq_cable
vbridge_info = []
for vb_ in d.get("vbridges", []):
    A_ = np.array(vb_["A"], float); B_ = np.array(vb_["B"], float); L_ = float(np.linalg.norm(B_ - A_)); u_ = (B_ - A_) / L_; n_ = np.array([-u_[1], u_[0]])
    if not FRAME.contains(Point(A_)) and not FRAME.contains(Point(B_)): continue   # шаг 5.88: мосты удалённого запада не строятся
    A_ = A_ + n_ * vb_.get("off", 0.0); B_ = B_ + n_ * vb_.get("off", 0.0); hf_ = float(vb_["half"])
    ax_ = LineString([tuple(A_), tuple(B_)]); iw_ = ax_.intersection(WATER); ss_ = [ax_.project(Point(c_)) for g_ in getattr(iw_, "geoms", [iw_]) for c_ in g_.coords]
    wa_, wb_ = min(ss_), max(ss_); s0_ = wa_ + 0.6; s1_ = min(L_, wb_ + 60.0)
    U3 = np.array([u_[0], 0.0, u_[1]]); N3 = np.array([n_[0], 0.0, n_[1]])
    def at_(s, o=0.0, y=0.0): q_ = A_ + u_ * s + n_ * o; return (q_[0], y, q_[1])
    sm_ = (s0_ + s1_) / 2; hl_ = (s1_ - s0_) / 2
    cq_cable.obox(bm_, "stone", at_(sm_, 0.0, -0.9), U3, UP, N3, hl_, 1.1, hf_)                          # плита полотна, верх на высоте тротуара
    cq_cable.obox(bm_, "dark", at_(sm_, 0.0, 0.215), U3, UP, N3, hl_, 0.02, hf_ - 3.0, skip="-y")           # асфальт
    cq_cable.obox(bm_, "grey", at_(sm_, 0.0, 0.6), U3, UP, N3, hl_, 0.4, 0.3, skip="-y")                    # разделитель
    for sg_ in (1.0, -1.0):
        cq_cable.obox(bm_, "cream", at_(sm_, sg_ * (hf_ - 0.2), 0.75), U3, UP, N3, hl_, 0.55, 0.2, skip="-y")      # парапет
        cq_cable.obox(bm_, "steel", at_(sm_, sg_ * (hf_ - 0.2), 1.42), U3, UP, N3, hl_, 0.05, 0.08)              # поручень
        for s_ in np.arange(s0_ + 20.0, s1_ - 5.0, 45.0):                                                       # фонари
            cq_cable.obox(bm_, "steel", at_(s_, sg_ * (hf_ - 0.6), 4.7), U3, UP, N3, 0.09, 4.5, 0.09, skip="-y")
            cq_cable.obox(bm_, "steel", at_(s_, sg_ * (hf_ - 1.6), 9.1), U3, UP, N3, 0.07, 0.07, 1.1)
            cq_cable.obox(bm_, "glow", at_(s_, sg_ * (hf_ - 2.5), 9.0), U3, UP, N3, 0.3, 0.06, 0.45)
    np_ = max(1, int(round((wb_ - wa_) / 90.0))); piers_ = [wa_ + (wb_ - wa_) * (k_ + 0.5) / np_ for k_ in range(np_)]
    for s_ in piers_:
        cq_cable.obox(bm_, "grey", at_(s_, 0.0, (WY - 0.5 - 3.8) / 2), U3, UP, N3, 2.4, (-3.8 - (WY - 0.5)) / 2, hf_ * 0.7, skip="+y-y")     # опора
        cq_cable.obox(bm_, "stone", at_(s_, 0.0, -2.9), U3, UP, N3, 16.0, 0.9, hf_ * 0.85, skip="+y")                                          # утолщение балки над опорой
    lines.append("VB %.2f %.2f %.5f %.5f %.2f %.2f %.2f" % (A_[0], A_[1], u_[0], u_[1], wa_, s1_, hf_))
    lines.append(f"N {at_((wa_ + wb_) / 2)[0]:.1f} {at_((wa_ + wb_) / 2)[2]:.1f} {vb_['name']}")
    vbridge_info.append(dict(name=vb_["name"], water=[round(wa_, 1), round(wb_, 1)], deck=[round(s0_, 1), round(s1_, 1)], half=hf_, piers=len(piers_)))
D_ROAD = unary_union([substring(LineString([bd["A"], bd["B"]]), bridge_info[k]["deck"][0], bridge_info[k]["deck"][1]).buffer(cq_bridge.MED + cq_bridge.ROADW, cap_style="flat") for k, bd in BR.items()])
FL_ROAD = unary_union([ROAD, D_ROAD]); FL_UP = unary_union([RAISED, DECK.difference(D_ROAD)])          # высота пола на мостах: асфальт и тротуары
write_ssm(os.path.join(MODELS, "cq_s8_land.ssm"), lm, MATS8); write_ssm(os.path.join(MODELS, "cq_s8_bridges.ssm"), bm_, MATS8)
lines.append("M cq_s8_land 0 0"); lines.append("M cq_s8_bridges 0 0")

# ---- шаг 5.75: канатная дорога 长江索道. Оси двух путей и контуры станций - OSM; высота причалов (38 м), провис (12 м) - оценка.
import cq_cable
from shapely.ops import nearest_points
ways_ = {e["id"]: e for e in d["elements"] if e["type"] == "way"}
ca_ = [np.array([nodes[n] for n in ways_[w_]["nodes"]]) for w_ in (129498052, 1499802147)]
CA, CB = (ca_[0][0] + ca_[1][0]) / 2, (ca_[0][-1] + ca_[1][-1]) / 2; C_OFF = float(np.linalg.norm(ca_[0][0] - ca_[1][0])) / 2; C_YA, C_YB, C_SAG = 38.0, 38.0, 12.0
c_ax = LineString([CA, CB]); st_a = Polygon([nodes[n] for n in ways_[584370214]["nodes"]]).buffer(0); st_b = Polygon([nodes[n] for n in ways_[584370215]["nodes"]]).buffer(0)
c_s0 = c_ax.intersection(st_a).length + 5.2; c_s1 = c_ax.length - c_ax.intersection(st_b).length - 5.2
cm_ = Mesh(); cable_info = cq_cable.line(cm_, CA, CB, C_YA, C_YB, C_SAG, c_s0, c_s1, C_OFF)
rb_ = list(st_b.minimum_rotated_rectangle.exterior.coords)[:4]; rc_ = np.mean(np.array(rb_), axis=0); e1_ = np.array(rb_[1]) - np.array(rb_[0]); e2_ = np.array(rb_[2]) - np.array(rb_[1])
cq_cable.obox(cm_, "cream", (rc_[0], (C_YB + 8.0) / 2, rc_[1]), (e1_[0] / np.linalg.norm(e1_), 0, e1_[1] / np.linalg.norm(e1_)), (0, 1, 0), (e2_[0] / np.linalg.norm(e2_), 0, e2_[1] / np.linalg.norm(e2_)),
               np.linalg.norm(e1_) / 2, (C_YB + 8.0) / 2, np.linalg.norm(e2_) / 2, skip="-y")              # станция 上新街 на южном берегу: простой объём по контуру OSM
cq_cable.obox(cm_, "red", (rc_[0], C_YB + 8.4, rc_[1]), (e1_[0] / np.linalg.norm(e1_), 0, e1_[1] / np.linalg.norm(e1_)), (0, 1, 0), (e2_[0] / np.linalg.norm(e2_), 0, e2_[1] / np.linalg.norm(e2_)),
               np.linalg.norm(e1_) / 2 + 0.6, 0.4, np.linalg.norm(e2_) / 2 + 0.6)
# вход для игрока: ближайшая к станции точка тротуара; там красная стойка с белой шапкой
pa_, pb_ = nearest_points(SIDE, st_a); dv_ = np.array([pa_.x - pb_.x, pa_.y - pb_.y]); dn_ = float(np.linalg.norm(dv_))
if dn_ > 30.0 or dn_ < 1e-6: fa_ = np.array(HFP["suodao"]["to_street"], float); fa_ /= np.linalg.norm(fa_); pb_ = st_a.exterior.interpolate(st_a.exterior.project(Point(st_a.centroid.x + fa_[0] * 60, st_a.centroid.y + fa_[1] * 60))); dv_ = fa_ * 3.0; pa_ = Point(pb_.x + dv_[0], pb_.y + dv_[1]); dn_ = 3.0
C_IN = np.array([pa_.x, pa_.y]) + dv_ / dn_ * 1.6
if not SIDE.contains(Point(C_IN)) or BUILD.distance(Point(C_IN)) < 0.8: C_IN = np.array([pa_.x, pa_.y]) + dv_ / dn_ * 0.4
cpost_ = C_IN - dv_ / dn_ * 1.2 + np.array([-dv_[1], dv_[0]]) / dn_ * 1.4
cq_cable.obox(cm_, "red", (cpost_[0], 1.5, cpost_[1]), (1, 0, 0), (0, 1, 0), (0, 0, 1), 0.13, 1.5, 0.13, skip="-y"); cq_cable.obox(cm_, "white", (cpost_[0], 3.2, cpost_[1]), (1, 0, 0), (0, 1, 0), (0, 0, 1), 0.45, 0.22, 0.45)
write_ssm(os.path.join(MODELS, "cq_s9_cable.ssm"), cm_, MATS8); lines.append("M cq_s9_cable 0 0"); cabm_ = cq_cable.cabin(Mesh()); write_ssm(os.path.join(MODELS, "cq_cabin.ssm"), cabm_, MATS8)
da_, db_ = cable_info["dock_a"], cable_info["dock_b"]
K_LINE = "K %.2f %.2f %.1f %.2f %.2f %.1f %.1f %.2f %.2f %.2f %.2f" % (da_[0], da_[1], C_YA, db_[0], db_[1], C_YB, C_SAG, C_OFF, cq_cable.FLOOR, C_IN[0], C_IN[1])
cable_info.update(ya=C_YA, yb=C_YB, sag=C_SAG, off=round(C_OFF, 2), entrance=[round(float(C_IN[0]), 1), round(float(C_IN[1]), 1)], tris=cm_.tris(), cabin_tris=cabm_.tris(), entrance_to_station_m=round(dn_, 1))
C_COR = c_ax.buffer(C_OFF + 8.0)
# ---- парапет по кромке полуострова (суша, на которой стоит памятник) внутри площадки; у мостов - разрыв
MAINL = max(polys(LAND), key=lambda q: q.contains(Point(0.0, 0.0)))
bl = MAINL.exterior.simplify(0.8).intersection(sbox(PLAY[0] - 40, PLAY[1] - 40, PLAY[2] + 40, PLAY[3] + 40)).difference(DECK.buffer(0.05)); bank_m = 0.0
for q in ([bl] if bl.geom_type == "LineString" else [x for x in getattr(bl, "geoms", []) if x.geom_type == "LineString"]):
    c = list(q.coords)
    for a, b in zip(c, c[1:]):
        a = np.array(a); b = np.array(b); L = float(np.linalg.norm(b - a))
        if L < 0.3: continue
        t = (b - a) / L; nn = np.array([-t[1], t[0]]) * 0.25; bank_m += L
        for sg in (1.0, -1.0):
            dm.poly("curb", [P3(a + nn * sg, 0.0), P3(b + nn * sg, 0.0), P3(b + nn * sg, 1.1), P3(a + nn * sg, 1.1)] if sg > 0 else [P3(b + nn * sg, 0.0), P3(a + nn * sg, 0.0), P3(a + nn * sg, 1.1), P3(b + nn * sg, 1.1)],
                    [(0.0, 0.0), (L / 1.2, 0.0), (L / 1.2, 0.9), (0.0, 0.9)], np.array([nn[0] * sg, 0.0, nn[1] * sg]))
        dm.poly("curb", [P3(a - nn, 1.1), P3(b - nn, 1.1), P3(b + nn, 1.1), P3(a + nn, 1.1)], [(0.0, 0.0), (L / 1.2, 0.0), (L / 1.2, 0.4), (0.0, 0.4)], UP)
        new_L.append((float(a[0]), float(a[1]), float(b[0]), float(b[1])))
# ---- шаг 5.88: сплошной барьер в 70 м от западного края карты.
# Линия идёт по суше от воды до воды; дороги и тропинки заканчиваются у неё.
barrier_parts = []
for q in lines_of(BARRIER_LINE.intersection(MAINL.buffer(0.4))):
    if q.length >= 1.0:
        fence_run(q, 0.0)
        barrier_parts.append(q)
print("BARRIER", BARRIER_X, "segments", len(barrier_parts), "length", round(sum(q.length for q in barrier_parts), 1), flush=True)
# ---- дальние берега: дома одной лёгкой моделью (контур и высота - OSM; где высоты нет - оценка по площади)
fm = Mesh(); far_n = 0; far_est = 0
for fb in d.get("far", []):
    pg = Polygon(fb["p"]).buffer(0)
    if pg.geom_type != "Polygon" or WATER.intersection(pg).area > 0.3 * pg.area: continue
    if not FRAME.contains(pg.centroid): continue                                # шаг 5.88: силуэты удалённого запада не нужны
    # В прежней рамке и на главном острове стоят настоящие здания; дальние
    # силуэты на том берегу сохраняются (при расширении PLAY их не удаляем).
    if sbox(PLAY_BASE[0], -1094.0, 1226.0, PLAY_BASE[3]).contains(pg.centroid) or ACTIVE_POLY.contains(pg.centroid) or C_COR.intersects(pg): continue
    h = fb["h"]
    if not h or h < 6.0: h = 18.0 + (fb["id"] % 7) * 14.0 + min(60.0, pg.area / 60.0); far_est += 1
    pp = list(sh_orient(pg, 1.0).exterior.coords)[:-1]; mat = ["glass_a", "glass_b", "glass_c", "glass_d", "clad"][fb["id"] % 5]; s_ = 0.0
    for a, b in zip(pp, pp[1:] + pp[:1]):
        L = math.hypot(b[0] - a[0], b[1] - a[1])
        if L < 0.5: continue
        fm.poly(mat, [P3(a, 0.0), P3(b, 0.0), P3(b, h), P3(a, h)], [(s_ / 6.0, 0.0), ((s_ + L) / 6.0, 0.0), ((s_ + L) / 6.0, h / 6.4), (s_ / 6.0, h / 6.4)], np.array([(b[1] - a[1]) / L, 0.0, -(b[0] - a[0]) / L])); s_ += L
    for t_ in shapely.constrained_delaunay_triangles(pg).geoms:
        c_ = list(t_.exterior.coords)[:3]; fm.poly("pal", [P3(v_, h) for v_ in c_], pal_uv("roof", 3), UP)
    far_n += 1
if far_n: write_ssm(os.path.join(MODELS, "cq_s8_far.ssm"), fm, MATS8); lines.append("M cq_s8_far 0 0")

# ---------------------------------------------------------------- высота пола по клеткам 0,5 м: 0 - как раньше, иначе сантиметры
from PIL import Image, ImageDraw
CELL = 0.5; bx0, bz0, bx1, bz1 = FL_ROAD.union(FL_UP).bounds; bx0 = math.floor(bx0) - 1; bz0 = math.floor(bz0) - 1
GW = int(math.ceil((bx1 - bx0) / CELL)) + 2; GH = int(math.ceil((bz1 - bz0) / CELL)) + 2
def raster(geom, val, im):
    dr = ImageDraw.Draw(im)
    for q in sorted(polys(geom), key=lambda q: -q.area):
        dr.polygon([((x - bx0) / CELL - 0.5, (z - bz0) / CELL - 0.5) for x, z in q.exterior.coords], fill=val)
        for h in q.interiors: dr.polygon([((x - bx0) / CELL - 0.5, (z - bz0) / CELL - 0.5) for x, z in h.coords], fill=0)
r_road = Image.new("L", (GW, GH), 0); raster(FL_ROAD, 1, r_road); r_up = Image.new("L", (GW, GH), 0); raster(FL_UP, 1, r_up); r_m = Image.new("L", (GW, GH), 0); raster(MOUTH, 1, r_m)
fl = np.where(np.array(r_up) > 0, int(round(SWY * 100)), np.where((np.array(r_road) > 0) & (np.array(r_m) == 0), int(round(RY * 100)), 0)).astype(np.uint8)
if LH is not None:                                                    # шаги 5.77-5.78: двор монастыря и площадь перед воротами (9 см), площадка зала (1,8 м) и ступени к ней
    for pq, cmv in LH["floor"]:
        r_t = Image.new("L", (GW, GH), 0); raster(Polygon([(LH["c"][0] + x, LH["c"][1] + z) for x, z in pq]), 1, r_t); fl = np.where(np.array(r_t) > 0, cmv, fl).astype(np.uint8)
    rp_ = LH["ramp"]; ox_, oz_ = LH["c"][0] + rp_["o"][0], LH["c"][1] + rp_["o"][1]                  # лестница зала: высота считается в центре каждой клетки (полосы по 0,5 м закрашивались бы неровно)
    i0_, j0_ = int((ox_ - 40.0 - bx0) / CELL), int((oz_ - 40.0 - bz0) / CELL); jj_, ii_ = np.mgrid[j0_:j0_ + 160, i0_:i0_ + 160]
    X_ = bx0 + (ii_ + 0.5) * CELL - ox_; Z_ = bz0 + (jj_ + 0.5) * CELL - oz_; S_ = X_ * rp_["u"][0] + Z_ * rp_["u"][1]; T_ = X_ * rp_["v"][0] + Z_ * rp_["v"][1]
    hv_ = np.clip(rp_["h0"] + (rp_["h1"] - rp_["h0"]) * (T_ - rp_["t0"]) / (rp_["t1"] - rp_["t0"]), rp_["h1"], rp_["h0"]); on_ = (np.abs(S_) <= rp_["sw"] + 0.3) & (T_ >= rp_["t0"]) & (T_ <= rp_["t1"] + 0.3)
    fl[j0_:j0_ + 160, i0_:i0_ + 160] = np.where(on_, np.round(hv_), fl[j0_:j0_ + 160, i0_:i0_ + 160]).astype(np.uint8)
flat = fl.reshape(-1); cuts = np.flatnonzero(np.diff(flat)) + 1; starts = np.concatenate([[0], cuts]); ends = np.concatenate([cuts, [len(flat)]]); runs = bytearray()
for s, e in zip(starts, ends):
    n = int(e - s); v = int(flat[s])
    while n > 0: k = min(n, 65535); runs += struct.pack("<HB", k, v); n -= k
with open(os.path.join(ASSETS, "cq_floor.bin"), "wb") as f:
    f.write(b"CQF1"); f.write(struct.pack("<ii", GW, GH)); f.write(struct.pack("<fff", bx0, bz0, CELL)); f.write(bytes(runs))

# ---------------------------------------------------------------- прежние плоские полосы асфальта - убрать из мостовой
gp = os.path.join(MODELS, "cq_s1_ground.ssm"); parts = ssmread.read(gp); removed = 0
if any(p["tex"] == "cq_road.jpg" or (p["tex"] == "cq_pave2.jpg" and len(p["idx"]) == 6) for p in parts):
    gm = Mesh(); gmats = {}
    for k, p in enumerate(parts):
        if p["tex"] == "cq_road.jpg": removed += len(p["idx"]) // 3; continue
        if p["tex"] == "cq_pave2.jpg" and len(p["idx"]) == 6: continue                 # шаг 5.74: земля-квадрат 1800 м заменена сушей по берегам (cq_s8_land)
        key = f"{p['tex']}|{p['flags']}"; gmats[key] = (p["tex"], int(p["flags"])); dd = gm._part(key); b = len(dd["P"])
        dd["P"].extend(p["pos"]); dd["N"].extend(p["nrm"]); dd["U"].extend([tuple(u) for u in p["uv"]]); dd["I"].extend((p["idx"] + b).tolist())
    write_ssm(gp, gm, gmats)

# ---------------------------------------------------------------- запись
g_road, t_road, p_road = g.write("cq_s5_r", 450); g_dec, t_dec, p_dec = dm.write("cq_s5_d", 320)
out = []
for ln in lines:
    if ln.startswith("# ShopSim: Чунцин"): ln = ln.replace("улицы 1-3", "улицы 1-5").replace("улицы 1-4", "улицы 1-5")
    if ln.startswith("PLAY "): ln = "PLAY %.0f %.0f %.0f %.0f" % PLAY                 # шаг 5.73: площадка с новыми районами
    if ln.startswith("M cq_s7_river"): continue
    out.append(ln)
out.append("# шаг 5.71 (tools/cq/make_street5.py): G модель x z даль - квадрат дороги или уличной мебели, виден до заданного расстояния | F - высота пола по клеткам | L x0 z0 x1 z1 - ограждение (отрезок-преграда)")
out += g_road + g_dec + ["F cq_floor.bin"]
out += ["# шаг 5.72: X x z взгляд_x взгляд_z - остановка автобуса в аэропорт: первая - место прилёта, у любой можно уехать домой"]
out += [f"X {a:.2f} {b:.2f} {c:.2f} {e:.2f}" for a, b, c, e in EXITS]
out += ["# шаг 5.75: K ax az ay bx bz by провис полурасстояние_путей пол_ниже_каната вход_x вход_z - канатная дорога: причалы A и B (ось между путями), вход для игрока", K_LINE]
if LH is not None:
    out += ["# шаг 5.78: Q имя x z занято y0 y1 - точка проверки монастыря (свободна / занята, высота пола от и до) | QW x z ... - путь проверки пешком от площади в зал"]
    out += ["Q %s %.2f %.2f %d %.2f %.2f" % (t, LH["c"][0] + x, LH["c"][1] + z, bl, y0, y1) for t, x, z, bl, y0, y1 in LH["tests"]]
    out += ["QW " + " ".join("%.2f %.2f" % (LH["c"][0] + x, LH["c"][1] + z) for x, z in LH["walk"])]
    out += ["# шаг 5.77: I курильница_x курильница_z ворота_x ворота_z - монастырь 罗汉寺: у курильницы во дворе E - поставить благовония; у ворот - приветствие",
            "I %.2f %.2f %.2f %.2f" % (LH["c"][0] + LH["marks"]["burner"][0], LH["c"][1] + LH["marks"]["burner"][1], LH["c"][0] + LH["marks"]["gate"][0], LH["c"][1] + LH["marks"]["gate"][1])]
out += [f"C {x:.2f} {z:.2f} {r:.2f}" for x, z, r in new_circ] + [f"L {a:.2f} {b:.2f} {c:.2f} {e:.2f}" for a, b, c, e in new_L]
out += ["# шаг 5.78: T имя_модели ... - любая модель игры (куст, бамбук) | PK x z поворот - машина на стоянке (модель и цвет выбирает игра) | проходы, дворы, стоянки, заборы, номера домов - в моделях cq_s5_*"]
out += ["# шаг 5.79: R узел_а узел_б односторонняя полос ширина класс стоп_а светофор_а группа_а стоп_б светофор_б группа_б число_точек x z ... - дорога для машин | RX дорога место светофор - переход со светофором | SC вид сдвиг - светофор (0 - перекрёсток, две группы, круг 60 с; 1 - переход, круг 50 с) | SV / SP x y z fx fz светофор группа - огни для машин / для пешеходов"]
out += ["R %d %d %d %d %.1f %d %.1f %d %d %.1f %d %d %d %s" % (e["a"], e["b"], int(e["v"]["one"]), e["v"]["lanes"], e["v"]["w"], cls_rank(e["v"]["hw"]), e["stop"][0], e["ctl"][0], e["grp"][0], e["stop"][1], e["ctl"][1], e["grp"][1],
                                                              len(e["pts"]), " ".join("%.1f %.1f" % p for p in e["pts"])) for e in EDGES]
out += ["RX %d %.1f %d" % (e["ix"], p_, c_) for e in EDGES for p_, c_ in e["xs"]] + ["SC %d %d" % (c[1], c[2]) for c in SIGC]
out += ["SV %.2f %.2f %.2f %.3f %.3f %d %d" % q for q in SIG_V] + ["SP %.2f %.2f %.2f %.3f %.3f %d %d" % q for q in SIG_P]
from PIL import Image as _Im, ImageDraw as _Dr                           # жёлтого горящего огня в общем листе декора нет: свой маленький лист 32 x 32 (без шрифтов)
_im = _Im.new("RGB", (32, 32), (18, 18, 20)); _d = _Dr.Draw(_im); _d.ellipse([3, 3, 28, 28], fill=(255, 190, 30)); _d.ellipse([8, 8, 23, 23], fill=(255, 250, 90)); _im.save(os.path.join(MODELS, "cq_sig_y.png"))
MATS["sig_y"] = ("cq_sig_y.png", MATS["decor_e"][1])
for nm_, reg_, w_, h_ in (("cq_sig_g", "l_grn", 0.36, 0.36), ("cq_sig_y", None, 0.36, 0.36), ("cq_sig_r", "l_red", 0.36, 0.36), ("cq_sig_pg", "ped_green", 0.32, 0.64), ("cq_sig_pr", "ped_red", 0.32, 0.64)):
    sm_ = Mesh(); sm_.poly("decor_e" if reg_ else "sig_y", [(-w_ / 2, 0.0, 0.0), (w_ / 2, 0.0, 0.0), (w_ / 2, h_, 0.0), (-w_ / 2, h_, 0.0)], reg_uv(reg_) if reg_ else [(0.0, 1.0), (1.0, 1.0), (1.0, 0.0), (0.0, 0.0)], np.array([0.0, 0.0, 1.0]))
    write_ssm(os.path.join(MODELS, nm_ + ".ssm"), sm_, MATS)
out += ["PK %.2f %.2f %.3f" % q for q in new_PK] + ["P 4 " + " ".join("%.2f %.2f" % p for p in q) for q in new_P]
out += [f"T {k} {x:.2f} {z:.2f} {a:.2f} {s:.2f}" for k, x, z, a, s in new_T] + [f"W {a:.2f} {b:.2f} {c:.2f} {e:.2f} {l:.2f} {r:.2f}" for a, b, c, e, l, r in new_W]
# ---------------------------------------------------------------- шаг 5.80: прохожие переходят улицы
# Дорожки тротуаров кончались у каждого перекрёстка, и прохожие ходили только вдоль улиц. Теперь: (а) концы дорожек у одного угла перекрёстка
# соединяются короткой дорожкой по тротуару; (б) через каждую «зебру» идёт дорожка-переход (строка WX: концы, ширина, светофор и группа;
# светофор -1 - переход без светофора). Дорожка тротуара режется в точке, куда приходит переход, - так игра видит общий узел.
_W = [[np.array([float(q[1]), float(q[2])]), np.array([float(q[3]), float(q[4])]), float(q[5]), float(q[6])] for q in (l.split() for l in out if l.startswith("W "))]
out = [l for l in out if not l.startswith("W ")]
_ob = [Point(float(q[1]), float(q[2])).buffer(float(q[3]) + 0.22) for q in (l.split() for l in out if l.startswith("C "))]
_ob += [LineString([(float(q[1]), float(q[2])), (float(q[3]), float(q[4]))]).buffer(0.3) for q in (l.split() for l in out if l.startswith("L "))]
OBST2 = unary_union(_ob + [BUILD.buffer(0.25)]); xstat = dict(corner_links=0, crossings=0, crossings_signal=0, crossings_skipped=0, splits=0)
# (0) прежние дорожки пешеходных улиц кое-где лежат поперёк проезда: этот кусок становится переходом без светофора (люди пропускают машины)
_RS = unary_union([LineString(list(zip(c_[0::2], c_[1::2]))).buffer(w_ / 2 - 0.4, cap_style="flat") for w_, c_ in ((float(q[5]), [float(x) for x in q[14:14 + 2 * int(q[13])]]) for q in (l.split() for l in out if l.startswith("R ")))])
_WXW = []; _W0 = []; xstat["path_on_road"] = 0
for a, b, wl, wr in _W:
    ls_ = LineString([a, b]); x_ = ls_.intersection(_RS); L = ls_.length
    if x_.is_empty or x_.length < 0.5: _W0.append([a, b, wl, wr]); continue
    iv = sorted((max(0.0, min(ls_.project(Point(c_)) for c_ in g_.coords) - 0.8), min(L, max(ls_.project(Point(c_)) for c_ in g_.coords) + 0.8)) for g_ in (getattr(x_, "geoms", None) or [x_]) if g_.length > 0.3)
    mg = []
    for s0_, s1_ in iv:
        if s0_ < 2.0: s0_ = 0.0
        if L - s1_ < 2.0: s1_ = L
        if mg and s0_ - mg[-1][1] < 2.0: mg[-1][1] = max(mg[-1][1], s1_)
        else: mg.append([s0_, s1_])
    d_ = (b - a) / L; pos_ = 0.0
    def _joined(pt): return sum(1 for a2, b2, _, _ in _W for e2 in (a2, b2) if np.linalg.norm(e2 - pt) < 1.5) >= 2
    for s0_, s1_ in mg:
        if s0_ > pos_: _W0.append([a + d_ * pos_, a + d_ * s0_, wl, wr])
        q0 = a + d_ * s0_; q1 = a + d_ * s1_; pos_ = s1_
        if (s0_ == 0.0 and not _joined(a)) or (s1_ == L and not _joined(b)): xstat["path_end_cut"] = xstat.get("path_end_cut", 0) + 1; continue
        _WXW.append((float(q0[0]), float(q0[1]), float(q1[0]), float(q1[1]), wl, wr, -1, 0)); xstat["path_on_road"] += 1
    if pos_ < L: _W0.append([a + d_ * pos_, b, wl, wr])
_W = _W0
_ends = [(i, k) for i in range(len(_W)) for k in (0, 1)]
for j in JUNC:                                                            # (а) углы перекрёстков
    near = [(i, k) for i, k in _ends if np.linalg.norm(_W[i][k] - j["J"]) < j["r"] + 12.0]; used = set()
    cand = sorted(((float(np.linalg.norm(_W[i0][k0] - _W[i1][k1])), i0, k0, i1, k1) for n0, (i0, k0) in enumerate(near) for (i1, k1) in near[n0 + 1:] if i0 != i1), key=lambda q: q[0])
    for d_, i0, k0, i1, k1 in cand:
        if d_ < 1.5 or d_ > 16.0 or (i0, k0) in used or (i1, k1) in used: continue
        a = _W[i0][k0]; b = _W[i1][k1]; cor = LineString([a, b]).buffer(0.62, cap_style="flat")
        if not SIDE.buffer(0.05).contains(cor) or cor.intersects(OBST2): continue
        _W.append([a.copy(), b.copy(), 0.6, 0.6]); used.add((i0, k0)); used.add((i1, k1)); xstat["corner_links"] += 1
# шаг 5.81: подход к переходу ищется не одной прямой, а кратчайшим путём по клеткам тротуара (0,25 м) - вокруг столбов и вдоль узких тротуаров
# с ограждением. Точка на тротуаре выбирается от ближней к дальней: если за своей проезжей частью лежит узкая разделительная полоса без дорожек,
# переход идёт дальше, через вторую проезжую часть (но не дальше 11 м и не вдоль чужой дороги). Островок безопасности без дорожек соединяет два
# перехода между собой. Проверка правилом игры (cq::blocked, радиус 0,2 м) - _fit - делается и для каждого звена подхода.
import heapq
from shapely.prepared import prep as _prep
from shapely.geometry import box as _box
from shapely.strtree import STRtree as _STR
from PIL import Image, ImageDraw
_SIDEP = _prep(SIDE.buffer(0.05)); _OBP = _prep(OBST2)
if os.environ.get("CQ_DUMP"):                                             # шаг 5.81: снимок данных для отладки переходов (в сборке не нужен)
    import pickle as _pk
    _pk.dump(dict(W=_W, ZEB=ZEB, SIDE=SIDE.wkb, SIDE0=SIDE0.wkb, ROAD=ROAD.wkb, BUILD=BUILD.wkb, OBST2=OBST2.wkb, out=[l for l in out if l[:2] in ("C ", "L ", "P ", "PL", "R ")], WXW=_WXW,
                  JUNC=[(float(j["J"][0]), float(j["J"][1]), float(j["r"])) for j in JUNC], xstat=dict(xstat)), open(os.environ["CQ_DUMP"], "wb"))
_gb = [Point(float(q[1]), float(q[2])).buffer(float(q[3]) + 0.2) for q in (l.split() for l in out if l.startswith("C "))]
_gb += [LineString([(float(q[1]), float(q[2])), (float(q[3]), float(q[4]))]).buffer(0.26) for q in (l.split() for l in out if l.startswith("L "))]
for q in (l.split() for l in out if l.startswith("P ")):
    n_ = int(q[1]); c_ = [float(x) for x in q[2:2 + 2 * n_]]
    if n_ >= 3: _gb.append(Polygon(list(zip(c_[0::2], c_[1::2]))).buffer(0).buffer(0.2))
_gt = _STR(_gb); _pl = [float(x) for x in next(l for l in out if l.startswith("PLAY ")).split()[1:5]]
def _blk(x, z):
    if x < _pl[0] or x > _pl[2] or z < _pl[1] or z > _pl[3]: return True
    pt = Point(x, z); return any(_gb[i].contains(pt) for i in _gt.query(pt))
def _hit(g_):
    x0_, z0_, x1_, z1_ = g_.bounds
    return x0_ < _pl[0] or x1_ > _pl[2] or z0_ < _pl[1] or z1_ > _pl[3] or any(_gb[int(i)].intersects(g_) for i in _gt.query(g_))
def _fit(a, b, wl, wr):
    """Ширина дорожки по правилу игры (cq::blocked): None - ось занята; иначе (влево, вправо) - сколько свободно, шагами 0,3 м. Шаг 5.81: проверка
    точная (отрезок оси и полоса до края против каждой преграды), а не по точкам через 0,5 м - мимо точек проходил столб у края перехода."""
    a = np.array([round(float(a[0]), 2), round(float(a[1]), 2)]); b = np.array([round(float(b[0]), 2), round(float(b[1]), 2)])      # как в файле
    L = float(np.linalg.norm(b - a))
    if L < 0.05: return None
    tx, tz = (b - a) / L; n_ = np.array([tz, -tx])
    if _hit(LineString([a, b])): return None
    def side(w, sg):
        k = 1
        while True:
            o = min(k * 0.3, w)
            if _hit(Polygon([a, b, b + n_ * sg * o, a + n_ * sg * o])): return round(max(0.0, (k - 1) * 0.3), 2)
            if o >= w: return w
            k += 1
    return side(wl, -1.0), side(wr, 1.0)
def _legs_ok(pl):
    """Звенья соединительной дорожки: свободны по правилу игры и не лежат на проезжей части."""
    return all(_fit(x0, x1, 0.6, 0.6) is not None and LineString([x0, x1]).intersection(_RS).length < 0.3 for x0, x1 in zip(pl, pl[1:]))
_RES = 0.25; _SIDE_E = SIDE.buffer(-0.30).intersection(_box(_pl[0] + 0.6, _pl[1] + 0.6, _pl[2] - 0.6, _pl[3] - 0.6)); _OB_E = unary_union([OBST2] + [g_.buffer(0.05) for g_ in _gb if g_.area > 1.5]).buffer(0.12); _SEP = _prep(_SIDE_E); _OEP = _prep(_OB_E)
_wls = [LineString([a, b]) for a, b, _, _ in _W]; _wtree = _STR(_wls); _NW0 = len(_W)
def _polys(g): return [q for q in ([g] if g.geom_type == "Polygon" else [x for y in getattr(g, "geoms", []) for x in _polys(y)]) if not q.is_empty and len(q.exterior.coords) >= 3]
def _grid(c, R, area=None):
    """Клетки тротуара вокруг точки c: свободно (тротуар без 0,3 м у края и без преград с запасом), номер дорожки под клеткой."""
    n = int(2 * R / _RES); im = Image.new("L", (n, n), 0); d = ImageDraw.Draw(im); bx = _box(c[0] - R, c[1] - R, c[0] + R, c[1] + R)
    def px(q): return ((q[0] - c[0] + R) / _RES - 0.5, (q[1] - c[1] + R) / _RES - 0.5)
    for g_ in _polys((_SIDE_E if area is None else area).intersection(bx)):
        d.polygon([px(q) for q in g_.exterior.coords], fill=1)
        for h_ in g_.interiors: d.polygon([px(q) for q in h_.coords], fill=0)
    for g_ in _polys(_OB_E.intersection(bx)): d.polygon([px(q) for q in g_.exterior.coords], fill=0)
    tg = Image.new("I", (n, n), 0); dt = ImageDraw.Draw(tg)
    for i in _wtree.query(bx):
        i = int(i); a, b = _W[i][0], _W[i][1]; dt.line([px(a), px(b)], fill=i + 1, width=3)
    return np.array(im, dtype=bool), np.array(tg, dtype=np.int32), px
def _route(e, extra=None, maxlen=80.0, R=56.0, area=None, good=None):
    """Кратчайший путь по клеткам тротуара от точки e до ближайшей дорожки (или до точки из extra: {номер: точка}). Возвращает (ломаная, цель) или None.
    good(номер дорожки) - годится ли дорожка как цель."""
    free, tg, px = _grid(e, R, area); n = free.shape[0]
    if extra:
        tg = np.zeros_like(tg)
        for k_, q_ in extra.items():
            x_, y_ = px(q_); x_ = int(round(x_)); y_ = int(round(y_))
            if 1 <= x_ < n - 1 and 1 <= y_ < n - 1: tg[y_ - 1:y_ + 2, x_ - 1:x_ + 2] = k_ + 1
    inner = free.copy(); inner[1:, :] &= free[:-1, :]; inner[:-1, :] &= free[1:, :]; inner[:, 1:] &= free[:, :-1]; inner[:, :-1] &= free[:, 1:]
    sx, sy = px(e); sx = int(round(sx)); sy = int(round(sy)); st = None
    for rad in range(0, 4):                                              # ближайшая свободная клетка (до 0,75 м)
        for dy in range(-rad, rad + 1):
            for dx in range(-rad, rad + 1):
                if st is None and 0 <= sy + dy < n and 0 <= sx + dx < n and free[sy + dy, sx + dx]: st = (sy + dy, sx + dx)
    if st is None: return None
    dist = {st: 0.0}; prev = {}; pq = [(0.0, st)]; goal = None; lim = maxlen / _RES
    while pq:
        d0, u = heapq.heappop(pq)
        if d0 > dist.get(u, 1e18): continue
        if tg[u] > 0 and free[u] and (good is None or extra or good(int(tg[u]) - 1)): goal = u; break
        if d0 > lim * 3: break
        for dy, dx, w_ in ((1, 0, 1.0), (-1, 0, 1.0), (0, 1, 1.0), (0, -1, 1.0), (1, 1, 1.414), (1, -1, 1.414), (-1, 1, 1.414), (-1, -1, 1.414)):
            v = (u[0] + dy, u[1] + dx)
            if not (0 <= v[0] < n and 0 <= v[1] < n) or not free[v]: continue
            if dy and dx and not (free[u[0] + dy, u[1]] and free[u[0], u[1] + dx]): continue
            nd = d0 + w_ * (1.0 if inner[v] else 2.5)
            if nd < dist.get(v, 1e18): dist[v] = nd; prev[v] = u; heapq.heappush(pq, (nd, v))
    if goal is None: return None
    cells = [goal]
    while cells[-1] in prev: cells.append(prev[cells[-1]])
    cells.reverse()
    def wp(c_): return np.array([e[0] - R + (c_[1] + 0.5) * _RES, e[1] - R + (c_[0] + 0.5) * _RES])
    def los(a_, b_):
        L = float(np.linalg.norm(b_ - a_)); m = max(1, int(L / (_RES * 0.5)))
        for k in range(m + 1):
            q_ = a_ + (b_ - a_) * (k / m); x_ = int((q_[0] - e[0] + R) / _RES); y_ = int((q_[1] - e[1] + R) / _RES)
            if not (0 <= x_ < n and 0 <= y_ < n) or not free[y_, x_]: return False
        return True
    pts = [wp(c_) for c_ in cells]; pl = [pts[0]]; i = 0
    while i < len(pts) - 1:                                               # спрямление: от точки - к самой дальней видимой
        j = len(pts) - 1
        while j > i + 1 and not los(pts[i], pts[j]): j -= 1
        pl.append(pts[j]); i = j
    if sum(float(np.linalg.norm(b_ - a_)) for a_, b_ in zip(pl, pl[1:])) > maxlen: return None
    return pl, int(tg[goal]) - 1
_RL = [(LineString(list(zip(c_[0::2], c_[1::2]))), w_) for w_, c_ in ((float(q[5]), [float(x) for x in q[14:14 + 2 * int(q[13])]]) for q in (l.split() for l in out if l.startswith("R ")))]
_rtree = _STR([l for l, _ in _RL])
def _along(pt, r):
    """Лежит ли точка на дороге, которая идёт вдоль перехода (а не поперёк): такой асфальт переходом не пересекают."""
    P_ = Point(pt)
    for i in _rtree.query(P_.buffer(12.0)):
        l, w_ = _RL[int(i)]
        if l.distance(P_) > w_ / 2 + 0.3: continue
        s_ = l.project(P_); a_ = l.interpolate(max(0.0, s_ - 1.0)); b_ = l.interpolate(min(l.length, s_ + 1.0)); d_ = np.array([b_.x - a_.x, b_.y - a_.y]); n_ = float(np.linalg.norm(d_))
        if n_ > 1e-6 and abs(float(np.dot(d_ / n_, r))) > 0.6: return True
    return False
def _spots(p, t, r, sgn, hwid):
    """Точки тротуара, куда может прийти переход на стороне sgn, от ближней к дальней: край тротуара за своей проезжей частью, а если там
    узкая разделительная полоса без дорожек - тротуар за второй проезжей частью."""
    res = []
    for dk in (0.0, -1.0, 1.0, -1.7, 1.7):
        was = False
        for m_ in range(1, int(_XMAX * 4) + 1):
            m0 = m_ * 0.25; q_ = Point(p + t * dk + r * sgn * (hwid + m0)); ok_ = _SEP.contains(q_) and not _OEP.contains(q_)
            if ok_ and not was:
                if m0 > 1.5 and any(_along(p + t * dk + r * sgn * (hwid + x_), r) for x_ in np.arange(1.0, m0 - 0.4, 1.5)): break
                for off in (m0 + 0.5, m0 + 0.25, m0):
                    e = p + t * dk + r * sgn * (hwid + off); curb = p + t * dk
                    if not _SEP.contains(Point(e)) or _OEP.contains(Point(e)) or _OBP.intersects(LineString([curb, e]).buffer(0.5, cap_style="flat")): continue
                    res.append((m0, abs(dk), e, dk)); break
            was = ok_
    res.sort(key=lambda q: (round(q[0] / 3.0), q[1], q[0])); return [(q[2], q[3]) for q in res]
def _split(i, q):
    a, b, wl, wr = _W[i]; _W[i] = [a, q.copy(), wl, wr]; _W.append([q.copy(), b, wl, wr]); xstat["splits"] += 1
WX = []; xstat.update(links=0, link_legs=0, island_links=0, crossings=0, crossings_signal=0); _fails = []; _zs = []; _cutreg = {}
def _anchor(e):
    """Привязка точки e к сети дорожек: (номер дорожки, доля, точка, прямо ли) и звенья соединительной дорожки."""
    rt = _route(e)
    if rt is None: return None
    pl, i = rt; a, b = _W[i][0], _W[i][1]; ab = b - a; L = float(np.linalg.norm(ab)); u = float(np.clip(np.dot(pl[-1] - a, ab) / (L * L), 0.0, 1.0))
    if u * L < 2.0: u = 0.0
    elif (1.0 - u) * L < 2.0: u = 1.0
    new_ = True
    for u2 in _cutreg.get(i, []):                                          # рядом уже есть разрез этой дорожки - привязка к нему
        if abs(u2 - u) * L < 2.0: u = u2; new_ = False; break
    q = a + ab * u; pl = [e] + [x for x in pl[1:-1] if np.linalg.norm(x - e) > 0.3 and np.linalg.norm(x - q) > 0.3] + [q]
    direct = np.linalg.norm(e - q) < 2.5                                 # дорожка рядом: переход приходит прямо на неё
    if not direct and not _legs_ok(pl): xstat["route_unfit"] = xstat.get("route_unfit", 0) + 1; return None
    if new_ and 0.0 < u < 1.0: _cutreg.setdefault(i, []).append(u)
    return (i, u, q, direct), ([] if direct else list(zip(pl, pl[1:])))
for zi, (p, r, hwid, ci, grp) in enumerate(ZEB):                          # (б) переходы: точки на обоих тротуарах и их привязка к дорожкам
    t = np.array([r[1], -r[0]]); ends = []
    for sgn in (-1, 1):
        cands = _spots(p, t, r, sgn, hwid); en = dict(e=None, dk=0.0, anchor=None, legs=None, peer=None)
        if not cands: xstat["side_no_spot"] = xstat.get("side_no_spot", 0) + 1; _fails.append((zi, sgn, "spot"))
        for e, dk in cands[:6]:
            an = _anchor(e)
            if an is not None: en.update(e=e, dk=dk, anchor=an[0], legs=an[1]); break
        else:
            if cands: en.update(e=cands[0][0], dk=cands[0][1])
        ends.append(en)
    _zs.append(dict(zi=zi, p=p, r=r, t=t, hwid=hwid, ci=ci, grp=grp, ends=ends, ok=ends[0]["e"] is not None and ends[1]["e"] is not None))
for z in _zs:                                                             # прямой ли переход и свободен ли: до островков и повторов
    if not z["ok"]:
        _fails.append((z["zi"], 0, "".join("S" if en["e"] is None else "+" for en in z["ends"]))); continue
    r = z["r"]; pts = [en["anchor"][2] if en["anchor"] is not None and en["anchor"][3] else en["e"] for en in z["ends"]]; z["pts"] = pts
    cor = LineString([pts[0], pts[1]]).buffer(0.5, cap_style="flat"); f_ = _fit(pts[0], pts[1], 1.2, 1.2)
    if _OBP.intersects(cor) or abs(float(np.dot(pts[1] - pts[0], r))) < 0.9 * float(np.linalg.norm(pts[1] - pts[0])) or f_ is None or f_[0] + f_[1] < 1.0:
        z["ok"] = False; xstat["skip_obst"] = xstat.get("skip_obst", 0) + 1; _fails.append((z["zi"], 0, "obst")); continue
    a0, a1 = z["ends"][0]["anchor"], z["ends"][1]["anchor"]
    if a0 is not None and a1 is not None and a0[3] and a1[3] and a0[0] == a1[0]: z["ok"] = False; _fails.append((z["zi"], 0, "same"))
_loose = {(k, s): en["e"] for k, z in enumerate(_zs) if z["ok"] for s, en in enumerate(z["ends"]) if en["anchor"] is None}
for (k, s), e in list(_loose.items()):                                    # островок без дорожек: два перехода соединяются между собой
    ex = {kk * 2 + ss: q for (kk, ss), q in _loose.items() if kk != k and np.linalg.norm(q - e) < 30.0}
    if not ex: continue
    rt = _route(e, extra=ex, maxlen=30.0)
    if rt is None: continue
    pl, id_ = rt; k2, s2 = id_ // 2, id_ % 2; e2 = _loose[(k2, s2)]; pl = [e] + [x for x in pl[1:-1] if np.linalg.norm(x - e) > 0.3 and np.linalg.norm(x - e2) > 0.3] + [e2]
    if not _legs_ok(pl): continue
    _zs[k]["ends"][s]["peer"] = (k2, s2); _zs[k]["ends"][s]["legs"] = list(zip(pl, pl[1:]))
def _settle():
    chg = True
    while chg:                                                            # переход годен, если оба конца привязаны: к дорожке или к годному соседу по островку
        chg = False
        for z in _zs:
            if z["ok"] and any(en["anchor"] is None and (en["peer"] is None or not _zs[en["peer"][0]]["ok"]) for en in z["ends"]):
                z["ok"] = False; chg = True; _fails.append((z["zi"], 0, "".join("a" if en["anchor"] is None else "+" for en in z["ends"])))
_settle(); _kept = []
for z in _zs:                                                             # две проезжие части одной улицы дают два перехода через один и тот же асфальт - нужен один
    if not z["ok"]: continue
    mid_ = (z["pts"][0] + z["pts"][1]) / 2
    if any(abs(float(np.dot(qd, z["r"]))) > 0.8 and LineString([qa, qb]).distance(Point(mid_)) < 9.0 for qa, qb, qd in _kept):
        z["ok"] = False; z["dup"] = True; xstat["crossings_dup"] = xstat.get("crossings_dup", 0) + 1; continue
    _kept.append((z["pts"][0], z["pts"][1], (z["pts"][1] - z["pts"][0]) / np.linalg.norm(z["pts"][1] - z["pts"][0])))
_settle(); _done = set()
xstat["crossings_skipped"] = sum(1 for z in _zs if not z["ok"] and not z.get("dup")); xstat["skip_sig"] = sum(1 for z in _zs if not z["ok"] and not z.get("dup") and z["ci"] >= 0); xstat["skip_nosig"] = xstat["crossings_skipped"] - xstat["skip_sig"]
for k, z in enumerate(_zs):                                               # запись: переходы, соединительные дорожки и разрезы дорожек в точках привязки
    if not z["ok"]: continue
    pts = z["pts"]; WX.append((float(pts[0][0]), float(pts[0][1]), float(pts[1][0]), float(pts[1][1]), 1.2, 1.2, z["ci"], z["grp"])); xstat["crossings"] += 1; xstat["crossings_signal"] += int(z["ci"] >= 0)
    for s, en in enumerate(z["ends"]):
        if en["anchor"] is not None:
            if en["legs"]: xstat["links"] += 1
        else:
            k2, s2 = en["peer"]
            if (k2, s2, k, s) in _done: continue
            _done.add((k, s, k2, s2)); xstat["island_links"] += 1
        for x0, x1 in en["legs"] or []: _W.append([x0.copy(), x1.copy(), 0.6, 0.6]); xstat["link_legs"] += 1
for i, us in _cutreg.items():
    a, b, wl, wr = _W[i]; ks = [0.0] + sorted(us) + [1.0]; xstat["splits"] += len(ks) - 2
    _W[i] = [a + (b - a) * ks[0], a + (b - a) * ks[1], wl, wr]
    for k0, k1 in zip(ks[1:], ks[2:]): _W.append([a + (b - a) * k0, a + (b - a) * k1, wl, wr])
# шаг 5.81: сеть дорожек была из сотен отдельных кусков (дорожка тротуара рвётся у каждого дерева, фонаря и перекрёстка), и прохожий ходил по
# своему куску взад-вперёд. Теперь каждый тупик соединяется с ближайшей дорожкой другого куска сети - тем же поиском по клеткам, по тротуару
# или проходу между домами, не дальше 45 м. Узел сети - как в игре: концы ближе 1,5 м считаются одним.
def _net():
    nodes = {}; pts_ = []; par = []
    def node(q):
        kx, kz = int(math.floor(q[0] / 1.5)), int(math.floor(q[1] / 1.5))
        for ix in (kx - 1, kx, kx + 1):
            for iz in (kz - 1, kz, kz + 1):
                for j in nodes.get((ix, iz), ()):
                    if math.hypot(pts_[j][0] - q[0], pts_[j][1] - q[1]) < 1.5: return j
        nodes.setdefault((kx, kz), []).append(len(pts_)); pts_.append((float(q[0]), float(q[1]))); par.append(len(par)); return len(pts_) - 1
    def find(i):
        while par[i] != i: par[i] = par[par[i]]; i = par[i]
        return i
    en = [(node(a), node(b)) for a, b, _, _ in _W]; deg = {}
    for a, b in en + [(node(q[0:2]), node(q[2:4])) for q in WX + _WXW]: par[find(a)] = find(b); deg[a] = deg.get(a, 0) + 1; deg[b] = deg.get(b, 0) + 1
    return en, deg, find, par
def _netstat(tag):
    en, deg, find, par = _net(); ln = {}
    for (a, b), (p0, p1, _, _) in zip(en, _W): ln[find(a)] = ln.get(find(a), 0.0) + float(np.linalg.norm(p1 - p0))
    xstat[tag + "_parts"] = len(ln); xstat[tag + "_main_pct"] = round(100.0 * max(ln.values()) / sum(ln.values()), 1); xstat[tag + "_dead_ends"] = sum(1 for a, b in en for q in (a, b) if deg[q] == 1)
_netstat("net0")
_WALK_E = unary_union([SIDE, LANE.difference(ROAD.buffer(0.3))]).buffer(-0.30).intersection(_box(_pl[0] + 0.6, _pl[1] + 0.6, _pl[2] - 0.6, _pl[3] - 0.6))
xstat.update(dead_links=0, dead_legs=0, dead_unfit=0)
for _pass in range(3):
    _wls = [LineString([a, b]) for a, b, _, _ in _W]; _wtree = _STR(_wls); _cutreg = {}; en, deg, find, par = _net(); _nw = len(_W); _added = 0
    for i in range(_nw):
        for k in (0, 1):
            nd = en[i][k]
            if deg[nd] != 1: continue
            e = _W[i][k]; me = find(nd)
            rt = _route(e, maxlen=45.0, R=36.0, area=_WALK_E, good=lambda j: find(en[j][0]) != me)
            if rt is None: continue
            pl, j = rt; a, b = _W[j][0], _W[j][1]; ab = b - a; L = float(np.linalg.norm(ab)); u = float(np.clip(np.dot(pl[-1] - a, ab) / (L * L), 0.0, 1.0))
            if u * L < 2.0: u = 0.0
            elif (1.0 - u) * L < 2.0: u = 1.0
            new_ = True
            for u2 in _cutreg.get(j, []):
                if abs(u2 - u) * L < 2.0: u = u2; new_ = False; break
            q = a + ab * u; pl = [e] + [x for x in pl[1:-1] if np.linalg.norm(x - e) > 0.3 and np.linalg.norm(x - q) > 0.3] + [q]
            if np.linalg.norm(q - e) < 1.5: continue                     # концы и так один узел
            if not _legs_ok(pl): xstat["dead_unfit"] += 1; continue
            if new_ and 0.0 < u < 1.0: _cutreg.setdefault(j, []).append(u)
            for x0, x1 in zip(pl, pl[1:]): _W.append([x0.copy(), x1.copy(), 0.6, 0.6]); xstat["dead_legs"] += 1
            xstat["dead_links"] += 1; _added += 1; par[find(nd)] = find(en[j][0]); deg[nd] = 2
    for i, us in _cutreg.items():
        a, b, wl, wr = _W[i]; ks = [0.0] + sorted(us) + [1.0]; xstat["splits"] += len(ks) - 2
        _W[i] = [a + (b - a) * ks[0], a + (b - a) * ks[1], wl, wr]
        for k0, k1 in zip(ks[1:], ks[2:]): _W.append([a + (b - a) * k0, a + (b - a) * k1, wl, wr])
    _cutreg = {}
    if not _added: break
_netstat("net1")
# тупик в том же куске сети (дорожка кончилась у угла, а соседняя начинается за ним) соединяется с соседней дорожкой, если по сети до неё
# втрое дальше, чем напрямик по тротуару (и не ближе 25 м) - иначе соединение ничего не даёт.
xstat.update(near_links=0, near_legs=0)
for _pass in range(2):
    _wls = [LineString([a, b]) for a, b, _, _ in _W]; _wtree = _STR(_wls); _cutreg = {}; en, deg, find, par = _net(); _nw = len(_W); _added = 0; _adj = {}
    for (a, b), (p0, p1, _, _) in zip(en, _W): L = float(np.linalg.norm(p1 - p0)); _adj.setdefault(a, []).append((b, L)); _adj.setdefault(b, []).append((a, L))
    for q in WX + _WXW: a = None                                          # переходы в счёт расстояния не идут: соединение по тротуару полезно и рядом с переходом
    def _far(n0, lim):
        """Расстояния по сети от узла n0 (до lim метров)."""
        dist = {n0: 0.0}; pq = [(0.0, n0)]
        while pq:
            d0, u = heapq.heappop(pq)
            if d0 > dist.get(u, 1e18) or d0 > lim: continue
            for v, L in _adj.get(u, ()):
                if d0 + L < dist.get(v, 1e18): dist[v] = d0 + L; heapq.heappush(pq, (d0 + L, v))
        return dist
    for i in range(_nw):
        for k in (0, 1):
            nd = en[i][k]
            if deg[nd] != 1: continue
            e = _W[i][k]; mine = set(en[i])
            rt = _route(e, maxlen=30.0, R=26.0, area=_WALK_E, good=lambda j: j != i and not (mine & set(en[j])))
            if rt is None: continue
            pl, j = rt; a, b = _W[j][0], _W[j][1]; ab = b - a; L = float(np.linalg.norm(ab)); u = float(np.clip(np.dot(pl[-1] - a, ab) / (L * L), 0.0, 1.0))
            if u * L < 2.0: u = 0.0
            elif (1.0 - u) * L < 2.0: u = 1.0
            new_ = True
            for u2 in _cutreg.get(j, []):
                if abs(u2 - u) * L < 2.0: u = u2; new_ = False; break
            q = a + ab * u; pl = [e] + [x for x in pl[1:-1] if np.linalg.norm(x - e) > 0.3 and np.linalg.norm(x - q) > 0.3] + [q]
            ln_ = sum(float(np.linalg.norm(x1 - x0)) for x0, x1 in zip(pl, pl[1:]))
            if np.linalg.norm(q - e) < 1.5: continue
            lim = max(25.0, 3.0 * ln_); dd = _far(nd, lim + L + 1.0)
            if min(dd.get(en[j][0], 1e9) + u * L, dd.get(en[j][1], 1e9) + (1.0 - u) * L) < lim: continue
            if not _legs_ok(pl): xstat["dead_unfit"] += 1; continue
            if new_ and 0.0 < u < 1.0: _cutreg.setdefault(j, []).append(u)
            for x0, x1 in zip(pl, pl[1:]): _W.append([x0.copy(), x1.copy(), 0.6, 0.6]); xstat["near_legs"] += 1
            xstat["near_links"] += 1; _added += 1; deg[nd] = 2
    for i, us in _cutreg.items():
        a, b, wl, wr = _W[i]; ks = [0.0] + sorted(us) + [1.0]; xstat["splits"] += len(ks) - 2
        _W[i] = [a + (b - a) * ks[0], a + (b - a) * ks[1], wl, wr]
        for k0, k1 in zip(ks[1:], ks[2:]): _W.append([a + (b - a) * k0, a + (b - a) * k1, wl, wr])
    _cutreg = {}
    if not _added: break
_netstat("net2")
# шаг 5.81: «зебра» на всю ширину улицы. Переход через улицу из двух проезжих частей раньше был нарисован только на одной; на второй нет ни
# полос, ни стоп-линии, ни светофора. Полосы дорисовываются по всей длине перехода (где под ним асфальт и ещё нет «зебры»); у перехода со своим
# светофором (посреди квартала) вторая проезжая часть получает место остановки (строка RX), стоп-линию и светофор на столбе у правого тротуара.
xm = Tiles(); _ROADP = _prep(ROAD); xstat.update(paint_stripes=0, paint_crossings=0, twin_rx=0, twin_heads=0); _c0 = len(new_circ); _dm0 = dm; dm = xm; _xlines = []
_elines = [LineString(e_["pts"]) for e_ in EDGES]; _etree = _STR(_elines)
def _covered(c):
    return any(abs(float(np.dot(c - p_, r_))) <= h_ + 0.25 and abs(float(np.dot(c - p_, np.array([r_[1], -r_[0]])))) <= 2.3 for p_, r_, h_, _, _ in ZEB if abs(c[0] - p_[0]) < 20.0 and abs(c[1] - p_[1]) < 20.0)
for z in _zs:
    if not z["ok"]: continue
    a, b = z["pts"]; L = float(np.linalg.norm(b - a)); d = (b - a) / L; tt = z["t"]; n_ = 0; o = 0.5
    while o < L - 0.3:
        c = a + d * o; o += 0.9
        if not _ROADP.contains(Point(c).buffer(0.3)) or _covered(c): continue
        xm.poly("pal", [P3(c - tt * 2 - d * 0.225, MY), P3(c + tt * 2 - d * 0.225, MY), P3(c + tt * 2 + d * 0.225, MY), P3(c - tt * 2 + d * 0.225, MY)][::(1 if float(tt[0] * d[1] - tt[1] * d[0]) < 0 else -1)], pal_uv("white"), UP); n_ += 1
    xstat["paint_stripes"] += n_; xstat["paint_crossings"] += int(n_ >= 3); _xlines.append(LineString([a, b]))
_plines = [LineString([a, b]) for a, b, _, _ in _W] + _xlines; _ptree = _STR(_plines)
_OBC = _prep(unary_union([Point(x, z).buffer(r + 0.25) for x, z, r in new_circ + circles] + [BUILD.buffer(0.3)]))        # ограждение столбу не мешает: он встаёт в его линию, как прежние
def _clear(c, m=0.95): return on_walk(c, 0.15) and not _OBC.intersects(Point(c).buffer(0.3)) and all(_plines[int(i)].distance(Point(c)) >= m for i in _ptree.query(Point(c).buffer(m + 0.1)))
for z in _zs:
    if not z["ok"] or z["ci"] < 0 or SIGC[z["ci"]][1] != 1: continue
    seg = LineString(z["pts"]); ci = z["ci"]
    for i in _etree.query(seg):
        e_ = EDGES[int(i)]; ln = _elines[int(i)]; x_ = ln.intersection(seg)
        if x_.is_empty or x_.geom_type != "Point": continue
        pos = float(ln.project(x_))
        if pos < 6.0 or pos > e_["len"] - 6.0 or any(abs(p_ - pos) < 9.0 for p_, _ in e_["xs"]): continue
        e_["xs"].append((pos, ci)); out.append("RX %d %.1f %d" % (e_["ix"], pos, ci)); xstat["twin_rx"] += 1; hw = e_["v"]["w"] / 2; X = np.array([x_.x, x_.y])
        for dr in ((1,) if e_["v"]["one"] else (1, -1)):                  # dr - направление движения по дороге: по ходу линии или навстречу
            q0_ = ln.interpolate(max(0.0, min(ln.length, pos - 0.5))); q1_ = ln.interpolate(max(0.0, min(ln.length, pos + 0.5))); tv = np.array([q1_.x - q0_.x, q1_.y - q0_.y]); tv = tv / np.linalg.norm(tv) * dr; rv = right(tv)
            ps = X - tv * 3.4; s0_ = ps + rv * (0.25 if not e_["v"]["one"] else -hw + 0.3); s1_ = ps + rv * (hw - 0.3)
            xm.poly("pal", [P3(s0_ - tv * 0.15, MY), P3(s1_ - tv * 0.15, MY), P3(s1_ + tv * 0.15, MY), P3(s0_ + tv * 0.15, MY)][::-1], pal_uv("white"), UP)
            for sd in ((1, -1) if e_["v"]["one"] else (1,)):              # столб справа по ходу; на односторонней, если справа места нет, - слева
                c = X + rv * sd * (hw + 0.7) - tv * 2.7
                if not _clear(c): continue
                f = -tv; post(c, 4.3, "grey", 0.16); box3("black", c, f, 0.3, 0.44, SWY + 3.06, SWY + 4.3, bottom=True)
                for k, nm in enumerate(("l_grn_off", "l_yel_off", "l_red_off")): plate("decor", nm, c + f * 0.16, f, 0.36, SWY + 3.12 + k * 0.38, SWY + 3.48 + k * 0.38, back=None)
                hq_ = c + f * 0.172; out.append("SV %.2f %.2f %.2f %.3f %.3f %d %d" % (float(hq_[0]), SWY + 3.12, float(hq_[1]), float(f[0]), float(f[1]), ci, 0)); SIG_V.append((float(hq_[0]), SWY + 3.12, float(hq_[1]), float(f[0]), float(f[1]), ci, 0))
                box3("black", c - rv * sd * 0.14, rv, 0.12, 0.36, SWY + 2.2, SWY + 2.94, bottom=True); hq_ = c - rv * sd * 0.212       # и пешеходный - лицом к переходу
                out.append("SP %.2f %.2f %.2f %.3f %.3f %d %d" % (float(hq_[0]), SWY + 2.25, float(hq_[1]), float(-rv[0] * sd), float(-rv[1] * sd), ci, 0)); SIG_P.append((float(hq_[0]), SWY + 2.25, float(hq_[1]), float(-rv[0] * sd), float(-rv[1] * sd), ci, 0))
                xstat["twin_heads"] += 1; break
dm = _dm0; _gx, _tx, _px = xm.write("cq_s5_x", 320); out += _gx + [f"C {x:.2f} {z:.2f} {r:.2f}" for x, z, r in new_circ[_c0:]]; xstat["paint_tris"] = _tx; xstat["paint_tiles"] = len(_gx)
_gb += [Point(x, z).buffer(r + 0.2) for x, z, r in new_circ[_c0:]]; _gt = _STR(_gb)
# проверка тем же правилом, что в игре (cq::blocked, радиус 0,2 м): точки через 1 м по оси и по обоим краям дорожки. Мешает край - дорожка
# с этой стороны сужается; мешает ось - дорожка (или переход) убирается.
_W2 = []; xstat["fit_dropped"] = 0; xstat["fit_narrowed"] = 0; xstat["fit_cross_dropped"] = 0
for a, b, l, r in _W:
    f_ = _fit(a, b, l, r)
    if f_ is None: xstat["fit_dropped"] += 1; continue
    if f_ != (l, r): xstat["fit_narrowed"] += 1
    _W2.append([a, b, f_[0], f_[1]])
_W = _W2; WX2 = []
xstat["w_on_road"] = sum(1 for a, b, _, _ in _W if LineString([a, b]).intersection(_RS).length > 0.5)       # шаг 5.81: должно быть 0 - через улицу только переходы
for q in WX:
    f_ = _fit(q[0:2], q[2:4], q[4], q[5])
    if f_ is None or f_[0] + f_[1] < 1.0: xstat["fit_cross_dropped"] += 1; xstat["crossings"] -= 1; xstat["crossings_signal"] -= int(q[6] >= 0); xstat["crossings_skipped"] += 1; continue
    if f_ != (q[4], q[5]): xstat["fit_narrowed"] += 1
    WX2.append(q[0:4] + (f_[0], f_[1]) + q[6:8])
WX = WX2 + _WXW
out += [f"W {a[0]:.2f} {a[1]:.2f} {b[0]:.2f} {b[1]:.2f} {l:.2f} {r:.2f}" for a, b, l, r in _W] + ["WX %.2f %.2f %.2f %.2f %.2f %.2f %d %d" % tuple(q) for q in WX]
print("XWALK", json.dumps(xstat))
open(os.path.join(ASSETS, "chongqing.txt"), "w", encoding="utf-8").write("\n".join(out) + "\n")
info = dict(heroes=hero_tris, road_tris=t_road, decor_tris=t_dec, ground_tris_removed=removed, veh_ways=len(veh), veh_len_m=round(sum(v["line"].length for v in veh)), road_m2=round(ROAD.area),
            sidewalk_m2=round(SIDE.area), kerb_m=round(ROAD.intersection(SIDE0).length), junctions=len(JUNC), major=[(round(float(j["J"][0])), round(float(j["J"][1]))) for j in MAJOR],
            floor_grid=(GW, GH), floor_bytes=os.path.getsize(os.path.join(ASSETS, "cq_floor.bin")), circles=len(new_circ), rails_L=len(new_L), paths=len(new_W),
            paths_m=round(sum(math.hypot(c - a, e - b) for a, b, c, e, l, r in new_W)), props=len(new_T), **{k: (round(v) if isinstance(v, float) else v) for k, v in stat.items()})
info.update(play=PLAY, new_buildings=len(new_stats), new_buildings_tris=new_tris, river_m2=round(river_m2), land_tris=lm.tris(), slope_tris=slope_tris, bank_parapet_m=round(bank_m), water_y=WY,
            bridges={k: {kk: vv for kk, vv in v.items() if kk not in ("rails", "walk")} for k, v in bridge_info.items()}, bridge_tris=bm_.tris(), far_buildings=far_n, vbridges=vbridge_info, far_height_est=far_est, far_tris=fm.tris(), cable=cable_info)
info["dress"] = dstat
info["finish"] = _rem_info
info["traffic"] = dict(roads=len(EDGES), roads_m=round(sum(e["len"] for e in EDGES)), nodes=len(node_ix), signal_ends=sum(1 for e in EDGES for c in e["ctl"] if c >= 0), crossings=sum(len(e["xs"]) for e in EDGES), controllers=len(SIGC), junction_ctl=sum(1 for c in SIGC if c[1] == 0), heads_v=len(SIG_V), heads_p=len(SIG_P))
info["dress_where"] = dict(lots=[(round(float(q[0][0]), 1), round(float(q[0][1]), 1), q[3], q[4], round(float(q[5].x), 1), round(float(q[5].y), 1)) for q in LOTS],
                           yards=[(round(q.centroid.x, 1), round(q.centroid.y, 1), round(q.area)) for q in YARDS], plates=PLATE_AT[:400],
                           xings=[(round(float(q.x), 1), round(float(q.y), 1), int(x["sig"]), int(x["junc"])) for q, x in zip(XC[len(XC) - len(XING):], XING)])
if LH is not None: info["luohan"] = dict(skipped=lh_skipped, props=len(LH["props"]), plot_m2=round(LH["plot"].area), hall_tris=LH["hall"].tris(), yard_tris=LH["yard"].tris(), walls=len(LH["walls"]), circles=len(LH["circles"]), axis=LH["axis"],
                                         marks={k: (round(LH["c"][0] + x, 2), round(LH["c"][1] + z, 2)) for k, (x, z) in LH["marks"].items()})
json.dump([dict(way=a, name=b, kind=c, h=e, src=f, x=x, z=z, tris=t) for a, b, c, e, f, x, z, t in sorted(new_stats, key=lambda r: (r[6], r[5]))], open(os.path.join(HERE, "street7_buildings.json"), "w", encoding="utf-8"), ensure_ascii=False, indent=0)
json.dump(info, open(os.path.join(HERE, "street5_stats.json"), "w", encoding="utf-8"), ensure_ascii=False, indent=1)
info["tris_by_mat"] = {}
for mm in list(g.t.values()) + list(dm.t.values()):
    for k, dd in mm.parts.items(): info["tris_by_mat"][k] = info["tris_by_mat"].get(k, 0) + len(dd["I"]) // 3
info["tiles"] = (len(g.t), len(dm.t)); info["parts"] = (p_road, p_dec)
print("STREET5_OK", json.dumps(info, ensure_ascii=False))
