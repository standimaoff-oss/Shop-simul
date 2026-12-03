#!/usr/bin/env python3
"""ShopSim, шаг 5.12: новые ели. Модели и текстуры строятся целиком здесь, без загрузок (нужны только numpy и PIL).

  spruce / spruce_m      - ель обыкновенная: тёмная, ветви мутовками, опущены вниз, концы приподняты
  spruce_b / spruce_b_m  - голубая ель, какие сажают у административных зданий: плотный ровный конус до земли

Каждая ветвь - «домик» из двух пластин с еловой лапой (ось ветви - конёк, половины свисают в стороны), поэтому дерево
объёмное с любой стороны, а не набор плоских карточек. *_m - упрощённая модель для средней дистанции.
Листовой флаг 4 (свой оттенок у каждого дерева, мягкий свет, снег на лапах) + флаг 32 «вечнозелёное»: не желтеет и не облетает.

Запуск:  cd tools && python3 make_spruce.py
"""
import math, os, random, struct
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "assets", "models")
F_ALPHA, F_TWOSIDED, F_FOLIAGE, F_EVERGREEN = 1, 2, 4, 32


def write_ssm(name, parts):
    allp = np.concatenate([p["pos"] for p in parts])
    with open(os.path.join(OUT, name + ".ssm"), "wb") as f:
        f.write(b"SSM1"); f.write(struct.pack("<I", len(parts))); f.write(struct.pack("<6f", *allp.min(0), *allp.max(0)))
        for p in parts:
            pos, nrm, uv, idx = p["pos"], p["nrm"], p["uv"], p["idx"]
            assert len(pos) < 65535
            nm = p["tex"].encode()
            pmin, pmax, umin, umax = pos.min(0), pos.max(0), uv.min(0), uv.max(0)
            f.write(struct.pack("<B", len(nm))); f.write(nm)
            f.write(struct.pack("<III", p["flags"], len(pos), idx.size))
            f.write(struct.pack("<10f", *pmin, *pmax, *umin, *umax))
            v = np.zeros(len(pos), dtype=[("p", "<u2", 3), ("n", "i1", 3), ("z", "u1"), ("t", "<u2", 2)])
            v["p"] = np.round((pos - pmin) / np.maximum(pmax - pmin, 1e-9) * 65535)
            v["n"] = np.round(np.clip(nrm, -1, 1) * 127)
            v["t"] = np.round((uv - umin) / np.maximum(umax - umin, 1e-9) * 65535)
            f.write(v.tobytes()); f.write(idx.astype("<u2").tobytes())
    return sum(p["idx"].size for p in parts) // 3


class Mesh:
    def __init__(self):
        self.pos, self.nrm, self.uv, self.idx = [], [], [], []

    def quad(self, p, n, t):
        b = len(self.pos)
        self.pos += [tuple(x) for x in p]; self.nrm += [tuple(x) for x in n]; self.uv += [tuple(x) for x in t]
        self.idx += [b, b + 1, b + 2, b, b + 2, b + 3]

    def part(self, tex, flags):
        return dict(pos=np.asarray(self.pos, np.float32), nrm=np.asarray(self.nrm, np.float32), uv=np.asarray(self.uv, np.float32),
                    idx=np.asarray(self.idx, np.int64), tex=tex, flags=flags)


def unit(v):
    v = np.asarray(v, float)
    return v / max(np.linalg.norm(v), 1e-9)


