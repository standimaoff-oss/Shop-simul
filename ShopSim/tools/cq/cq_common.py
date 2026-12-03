# ShopSim, шаг 5.67. Чунцин: общие части генераторов - сетка из четырёхугольников с материалами, запись .ssm (SSM1),
# многоугольники (площадь, упрощение, отступ, триангуляция «отрезанием ушей»).
import math, struct
import numpy as np

class Mesh:
    """Грани с плоскими нормалями; координаты игры: x - восток, y - вверх, z - юг (правая тройка)."""
    def __init__(self): self.parts = {}
    def _part(self, mat): return self.parts.setdefault(mat, {"P": [], "N": [], "U": [], "I": []})
    def poly(self, mat, p, uv, out=None):
        p = [np.asarray(q, float) for q in p]; n = np.cross(p[1] - p[0], p[-1] - p[0]); ln = np.linalg.norm(n)
        if ln < 1e-10: return
        n = n / ln
        if out is not None and float(np.dot(n, out)) < 0: p = p[::-1]; uv = list(uv)[::-1]; n = -n
        d = self._part(mat); b = len(d["P"])
        d["P"].extend(p); d["N"].extend([n] * len(p)); d["U"].extend([tuple(q) for q in uv])
        for i in range(1, len(p) - 1): d["I"].extend([b, b + i, b + i + 1])
    def quads(self): return sum(len(d["I"]) // 6 for d in self.parts.values())
    def tris(self): return sum(len(d["I"]) // 3 for d in self.parts.values())

def write_ssm(path, mesh, mats):
    """mats: имя материала -> (файл текстуры, флаги). Куски не больше 60000 вершин (индексы u16)."""
    chunks = []
    for mat, d in mesh.parts.items():
        P = np.array(d["P"], float); N = np.array(d["N"], float); U = np.array(d["U"], float); I = np.array(d["I"], int)
        if not len(I): continue
        tex, flags = mats[mat]
        tri = I.reshape(-1, 3); start = 0
        while start < len(tri):
            sub = tri[start:start + 20000]; start += 20000
            used, inv = np.unique(sub.reshape(-1), return_inverse=True)
            chunks.append((tex, flags, P[used], N[used], U[used], inv.astype(np.uint16)))
    allp = np.concatenate([c[2] for c in chunks])
    with open(path, "wb") as f:
        f.write(b"SSM1"); f.write(struct.pack("<I", len(chunks))); f.write(struct.pack("<6f", *allp.min(0), *allp.max(0)))
        for tex, flags, P, N, U, I in chunks:
            nm = tex.encode(); pmin, pmax = P.min(0), P.max(0); umin, umax = U.min(0), U.max(0)
            f.write(struct.pack("<B", len(nm))); f.write(nm)
            f.write(struct.pack("<III", flags, len(P), I.size)); f.write(struct.pack("<10f", *pmin, *pmax, *umin, *umax))
            v = np.zeros(len(P), dtype=[("p", "<u2", 3), ("n", "i1", 3), ("z", "u1"), ("t", "<u2", 2)])
            v["p"] = np.round((P - pmin) / np.maximum(pmax - pmin, 1e-9) * 65535)
            v["n"] = np.round(np.clip(N, -1, 1) * 127)
            v["t"] = np.round((U - umin) / np.maximum(umax - umin, 1e-9) * 65535)
            f.write(v.tobytes()); f.write(I.astype("<u2").tobytes())
    return sum(c[5].size // 3 for c in chunks), len(chunks)

# ---------------------------------------------------------------- многоугольники в плане (x, z)
def area2(p): return sum(p[i][0] * p[(i + 1) % len(p)][1] - p[(i + 1) % len(p)][0] * p[i][1] for i in range(len(p))) / 2.0
def orient(p):
    """Положительная площадь: наружная нормаль ребра a->b равна (dz, -dx)."""
    p = [tuple(q) for q in p]
    if len(p) > 1 and math.hypot(p[0][0] - p[-1][0], p[0][1] - p[-1][1]) < 1e-6: p = p[:-1]
    return p if area2(p) > 0 else p[::-1]
def simplify(p, min_len=1.5, min_turn=7.0):
    p = list(p); changed = True
    while changed and len(p) > 4:
        changed = False
        for i in range(len(p)):
            a, b, c = p[i - 1], p[i], p[(i + 1) % len(p)]
            l1 = math.hypot(b[0] - a[0], b[1] - a[1]); l2 = math.hypot(c[0] - b[0], c[1] - b[1])
            if l1 < 1e-6 or l2 < 1e-6: del p[i]; changed = True; break
            cs = ((b[0] - a[0]) * (c[0] - b[0]) + (b[1] - a[1]) * (c[1] - b[1])) / (l1 * l2)
            turn = math.degrees(math.acos(max(-1.0, min(1.0, cs))))
            if turn < min_turn or (min(l1, l2) < min_len and turn < 40.0): del p[i]; changed = True; break
    return p
def edges(p):
    """-> список (a, b, n, t, L): концы, наружная нормаль, направление, длина."""
    out = []
    for i in range(len(p)):
        a = np.array(p[i], float); b = np.array(p[(i + 1) % len(p)], float); d = b - a; L = float(np.linalg.norm(d))
        if L < 1e-6: continue
        t = d / L; out.append((a, b, np.array([t[1], -t[0]]), t, L))
    return out
def inset(p, d):
    """Сдвиг рёбер внутрь на d (пересечение соседних сдвинутых прямых); при вырождении - исходная вершина, сдвинутая по биссектрисе."""
    E = edges(p); n = len(E); out = []
    for i in range(n):
        a0, b0, n0, t0, _ = E[i - 1]; a1, b1, n1, t1, _ = E[i]
        p0 = a0 - n0 * d; p1 = a1 - n1 * d; den = t0[0] * t1[1] - t0[1] * t1[0]
        if abs(den) < 0.05: q = a1 - (n0 + n1) / max(np.linalg.norm(n0 + n1), 1e-6) * d
        else:
            s = ((p1[0] - p0[0]) * t1[1] - (p1[1] - p0[1]) * t1[0]) / den; q = p0 + t0 * s
            if np.linalg.norm(q - a1) > 4.0 * abs(d) + 0.5: q = a1 - (n0 + n1) / max(np.linalg.norm(n0 + n1), 1e-6) * d
        out.append((float(q[0]), float(q[1])))
    return out
def scale_poly(p, s, c=None):
    if c is None: c = centroid(p)
    return [(c[0] + (x - c[0]) * s, c[1] + (z - c[1]) * s) for x, z in p]
def centroid(p):
    a = area2(p); cx = cz = 0.0
    for i in range(len(p)):
        x0, z0 = p[i]; x1, z1 = p[(i + 1) % len(p)]; k = x0 * z1 - x1 * z0; cx += (x0 + x1) * k; cz += (z0 + z1) * k
    return (cx / (6 * a), cz / (6 * a)) if abs(a) > 1e-9 else (sum(q[0] for q in p) / len(p), sum(q[1] for q in p) / len(p))
def inside(p, x, z):
    c = False
    for i in range(len(p)):
        x0, z0 = p[i]; x1, z1 = p[(i + 1) % len(p)]
        if (z0 > z) != (z1 > z) and x < x0 + (z - z0) * (x1 - x0) / (z1 - z0): c = not c
    return c
def triangulate(p):
    """Отрезание ушей; p с положительной площадью. -> список троек индексов."""
    idx = list(range(len(p))); tris = []; guard = 0
    def cross(o, a, b): return (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0])
    while len(idx) > 3 and guard < 20000:
        guard += 1; done = False
        for k in range(len(idx)):
            i0, i1, i2 = idx[k - 1], idx[k], idx[(k + 1) % len(idx)]; a, b, c = p[i0], p[i1], p[i2]
            if cross(a, b, c) <= 1e-9: continue
            ok = True
            for j in idx:
                if j in (i0, i1, i2): continue
                q = p[j]
                if cross(a, b, q) >= -1e-9 and cross(b, c, q) >= -1e-9 and cross(c, a, q) >= -1e-9: ok = False; break
            if ok: tris.append((i0, i1, i2)); del idx[k]; done = True; break
        if not done: del idx[0]            # вырожденный остаток - пропускаем вершину
    if len(idx) == 3: tris.append(tuple(idx))
    return tris
