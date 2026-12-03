# ShopSim, шаг 5.68. Здания улицы 2 в Чунцине, этапы 4-6 регламента.
#   python3 tools/cq/hero_tex.py blockout <имя> <рабочая папка>          -> guides/blockout.png (разметка атласа для рисующей нейросети)
#   python3 tools/cq/hero_tex.py final <имя> <рабочая папка> [atlas_ai]  -> textures/base_color.png + height / normal / roughness / gloss,
#                                                                         night_mask.png (R - стекло, G - номер окна: ночью светится часть окон)
# Разметка рисуется скриптом: модули фасада, витрины, вход, вывески, экран - каждый в своём острове (hero_defs.ISL). Нейросеть
# перерисовывает её в «настоящие» материалы, не сдвигая островов; вывески и экран потом кладутся скриптом поверх (точный текст).
import sys, os, json
import numpy as np, cv2
from PIL import Image, ImageDraw, ImageFont
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
from hero_defs import R, ISL, HEROES, SMOOTH
from skill_mod2 import suppress_red_guide_leaks, apply_uv_bleed, height_to_normal_and_roughness
MODE, NAME, W = sys.argv[1], sys.argv[2], sys.argv[3]; AI = sys.argv[4] if len(sys.argv) > 4 else None
H = HEROES[NAME]; pal = H["pal"]; rng = np.random.default_rng(H["way"] % 9973)
FONT = "/usr/share/fonts/opentype/noto/NotoSerifCJK-Bold.ttc"
def mul(c, k): return tuple(int(max(0, min(255, v * k))) for v in c)
def mix(a, b, t): return tuple(int(a[i] * (1 - t) + b[i] * t) for i in range(3))
def vgrad(w, h, top, bot):
    t = np.linspace(0, 1, h)[:, None, None]; a = np.array(top, float)[None, None, :] * (1 - t) + np.array(bot, float)[None, None, :] * t
    return Image.fromarray(np.broadcast_to(a, (h, w, 3)).astype(np.uint8).copy())
def grain(im, amp):
    a = np.asarray(im).astype(np.float32); a += rng.normal(0, amp, a.shape[:2])[:, :, None]
    return Image.fromarray(np.clip(a, 0, 255).astype(np.uint8))
def curtain(w, h, seed_shift=0, bays=3, floors=4):
    g = pal["glass"]; im = vgrad(w, h, mul(g, 1.12), mul(g, 0.9)); d = ImageDraw.Draw(im); fh = h / floors; bw = w / bays; cells = []
    for j in range(floors):
        y0 = j * fh; sp = fh * 0.22
        d.rectangle([0, y0 + fh - sp, w, y0 + fh], fill=pal["spandrel"])
        for i in range(bays):
            x0 = i * bw; col = mul(mix(g, pal["glass2"], rng.uniform(0.0, 0.55)), rng.uniform(0.9, 1.1))
            d.rectangle([x0 + 3, y0 + 3, x0 + bw - 3, y0 + fh - sp - 2], fill=col)
            d.polygon([(x0 + 3, y0 + 3), (x0 + bw * 0.55, y0 + 3), (x0 + bw * 0.25, y0 + fh - sp - 2), (x0 + 3, y0 + fh - sp - 2)], fill=mul(col, 1.1))      # отсвет неба
            d.line([(x0 + bw / 2, y0), (x0 + bw / 2, y0 + fh)], fill=mul(pal["frame"], 0.8), width=2)
            cells.append((x0 + 3, y0 + 3, x0 + bw - 3, y0 + fh - sp - 2))
    for i in range(bays + 1): d.rectangle([i * bw - 3, 0, i * bw + 3, h], fill=pal["frame"])
    for j in range(floors + 1): d.rectangle([0, j * fh - 2, w, j * fh + 1], fill=pal["frame"])
    if "neon" in pal: d.rectangle([w / 2 - 2, 0, w / 2 + 2, h], fill=pal["neon"])
    return im, cells