# ------------------------------------------------------------------ текстура еловой лапы
def bough_texture(path, palette, seed, size=(256, 512)):
    """Лапа сверху: ось снизу вверх (v = 0 у ствола - низ картинки), боковые веточки ёлочкой, всё в хвое."""
    rnd = random.Random(seed)
    S = 3
    W, H = size[0] * S, size[1] * S
    im = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    dark, mid, light, tip, wood = palette

    def mix(a, b, k):
        return tuple(int(a[i] + (b[i] - a[i]) * k) for i in range(3))

    def needles(x0, y0, x1, y1, shade, nl, dens):
        L = math.hypot(x1 - x0, y1 - y0)
        if L < 1: return
        ux, uy = (x1 - x0) / L, (y1 - y0) / L
        n = max(3, int(L / (dens * S)))
        for i in range(n + 1):
            k = i / n
            px, py = x0 + (x1 - x0) * k, y0 + (y1 - y0) * k
            fresh = max(0.0, (k - 0.72) / 0.28)
            for side in (-1, 1):
                a = rnd.uniform(0.75, 1.15) * side
                ca, sa = math.cos(a), math.sin(a)
                dx, dy = ux * ca - uy * sa, ux * sa + uy * ca
                ln = nl * S * rnd.uniform(0.7, 1.15) * (1.0 - 0.35 * k)
                col = mix(mix(dark, mid, rnd.random()), light, rnd.random() * 0.55 * shade)
                col = mix(col, tip, fresh * rnd.uniform(0.3, 0.9))
                col = tuple(int(c * (0.62 + 0.38 * shade)) for c in col)
                d.line([px, py, px + dx * ln, py + dy * ln], fill=col + (255,), width=max(1, int(1.6 * S)))

    def twig(x0, y0, ang, L, depth, shade):
        x1, y1 = x0 + math.sin(ang) * L, y0 - math.cos(ang) * L
        if depth < 2 and L > 26 * S:
            n = int(L / (12 * S))
            for i in range(1, n + 1):
                k = i / (n + 1)
                for side in (-1, 1):
                    if rnd.random() < 0.12: continue
                    sub = L * (0.50 - 0.30 * k) * rnd.uniform(0.75, 1.1)
                    twig(x0 + (x1 - x0) * k, y0 + (y1 - y0) * k, ang + side * rnd.uniform(0.62, 0.85), sub, depth + 1, shade * 0.93 + 0.07 * k)
        d.line([x0, y0, x1, y1], fill=wood + (255,), width=max(1, int((3.2 - depth) * S)))
        needles(x0, y0, x1, y1, shade, 9.5 - 1.5 * depth, 1.9)

    # главная ось и боковые ветви: внизу (у ствола) короткие и редкие, в середине самые длинные, к концу сходят на нет
    cx = W / 2
    n = 21
    for i in range(n):
        k = (i + 0.6) / n
        y = H * (0.985 - 0.93 * k)
        wide = math.sin(min(1.0, k * 1.5 + 0.12) * math.pi * 0.5) * (1.0 - k) ** 0.75 * 1.55
        for side in (-1, 1):
            L = W * 0.47 * min(1.0, wide) * rnd.uniform(0.86, 1.0)
            twig(cx + rnd.uniform(-2, 2) * S, y + rnd.uniform(-5, 5) * S, side * rnd.uniform(0.86, 1.02), L / math.sin(0.95) * 0.86, 0, 0.5 + 0.5 * k)
    d.line([cx, H, cx, H * 0.06], fill=wood + (255,), width=int(4.5 * S))
    needles(cx, H, cx, H * 0.03, 0.9, 10.5, 1.8)
    im = im.resize(size, Image.LANCZOS)
    a = np.asarray(im).astype(np.float32)
    # у ствола лапа в тени, конец светлее
    v = np.linspace(1.0, 0.0, size[1])[:, None, None]          # 1 вверху картинки (конец лапы)
    a[..., :3] *= 0.58 + 0.42 * v
    alpha = a[..., 3:4] / 255.0
    # под прозрачными точками - средний цвет хвои, иначе на мелких уровнях по краям появится тёмная кайма
    avg = (a[..., :3] * alpha).sum((0, 1)) / max(alpha.sum(), 1.0)
    rgb = a[..., :3] * alpha + avg * (1 - alpha)
    out = np.concatenate([rgb, np.clip(a[..., 3:4] * 1.35, 0, 255)], axis=2).astype(np.uint8)
    Image.fromarray(out, "RGBA").save(path)


