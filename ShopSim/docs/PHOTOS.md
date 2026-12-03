# ShopSim — фотографии из игры: Чунцин

Прямая ссылка: https://github.com/standimaoff-oss/Shop-simul/blob/arena/4ba434fe-shop-simul/ShopSim/docs/PHOTOS.md

Скачать Windows-релиз: https://github.com/standimaoff-oss/Shop-simul/raw/refs/heads/arena/4ba434fe-shop-simul/ShopSim-win64-0.5.87.zip

## Шаг 5.92: кадры из игры (llvmpipe, maxtex 512, nomsaa, islrooms)

Снимки сделаны нативной Linux-сборкой на llvmpipe (программный OpenGL, Mesa 23.0.4).
Параметры: `--maxtex 512 --nomsaa --islrooms --weather 0`.
Все текстуры в полном разрешении, MSAA отключён, обманный интерьер включён.

### 1. Центр острова — вид на восток к Цзефанбэй

![Центр](photos/cq592/cq592_01_central.jpg)

[Открыть на GitHub](https://github.com/standimaoff-oss/Shop-simul/blob/arena/4ba434fe-shop-simul/ShopSim/docs/photos/cq592/cq592_01_central.jpg)

Камера (0, 0) → (200, 0). 1 929 298 △, 12.3 мс/кадр.

### 2. Северный жилой квартал

![Север](photos/cq592/cq592_02_north.jpg)

[Открыть на GitHub](https://github.com/standimaoff-oss/Shop-simul/blob/arena/4ba434fe-shop-simul/ShopSim/docs/photos/cq592/cq592_02_north.jpg)

Камера (200, −400) → (300, −300). 2 542 546 △, 20.3 мс/кадр.

### 3. Западный барьер — вид на восток

![Барьер](photos/cq592/cq592_03_barrier.jpg)

[Открыть на GitHub](https://github.com/standimaoff-oss/Shop-simul/blob/arena/4ba434fe-shop-simul/ShopSim/docs/photos/cq592/cq592_03_barrier.jpg)

Камера (−400, 0) → (−200, 0). 2 958 664 △, 68.9 мс/кадр.

### 4. Хунъядун и набережная

![Хунъядун](photos/cq592/cq592_04_hongya.jpg)

[Открыть на GitHub](https://github.com/standimaoff-oss/Shop-simul/blob/arena/4ba434fe-shop-simul/ShopSim/docs/photos/cq592/cq592_04_hongya.jpg)

Камера (100, −600) → (200, −500). 2 146 405 △, 29.0 мс/кадр.

### 5. Мост и северная набережная

![Мост](photos/cq592/cq592_05_bridge.jpg)

[Открыть на GitHub](https://github.com/standimaoff-oss/Shop-simul/blob/arena/4ba434fe-shop-simul/ShopSim/docs/photos/cq592/cq592_05_bridge.jpg)

Камера (500, 200) → (400, −200). 2 870 033 △, 273.6 мс/кадр.

### 6. Южный квартал

![Юг](photos/cq592/cq592_06_south.jpg)

[Открыть на GitHub](https://github.com/standimaoff-oss/Shop-simul/blob/arena/4ba434fe-shop-simul/ShopSim/docs/photos/cq592/cq592_06_south.jpg)

Камера (300, −700) → (200, −500). 2 458 444 △, 186.7 мс/кадр.

### 7. Чаотяньмэнь — восточная оконечность

![Чаотяньмэнь](photos/cq592/cq592_07_chaotian.jpg)

[Открыть на GitHub](https://github.com/standimaoff-oss/Shop-simul/blob/arena/4ba434fe-shop-simul/ShopSim/docs/photos/cq592/cq592_07_chaotian.jpg)

Камера (800, −900) → (700, −800). 3 293 618 △, 438.5 мс/кадр.

### 8. Крупный план фасада

![Фасад](photos/cq592/cq592_08_closeup.jpg)

[Открыть на GitHub](https://github.com/standimaoff-oss/Shop-simul/blob/arena/4ba434fe-shop-simul/ShopSim/docs/photos/cq592/cq592_08_closeup.jpg)

Камера (90, −10) → (61, −11). 725 602 △, 65.0 мс/кадр.

### 9. Жилой квартал крупным планом

![Жилой](photos/cq592/cq592_09_residential.jpg)

[Открыть на GitHub](https://github.com/standimaoff-oss/Shop-simul/blob/arena/4ba434fe-shop-simul/ShopSim/docs/photos/cq592/cq592_09_residential.jpg)

Камера (240, −350) → (260, −320). 1 987 703 △, 24.1 мс/кадр.

### 10. Центр на закате

![Закат](photos/cq592/cq592_10_evening.jpg)

[Открыть на GitHub](https://github.com/standimaoff-oss/Shop-simul/blob/arena/4ba434fe-shop-simul/ShopSim/docs/photos/cq592/cq592_10_evening.jpg)

Камера (0, 0) → (200, 0), `--sunset`. 1 924 941 △, 10.9 мс/кадр.

---

## Планы и схемы

### План острова

![План](chongqing_plan.png)

[Открыть на GitHub](https://github.com/standimaoff-oss/Shop-simul/blob/arena/4ba434fe-shop-simul/ShopSim/docs/chongqing_plan.png)

### Достройка (infill)

![Достройка](chongqing_infill.png)

[Открыть на GitHub](https://github.com/standimaoff-oss/Shop-simul/blob/arena/4ba434fe-shop-simul/ShopSim/docs/chongqing_infill.png)

---

## Технические подробности

- **Рендеринг**: llvmpipe (LLVM 15.0.6, 256 бит), программный OpenGL
- **Xvfb** :97, экран 1280×720×24
- 888 зданий, 704 дорог, 12 844 объекта, 4 317 913 △
- **BAD 0 of 3929**, **ON_ROAD 0**
- SHA-256: `c2447b2064d0c6f30124f0c7cd662b6da21e4f8798eccd26b2b64c8c614c996d`

### Обманный интерьер

Система `roomBehindGlass` работает для 43 зданий-героев (небоскрёбы с атласной текстурой
и маской `_m.png`). Маски для стеклянных текстур (`cq_glass_*_m.png`) присутствуют
в сборке (49 файлов, 70% пикселей — комнаты типов 1–7). Для 182 процедурных
жилых домов система использует текстуры стекла с пробивными окнами; маски
для них не генерируются, так как процедурные здания используют раздельные
текстуры (стена + стекло), а не единый атлас.

## Прямые ссылки

- [Windows-релиз (ZIP)](https://github.com/standimaoff-oss/Shop-simul/raw/refs/heads/arena/4ba434fe-shop-simul/ShopSim-win64-0.5.87.zip)
- [SHA-256](https://github.com/standimaoff-oss/Shop-simul/raw/refs/heads/arena/4ba434fe-shop-simul/ShopSim-win64-0.5.87.zip.sha256)
- [QA-отчёт](https://github.com/standimaoff-oss/Shop-simul/blob/arena/4ba434fe-shop-simul/ShopSim/docs/cq/street21/QA_REPORT.md)
