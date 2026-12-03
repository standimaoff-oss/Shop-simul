# ShopSim, шаг 5.78. Чунцин, монастырь 罗汉寺: скачать исходники готовых 3D-моделей для tools/cq/lh_import.py.
#   python3 tools/cq/lh_fetch.py <папка исходников>
# Poly Haven (polyhaven.com, лицензия CC0): 12 моделей, вариант glTF 1k - сам .gltf, его .bin и только цветовая карта (*_diff_*).
# Smithsonian 3D (3d.si.edu, CC0 - проверено на страницах предметов 11.11.2026): два файла «Low resolution 3D mesh, glb» по 150 тыс. треугольников.
#   Остальные варианты Smithsonian сжаты Draco - Blender 4.3 из tools/setup_env.sh их не читает.
#   cosmic  - «Buddha draped in robes portraying the Realms of Existence» (Cosmic Buddha), известняк, Северная Ци, 550-577 гг., Freer Gallery F1923.15
#   xianglu - «Lidded incense burner (xianglu)…» - курильница-гора «бошаньлу», бронза с инкрустацией, Западная Хань, II в. до н. э., Freer Gallery F1947.15a-b
# В рабочей папке исходники не хранятся (18 МБ): в проекте лежат только лёгкие сетки tools/cq/lh_models/*.npz и картинки assets/models/cq_lh_*.jpg.
import json, os, sys, urllib.request
OUT = sys.argv[1]; UA = {"User-Agent": "ShopSim-dev/1.0"}
PH = ["chinese_console_table", "chinese_screen_panels", "brass_vase_01", "brass_vase_03", "brass_diya_lantern", "antique_ceramic_vase_01", "planter_pot_clay", "chinese_stool",
      "wooden_lantern_01", "namaqualand_boulder_03", "chinese_armchair", "chinese_tea_table"]
SI = {"cosmic.glb": "https://3d-api.si.edu/content/document/3d_package:d8c62be8-4ebc-11ea-b77f-2e728ce88125/resources/cosmic-buddha-laser-scan-150k.glb",
      "xianglu.glb": "https://3d-api.si.edu/content/document/3d_package:ce850625-2cf1-4c6f-9086-0d5845d9a664/resources/incense-burner-in-the-form-of-a-mountain-(boshanlu)-150k-4096.glb"}
def get(url, path):
    if os.path.exists(path) and os.path.getsize(path) > 0: return
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with urllib.request.urlopen(urllib.request.Request(url, headers=UA), timeout=120) as r, open(path, "wb") as f: f.write(r.read())
for pid in PH:
    with urllib.request.urlopen(urllib.request.Request("https://api.polyhaven.com/files/" + pid, headers=UA), timeout=60) as r: g = json.load(r)["gltf"]["1k"]["gltf"]
    get(g["url"], os.path.join(OUT, pid, pid + ".gltf"))
    for rel, inc in g.get("include", {}).items():
        if rel.endswith(".bin") or "diff" in rel: get(inc["url"], os.path.join(OUT, pid, rel))
for name, url in SI.items(): get(url, os.path.join(OUT, name))
print("LH_FETCH_OK", len(PH), len(SI))
