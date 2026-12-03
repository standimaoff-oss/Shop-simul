#!/usr/bin/env python3
# Упаковка шага 5.84 (та же, что в 5.83): stage/ShopSim -> ShopSim-win64.zip, размер и число файлов вписываются в README (неподвижная точка).
import os, re, shutil, subprocess, sys, zipfile
H = os.path.expanduser('~'); C = H + '/.cache'; S = H + '/ShopSim'; ST = C + '/stage'; G = ST + '/ShopSim'
def sh(c, **k): return subprocess.run(c, shell=True, check=True, capture_output=True, text=True, **k).stdout
def sp(n): return f'{n:,}'.replace(',', ' ')
os.makedirs(ST, exist_ok=True)
sh(f'rsync -a --delete {C}/as/ShopSim/ {G}/')
shutil.copy2(C + '/bw/game/ShopSim.exe', G + '/ShopSim.exe')
for f in ('PLAN.md', 'IDEAS.md', 'LICENSES.md'): shutil.copy2(S + '/' + f, G + '/' + f)
shutil.rmtree(G + '/save', ignore_errors=True)
tpl = open(C + '/README.tpl', encoding='utf-8').read()
nf = int(sh(f'cd {ST} && find ShopSim -type f | wc -l'))
def readme(size, pad): return tpl.replace('@ZIP@', sp(size)).replace('@NF@', sp(nf)) + '\n' * pad
def full(size, pad):
    open(G + '/README.md', 'w', encoding='utf-8').write(readme(size, pad))
    if os.path.exists(C + '/out.zip'): os.remove(C + '/out.zip')
    sh(f'cd {ST} && zip -r -9 -X -q {C}/out.zip ShopSim && advzip -z -3 -q {C}/out.zip')
    z = zipfile.ZipFile(C + '/out.zip'); return os.path.getsize(C + '/out.zip'), z.getinfo('ShopSim/README.md').compress_size, len([i for i in z.infolist() if not i.is_dir()])
R = C + '/tmp/rz'; shutil.rmtree(R, ignore_errors=True); os.makedirs(R + '/ShopSim')
def csize(size, pad):
    open(R + '/ShopSim/README.md', 'w', encoding='utf-8').write(readme(size, pad))
    if os.path.exists(R + '/r.zip'): os.remove(R + '/r.zip')
    sh(f'cd {R} && zip -r -9 -X -q r.zip ShopSim/README.md && advzip -z -3 -q r.zip')
    return zipfile.ZipFile(R + '/r.zip').getinfo('ShopSim/README.md').compress_size
s1, c1, n1 = full(61000000, 0); assert n1 == nf, (n1, nf); print('first', s1, c1, nf, flush=True)
assert csize(61000000, 0) == c1, 'отдельное сжатие README не совпало с архивом'
pad = 0; base = s1 - c1; g = s1; ok = None
while ok is None and pad < 12:
    seen = set()
    for _ in range(40):
        x = base + csize(g, pad)
        if x == g: ok = g; break
        if x in seen: break
        seen.add(x); g = x
    if ok is None: pad += 1; base = s1 - c1; print('cycle, pad', pad, flush=True)
assert ok is not None
s2, c2, n2 = full(ok, pad); print('final', s2, ok, pad, flush=True)
assert s2 == ok and n2 == nf, (s2, ok)
sh(f'unzip -tq {C}/out.zip')
shutil.copy2(C + '/out.zip', H + '/ShopSim-win64.zip'); shutil.copy2(G + '/README.md', S + '/README.md')
print('ZIP_FIXED', s2, 'files', nf)
