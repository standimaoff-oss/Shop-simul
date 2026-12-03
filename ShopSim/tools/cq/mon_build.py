# ShopSim, шаг 5.67. Чунцин: памятник «Цзефанбэй» (抗战胜利纪功碑暨人民解放纪念碑), этап 1-3 регламента
# TZ_SKILL_Blender_UV_Texturing_ArenaAI.md: геометрия (bmesh), развёртка по квадрантам 2x2, карты uv_layout / uv_mask / edge_guide.
#   blender -b --factory-startup --python tools/cq/mon_build.py -- <рабочая папка>
# Размеры по открытым описаниям (dfz.cq.gov.cn, whlyw.cq.gov.cn): восьмигранник со стороной 2,55 м, общая высота 27,5 м,
# круглая площадка радиусом 10 м и высотой 1,6 м (её строит игра), часы на четырёх гранях, обращённых к улицам,
# по пять окон на остальных четырёх. Остальное (высоты поясов, выступы) - по фотографиям, на глаз.
# Начало координат - верх площадки под осью памятника; лицевая грань (с надписью) смотрит в -Y; Z вверх; метры.
import bpy, bmesh, math, sys, json, os
from mathutils import Vector
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
OUT = sys.argv[sys.argv.index("--") + 1]

SIDE = 2.55
F_SH = SIDE * (1 + math.sqrt(2))            # 6,156 м между противоположными гранями ствола
Z_PED = 4.6                                  # верх цоколя
Z_SH1 = 19.0                                 # верх ствола
Z_CL0, Z_CL1 = 19.9, 22.1                    # пояс часов
Z_DECK = 22.45                               # пол смотровой площадки
Z_LAN = 24.6                                 # верх фонаря
Z_TOP = 25.9                                 # верх шлема (27,5 м от мостовой вместе с площадкой 1,6 м)
TAGS = {}                                    # номер метки -> имя (для развёртки и рисования поверх)
def tag_id(name):
    if name not in TAGS: TAGS[name] = len(TAGS) + 1
    return TAGS[name]

def oct_dirs():
    """8 граней: нормаль n, касательная t (вправо, если смотреть на грань снаружи); грань 0 смотрит в -Y."""
    out = []
    for k in range(8):
        a = math.radians(-90 + 45 * k)
        n = Vector((math.cos(a), math.sin(a), 0)); t = Vector((-n.y, n.x, 0))
        out.append((n, t))
    return out
DIRS = oct_dirs()
CLOCK_FACES = (0, 2, 4, 6)                   # к улицам; на грани 0 - надпись
def half_side(F): return F / 2 * math.tan(math.radians(22.5))

