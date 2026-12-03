#!/usr/bin/env python3
"""Загрузка OBJ и быстрый просмотр / проверка видимости через moderngl (нужен xvfb-run).
Используется tools/make_buildings.py и для ручного просмотра скачанных моделей:
    xvfb-run -a python3 tools/objview.py model.obj out.jpg [папка_с_текстурами]"""
import os, sys, re, math
import numpy as np
from PIL import Image

def load_obj(path):
    """-> V (n,3), T (m,2), groups {mtl: (fv (k,3) int, ft (k,3) int)}, mtl {name: texture basename or None}"""
    V, T, groups, cur = [], [], {}, 'default'
    mtlfile = None
    for l in open(path, errors='ignore'):
        if l.startswith('v '):
            p = l.split(); V.append((float(p[1]), float(p[2]), float(p[3])))
        elif l.startswith('vt '):
            p = l.split(); T.append((float(p[1]), float(p[2])))
        elif l.startswith('usemtl'):
            cur = l.split(None, 1)[1].strip()
        elif l.startswith('mtllib'):
            mtlfile = l.split(None, 1)[1].strip()
        elif l.startswith('f '):
            p = l.split()[1:]
            idx = []
            for q in p:
                a = q.split('/')
                vi = int(a[0]); ti = int(a[1]) if len(a) > 1 and a[1] else 0
                idx.append((vi - 1 if vi > 0 else len(V) + vi, ti - 1 if ti > 0 else (len(T) + ti if ti < 0 else -1)))
            g = groups.setdefault(cur, ([], []))
            for i in range(1, len(idx) - 1):
                g[0].append((idx[0][0], idx[i][0], idx[i + 1][0]))
                g[1].append((idx[0][1], idx[i][1], idx[i + 1][1]))
    mtl = {}
    if mtlfile:
        mp = os.path.join(os.path.dirname(path), mtlfile)
        if os.path.exists(mp):
            name = None
            for l in open(mp, errors='ignore'):
                l = l.strip()
                if l.startswith('newmtl'): name = l.split(None, 1)[1].strip(); mtl[name] = {'tex': None, 'kd': (0.8, 0.8, 0.8)}
                elif l.startswith('map_Kd') and name and len(l.split(None, 1)) > 1: mtl[name]['tex'] = re.split(r'[\\/]', l.split(None, 1)[1].strip())[-1]
                elif l.startswith('Kd ') and name: mtl[name]['kd'] = tuple(float(x) for x in l.split()[1:4])
    V = np.array(V, np.float32); T = np.array(T if T else [(0, 0)], np.float32)
    G = {k: (np.array(a, np.int32).reshape(-1, 3), np.array(b, np.int32).reshape(-1, 3)) for k, (a, b) in groups.items()}
    return V, T, G, mtl

def find_tex(name, dirs):
    if not name: return None
    stem = os.path.splitext(name)[0].lower()
    for d in dirs:
        for root, _, files in os.walk(d):
            for f in files:
                s = os.path.splitext(f)[0].lower()
                if s == stem or s.startswith(stem) or stem.startswith(s):
                    if f.lower().endswith(('.png', '.jpg', '.jpeg', '.tga', '.bmp')): return os.path.join(root, f)
    return None

def look_at(eye, tgt, up=(0, 1, 0)):
    eye = np.array(eye, np.float64); tgt = np.array(tgt, np.float64)
    f = tgt - eye; f /= np.linalg.norm(f)
    s = np.cross(f, up); s /= np.linalg.norm(s)
    u = np.cross(s, f)
    M = np.eye(4); M[0, :3] = s; M[1, :3] = u; M[2, :3] = -f
    M[0, 3] = -s @ eye; M[1, 3] = -u @ eye; M[2, 3] = f @ eye
    return M

def persp(fov, asp, n, f):
    t = 1 / math.tan(math.radians(fov) / 2)
    P = np.zeros((4, 4)); P[0, 0] = t / asp; P[1, 1] = t; P[2, 2] = (f + n) / (n - f); P[2, 3] = 2 * f * n / (n - f); P[3, 2] = -1
    return P

def ortho(hw, hh, n, f):
    P = np.eye(4); P[0, 0] = 1 / hw; P[1, 1] = 1 / hh; P[2, 2] = -2 / (f - n); P[2, 3] = -(f + n) / (f - n)
    return P