def tiles(w, h, col, col2, sx=16, sy=8):
    im = Image.new("RGB", (w, h), col); d = ImageDraw.Draw(im)
    for y in range(0, h, sy): d.line([(0, y), (w, y)], fill=mix(col, col2, 0.55), width=1)
    for x in range(0, w, sx): d.line([(x, 0), (x, h)], fill=mix(col, col2, 0.35), width=1)
    return im
def punched(w, h, bays=3, floors=4):
    im = tiles(w, h, pal["stone"], pal["stone2"]); d = ImageDraw.Draw(im); fh = h / floors; bw = w / bays; cells = []
    for j in range(floors):
        d.rectangle([0, j * fh - 2, w, j * fh + 2], fill=pal["stone2"])
        for i in range(bays):
            cx = i * bw + bw / 2; ww = bw * 0.56; y0 = j * fh + fh * 0.2; y1 = j * fh + fh * 0.72
            d.rectangle([cx - ww / 2 - 4, y0 - 4, cx + ww / 2 + 4, y1 + 4], fill=pal["frame"])
            d.rectangle([cx - ww / 2, y0, cx + ww / 2, y1], fill=mul(mix(pal["glass"], pal["glass2"], rng.uniform(0, 0.6)), rng.uniform(0.85, 1.1)))
            d.line([(cx, y0), (cx, y1)], fill=pal["frame"], width=3); d.line([(cx - ww / 2, y0 + (y1 - y0) * 0.3), (cx + ww / 2, y0 + (y1 - y0) * 0.3)], fill=pal["frame"], width=2)
            d.rectangle([cx - ww / 2 - 7, y1 + 4, cx + ww / 2 + 7, y1 + 9], fill=mul(pal["frame"], 0.86))
            if rng.random() < 0.45: d.rectangle([cx + ww / 2 - 22, y1 + 12, cx + ww / 2 + 2, y1 + 28], fill=(222, 222, 216), outline=(120, 120, 118))      # кондиционер
            cells.append((cx - ww / 2, y0, cx + ww / 2, y1))
    return im, cells
def lamella(w, h, shift=0):
    """Шаг 5.69: пояс золотистых вертикальных ламелей с узкими щелями окон (верх торгового центра 国泰广场)."""
    g = pal["gold"]; im = vgrad(w, h, mul(g, 1.06), mul(g, 0.9)); d = ImageDraw.Draw(im); cells = []; n = 9; sw = w / n
    for i in range(n):
        x0 = i * sw; d.rectangle([x0, 0, x0 + 3, h], fill=mul(g, 0.62)); d.rectangle([x0 + 3, 0, x0 + 8, h], fill=mul(g, 1.14))
        if (i + shift) % 3 == 1:
            d.rectangle([x0 + sw * 0.3, h * 0.08, x0 + sw * 0.78, h * 0.92], fill=mix(pal["glass"], pal["glass2"], 0.4)); cells.append((x0 + sw * 0.3, h * 0.08, x0 + sw * 0.78, h * 0.92))
    d.rectangle([0, 0, w, 6], fill=mul(g, 0.7)); d.rectangle([0, h - 7, w, h], fill=mul(g, 0.7))
    return im, cells