class Part:
    def __init__(self, name):
        self.name = name; self.bm = bmesh.new(); self.tag = self.bm.faces.layers.int.new("tag"); self.kl = self.bm.faces.layers.int.new("k"); self.k = -1
    def quad(self, p0, p1, p2, p3, tag=0):
        vs = [self.bm.verts.new(p) for p in (p0, p1, p2, p3)]
        f = self.bm.faces.new(vs); f[self.tag] = tag; f[self.kl] = self.k; return f
    def poly(self, pts, tag=0):
        f = self.bm.faces.new([self.bm.verts.new(p) for p in pts]); f[self.tag] = tag; f[self.kl] = self.k; return f
    def panel(self, o, u, v, W, H, openings=(), depth=0.0, tag=0, back_tag=0):
        """Плоская панель W x H из точки o (u вправо, v вверх; нормаль = u x v наружу) с прямоугольными проёмами
        (x, y, w, h) глубиной depth: стенки проёма и дно (метка back_tag)."""
        n = u.cross(v).normalized()
        xs = sorted(set([0.0, W] + [c for (x, y, w, h) in openings for c in (x, x + w)]))
        ys = sorted(set([0.0, H] + [c for (x, y, w, h) in openings for c in (y, y + h)]))
        def inside(cx, cy): return any(x < cx < x + w and y < cy < y + h for (x, y, w, h) in openings)
        P = lambda x, y, d=0.0: o + u * x + v * y - n * d
        for i in range(len(xs) - 1):
            for j in range(len(ys) - 1):
                if inside((xs[i] + xs[i + 1]) / 2, (ys[j] + ys[j + 1]) / 2): continue
                self.quad(P(xs[i], ys[j]), P(xs[i + 1], ys[j]), P(xs[i + 1], ys[j + 1]), P(xs[i], ys[j + 1]), tag)
        for (x, y, w, h) in openings:
            if depth <= 0: continue
            self.quad(P(x, y), P(x, y, depth), P(x, y + h, depth), P(x, y + h), tag)                          # левая стенка
            self.quad(P(x + w, y, depth), P(x + w, y), P(x + w, y + h), P(x + w, y + h, depth), tag)          # правая
            self.quad(P(x, y), P(x + w, y), P(x + w, y, depth), P(x, y, depth), tag)                          # низ
            self.quad(P(x, y + h, depth), P(x + w, y + h, depth), P(x + w, y + h), P(x, y + h), tag)          # верх
            self.quad(P(x, y, depth), P(x + w, y, depth), P(x + w, y + h, depth), P(x, y + h, depth), back_tag)
    def box(self, c, ax, ay, az, sx, sy, sz, tag=0, bottom=False, top=True):
        """Брус: середина нижней грани c, оси ax, ay (в плане), az вверх; размеры sx, sy, sz."""
        P = lambda i, j, k: c + ax * (sx / 2 * i) + ay * (sy / 2 * j) + az * (sz * k)
        self.quad(P(-1, -1, 0), P(1, -1, 0), P(1, -1, 1), P(-1, -1, 1), tag)
        self.quad(P(1, -1, 0), P(1, 1, 0), P(1, 1, 1), P(1, -1, 1), tag)
        self.quad(P(1, 1, 0), P(-1, 1, 0), P(-1, 1, 1), P(1, 1, 1), tag)
        self.quad(P(-1, 1, 0), P(-1, -1, 0), P(-1, -1, 1), P(-1, 1, 1), tag)
        if top: self.quad(P(-1, -1, 1), P(1, -1, 1), P(1, 1, 1), P(-1, 1, 1), tag)
        if bottom: self.quad(P(-1, 1, 0), P(1, 1, 0), P(1, -1, 0), P(-1, -1, 0), tag)
    def oct_ring(self, F0, z0, F1, z1, tag=0):
        """Пояс восьмигранника от (F0, z0) до (F1, z1): 8 граней (стенка, скос или горизонтальная полка)."""
        for kk, (n, t) in enumerate(DIRS):
            self.k = kk
            h0, h1 = half_side(F0), half_side(F1)
            a0 = n * (F0 / 2) - t * h0 + Vector((0, 0, z0)); b0 = n * (F0 / 2) + t * h0 + Vector((0, 0, z0))
            a1 = n * (F1 / 2) - t * h1 + Vector((0, 0, z1)); b1 = n * (F1 / 2) + t * h1 + Vector((0, 0, z1))
            self.quad(a0, b0, b1, a1, tag)
        self.k = -1
    def oct_cap(self, F, z, tag=0, up=True):
        pts = []
        for (n, t) in DIRS:
            pts.append(n * (F / 2) - t * half_side(F) + Vector((0, 0, z)))
        self.poly(pts if up else pts[::-1], tag)
    def finish(self, bevel=0.0, min_angle=30.0):
        bm = self.bm
        bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=0.0005)
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        if bevel > 0:
            es = [e for e in bm.edges if len(e.link_faces) == 2 and e.calc_face_angle_signed() > math.radians(min_angle)]
            if es: bmesh.ops.bevel(bm, geom=es, offset=bevel, offset_type='OFFSET', segments=1, profile=0.5, affect='EDGES', clamp_overlap=True)
        me = bpy.data.meshes.new(self.name); bm.to_mesh(me)
        ob = bpy.data.objects.new(self.name, me); bpy.context.scene.collection.objects.link(ob)
        return ob

Z = Vector((0, 0, 1))
# ------------------------------------------------------------------ ствол: 8 граней, по углам - лопатки (выступ 10 см)
shaft = Part("Mon_Shaft")
PIL_W, PIL_D = 0.46, 0.10
WIN_W, WIN_H = 0.62, 1.05
for k, (n, t) in enumerate(DIRS):
    shaft.k = k
    hs = SIDE / 2
    base = n * (F_SH / 2) + Z * Z_PED
    H = Z_SH1 - Z_PED
    wl = hs - PIL_W                                   # половина ширины утопленного поля
    ops = []
    if k not in CLOCK_FACES:                          # пять окон с решёткой
        for i in range(5): ops.append((wl - WIN_W / 2, 1.5 + i * 2.55, WIN_W, WIN_H))
    shaft.panel(base - t * wl, t, Z, 2 * wl, H, ops, 0.16, tag_id("inscription") if k == 0 else 0, tag_id("window"))
    for s in (-1, 1):                                 # уступ и лицо лопатки по обе стороны поля
        e0 = base + t * (s * wl); e1 = e0 + n * PIL_D
        c1 = base + t * (s * hs) + n * PIL_D + t * (s * PIL_D * math.tan(math.radians(22.5)))    # наружный угол лопатки
        if s < 0:
            shaft.quad(e1, e0, e0 + Z * H, e1 + Z * H)
            shaft.quad(c1, e1, e1 + Z * H, c1 + Z * H, tag_id("pilaster"))
        else:
            shaft.quad(e0, e1, e1 + Z * H, e0 + Z * H)
            shaft.quad(e1, c1, c1 + Z * H, e1 + Z * H, tag_id("pilaster"))
