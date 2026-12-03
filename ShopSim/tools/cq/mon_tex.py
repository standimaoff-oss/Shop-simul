# ShopSim, шаг 5.67. Памятник «Цзефанбэй», этапы 5-6 регламента: сборка атласа 2048 из трёх нарисованных ИИ четвертей
# (ствол, цоколь, верх), точные детали поверх по меткам островов (надпись, циферблаты, плиты, двери, стёкла),
# зачистка красных маркеров, UV Bleed, карты height / normal / roughness / gloss (модуль 4.2 регламента).
#   python3 tools/cq/mon_tex.py <рабочая папка>
import sys, os, json, math
import numpy as np, cv2
from PIL import Image, ImageDraw, ImageFont, ImageFilter
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from skill_mod2 import suppress_red_guide_leaks, apply_uv_bleed, height_to_normal_and_roughness
W = sys.argv[1]; R = 2048
info = json.load(open(f"{W}/guides/islands.json")); TAG = {v: k for k, v in info["tags"].items()}; TAG[0] = ""
mask = np.array(Image.open(f"{W}/guides/uv_mask.png").convert("L"))
rng = np.random.default_rng(7)

atlas = np.zeros((R, R, 3), np.uint8)
def quad(path, x, y, clean):
    a = np.array(Image.open(path).convert("RGB").resize((R // 2, R // 2), Image.Resampling.LANCZOS))
    if clean: a = suppress_red_guide_leaks(a)          # в четверти ствола розовая плитка настоящая - там зачистка не применяется
    atlas[y:y + R // 2, x:x + R // 2] = a
SRC = os.path.join(os.path.dirname(os.path.abspath(__file__)), "src_tex")          # четверти атласа, нарисованные ИИ по uv_layout + edge_guide
quad(f"{SRC}/mon_q1.jpg", 0, 0, False)
quad(f"{SRC}/mon_q2.jpg", R // 2, 0, True)
quad(f"{SRC}/mon_q3.jpg", 0, R // 2, True)
atlas[R // 2:, R // 2:] = (222, 212, 192)
# лёгкая резкость после увеличения
bl = cv2.GaussianBlur(atlas, (0, 0), 1.2); atlas = cv2.addWeighted(atlas, 1.45, bl, -0.45, 0)

def rect(isl, pad=0):
    u0, v0, w, h = isl["uv"]
    x0 = int(math.floor(u0 * R)) - pad; x1 = int(math.ceil((u0 + w) * R)) + pad
    y1 = int(math.ceil((1 - v0) * R)) + pad; y0 = int(math.floor((1 - v0 - h) * R)) - pad
    return max(x0, 0), max(y0, 0), min(x1, R), min(y1, R)
def tint(isl, col, keep=1.0, pad=2):
    """Цвет col с сохранением нарисованной фактуры (яркость относительно средней по острову)."""
    x0, y0, x1, y1 = rect(isl, pad)
    if x1 <= x0 or y1 <= y0: return
    reg = atlas[y0:y1, x0:x1].astype(np.float32)
    lum = reg.mean(axis=2, keepdims=True); m = max(float(lum.mean()), 1.0)
    k = 1.0 + (lum / m - 1.0) * keep
    atlas[y0:y1, x0:x1] = np.clip(np.array(col, np.float32)[None, None, :] * k, 0, 255).astype(np.uint8)
def flat(isl, col, noise=5.0, pad=2):
    x0, y0, x1, y1 = rect(isl, pad)
    if x1 <= x0 or y1 <= y0: return
    n = rng.normal(0, noise, (y1 - y0, x1 - x0, 1))
    atlas[y0:y1, x0:x1] = np.clip(np.array(col, np.float32)[None, None, :] + n, 0, 255).astype(np.uint8)
def paste(isl, im):
    x0, y0, x1, y1 = rect(isl, 0)
    if x1 - x0 < 2 or y1 - y0 < 2: return
    atlas[y0:y1, x0:x1] = np.array(im.convert("RGB").resize((x1 - x0, y1 - y0), Image.Resampling.LANCZOS))
def crop(isl):
    x0, y0, x1, y1 = rect(isl, 0); return Image.fromarray(atlas[y0:y1, x0:x1])
FONT = "/usr/share/fonts/opentype/noto/NotoSerifCJK-Bold.ttc"
smooth = []                                            # прямоугольники гладких материалов (стекло, металл) для карты шероховатости
stats = {}
for oname, od in info["objects"].items():
    ppm = od["px_per_m_at_1024"]
    for isl in od["islands"]:
        t = TAG[isl["tag"]]; stats[t] = stats.get(t, 0) + 1
        big = isl["wm"] > 0.3 and isl["hm"] > 0.3
        if t == "pilaster": tint(isl, (176, 134, 118), 0.9)
        elif t == "inscription":
            tint(isl, (226, 206, 168), 0.9)
            if isl["hm"] > 10:                         # лицевая грань: «人民解放纪念碑» сверху вниз, золотом
                S = 4; im = crop(isl).resize(((rect(isl)[2] - rect(isl)[0]) * S, (rect(isl)[3] - rect(isl)[1]) * S), Image.Resampling.LANCZOS)
                d = ImageDraw.Draw(im); kx = im.size[0] / isl["wm"]; ky = im.size[1] / isl["hm"]
                fs = int(1.12 * ky); f = ImageFont.truetype(FONT, fs, index=2)
                for i, ch in enumerate("人民解放纪念碑"):
                    cx = im.size[0] / 2; cy = (1.9 + i * 1.50) * ky
                    d.text((cx + 0.02 * kx, cy + 0.03 * ky), ch, font=f, fill=(96, 70, 30), anchor="mm")
                    d.text((cx, cy), ch, font=f, fill=(214, 172, 62), anchor="mm")
                paste(isl, im)
        elif t == "window": flat(isl, (34, 42, 50), 3); smooth.append(rect(isl))
        elif t == "glass":
            flat(isl, (46, 60, 72), 3); smooth.append(rect(isl))
            if big:
                im = crop(isl); d = ImageDraw.Draw(im); w_, h_ = im.size
                d.line([(w_ / 2, 0), (w_ / 2, h_)], fill=(210, 200, 180), width=max(2, w_ // 22))
                d.line([(0, h_ * 0.38), (w_, h_ * 0.38)], fill=(210, 200, 180), width=max(2, w_ // 22)); paste(isl, im)
        elif t == "door": flat(isl, (22, 20, 19), 2)
        elif t == "door_leaf":
            flat(isl, (74, 44, 30), 5)
            if isl["hm"] > 2:
                S = 4; x0, y0, x1, y1 = rect(isl); im = crop(isl).resize(((x1 - x0) * S, (y1 - y0) * S)); d = ImageDraw.Draw(im); w_, h_ = im.size
                for (a, b) in ((0.06, 0.40), (0.46, 0.94)):
                    d.rectangle([w_ * 0.14, h_ * a, w_ * 0.86, h_ * b], outline=(40, 22, 14), width=max(2, w_ // 18))
                    d.rectangle([w_ * 0.22, h_ * (a + 0.03), w_ * 0.78, h_ * (b - 0.03)], fill=(88, 54, 36))
                paste(isl, im)
        elif t == "tablet":
            tint(isl, (72, 70, 68), 0.5)
            if isl["hm"] > 2 and isl["wm"] > 1.2:      # каменная плита с высеченным текстом (текст условный - золотые столбцы штрихов)
                S = 4; x0, y0, x1, y1 = rect(isl); im = crop(isl).resize(((x1 - x0) * S, (y1 - y0) * S)); d = ImageDraw.Draw(im); w_, h_ = im.size
                d.rectangle([w_ * 0.05, h_ * 0.035, w_ * 0.95, h_ * 0.965], outline=(150, 126, 70), width=max(2, w_ // 60))
                f = ImageFont.truetype(FONT, int(h_ * 0.042), index=2)
                txt = "抗战胜利纪功碑暨人民解放纪念碑重庆市人民政府立一九四七年建成一九五零年改题国家重点文物保护单位"
                n = 0
                for c in range(7):
                    for r_ in range(17):
                        d.text((w_ * (0.86 - c * 0.12), h_ * (0.10 + r_ * 0.05)), txt[n % len(txt)], font=f, fill=(196, 164, 84), anchor="mm"); n += 1
                paste(isl, im)
        elif t == "relief":
            tint(isl, (196, 172, 136), 0.8)
            if big and isl["wm"] > 1.5:                # барельеф: рамка и условные фигуры (рисунок, не копия настоящего)
                S = 4; x0, y0, x1, y1 = rect(isl); im = crop(isl).resize(((x1 - x0) * S, (y1 - y0) * S)); d = ImageDraw.Draw(im); w_, h_ = im.size
                d.rectangle([w_ * 0.04, h_ * 0.05, w_ * 0.96, h_ * 0.95], outline=(140, 116, 86), width=max(3, w_ // 40))
                for i in range(5):
                    cx = w_ * (0.2 + i * 0.15); top_ = h_ * (0.30 + 0.05 * ((i * 7) % 3))
                    d.ellipse([cx - w_ * 0.04, top_, cx + w_ * 0.04, top_ + h_ * 0.10], fill=(214, 192, 156), outline=(150, 124, 92))
                    d.polygon([(cx - w_ * 0.06, h_ * 0.88), (cx - w_ * 0.045, top_ + h_ * 0.11), (cx + w_ * 0.045, top_ + h_ * 0.11), (cx + w_ * 0.06, h_ * 0.88)], fill=(210, 188, 150), outline=(150, 124, 92))
                im = im.filter(ImageFilter.GaussianBlur(S * 0.4)); paste(isl, im)
        elif t == "dial":
            S = 4; x0, y0, x1, y1 = rect(isl); w_, h_ = (x1 - x0) * S, (y1 - y0) * S
            im = Image.new("RGB", (w_, h_), (236, 232, 220)); d = ImageDraw.Draw(im); cx, cy, r = w_ / 2, h_ / 2, min(w_, h_) / 2
            d.ellipse([cx - r * 0.99, cy - r * 0.99, cx + r * 0.99, cy + r * 0.99], fill=(240, 237, 228), outline=(40, 38, 36), width=int(r * 0.07))
            d.ellipse([cx - r * 0.78, cy - r * 0.78, cx + r * 0.78, cy + r * 0.78], outline=(60, 58, 54), width=max(2, int(r * 0.012)))
            for i in range(60):
                a = math.radians(i * 6); c_, s_ = math.sin(a), -math.cos(a); major = i % 5 == 0
                r0 = r * (0.66 if major else 0.80); r1 = r * 0.90
                d.line([(cx + c_ * r0, cy + s_ * r0), (cx + c_ * r1, cy + s_ * r1)], fill=(30, 28, 26), width=int(r * (0.05 if major else 0.014)))
            d.ellipse([cx - r * 0.06, cy - r * 0.06, cx + r * 0.06, cy + r * 0.06], fill=(30, 28, 26))
            paste(isl, im); smooth.append(rect(isl))
        elif t == "metal": flat(isl, (58, 50, 40), 6); smooth.append(rect(isl))
        elif t == "lattice": flat(isl, (224, 214, 194), 5)
        elif t == "clock_niche": tint(isl, (228, 212, 178), 0.8)
        elif oname == "Mon_Details": flat(isl, (222, 212, 192), 4)
print("острова по меткам:", stats)

atlas = apply_uv_bleed(atlas, mask, erode_px=1, bleed_px=16)
os.makedirs(f"{W}/textures", exist_ok=True)
Image.fromarray(atlas).save(f"{W}/textures/base_color.png")
# карта высот: тёмные швы - ниже, светлые подушки камня и плитки - выше
lum = cv2.cvtColor(atlas, cv2.COLOR_RGB2GRAY).astype(np.float32) / 255.0
hp = lum - cv2.GaussianBlur(lum, (0, 0), 7.0)
hgt = np.clip(0.5 + hp * 2.6, 0, 1)
for (x0, y0, x1, y1) in smooth: hgt[y0:y1, x0:x1] = 0.5       # стекло, металл и циферблаты - без рельефа
hgt_u8 = apply_uv_bleed((hgt * 255).astype(np.uint8), mask, erode_px=0, bleed_px=16)
Image.fromarray(hgt_u8).save(f"{W}/textures/height.png")
nrm, rough, gloss = height_to_normal_and_roughness(hgt_u8, mask)
for (x0, y0, x1, y1) in smooth: rough[y0:y1, x0:x1] = 46
gloss = 255 - rough
Image.fromarray(nrm).save(f"{W}/textures/normal.png"); Image.fromarray(rough).save(f"{W}/textures/roughness.png"); Image.fromarray(gloss).save(f"{W}/textures/gloss.png")
# проверка: красных маркеров и непрокрашенных (чёрных) островов быть не должно
r_, g_, b_ = [atlas[:, :, i].astype(np.int16) for i in range(3)]
red = int(((r_ > 150) & (r_ - np.maximum(g_, b_) > 75) & (mask > 127)).sum())
dark = int(((atlas.max(axis=2) < 12) & (mask > 127)).sum())
print("TEX_OK red_px", red, "black_px", dark, "mask_px", int((mask > 127).sum()))