# ------------------------------------------------------------------ дерево
def build(cfg, seed, lod):
    rnd = random.Random(seed)
    H = cfg["H"]
    leaf, bark = Mesh(), Mesh()
    # ствол: сужающийся семигранник, вершина у самой макушки
    sides = 7 if lod == 0 else 4
    rings = [(0.0, cfg["trunk"] * 1.25), (0.35, cfg["trunk"]), (H * 0.5, cfg["trunk"] * 0.62), (H * 0.96, 0.025)]
    for (y0, r0), (y1, r1) in zip(rings[:-1], rings[1:]):
        for k in range(sides):
            a0, a1 = 2 * math.pi * k / sides, 2 * math.pi * (k + 1) / sides
            c0, s0, c1, s1 = math.cos(a0), math.sin(a0), math.cos(a1), math.sin(a1)
            bark.quad([(c0 * r0, y0, s0 * r0), (c0 * r1, y1, s0 * r1), (c1 * r1, y1, s1 * r1), (c1 * r0, y0, s1 * r0)],
                      [(c0, 0.1, s0), (c0, 0.1, s0), (c1, 0.1, s1), (c1, 0.1, s1)],
                      [(k / sides * 2, y0 * 0.45), (k / sides * 2, y1 * 0.45), ((k + 1) / sides * 2, y1 * 0.45), ((k + 1) / sides * 2, y0 * 0.45)])

    def card(p0, p1, s, half, roof, tilt, v0, v1, jit):
        """Пластина-«домик» вдоль отрезка p0-p1: ось - конёк, половины шириной half свисают в стороны на угол roof."""
        up = np.array([0.0, 1.0, 0.0])
        if roof is None:        # вдали: одна плоская пластина вместо двух половин
            r = unit((p1[0], 0.0, p1[2]))
            n = unit(r + up * 0.4 + jit)
            o = s * half
            leaf.quad([p0 - o + up * half * tilt, p0 + o - up * half * tilt, p1 + o - up * half * tilt, p1 - o + up * half * tilt], [n] * 4,
                      [(0, 1 - v0), (1, 1 - v0), (1, 1 - v1), (0, 1 - v1)])
            return
        for side in (-1, 1):
            off = s * side * half * math.cos(roof) - up * half * math.sin(roof) + up * side * half * tilt
            e0, e1 = p0 + off, p1 + off

            def nrm(p, edge):       # нормали «пухлые»: от ствола наружу и немного вверх - дерево освещено как объёмный конус
                r = unit((p[0], 0.0, p[2]))
                return unit(r * 1.0 + up * (0.45 if not edge else 0.15) + s * side * (0.4 if edge else 0.0) + jit)
            um, ue = 0.5, 0.5 + 0.5 * side
            q = [p0, p1, e1, e0]
            n = [nrm(p0, False), nrm(p1, False), nrm(e1, True), nrm(e0, True)]
            t = [(um, 1 - v0), (um, 1 - v1), (ue, 1 - v1), (ue, 1 - v0)]
            if side < 0: q, n, t = q[::-1], n[::-1], t[::-1]
            leaf.quad(q, n, t)

    def branch(y, ang, L, rise, droop, lift, width, roof, segs, twigs=0, fringe=0.0):
        """Ветвь от ствола: rise - начальный наклон вверх, droop - провисание середины, lift - подъём конца,
        twigs - сколько пар боковых веточек (у ели они расходятся веером и свисают), fringe - бахрома под ветвью."""
        d = np.array([math.cos(ang), 0.0, math.sin(ang)])
        s = np.array([-math.sin(ang), 0.0, math.cos(ang)])
        up = np.array([0.0, 1.0, 0.0])
        jit = np.array([rnd.uniform(-0.28, 0.28), rnd.uniform(-0.2, 0.3), rnd.uniform(-0.28, 0.28)])

        def at(k):
            h = math.tan(rise) * L * k - droop * L * math.sin(k * math.pi * 0.62) ** 1.4 + lift * L * k ** 3
            return np.array([0.0, y, 0.0]) + d * (L * k * math.cos(rise * 0.5) + 0.03) + up * h
        pts = [at(i / segs) for i in range(segs + 1)]
        tilt = rnd.uniform(-0.18, 0.18)
        for i in range(segs):
            card(pts[i], pts[i + 1], s, width * L * 0.5, roof, tilt, i / segs, (i + 1) / segs, jit)
        for j in range(twigs):
            k = 0.30 + 0.52 * (j + rnd.uniform(0.2, 0.8)) / twigs
            base = at(k)
            for side in (-1, 1):
                a2 = ang + side * rnd.uniform(0.75, 1.05)
                d2 = np.array([math.cos(a2), 0.0, math.sin(a2)])
                s2 = np.array([-math.sin(a2), 0.0, math.cos(a2)])
                L2 = L * (0.50 - 0.28 * k) * rnd.uniform(0.85, 1.15) + 0.12
                tip = base + d2 * L2 - up * L2 * rnd.uniform(0.25, 0.5)
                j2 = jit + np.array([rnd.uniform(-0.25, 0.25), rnd.uniform(-0.2, 0.2), rnd.uniform(-0.25, 0.25)])
                card(base, tip, s2, L2 * 0.36, roof * 0.8 if lod == 0 else None, rnd.uniform(-0.25, 0.25), 0.12, 1.0, j2)
        if fringe > 0:      # свисающие веточки под ветвью: сбоку она выглядит гребёнкой, а не тонкой линией
            for i in range(segs):
                k0, k1 = i / segs, (i + 1) / segs
                h0 = fringe * L * (0.3 + 0.7 * math.sin(min(1.0, k0 + 0.25) * math.pi)) * 0.5
                h1 = fringe * L * (0.3 + 0.7 * math.sin(min(1.0, k1 + 0.25) * math.pi)) * 0.5 * (0.0 if i == segs - 1 else 1.0)
                r0, r1 = unit((pts[i][0], 0, pts[i][2])), unit((pts[i + 1][0], 0, pts[i + 1][2]))
                leaf.quad([pts[i], pts[i + 1], pts[i + 1] - up * h1, pts[i] - up * h0],
                          [unit(r0 + up * 0.3 + jit), unit(r1 + up * 0.3 + jit), unit(r1 - up * 0.3 + jit), unit(r0 - up * 0.3 + jit)],
                          [(0.5, 1 - k0), (0.5, 1 - k1), (0.5 + 0.5 * min(1.0, h1 / (L * 0.3)), 1 - k1), (0.5 + 0.5 * min(1.0, h0 / (L * 0.3)), 1 - k0)])

    y = H * cfg["first"]
    while y < H * 0.955:
        t = (y - H * cfg["first"]) / (H * (1 - cfg["first"]))
        L = cfg["R"] * ((1 - t) ** cfg["shape"]) + 0.16
        nb = cfg["whorl"] if lod == 0 else max(5, cfg["whorl"] - 1)
        if t > 0.8: nb = max(4, nb - 1)
        a0 = rnd.uniform(0, 2 * math.pi)
        gap = cfg["gap"] * (1.0 - 0.52 * t) * (1.0 if lod == 0 else 1.2)
        for k in range(nb):
            ang = a0 + 2 * math.pi * k / nb + rnd.uniform(-0.22, 0.22)
            Lb = L * rnd.uniform(0.84, 1.08)
            rise = cfg["rise0"] + (cfg["rise1"] - cfg["rise0"]) * t ** 1.5 + rnd.uniform(-0.08, 0.08)
            droop = cfg["droop"] * (1 - t) ** 0.7 * rnd.uniform(0.75, 1.2)
            if lod == 0:
                branch(y + rnd.uniform(-0.07, 0.07), ang, Lb, rise, droop, cfg["lift"] * rnd.uniform(0.7, 1.2), cfg["width"], cfg["roof"] + rnd.uniform(-0.1, 0.1),
                       3 if Lb > 1.1 else 2, twigs=(3 if Lb > 1.5 else 2 if Lb > 0.8 else 0), fringe=cfg["fringe"] if Lb > 0.7 else 0.0)
            else:       # вдали - меньше ветвей, веточки плоские, бахромы нет
                branch(y + rnd.uniform(-0.07, 0.07), ang, Lb, rise, droop, cfg["lift"], cfg["width"] * 1.15, cfg["roof"] + 0.05, 1 if Lb < 1.3 else 2,
                       twigs=(2 if Lb > 0.8 else 0))
        if lod == 0 and L > 0.9:        # между мутовками - короткие ветви у ствола: крона не просвечивает насквозь
            for k in range(nb - 3):
                ang = a0 + 2 * math.pi * (k + 0.5) / (nb - 3) + rnd.uniform(-0.3, 0.3)
                branch(y + gap * 0.5 + rnd.uniform(-0.08, 0.08), ang, L * rnd.uniform(0.45, 0.62), rise + 0.12, droop * 0.6, 0.1, cfg["width"] * 1.9, cfg["roof"] + 0.1, 1)
        y += gap * rnd.uniform(0.9, 1.1)
    # макушка: три короткие лапы круто вверх и верхний побег
    for k in range(3):
        branch(H * 0.955, k * 2.094 + 0.4, 0.42, 1.05, 0.0, 0.0, 0.8, 0.5, 1)
    for k in range(2):
        a = k * math.pi / 2
        dx, dz = math.cos(a) * 0.16, math.sin(a) * 0.16
        n = unit((0.0, 1.0, 0.0))
        leaf.quad([(-dx, H * 0.93, -dz), (dx, H * 0.93, dz), (dx, H * 1.0 + 0.25, dz), (-dx, H * 1.0 + 0.25, -dz)], [n] * 4,
                  [(0.36, 0.5), (0.64, 0.5), (0.64, 0.02), (0.36, 0.02)])
    return [bark.part("tree_bark.jpg", 0), leaf.part(cfg["tex"], F_ALPHA | F_TWOSIDED | F_FOLIAGE | F_EVERGREEN)]