ob_shaft = shaft.finish(bevel=0.022, min_angle=55)

# ------------------------------------------------------------------ цоколь: восьмигранник, восемь каменных столбов, плиты с надписями, дверь
stone = Part("Mon_Stone")
F_P = 7.0
stone.oct_ring(F_P + 0.5, 0.0, F_P + 0.5, 0.45)                 # нижний пояс
stone.oct_ring(F_P + 0.5, 0.45, F_P, 0.60)
for k, (n, t) in enumerate(DIRS):                               # стены цоколя; на лицевой грани - дверь
    stone.k = k
    hs = half_side(F_P); o = n * (F_P / 2) - t * hs + Z * 0.60
    ops = [(hs - 0.65, 0.0, 1.30, 2.30)] if k == 0 else []
    stone.panel(o, t, Z, 2 * hs, 3.25, ops, 0.35, 0, tag_id("door"))
    if k != 0:                                                  # плита с надписью (выступает на 5 см)
        c = n * (F_P / 2) + Z * 1.05
        stone.box(c + n * 0.025, t, n, Z, 1.45, 0.05, 2.25, tag_id("tablet"))
stone.oct_ring(F_P, 3.85, F_P + 0.36, 4.05)                     # карниз в два уступа
stone.oct_ring(F_P + 0.36, 4.05, F_P + 0.36, 4.30)
stone.oct_ring(F_P + 0.36, 4.30, F_P + 0.70, 4.42)
stone.oct_ring(F_P + 0.70, 4.42, F_P + 0.70, Z_PED)
stone.oct_ring(F_P + 0.70, Z_PED, F_SH - 0.1, Z_PED + 0.001)    # верхняя полка до ствола
for k in range(8):                                              # столбы по углам (с уступом и шапкой)
    stone.k = 8 + k                                             # 8..15 - столбы (у них своя пара образцов)
    a = math.radians(-90 + 45 * k + 22.5)
    r = Vector((math.cos(a), math.sin(a), 0)); q = Vector((-r.y, r.x, 0))
    Rc = F_P / 2 / math.cos(math.radians(22.5))
    c = r * (Rc + 0.05)
    stone.box(c, q, r, Z, 1.30, 1.10, 0.55, tag_id("pier"))
    stone.box(c + Z * 0.55, q, r, Z, 1.10, 0.92, 3.95, tag_id("pier"))
    stone.box(c + Z * 4.50, q, r, Z, 1.26, 1.06, 0.26, tag_id("pier"))
    stone.box(c + Z * 4.76, q, r, Z, 0.90, 0.74, 0.50, tag_id("pier"))
    stone.box(c + Z * 5.26, q, r, Z, 0.62, 0.50, 0.22, tag_id("pier"))
ob_stone = stone.finish(bevel=0.03, min_angle=55)

# ------------------------------------------------------------------ верх: карниз, пояс часов, площадка, фонарь, шлем
top = Part("Mon_Top")
F_C = 7.05
top.oct_ring(F_SH + 0.2, Z_SH1, F_SH + 0.2, Z_SH1 + 0.22)                    # три уступа карниза
top.oct_ring(F_SH + 0.2, Z_SH1 + 0.22, F_SH + 0.55, Z_SH1 + 0.34)
top.oct_ring(F_SH + 0.55, Z_SH1 + 0.34, F_SH + 0.55, Z_SH1 + 0.56)
top.oct_ring(F_SH + 0.55, Z_SH1 + 0.56, F_C, Z_SH1 + 0.70)
top.oct_ring(F_C, Z_SH1 + 0.70, F_C, Z_CL0)
top.oct_ring(F_SH + 0.2, Z_SH1, F_SH - 0.3, Z_SH1 - 0.001)                   # подшивка снизу
for k, (n, t) in enumerate(DIRS):                                            # пояс часов: на 4 гранях ниша под циферблат, на 4 - рельеф
    top.k = k
    hs = half_side(F_C); o = n * (F_C / 2) - t * hs + Z * Z_CL0
    Hc = Z_CL1 - Z_CL0
    if k in CLOCK_FACES: top.panel(o, t, Z, 2 * hs, Hc, [(hs - 0.95, 0.15, 1.90, 1.90)], 0.10, 0, tag_id("clock_niche"))
    else:
        top.panel(o, t, Z, 2 * hs, Hc)
        top.box(n * (F_C / 2 + 0.03) + Z * (Z_CL0 + 0.35), t, n, Z, 1.70, 0.06, 1.50, tag_id("relief"))
