#!/usr/bin/env python3
# ShopSim, шаг 5.74. Атлас комнат Чунцина cq_rooms.png (RGBA, 1,5 МБ) -> cq_rooms.jpg (цвет, качество 80) + cq_rooms_a.png (прозрачность,
# 8 бит серого). Прозрачность настоящая: шестой столбец каждого ряда - слой мебели, шейдер cqRoom читает его альфу, поэтому один JPEG
# её потерял бы. Игра (src/models.cpp) склеивает обе картинки при загрузке; если их нет, берёт старый cq_rooms.png.
#   python3 tools/cq/rooms_split.py assets/models          (исходный cq_rooms.png после этого удаляется)
import os, sys
from PIL import Image
d = sys.argv[1]; src = os.path.join(d, "cq_rooms.png")
im = Image.open(src).convert("RGBA"); a = im.getchannel("A")
bg = Image.new("RGB", im.size, (0, 0, 0)); bg.paste(im.convert("RGB"), mask=a.point(lambda v: 255 if v else 0))   # под полной прозрачностью - чёрный: меньше файл
bg.save(os.path.join(d, "cq_rooms.jpg"), quality=80, optimize=True, progressive=True)
a.save(os.path.join(d, "cq_rooms_a.png"), optimize=True)
os.remove(src)
print("ROOMS_SPLIT_OK", os.path.getsize(os.path.join(d, "cq_rooms.jpg")), os.path.getsize(os.path.join(d, "cq_rooms_a.png")))
