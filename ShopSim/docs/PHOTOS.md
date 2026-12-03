# ShopSim — фотографии из игры и план Чунцина

Прямая ссылка на эту страницу: https://github.com/standimaoff-oss/Shop-simul/blob/arena/4ba434fe-shop-simul/ShopSim/docs/PHOTOS.md

Скачать Windows-релиз: https://github.com/standimaoff-oss/Shop-simul/raw/refs/heads/arena/4ba434fe-shop-simul/ShopSim-win64-0.5.87.zip

## Шаг 5.91: настоящие кадры из игры

Ниже — **7 фотографий, отрисованных самой игрой ShopSim** на карте шага 5.91.
Это не планы, не коллажи и не диагностические проекции. Кадры сняты нативной
Linux-сборкой через llvmpipe (программный OpenGL) на Xvfb, 1600×900, `--nomsaa`.

В жилых домах достроенных кварталов теперь квартиры с окнами и балконами,
магазины на первых этажах и наружные блоки кондиционеров. Размытой зоны на
плане нет — остров застроен целиком.

![Контактный лист: 7 кадров из игры](photos/cq591/contact_sheet.jpg)

[Открыть контактный лист на GitHub](https://github.com/standimaoff-oss/Shop-simul/blob/arena/4ba434fe-shop-simul/ShopSim/docs/photos/cq591/contact_sheet.jpg)

### 1. Центр острова, вид на восток

![Центр острова](photos/cq591/cq591_01_central.jpg)

[Открыть фотографию на GitHub](https://github.com/standimaoff-oss/Shop-simul/blob/arena/4ba434fe-shop-simul/ShopSim/docs/photos/cq591/cq591_01_central.jpg)

Камера: (0, 0), цель: (200, 1). 2 030 563 треугольника, 11.5 мс/кадр.

### 2. Северный жилой квартал

![Северный квартал](photos/cq591/cq591_02_north.jpg)

[Открыть фотографию на GitHub](https://github.com/standimaoff-oss/Shop-simul/blob/arena/4ba434fe-shop-simul/ShopSim/docs/photos/cq591/cq591_02_north.jpg)

Камера: (200, −400), цель: (300, −300). 2 504 466 треугольников, 16.9 мс/кадр.

### 3. Западный барьер, вид на восток

![Западный барьер](photos/cq591/cq591_03_barrier.jpg)

[Открыть фотографию на GitHub](https://github.com/standimaoff-oss/Shop-simul/blob/arena/4ba434fe-shop-simul/ShopSim/docs/photos/cq591/cq591_03_barrier.jpg)

Камера: (−400, 0), цель: (−200, 0). 2 963 341 треугольник, 62.2 мс/кадр.

### 4. Вид сверху на центральную часть

![Вид сверху](photos/cq591/cq591_04_aerial.jpg)

[Открыть фотографию на GitHub](https://github.com/standimaoff-oss/Shop-simul/blob/arena/4ba434fe-shop-simul/ShopSim/docs/photos/cq591/cq591_04_aerial.jpg)

Камера: (200, 500), цель: (200, 0). 2 639 688 треугольников, 270 мс/кадр.

### 5. Вид издалека на остров

![Вид издалека](photos/cq591/cq591_05_far.jpg)

[Открыть фотографию на GitHub](https://github.com/standimaoff-oss/Shop-simul/blob/arena/4ba434fe-shop-simul/ShopSim/docs/photos/cq591/cq591_05_far.jpg)

Камера: (−200, 600), цель: (200, −200). 2 651 841 треугольник, 99.5 мс/кадр.

### 6. Мост и северная набережная

![Мост](photos/cq591/cq591_06_bridge.jpg)

[Открыть фотографию на GitHub](https://github.com/standimaoff-oss/Shop-simul/blob/arena/4ba434fe-shop-simul/ShopSim/docs/photos/cq591/cq591_06_bridge.jpg)

Камера: (500, 300), цель: (400, −300). 1 651 303 треугольника, 378 мс/кадр.

### 7. Хунъядун и набережная

![Хунъядун](photos/cq591/cq591_07_hongya.jpg)

[Открыть фотографию на GitHub](https://github.com/standimaoff-oss/Shop-simul/blob/arena/4ba434fe-shop-simul/ShopSim/docs/photos/cq591/cq591_07_hongya.jpg)

Камера: (100, −600), цель: (200, −500). 2 174 223 треугольника, 43.8 мс/кадр.

---

## Планы и схемы

### План острова Чунцин

![План острова](chongqing_plan.png)

[Открыть план на GitHub](https://github.com/standimaoff-oss/Shop-simul/blob/arena/4ba434fe-shop-simul/ShopSim/docs/chongqing_plan.png)

### Достройка (infill) — новые кварталы

![Достройка](chongqing_infill.png)

[Открыть на GitHub](https://github.com/standimaoff-oss/Shop-simul/blob/arena/4ba434fe-shop-simul/ShopSim/docs/chongqing_infill.png)

### Западный барьер

![Барьер](chongqing_barrier.png)

[Открыть на GitHub](https://github.com/standimaoff-oss/Shop-simul/blob/arena/4ba434fe-shop-simul/ShopSim/docs/chongqing_barrier.png)

### Южная часть

![Юг](chongqing_south.png)

[Открыть на GitHub](https://github.com/standimaoff-oss/Shop-simul/blob/arena/4ba434fe-shop-simul/ShopSim/docs/chongqing_south.png)

---

## Технические подробности

- Рендеринг: llvmpipe (LLVM 15.0.6, 256 бит), программный OpenGL
- Xvfb :97, экран 1280×720×24
- 888 зданий, 704 дорог, 12 844 объекта, 4 317 913 треугольников
- Windows-релиз не тестировался в этой среде (нет Wine/GPU)
- FPS на Intel HD 620 не измерялся (требуется реальное оборудование)

## Прямые ссылки

- [Windows-релиз (ZIP)](https://github.com/standimaoff-oss/Shop-simul/raw/refs/heads/arena/4ba434fe-shop-simul/ShopSim-win64-0.5.87.zip)
- [SHA-256](https://github.com/standimaoff-oss/Shop-simul/raw/refs/heads/arena/4ba434fe-shop-simul/ShopSim-win64-0.5.87.zip.sha256)
- [QA-отчёт](https://github.com/standimaoff-oss/Shop-simul/blob/arena/4ba434fe-shop-simul/ShopSim/docs/cq/street21/QA_REPORT.md)