F_D = 7.7
top.oct_ring(F_C, Z_CL1, F_D, Z_CL1 + 0.14)                                  # плита площадки
top.oct_ring(F_D, Z_CL1 + 0.14, F_D, Z_DECK)
top.oct_ring(F_D, Z_DECK, F_D - 0.36, Z_DECK + 0.001)                        # верх плиты под ограждением
top.oct_ring(F_D - 0.02, Z_DECK, F_D - 0.02, Z_DECK + 0.95, tag_id("parapet"))            # ограждение: наружная стенка, верх, внутренняя стенка
top.oct_ring(F_D - 0.02, Z_DECK + 0.95, F_D - 0.34, Z_DECK + 0.951)
top.oct_ring(F_D - 0.34, Z_DECK + 0.95, F_D - 0.34, Z_DECK, tag_id("parapet_in"))
top.oct_ring(F_D - 0.34, Z_DECK + 0.001, 4.0, Z_DECK + 0.002, tag_id("deck"))              # пол площадки
F_L = 4.0
for k, (n, t) in enumerate(DIRS):                                            # фонарь: в каждой грани - застеклённый проём
    top.k = k
    hs = half_side(F_L); o = n * (F_L / 2) - t * hs + Z * Z_DECK
    top.panel(o, t, Z, 2 * hs, Z_LAN - Z_DECK, [(hs - 0.52, 0.55, 1.04, 1.25)], 0.12, 0, tag_id("glass"))
top.oct_ring(F_L, Z_LAN, F_L + 0.5, Z_LAN + 0.12)
top.oct_ring(F_L + 0.5, Z_LAN + 0.12, F_L + 0.5, Z_LAN + 0.30)
prof = [(F_L + 0.5, Z_LAN + 0.30), (F_L + 0.10, Z_LAN + 0.34), (F_L - 0.25, Z_LAN + 0.62), (F_L - 1.0, Z_LAN + 0.90), (F_L - 2.1, Z_LAN + 1.10),
        (F_L - 3.0, Z_LAN + 1.22), (0.55, Z_TOP - 0.05), (0.40, Z_TOP + 0.25), (0.02, Z_TOP + 0.30)]
for (a, b) in zip(prof[:-1], prof[1:]): top.oct_ring(a[0], a[1], b[0], b[1], tag_id("dome"))
ob_top = top.finish(bevel=0.02, min_angle=55)

# ------------------------------------------------------------------ детали: циферблаты, стрелки, решётки окон, дверь, мачта с флюгером
det = Part("Mon_Details")
def disc(part, c, n, t, r, seg, tag, depth=0.0):
    pts = [c + t * (r * math.cos(2 * math.pi * i / seg)) + Z * (r * math.sin(2 * math.pi * i / seg)) for i in range(seg)]
    part.poly(pts, tag)
    if depth > 0:
        for i in range(seg):
            a, b = pts[i], pts[(i + 1) % seg]
            part.quad(a - n * depth, b - n * depth, b, a, tag_id("metal"))
for k in CLOCK_FACES:
    det.k = k
    n, t = DIRS[k]
    c = n * (F_C / 2 - 0.10 + 0.05) + Z * (Z_CL0 + 1.10)
    disc(det, c, n, t, 0.88, 28, tag_id("dial"), 0.05)
    for (ang, L, w) in ((math.radians(90 - 305), 0.45, 0.07), (math.radians(90 - 60), 0.70, 0.05)):      # 10:10
        d = t * math.cos(ang) + Z * math.sin(ang); s = t * (-math.sin(ang)) + Z * math.cos(ang)
        o = c + n * 0.012
        det.quad(o - s * (w / 2) - d * 0.08, o + s * (w / 2) - d * 0.08, o + s * (w / 2) + d * L, o - s * (w / 2) + d * L, tag_id("metal"))