SPRUCES = {
    # ель обыкновенная: нижние ветви опущены, концы приподняты, крона сквозистая, ствол внизу виден
    "spruce": dict(H=8.2, R=2.45, shape=0.85, first=0.12, trunk=0.15, whorl=7, gap=0.60, rise0=-0.06, rise1=0.75, droop=0.24, lift=0.18,
                   width=0.46, roof=0.48, fringe=0.30, tex="spruce_bough.png"),
    # голубая ель: ветви жёсткие, почти горизонтальные, плотные ярусы до самой земли
    "spruce_b": dict(H=6.2, R=2.1, shape=0.95, first=0.05, trunk=0.13, whorl=8, gap=0.48, rise0=0.06, rise1=0.80, droop=0.08, lift=0.10,
                     width=0.50, roof=0.40, fringe=0.18, tex="spruce_bough_blue.png"),
}


def main():
    bough_texture(os.path.join(OUT, "spruce_bough.png"),
                  ((22, 46, 30), (38, 70, 40), (62, 98, 52), (96, 132, 62), (58, 42, 30)), 5)
    bough_texture(os.path.join(OUT, "spruce_bough_blue.png"),
                  ((52, 78, 84), (78, 108, 112), (112, 142, 146), (150, 178, 176), (66, 56, 48)), 9)
    for i, (name, cfg) in enumerate(SPRUCES.items()):
        full = write_ssm(name, build(cfg, 31 + i * 17, 0))
        mid = write_ssm(name + "_m", build(cfg, 31 + i * 17, 1))
        print("%-9s %5d / %4d треугольников, высота %.1f м" % (name, full, mid, cfg["H"]))


if __name__ == "__main__":
    main()