def podium(w, h):
    cells = []
    if NAME == "times":                       # белая ромбическая решётка по стеклу
        im = vgrad(w, h, mul(pal["lat_glass"], 1.1), mul(pal["lat_glass"], 0.86)); d = ImageDraw.Draw(im)
        for k in range(-h, w + h, 40):
            d.line([(k, 0), (k + h, h)], fill=pal["lattice"], width=5); d.line([(k, h), (k + h, 0)], fill=pal["lattice"], width=5)
        d.rectangle([0, 0, w - 1, h - 1], outline=pal["lattice"], width=6); cells.append((6, 6, w - 6, h - 6))
    elif NAME == "guotai":                    # шаг 5.69: тёмные панели, две ленты остекления, золотистые вставки
        im = tiles(w, h, pal["stone"], pal["stone2"], 64, 32); d = ImageDraw.Draw(im)
        for j in range(2):
            y0 = h * (0.10 + 0.48 * j); y1 = y0 + h * 0.30
            d.rectangle([w * 0.06 - 3, y0 - 3, w * 0.94 + 3, y1 + 3], fill=pal["frame"]); d.rectangle([w * 0.06, y0, w * 0.94, y1], fill=mix(pal["glass"], pal["glass2"], 0.3 + 0.3 * j))
            for i in range(1, 6): d.line([(w * (0.06 + 0.88 * i / 6), y0), (w * (0.06 + 0.88 * i / 6), y1)], fill=pal["frame"], width=3)
            cells.append((w * 0.06, y0, w * 0.94, y1))
            d.rectangle([w * 0.06, y1 + h * 0.035, w * 0.94, y1 + h * 0.075], fill=pal["gold"])
    elif NAME == "ochre":
        im = tiles(w, h, pal["stone"], pal["stone2"]); d = ImageDraw.Draw(im)
        for i in range(2):
            x0 = w * (0.08 + 0.46 * i); d.rectangle([x0 - 4, h * 0.14 - 4, x0 + w * 0.38 + 4, h * 0.82 + 4], fill=pal["frame"])
            d.rectangle([x0, h * 0.14, x0 + w * 0.38, h * 0.82], fill=pal["glass"]); d.line([(x0 + w * 0.19, h * 0.14), (x0 + w * 0.19, h * 0.82)], fill=pal["frame"], width=3)
            d.line([(x0, h * 0.48), (x0 + w * 0.38, h * 0.48)], fill=pal["frame"], width=3); cells.append((x0, h * 0.14, x0 + w * 0.38, h * 0.82))
    else:                                     # каменные столбы и перемычка, между ними стекло в переплёте
        im = tiles(w, h, pal["stone"], pal["stone2"], 40, 20); d = ImageDraw.Draw(im); px = w * (0.09 if NAME == "wfc" else 0.05); ly = h * (0.10 if NAME == "wfc" else 0.06)
        d.rectangle([px, ly, w - px, h - ly * 0.5], fill=pal["glass"])
        for i in range(1, 3 if NAME == "wfc" else 4): d.line([(px + (w - 2 * px) * i / (3 if NAME == "wfc" else 4), ly), (px + (w - 2 * px) * i / (3 if NAME == "wfc" else 4), h)], fill=pal["frame"], width=4)
        for j in range(1, 2 + 1): d.line([(px, ly + (h - ly) * j / 2.0 - 2), (w - px, ly + (h - ly) * j / 2.0 - 2)], fill=pal["frame"], width=5)
        d.rectangle([px, ly + (h - ly) * 0.44, w - px, ly + (h - ly) * 0.5], fill=pal["spandrel"]); cells.append((px, ly, w - px, ly + (h - ly) * 0.44)); cells.append((px, ly + (h - ly) * 0.5, w - px, h - ly * 0.5))
    return im, cells