class Scene:
    """Меш с цветом/текстурой по материалам; рисует картинку и буфер номеров треугольников."""
    def __init__(self, V, T, G, mtl, texdirs=(), skip=(), size=(960, 720)):
        import moderngl
        self.ctx = moderngl.create_context(standalone=True)
        self.size = size
        ctx = self.ctx
        self.prog = ctx.program(vertex_shader='''#version 330
            uniform mat4 mvp; in vec3 p; in vec2 uv; in float tid; out vec2 vuv; flat out float vid; out vec3 wp;
            void main(){ gl_Position = mvp*vec4(p,1.0); vuv=uv; vid=tid; wp=p; }''',
            fragment_shader='''#version 330
            uniform sampler2D tex; uniform vec3 kd; uniform int mode; uniform int useTex;
            in vec2 vuv; flat in float vid; in vec3 wp; out vec4 o;
            void main(){
                if (mode==1) { int i=int(vid+0.5)+1; o=vec4(float(i&255)/255.0, float((i>>8)&255)/255.0, float((i>>16)&255)/255.0, 1.0); return; }
                vec4 c = useTex==1 ? texture(tex, vuv) : vec4(kd,1.0);
                if (c.a < 0.35) discard;
                vec3 n = normalize(cross(dFdx(wp), dFdy(wp)));
                float l = 0.55 + 0.45*abs(dot(n, normalize(vec3(0.4,0.8,0.45))));
                o = vec4(c.rgb*l, 1.0); }''')
        self.parts = []
        base = 0
        self.tri_mtl = []
        for name, (fv, ft) in G.items():
            if name in skip or len(fv) == 0: continue
            P = V[fv.reshape(-1)]
            uv = T[np.clip(ft.reshape(-1), 0, len(T) - 1)].copy(); uv[:, 1] = 1 - uv[:, 1]
            tid = np.repeat(np.arange(base, base + len(fv), dtype=np.float32), 3)[:, None]
            buf = ctx.buffer(np.hstack([P, uv, tid]).astype('f4').tobytes())
            vao = ctx.vertex_array(self.prog, [(buf, '3f 2f 1f', 'p', 'uv', 'tid')])
            tex = None
            m = mtl.get(name, {})
            tp = find_tex(m.get('tex'), texdirs) if texdirs else None
            if os.environ.get('FORCE_TEX'): tp = os.environ['FORCE_TEX']
            if tp:
                im = Image.open(tp).convert('RGBA'); im.thumbnail((1024, 1024))
                tex = ctx.texture(im.size, 4, im.tobytes()); tex.repeat_x = tex.repeat_y = True; tex.build_mipmaps()
            self.parts.append((vao, tex, m.get('kd', (0.8, 0.8, 0.8)), name, base, len(fv)))
            self.tri_mtl += [name] * len(fv)
            base += len(fv)
        self.ntri = base
        self.fbo = ctx.framebuffer(color_attachments=[ctx.texture(size, 4)], depth_attachment=ctx.depth_renderbuffer(size))

    def draw(self, mvp, mode=0, bg=(0.62, 0.72, 0.85)):
        import moderngl
        ctx = self.ctx
        self.fbo.use(); ctx.enable(moderngl.DEPTH_TEST); ctx.disable(moderngl.CULL_FACE)
        if mode == 1: self.fbo.clear(0, 0, 0, 1)
        else: self.fbo.clear(*bg, 1)
        self.prog['mvp'].write(np.asarray(mvp, 'f4').T.tobytes())
        self.prog['mode'].value = mode
        for vao, tex, kd, name, b, n in self.parts:
            self.prog['useTex'].value = 1 if (tex is not None and mode == 0) else 0
            self.prog['kd'].value = tuple(kd)
            if tex is not None: tex.use(0)
            vao.render()
        a = np.frombuffer(self.fbo.read(components=4), np.uint8).reshape(self.size[1], self.size[0], 4)[::-1]
        return a

    def ids(self, mvp):
        a = self.draw(mvp, 1).astype(np.int64)
        i = a[..., 0] + (a[..., 1] << 8) + (a[..., 2] << 16)
        return np.unique(i[i > 0]) - 1

def orbit_views(lo, hi, n=4, elev=18, fov=38, asp=4 / 3):
    c = (lo + hi) / 2; r = np.linalg.norm(hi - lo) / 2
    d = r / math.sin(math.radians(fov) / 2) * 1.02
    out = []
    for k in range(n):
        a = math.radians(35 + 360.0 * k / n); e = math.radians(elev)
        eye = c + d * np.array([math.cos(e) * math.sin(a), math.sin(e), math.cos(e) * math.cos(a)])
        out.append(persp(fov, asp, d * 0.02, d * 3) @ look_at(eye, c))
    return out

def montage(imgs, cols=2):
    rows = (len(imgs) + cols - 1) // cols
    h, w = imgs[0].shape[:2]
    M = Image.new('RGB', (w * cols, h * rows))
    for i, a in enumerate(imgs): M.paste(Image.fromarray(a[..., :3]), ((i % cols) * w, (i // cols) * h))
    return M

if __name__ == '__main__':
    V, T, G, mtl = load_obj(sys.argv[1])
    dirs = sys.argv[3:] or [os.path.dirname(os.path.abspath(sys.argv[1]))]
    skip = [k for k in G if k.upper().startswith('UCX')] + os.environ.get('SKIP', '').split(',')
    sc = Scene(V, T, G, mtl, dirs, skip, (800, 600))
    used = np.unique(np.concatenate([G[k][0].reshape(-1) for k in G if k not in skip]))
    lo, hi = V[used].min(0), V[used].max(0)
    print('size', (hi - lo).round(2), 'tris', sc.ntri, 'mats', [(p[3], p[5], p[1] is not None) for p in sc.parts])
    montage([sc.draw(m) for m in orbit_views(lo, hi)]).save(sys.argv[2], quality=85)
