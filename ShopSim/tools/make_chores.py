#!/usr/bin/env python3
"""ShopSim, шаг 5.60: экраны телевизоров для бытовых действий.
  tv_pic.ssm  - светящаяся картинка (h_tv_screen.jpg из tools/items_home.py): ставится перед экраном включённого телевизора
  tv_dark.ssm - тёмный экран: закрывает картинку выключенного плоского телевизора
Обе модели - единичный прямоугольник x -0.5..0.5, y 0..1, z = 0, лицом в +z; игра растягивает его под экран."""
import os, sys
import numpy as np
from PIL import Image
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_models as mm
OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "assets", "models")
Image.new("RGB", (4, 4), (16, 18, 22)).save(os.path.join(OUT, "tv_off.png"))
pos = np.array([[-0.5, 0, 0], [0.5, 0, 0], [0.5, 1, 0], [-0.5, 1, 0]], float); nrm = np.tile([0.0, 0.0, 1.0], (4, 1))
uv = np.array([[0, 1], [1, 1], [1, 0], [0, 0]], float); idx = np.array([0, 1, 2, 0, 2, 3])
for name, tex, flags in (("tv_pic", "h_tv_screen.jpg", 8), ("tv_dark", "tv_off.png", 0)):
    mm.write_ssm(os.path.join(OUT, name + ".ssm"), [dict(pos=pos, nrm=nrm, uv=uv, idx=idx, tex=tex, flags=flags)]); print(name)