for k, (n, t) in enumerate(DIRS):                                            # решётки окон: рама и переплёт (бетон)
    if k in CLOCK_FACES: continue
    det.k = k
    for i in range(5):
        cz = Z_PED + 1.5 + i * 2.55
        c0 = n * (F_SH / 2 - 0.09)
        for dx in (-0.155, 0.155): det.box(c0 + t * dx + Z * cz, t, n, Z, 0.045, 0.05, WIN_H, tag_id("lattice"), top=False)
        for dz in (0.26, 0.525, 0.79): det.box(c0 + Z * (cz + dz - 0.022), t, n, Z, WIN_W, 0.05, 0.045, tag_id("lattice"))
n0, t0 = DIRS[0]
det.k = -1
for s in (-1, 1):                                                            # створки двери
    det.box(n0 * (F_P / 2 - 0.30) + t0 * (s * 0.325) + Z * 0.60, t0, n0, Z, 0.62, 0.06, 2.26, tag_id("door_leaf"))
det.box(Vector((0, 0, Z_TOP + 0.25)), Vector((1, 0, 0)), Vector((0, 1, 0)), Z, 0.09, 0.09, 2.7, tag_id("metal"))      # мачта
det.box(Vector((0, 0, Z_TOP + 1.25)), Vector((1, 0, 0)), Vector((0, 1, 0)), Z, 1.50, 0.05, 0.05, tag_id("metal"))     # перекладины: стороны света
det.box(Vector((0, 0, Z_TOP + 1.30)), Vector((0, 1, 0)), Vector((1, 0, 0)), Z, 1.50, 0.05, 0.05, tag_id("metal"))
det.box(Vector((0.18, 0, Z_TOP + 2.45)), Vector((1, 0, 0)), Vector((0, 1, 0)), Z, 0.95, 0.03, 0.34, tag_id("metal"))  # флюгер
for a in range(3):                                                           # чашки анемометра
    d = Vector((math.cos(a * 2.094), math.sin(a * 2.094), 0))
    det.box(d * 0.30 + Z * (Z_TOP + 1.95), d, Vector((-d.y, d.x, 0)), Z, 0.16, 0.16, 0.14, tag_id("metal"))
    det.box(d * 0.15 + Z * (Z_TOP + 2.00), d, Vector((-d.y, d.x, 0)), Z, 0.30, 0.03, 0.03, tag_id("metal"))
ob_det = det.finish(bevel=0.0)

objs = [ob_shaft, ob_stone, ob_top, ob_det]
QUAD = {"Mon_Shaft": (0.0, 0.5), "Mon_Stone": (0.5, 0.5), "Mon_Top": (0.0, 0.0), "Mon_Details": (0.5, 0.0)}      # Q1, Q2, Q3, Q4

# ------------------------------------------------------------------ этап 2: развёртка. Острова - связные куски с близкими нормалями,
# каждый проецируется на свою плоскость (верх модели - верх острова), масштаб в квадранте единый, раскладка полками.
def master_k(k):
    """Грань-образец: лицевая (0) своя; остальные чётные берут рисунок грани 2, нечётные - грани 1; столбы 8..15 - двух образцов (8 и 9)."""
    if k < 0 or k == 0: return k
    if k >= 8: return 8 + (k - 8) % 2
    return 2 if k % 2 == 0 else 1
def rotz(v, steps):
    a = math.radians(45.0 * steps); c, s_ = math.cos(a), math.sin(a)
    return Vector((v.x * c - v.y * s_, v.x * s_ + v.y * c, v.z))