def shop(w, h, variant):
    im = Image.new("RGB", (w, h), pal["shop"]); d = ImageDraw.Draw(im); top = int(h * 0.17)
    board = [(150, 28, 30), (24, 60, 110), (32, 32, 34), (120, 86, 30)][(variant + H["ad"]) % 4]
    d.rectangle([8, 6, w - 8, top - 6], fill=board)
    x0, y0, x1, y1 = 10, top + 2, w - 10, h - 14
    g = np.asarray(vgrad(x1 - x0, y1 - y0, mul(pal["warm"], 0.62), pal["warm"])); im.paste(Image.fromarray(g), (x0, y0)); d = ImageDraw.Draw(im)
    d.rectangle([0, h - 14, w, h], fill=pal["stone2"])
    if variant == 0:                          # двустворчатая дверь и боковые витрины
        cx = w // 2; d.rectangle([cx - 46, y0 + 20, cx + 46, y1], outline=pal["shop"], width=5); d.line([(cx, y0 + 20), (cx, y1)], fill=pal["shop"], width=4)
        d.rectangle([cx - 10, y0 + 90, cx - 6, y0 + 130], fill=(230, 230, 230)); d.rectangle([cx + 6, y0 + 90, cx + 10, y0 + 130], fill=(230, 230, 230))
        for sx in (x0 + 34, x1 - 34):
            d.ellipse([sx - 8, y0 + 40, sx + 8, y0 + 56], fill=mul(pal["shop"], 1.6)); d.polygon([(sx - 14, y0 + 58), (sx + 14, y0 + 58), (sx + 20, y1 - 26), (sx - 20, y1 - 26)], fill=[(170, 40, 50), (40, 70, 130)][sx > w // 2])
    else:                                     # витрина с манекенами на подиуме
        d.rectangle([x0, y1 - 22, x1, y1], fill=(240, 236, 228))
        for k, sx in enumerate(range(x0 + 44, x1 - 20, 66)):
            d.ellipse([sx - 8, y0 + 34, sx + 8, y0 + 50], fill=(226, 200, 180)); d.polygon([(sx - 15, y0 + 52), (sx + 15, y0 + 52), (sx + 22, y1 - 24), (sx - 22, y1 - 24)], fill=[(30, 30, 36), (200, 170, 90), (150, 30, 40), (60, 100, 90)][k % 4])
        for sx in range(x0, x1, 96): d.line([(sx, y0), (sx, y1)], fill=pal["shop"], width=4)
    d.rectangle([x0, y0, x1, y1], outline=pal["shop"], width=4)
    return im, [(x0, y0, x1, y1)]
def entry(w, h):
    im = tiles(w, h, pal["stone"], pal["stone2"], 40, 20); d = ImageDraw.Draw(im); x0, y0, x1, y1 = int(w * 0.14), int(h * 0.12), int(w * 0.86), h - 10
    g = np.asarray(vgrad(x1 - x0, y1 - y0, mul(pal["warm"], 0.7), pal["warm"])); im.paste(Image.fromarray(g), (x0, y0)); d = ImageDraw.Draw(im)
    d.rectangle([x0 - 6, y0 - 6, x1 + 6, y1], outline=pal["frame"], width=6); d.rectangle([x0, y0 + (y1 - y0) * 0.3, x1, y0 + (y1 - y0) * 0.3 + 5], fill=pal["frame"])
    for i in range(1, 4): d.line([(x0 + (x1 - x0) * i / 4, y0 + (y1 - y0) * 0.3), (x0 + (x1 - x0) * i / 4, y1)], fill=pal["frame"], width=4)
    for i in (1, 3): d.rectangle([x0 + (x1 - x0) * i / 4 - 9, y0 + (y1 - y0) * 0.58, x0 + (x1 - x0) * i / 4 - 5, y0 + (y1 - y0) * 0.78], fill=(235, 235, 235))
    d.rectangle([0, h - 10, w, h], fill=pal["stone2"])
    return im, [(x0, y0, x1, y1)]
def mech(w, h):
    im = Image.new("RGB", (w, h), mul(pal["frame"], 0.55)); d = ImageDraw.Draw(im)
    for y in range(8, h - 8, 7): d.line([(6, y), (w - 6, y)], fill=mul(pal["frame"], 0.95), width=3)
    for x in range(0, w + 1, w // 3): d.rectangle([x - 3, 0, x + 3, h], fill=pal["frame"])
    d.rectangle([0, 0, w, 5], fill=pal["frame"]); d.rectangle([0, h - 6, w, h], fill=pal["frame"])
    return im
def sign(w, h, text):
    im = Image.new("RGB", (w, h), pal["board"]); d = ImageDraw.Draw(im); size = h - 22
    while size > 10:
        f = ImageFont.truetype(FONT, size, index=2); bb = d.textbbox((0, 0), text, font=f)
        if bb[2] - bb[0] <= w - 28: break
        size -= 2
    d.rectangle([3, 3, w - 4, h - 4], outline=mul(pal["text"], 0.7), width=2)
    d.text(((w - (bb[2] - bb[0])) / 2 - bb[0], (h - (bb[3] - bb[1])) / 2 - bb[1]), text, font=f, fill=pal["text"])
    return im
def screen(w, h):
    for cand in (os.path.join(HERE, "..", "..", "assets", "models", "cq_ads.jpg"), os.path.expanduser("~/.cache/as/ShopSim/assets/models/cq_ads.jpg")):
        if os.path.exists(cand):
            a = Image.open(cand).convert("RGB"); cw, ch = a.size[0] // 2, a.size[1] // 2; k = H["ad"]
            return a.crop(((k % 2) * cw, (k // 2) * ch, (k % 2 + 1) * cw, (k // 2 + 1) * ch)).resize((w, h), Image.Resampling.LANCZOS)
    return vgrad(w, h, (30, 60, 160), (200, 40, 90))
def exact(atlas):
    """Точные части поверх: вывески и экран."""
    for isl, txt in (("sign1", H["sign1"]), ("sign2", H["sign2"])):
        x, y, w, h = ISL[isl]; atlas.paste(sign(w, h, txt), (x, y))
    x, y, w, h = ISL["screen"]; atlas.paste(screen(w, h), (x, y))

def blockout():
    atlas = Image.new("RGB", (R, R), (0, 0, 0)); cells = {}
    def put(isl, im, cl=None):
        x, y, w, h = ISL[isl]; atlas.paste(im, (x, y))
        if cl: cells[isl] = [(x + c[0], y + c[1], x + c[2], y + c[3]) for c in cl]
    for isl in ("tower", "tower2"):
        x, y, w, h = ISL[isl]; im, cl = (punched(w, h) if H["style"] == "punched" else lamella(w, h, 0 if isl == "tower" else 1) if H["style"] == "fins" else curtain(w, h, floors=H.get("floors", 4))); put(isl, grain(im, 2.0), cl)
    x, y, w, h = ISL["podium"]; im, cl = podium(w, h); put("podium", grain(im, 2.0), cl)
    for k, isl in enumerate(("shop1", "shop2")):
        x, y, w, h = ISL[isl]; im, cl = shop(w, h, k); put(isl, im, cl)
    x, y, w, h = ISL["entry"]; im, cl = entry(w, h); put("entry", im, cl)
    x, y, w, h = ISL["mech"]; put("mech", mech(w, h))
    x, y, w, h = ISL["roof"]; put("roof", grain(Image.new("RGB", (w, h), pal["roof"]), 5.0))
    x, y, w, h = ISL["stone"]; put("stone", grain(tiles(w, h, pal["stone"], pal["stone2"], 40, 20), 2.5))
    x, y, w, h = ISL["trimV"]; im = Image.new("RGB", (w, h), pal["frame"]); d = ImageDraw.Draw(im); d.rectangle([0, 0, 3, h], fill=mul(pal["frame"], 0.8)); d.rectangle([w - 4, 0, w, h], fill=mul(pal["frame"], 0.8)); put("trimV", im)
    x, y, w, h = ISL["trimH"]; im = Image.new("RGB", (w, h), pal["frame"]); d = ImageDraw.Draw(im); d.rectangle([0, 0, w, 3], fill=mul(pal["frame"], 1.08)); d.rectangle([0, h - 5, w, h], fill=mul(pal["frame"], 0.78)); put("trimH", im)
    exact(atlas)
    return atlas, cells

os.makedirs(f"{W}/guides", exist_ok=True); os.makedirs(f"{W}/textures", exist_ok=True)
block, cells = blockout()
if MODE == "blockout":
    block.save(f"{W}/guides/blockout.png"); json.dump(cells, open(f"{W}/guides/cells.json", "w")); print("BLOCKOUT_OK", NAME); sys.exit(0)

mask = np.array(Image.open(f"{W}/guides/uv_mask.png").convert("L"))
if mask.shape[0] != R: mask = cv2.resize(mask, (R, R), interpolation=cv2.INTER_NEAREST)
src = "blockout"
if AI and os.path.exists(AI):
    a = np.array(Image.open(AI).convert("RGB").resize((R, R), Image.Resampling.LANCZOS))
    # зачистка красных маркеров (модуль 4.2) здесь не нужна и вредна: нейросети давалась разметка без красных линий Edge Guide,
    # а красное в атласе настоящее (платья в витринах, вывески, экран)
    bl = cv2.GaussianBlur(a, (0, 0), 1.0); a = cv2.addWeighted(a, 1.3, bl, -0.3, 0); atlas = Image.fromarray(a); src = "ai"
else: atlas = block.copy()
exact(atlas)
atlas = apply_uv_bleed(np.array(atlas), mask, erode_px=1, bleed_px=8)
Image.fromarray(atlas).save(f"{W}/textures/base_color.png")
smooth = [(ISL[k][0], ISL[k][1], ISL[k][0] + ISL[k][2], ISL[k][1] + ISL[k][3]) for k in SMOOTH if not (k.startswith("tower") and H["style"] == "punched")]
lum = cv2.cvtColor(atlas, cv2.COLOR_RGB2GRAY).astype(np.float32) / 255.0
hgt = np.clip(0.5 + (lum - cv2.GaussianBlur(lum, (0, 0), 5.0)) * 2.2, 0, 1)
for (x0, y0, x1, y1) in smooth: hgt[y0:y1, x0:x1] = 0.5 + (hgt[y0:y1, x0:x1] - 0.5) * 0.25      # стекло и металл: почти гладко
hgt_u8 = apply_uv_bleed((hgt * 255).astype(np.uint8), mask, erode_px=0, bleed_px=8)
Image.fromarray(hgt_u8).save(f"{W}/textures/height.png")
nrm, rough, gloss = height_to_normal_and_roughness(hgt_u8, mask)
for (x0, y0, x1, y1) in smooth: rough[y0:y1, x0:x1] = np.minimum(rough[y0:y1, x0:x1], 60)
gloss = 255 - rough
Image.fromarray(nrm).save(f"{W}/textures/normal.png"); Image.fromarray(rough).save(f"{W}/textures/roughness.png"); Image.fromarray(gloss).save(f"{W}/textures/gloss.png")
# маска ночных окон: R - стекло, G - номер окна
# номера 250..255 - витрины и вход: в игре они светятся всю ночь (остальные окна - примерно 40 % по случайному числу)
nm = np.zeros((R, R, 3), np.uint8); wid = 0; shopn = 0
for isl in ("tower", "tower2", "podium", "shop1", "shop2", "entry"):
    for (x0, y0, x1, y1) in cells.get(isl, []):
        if isl in ("shop1", "shop2", "entry"): k = 250 + shopn % 6; shopn += 1
        elif isl == "podium":                                  # большое остекление подиума делится на части: ночью светятся не целые стены, а отдельные залы
            nx, ny = (3, 3) if (x1 - x0) > 180 else (2, 2)
            for j in range(ny):
                for i in range(nx):
                    wid += 1; xa, xb = int(x0 + (x1 - x0) * i / nx), int(x0 + (x1 - x0) * (i + 1) / nx); ya, yb = int(y0 + (y1 - y0) * j / ny), int(y0 + (y1 - y0) * (j + 1) / ny)
                    nm[ya:yb, xa:xb, 0] = 255; nm[ya:yb, xa:xb, 1] = wid
            continue
        else: wid += 1; k = wid
        nm[int(y0):int(y1), int(x0):int(x1), 0] = 255; nm[int(y0):int(y1), int(x0):int(x1), 1] = k
Image.fromarray(nm).save(f"{W}/textures/night_mask.png", optimize=True)
r_, g_, b_ = [atlas[:, :, i].astype(np.int16) for i in range(3)]
keep = np.zeros((R, R), bool)
for k in ("tower", "tower2", "podium", "mech", "roof", "stone", "trimV", "trimH"): keep[ISL[k][1]:ISL[k][1] + ISL[k][3], ISL[k][0]:ISL[k][0] + ISL[k][2]] = True
red = int(((r_ > 150) & (r_ - np.maximum(g_, b_) > 75) & (mask > 127) & keep).sum()); dark = int(((atlas.max(axis=2) < 10) & (mask > 127)).sum())
# сходство с разметкой: насколько нарисованное нейросетью осталось в своих островах (корреляция яркости по маске)
bk = cv2.cvtColor(np.array(block), cv2.COLOR_RGB2GRAY).astype(np.float32); cur = cv2.cvtColor(atlas, cv2.COLOR_RGB2GRAY).astype(np.float32); m = mask > 127
cc = float(np.corrcoef(bk[m], cur[m])[0, 1])
print("TEX_OK", NAME, "src", src, "red_px", red, "black_px", dark, "mask_px", int(m.sum()), "windows", wid, "corr_blockout %.3f" % cc)
