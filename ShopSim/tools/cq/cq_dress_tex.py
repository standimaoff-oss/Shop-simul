# ShopSim, шаг 5.78. Чунцин: вторая картинка уличного декора models/cq_dress.png (512 x 256, с прозрачностью) -
# секция забора, цифры и знак 号 для табличек с номерами домов, знак стоянки «P», табличка 停车场, шлагбаум, табличка двора.
# Всё нарисовано здесь же (Pillow, шрифт Noto Sans CJK); настоящих табличек Чунцина в работе не было - вид условный.
#   REG2[имя] = (u0, v0, u1, v1) - место на картинке (v сверху вниз), make(path) - записать картинку
from PIL import Image, ImageDraw, ImageFont
import os
FONT = "/usr/share/fonts/opentype/noto/NotoSansCJK-Bold.ttc"
W, H = 512, 256
BOX = {"fence": (0, 0, 256, 128), "barrier": (0, 132, 256, 148), "psign": (260, 0, 356, 96), "ptext": (360, 0, 504, 48), "yard": (360, 52, 504, 100), "hao": (260, 100, 308, 148), "blue": (312, 104, 340, 144)}
for _k in range(10): BOX["d%d" % _k] = (_k * 34 + 2, 152, _k * 34 + 34, 200)
REG2 = {k: ((x0 + 0.5) / W, (y0 + 0.5) / H, (x1 - 0.5) / W, (y1 - 0.5) / H) for k, (x0, y0, x1, y1) in BOX.items()}
BLUE = (28, 78, 160, 255); WHITE = (255, 255, 255, 255)
def _font(sz): return ImageFont.truetype(FONT, sz, index=2)
def _ctext(d, box, s, f, fill):
    x0, y0, x1, y1 = box; bb = d.textbbox((0, 0), s, font=f); d.text(((x0 + x1) / 2 - (bb[0] + bb[2]) / 2, (y0 + y1) / 2 - (bb[1] + bb[3]) / 2), s, font=f, fill=fill)
def make(path):
    if os.path.exists(path) and not os.path.exists(FONT):
        return                                                       # нет Noto CJK: оставляем уже собранный лист декора
    im = Image.new("RGBA", (W, H), (0, 0, 0, 0)); d = ImageDraw.Draw(im)
    x0, y0, x1, y1 = BOX["fence"]; G = (38, 62, 48, 255); G2 = (60, 92, 72, 255)       # забор: секция 2,5 х 1,6 м - столбы по краям, прутья с остриями, две поперечины
    for x in range(x0 + 14, x1 - 8, 16): d.rectangle([x, y0 + 14, x + 3, y1 - 1], fill=G); d.polygon([(x - 2, y0 + 14), (x + 1.5, y0 + 2), (x + 5, y0 + 14)], fill=G2)
    d.rectangle([x0, y0 + 24, x1 - 1, y0 + 29], fill=G); d.rectangle([x0, y1 - 22, x1 - 1, y1 - 17], fill=G)
    d.rectangle([x0, y0 + 6, x0 + 7, y1 - 1], fill=G2); d.rectangle([x1 - 8, y0 + 6, x1 - 1, y1 - 1], fill=G2)
    x0, y0, x1, y1 = BOX["barrier"]
    for k, x in enumerate(range(x0, x1, 32)): d.rectangle([x, y0, x + 31, y1 - 1], fill=(214, 40, 36, 255) if k % 2 == 0 else (244, 244, 240, 255))
    x0, y0, x1, y1 = BOX["psign"]; d.rounded_rectangle([x0, y0, x1 - 1, y1 - 1], 10, fill=BLUE, outline=WHITE, width=4); _ctext(d, (x0, y0 - 6, x1, y1 - 6), "P", _font(78), WHITE)
    x0, y0, x1, y1 = BOX["ptext"]; d.rectangle([x0, y0, x1 - 1, y1 - 1], fill=BLUE, outline=WHITE, width=2); _ctext(d, (x0, y0 - 3, x1, y1 - 3), "停车场", _font(34), WHITE)
    x0, y0, x1, y1 = BOX["yard"]; d.rectangle([x0, y0, x1 - 1, y1 - 1], fill=(30, 110, 72, 255), outline=WHITE, width=2); _ctext(d, (x0, y0 - 3, x1, y1 - 3), "文明小区", _font(30), WHITE)
    x0, y0, x1, y1 = BOX["hao"]; d.rectangle([x0, y0, x1 - 1, y1 - 1], fill=BLUE); _ctext(d, (x0, y0 - 3, x1, y1 - 3), "号", _font(36), WHITE)
    x0, y0, x1, y1 = BOX["blue"]; d.rectangle([x0 - 4, y0 - 4, x1 + 3, y1 + 3], fill=BLUE)
    for k in range(10):
        x0, y0, x1, y1 = BOX["d%d" % k]; d.rectangle([x0 - 1, y0, x1, y1 - 1], fill=BLUE); _ctext(d, (x0, y0 - 3, x1, y1 - 3), str(k), _font(40), WHITE)
    im.save(path, optimize=True)
if __name__ == "__main__":
    import sys; make(sys.argv[1]); print("DRESS_TEX_OK")