def unwrap(ob, qx, qy, margin_px=6, res=1024):
    bm = bmesh.new(); bm.from_mesh(ob.data); bm.faces.ensure_lookup_table()
    uvl = bm.loops.layers.uv.verify(); tagl = bm.faces.layers.int.get("tag"); kl = bm.faces.layers.int.get("k")
    seen = set(); islands = []
    for f0 in bm.faces:
        if f0.index in seen: continue
        seen.add(f0.index); grp = [f0]; stack = [f0]; n0 = f0.normal.copy()
        while stack:
            f = stack.pop()
            for e in f.edges:
                for g in e.link_faces:
                    if g.index in seen or g[tagl] != f0[tagl] or g[kl] != f0[kl]: continue
                    if g.normal.angle(n0, 3.2) < math.radians(40.0):
                        seen.add(g.index); grp.append(g); stack.append(g)
        k = f0[kl]; mk = master_k(k); back = -(k - mk)                 # повернуть к образцу
        n = Vector((0, 0, 0)); c = Vector((0, 0, 0)); ar = 0.0
        for f in grp:
            a = f.calc_area(); n += f.normal * a; c += f.calc_center_median() * a; ar += a
        n = rotz(n.normalized() if n.length > 1e-9 else n0, back); c = rotz(c / max(ar, 1e-12), back)
        if abs(n.z) < 0.92: u = Z.cross(n).normalized(); v = n.cross(u).normalized()
        else: u = Vector((1, 0, 0)); v = Vector((0, 1, 0)) if n.z > 0 else Vector((0, -1, 0))
        co = {l.index: rotz(l.vert.co, back) for f in grp for l in f.loops}
        us = [p.dot(u) for p in co.values()]; vs = [p.dot(v) for p in co.values()]
        islands.append({"faces": grp, "u": u, "v": v, "u0": min(us), "v0": min(vs), "w": max(us) - min(us), "h": max(vs) - min(vs), "tag": f0[tagl],
                        "k": k, "mk": mk, "co": co, "key": (mk, f0[tagl], round(c.x, 2), round(c.y, 2), round(c.z, 2), round(ar, 3)), "c": c})
    masters = {}
    for isl in islands:
        if isl["k"] == isl["mk"]: masters[isl["key"]] = isl
    own = [isl for isl in islands if isl["k"] == isl["mk"] or isl["key"] not in masters]         # без образца - свой остров
    shared = len(islands) - len(own)
    def pack(scale):
        x = y = margin_px; row = 0; pos = []
        for isl in sorted(own, key=lambda i: -i["h"]):
            w = isl["w"] * scale + margin_px; h = isl["h"] * scale + margin_px
            if w > res - margin_px: return None
            if x + w > res: x = margin_px; y += row; row = 0
            if y + h > res: return None
            pos.append((isl, x, y)); x += w; row = max(row, h)
        return pos
    lo, hi = 1.0, 600.0
    for _ in range(40):
        mid = (lo + hi) / 2
        if pack(mid): lo = mid
        else: hi = mid
    scale = lo; pos = pack(scale); meta = []
    for isl, x, y in pos: isl["xy"] = (x, y)
    for isl in islands:
        m = isl if "xy" in isl else masters[isl["key"]]
        x, y = m["xy"]
        for f in isl["faces"]:
            for l in f.loops:
                p = isl["co"][l.index]
                px = x + (p.dot(m["u"]) - m["u0"]) * scale; py = y + (p.dot(m["v"]) - m["v0"]) * scale
                l[uvl].uv = (qx + px / res * 0.5, qy + py / res * 0.5)
        if m is isl:
            meta.append({"tag": isl["tag"], "k": isl["k"], "uv": [qx + x / res * 0.5, qy + y / res * 0.5, isl["w"] * scale / res * 0.5, isl["h"] * scale / res * 0.5],
                         "c": [round(isl["c"].x, 3), round(isl["c"].y, 3), round(isl["c"].z, 3)], "wm": round(isl["w"], 3), "hm": round(isl["h"], 3)})
    bm.to_mesh(ob.data); bm.free()
    print("   own islands", len(own), "shared", shared)
    return scale, meta
info = {"tags": TAGS, "objects": {}}
for ob in objs:
    qx, qy = QUAD[ob.name]
    sc, meta = unwrap(ob, qx, qy)
    info["objects"][ob.name] = {"px_per_m_at_1024": round(sc, 2), "islands": meta, "faces": len(ob.data.polygons)}
    print("UV", ob.name, "faces", len(ob.data.polygons), "islands", len(meta), "px/m", round(sc, 1))
json.dump(info, open(os.path.join(OUT, "guides", "islands.json"), "w"), ensure_ascii=False)

# ------------------------------------------------------------------ этап 3: карты обёртки и рёбер (модуль 4.1 регламента)
from skill_mod1 import export_uv_and_edge_guides
bpy.context.view_layer.update()
export_uv_and_edge_guides(objs, os.path.join(OUT, "guides"), res=2048)
bpy.context.preferences.filepaths.save_version = 0
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, "export", "monument_base.blend"))
print("BUILD_OK tris", sum(len(p.vertices) - 2 for ob in objs for p in ob.data.polygons))
