# ShopSim, шаг 5.87. glb из make_ber_forecourt.py -> assets/models/<имя>.ssm и текстура плит (процедурный гранит, без нейросети).
#   python3 tools/ber/ber_ssm.py <in.glb> <assets/models> <имя>
import sys, os
import numpy as np
from PIL import Image
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "cq")); sys.path.insert(0, os.path.join(HERE, ".."))
from cq_common import Mesh, write_ssm
import glbmini
GLB, MODELS, NAME = sys.argv[1], sys.argv[2], sys.argv[3]
TEX = f"{NAME}_stone.jpg"
# текстура: серый гранит, шум с заворотом (плитка повторяется без швов), тёмные вкрапления
N = 512; rng = np.random.default_rng(7)
k = np.fft.fftfreq(N)
kk = k[None, :] ** 2 + k[:, None] ** 2
blob = np.real(np.fft.ifft2(np.fft.fft2(rng.normal(size=(N, N))) * np.exp(-kk / (2 * 0.035 ** 2))))
blob = (blob - blob.mean()) / blob.std()
fine = np.real(np.fft.ifft2(np.fft.fft2(rng.normal(size=(N, N))) * np.exp(-kk / (2 * 0.2 ** 2))))
fine = (fine - fine.mean()) / fine.std()
speck = (rng.random((N, N)) < 0.003).astype(float)
speck = np.real(np.fft.ifft2(np.fft.fft2(speck) * np.exp(-kk / (2 * 0.08 ** 2)))); speck = speck / (speck.max() + 1e-9)
lum = 0.5 + 0.035 * blob + 0.015 * fine - 0.25 * speck
rgb = np.stack([lum * 186, lum * 182, lum * 174], -1)
Image.fromarray(np.clip(rgb, 0, 255).astype(np.uint8)).save(os.path.join(MODELS, TEX), quality=88)
mesh = Mesh()
for (nm, P, N_, U, I, mi) in glbmini.load(GLB)[1]:
    part = "kerb" if nm.endswith("_Kerb") else "stone"
    d = mesh._part(part); b = len(d["P"])
    d["P"].extend(np.asarray(P, float)); d["N"].extend(np.asarray(N_, float))
    d["U"].extend([tuple(u) for u in np.asarray(U, float)]); d["I"].extend((np.asarray(I) + b).tolist())
    print("PART", nm, part, len(P), "verts", len(I) // 3, "tris")
tris, chunks = write_ssm(os.path.join(MODELS, NAME + ".ssm"), mesh, {"stone": (TEX, 0), "kerb": (TEX, 0)})
print("SSM_OK", NAME, "tris", tris, "chunks", chunks)
