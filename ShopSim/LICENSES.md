# Лицензии сторонних материалов

| Что | Источник | Лицензия |
|---|---|---|
| Исходная основа карт (`assets/city.txt`, `assets/berlin.txt`, `assets/beijing.txt`; с шага 5.35 карты хранятся в игре и изменяются: река, дома, названия) | © участники OpenStreetMap, https://www.openstreetmap.org/copyright | ODbL 1.0 — авторство исходной основы указывается здесь; это единственное упоминание в проекте |
| Исходники фототекстур | Poly Haven, https://polyhaven.com | CC0 |
| Исходники фототекстур | ambientCG, https://ambientcg.com | CC0 |
| 3D-модели (`assets/models`): jacaranda_tree, island_tree_01, island_tree_02, shrub_02, street_lamp_01, metal_trash_can, modular_street_seating, painted_wooden_bench, utility_box_01, utility_box_02, covered_car, planter_box_01, trashbag | Poly Haven, https://polyhaven.com/models | CC0. Модели упрощены скриптом `tools/make_models.py` |
| 3D-модели предметов магазина (`assets/models`): steel_frame_shelves_01, steel_frame_shelves_02, steel_frame_shelves_03, worn_metal_rack, wooden_display_shelves_01, Shelf_01, wooden_bookshelf_worn, painted_wooden_shelves, CashRegister_01, metal_office_desk, painted_wooden_cabinet, painted_wooden_cabinet_02, vintage_wooden_drawer_01, painted_wooden_table, WoodenTable_01, CoffeeCart_01, Television_01, television_02, boombox, security_camera_01, wall_clock, ceiling_fan, modern_ceiling_lamp_01, painted_wooden_chair_01, plastic_monobloc_chair_01, metal_stool_01, Sofa_01, industrial_storage_cart, cardboard_box_01, plastic_crate_02, wooden_crate_02, WetFloorSign_01, korean_fire_extinguisher_01, potted_plant_04, medical_box, russian_food_cans_01, long_life_food, CheeseBox_01, bleach_bottle, multi_cleaner_bottle, plastic_bottle_gallon, spray_paint_bottles, food_apple_01 | Poly Haven, https://polyhaven.com/models | CC0. Упрощены, масштабированы и собраны в группы скриптом `tools/make_models.py items` |
| Модели машин, грузовиков и автобуса (`assets/models/v_*.ssm`, `v_*.png`, 23 вида): 1980s-sedan, 1980s-hatchback, 1990s-sedan, 1990s-hatchback, 1990s-station-wagon, 1990s-suv, 1990s-minivan, sedan, hatchback, suv, station-wagon, compact-car, pickup-truck, taxi, police-car, delivery-van, minibus, delivery-truck, dump-truck, garbage-truck, ambulance, fire-truck, city-bus | Grab3D, https://grab3d.com/models/vehicles/ | CC0 1.0 — так указано на сайте у каждой модели (без авторства и без регистрации). Скрипт `tools/make_vehicles.py` скачивает модели, упрощает их в 12–40 раз, делает три уровня детализации и раскраски |
| Набор Kenney «Car Kit» 3.1 | https://kenney.nl/assets/car-kit | CC0 1.0 (`third_party/kenney/License.txt`). Использовался в версиях 0.5.4–0.5.7; с 0.5.8 этих моделей в игре нет |
| Деревья (`assets/models/tree_a…f.ssm`, `tree_*_m.ssm`, `tree_bark*.jpg`, `tree_leaf_*.png`): геометрия BirchTree_1…5 и MapleTree_3 из набора Quaternius «Ultimate Stylized Nature» (май 2022), переработана скриптом `tools/make_trees.py`; текстура коры берёзы из того же набора. Листва и трава (`grass_tuft.png`) нарисованы скриптом | https://quaternius.com (зеркало https://github.com/agentkaerf/FreeModels) | CC0 1.0 |
| Ели (`assets/models/spruce*.ssm`, `spruce_bough*.png`) и эффекты служб (`beacon_*.ssm`, `fx_*.ssm`, `fx_*.png`) | построены в проекте (`tools/make_spruce.py`, `tools/make_fx.py`) | — | свои |
| Вывески и таблички служб, дворовый заборчик, плита ПО-2, люки и заплатки (`assets/textures/svc_atlas.png`, `fence_yard.png`, `fence_po2.jpg`, `road_decal.png`); перекраска пожарной машины (`v_fire_b.png`) | нарисованы в проекте (`tools/make_svc_tex.py`), сторонних материалов нет | — |
| Отвал снегоуборщика, оранжевый маячок, лопата, комья снега (`plow_blade.ssm`, `beacon_o.ssm`, `shovel.ssm`, `fx_snow.ssm`, `plow.png`, `fx_orange.png`, `fx_snow.png`) | построены в проекте (`tools/make_plow.py`) | — | свои |
| Модели людей и их анимация (`assets/people/men.ssk`, `women.ssk`): Casual_2, Casual_Hoodie, Suit, Worker, Punk, Farmer; Casual, Formal, Suit, Worker, Punk | Quaternius, наборы «Ultimate Modular Men» и «Ultimate Modular Women», https://quaternius.com. Файлы взяты с зеркала https://github.com/agentkaerf/FreeModels, потому что папки автора на Google Drive не отдавали файлы из-за квоты | CC0 1.0, тексты в `third_party/quaternius/`. Разобраны на части и пересобраны скриптом `tools/make_people.py` |
| Текстуры шага 5.5 (`facade_house.jpg`, `int_parquet.jpg`, `int_granite.jpg`, `int_marble.jpg`, `int_oak.jpg`, `int_terrazzo.jpg`): red_brick_03, yellow_brick, herringbone_parquet, granite_tile, marble_01, wood_floor, terrazzo_tiles | Poly Haven, https://polyhaven.com | CC0 |
| 46 предметов шага 5.5 (стеллажи «Лофт», «Сканди», «Классика» и другие, вешала, манекен, примерочная, мясная и хлебная витрины, печь, декор, одежда, выпечка; модели и их текстуры `x_*.png`) | Сделаны скриптом `tools/items_extra.py` | Собственная работа проекта |
| 25 предметов шага 5.6 (станция для шаурмы, роликовый гриль, микроволновка, тепловая витрина, коробки ингредиентов и заморозки, горячая выпечка, шаурма, хот-дог, газировка, чипсы, батончики; модели и их текстуры `x_*`, `goods_fb_*`) | Сделаны скриптом `tools/items_extra.py` | Собственная работа проекта |
| ТВ-панель на стену (`tv_wall.ssm`, `tv_wall_screen.jpg`) | Сделана скриптом `tools/make_models.py` | Собственная работа проекта |
| raylib 5.5 (`third_party/raylib`) | https://github.com/raysan5/raylib | zlib/libpng, текст в `third_party/raylib/LICENSE`. **Исходники изменены** (лицензия требует это отметить): `src/platforms/rcore_android.c` — размер кадра, очередь касаний, сохранение при сворачивании, контекст OpenGL ES 3, 24-битная глубина, экран не гаснет, завершение процесса; `src/rlgl.h` — `glDrawBuffers` вместо `glDrawBuffersEXT`. Все правки помечены словом ShopSim |
| earcut.hpp (`third_party/earcut`) | https://github.com/mapbox/earcut.hpp | ISC, текст в `third_party/earcut/LICENSE` |
| Шрифты DejaVu Sans (`assets/fonts`) | https://dejavu-fonts.github.io | Свободная лицензия DejaVu / Bitstream Vera |

Названия магазинов и организаций на вывесках с шага 5.35 придуманы заново (`tools/edit_map.py rename`); логотипы не используются: вывески нарисованы текстом.

Надписи и этикетки на упаковках товара — часть текстур моделей Poly Haven. Перед публичным выпуском стоит просмотреть их на совпадения с настоящими марками.

## Шаг 5.86

Чунцин, самая западная полоса полуострова до x = −2 800 м.

- **Карта.** Дороги, стены шести зданий и тротуары из OpenStreetMap (ODbL), без моделей зданий; данные те же ответы Overpass, что и в шаге 5.85.
- **Код.** `tools/cq/make_street5.py` (PLAY, CLIP), `src/chongqing.cpp` (`west3`, `district20`, правило торможения перед прохожим); собственный код проекта.

## Шаг 5.85

Чунцин, запад полуострова до x = −2 450 м.

- **Карта.** Контуры и высоты зданий, линии улиц и дорожек, названия и берега Цзялин/Янцзы (отношения 9087399 и 12982622) — © участники OpenStreetMap, ODbL 1.0, https://www.openstreetmap.org/copyright. Запросы Overpass: `tools/cq/overpass_street19_*.txt`; обработка `tools/cq/make_osm9.py`, выгрузка `tools/cq/osm9.json.gz`.
- **Модели и текстуры.** Новые дома типовые, уличные детали и силуэты построены скриптами проекта из прежних текстур; новых чужих моделей, текстур и звуков не добавлено.

## Шаг 5.84

Чунцин, запад полуострова до x = −1 500 м.

- **Карта.** Контуры и высоты домов, линии улиц и дорожек, названия, берега Цзялин и Янцзы (отношения 12982622 и 9087399), оси мостов 黄花园大桥 и 重庆长江大桥 — © участники OpenStreetMap, лицензия ODbL 1.0, https://www.openstreetmap.org/copyright. Новая выгрузка через Overpass API (запросы `tools/cq/overpass_street18_*.txt`), сокращена сценарием `tools/cq/make_osm8.py` до `tools/cq/osm8.json.gz`. Ширина тротуаров, места светофоров, ограждений, деревьев и скамеек, опоры и ограждение мостов, высота большинства силуэтов — оценка, в OSM этого нет.
- **Модели и текстуры.** Новые дома — типовые модели сценария `tools/cq/cq_blocks.py` с прежними текстурами игры; мосты собраны сценарием из брусков. Новых чужих моделей, текстур и звуков нет; нейросеть для картинок не использовалась.

## Шаг 5.83

Чунцин, юг полуострова до берега Янцзы.

- **Карта.** Контуры и высоты домов, линии улиц и дорожек, названия, берега Янцзы (отношение 9087399) — © участники OpenStreetMap, лицензия ODbL 1.0, https://www.openstreetmap.org/copyright. Новая выгрузка через Overpass API (запросы `tools/cq/overpass_street17_*.txt`), сокращена сценарием `tools/cq/make_osm7.py` до `tools/cq/osm7.json.gz`. Ширина тротуаров, места светофоров, ограждений, деревьев, скамеек и стоянок, высота домов без тега высоты — оценка, в OSM их нет.
- **Модели и текстуры.** Новые дома — типовые модели сценария `tools/cq/cq_blocks.py` с прежними текстурами игры. Новых чужих моделей, текстур и звуков нет; нейросеть для картинок не использовалась.

## Шаг 5.82

Чунцин: машины не останавливаются на «зебрах». Изменён только код игры (`src/chongqing.cpp`). Новых чужих материалов нет: ни моделей, ни текстур, ни звуков, ни данных карты не добавлено; нейросеть для картинок не использовалась.

## Шаг 5.81

Чунцин: переходы на остальных зебрах и связная сеть тротуаров. Новых чужих материалов нет: ни моделей, ни текстур, ни звуков не добавлено.

- **Карта.** Новые дорожки, переходы и проёмы в ограждениях построены скриптом `tools/cq/make_street5.py` из тех же линий улиц — © участники OpenStreetMap, лицензия ODbL 1.0; выгрузка прежняя (`tools/cq/osm6.json.gz`).
- **Модели** `assets/models/cq_s5_x*.ssm` (полосы зебр) сделаны тем же скриптом, без нейросети и чужих файлов; картинка разметки прежняя.

## Шаг 5.80

Чунцин: прохожие на переходах. Новых чужих материалов нет: ни моделей, ни текстур, ни звуков не добавлено.

- **Карта.** Дорожки прохожих и переходы (строки `W` и `WX` в `assets/chongqing.txt`) построены скриптом `tools/cq/make_street5.py` из тех же линий улиц — © участники OpenStreetMap, лицензия ODbL 1.0; выгрузка прежняя (`tools/cq/osm6.json.gz`).

## Шаг 5.79

Чунцин: машины на улицах и светофоры. Новых чужих материалов нет.

- **Карта.** Граф дорог построен из тех же линий улиц — © участники OpenStreetMap, лицензия ODbL 1.0; выгрузка прежняя (`tools/cq/osm6.json.gz`). Светофоров в данных нет: их места и расписание придуманы.
- **Модели огней** `assets/models/cq_sig_*.ssm` и картинка `cq_sig_y.png` сделаны скриптом `tools/cq/make_street5.py`, без нейросети и чужих файлов.
- **Машины** — модели из набора Самары, лицензии прежние (см. ниже).

## Шаг 5.78

Чунцин: проходы, дворы, стоянки, уличная мебель; монастырь 罗汉寺 с готовыми 3D-моделями.

- **Карта.** Пешеходные линии (`footway`, `steps`, `pedestrian`), линии улиц и контуры домов — © участники OpenStreetMap, лицензия ODbL 1.0; выгрузка прежняя (`tools/cq/osm6.json.gz`). Дворов, стоянок, переходов, светофоров и почти всех номеров домов в этой выгрузке нет — они расставлены по правилам сценария `tools/cq/make_street5.py`.
- **Готовые 3D-модели монастыря.** В игру входят упрощённые сетки (внутри `assets/models/cq_luohan.ssm` и `cq_b1309512032.ssm`) и уменьшенные цветовые карты `assets/models/cq_lh_*.jpg` (15 файлов). Исходники в проекте не хранятся; их скачивает `tools/cq/lh_fetch.py`, упрощает `tools/cq/lh_import.py` (Blender).

| Что в игре | Источник | Лицензия |
|---|---|---|
| Алтарный стол (`cq_lh_table.jpg`) | Poly Haven, «Chinese Console Table», https://polyhaven.com/a/chinese_console_table | CC0 |
| Ширмы (`cq_lh_screen.jpg`) | Poly Haven, «Chinese Screen Panels», https://polyhaven.com/a/chinese_screen_panels | CC0 |
| Латунные вазы (`cq_lh_vase1.jpg`, `cq_lh_vase3.jpg`) | Poly Haven, «Brass Vase 01», «Brass Vase 03», https://polyhaven.com/a/brass_vase_01, https://polyhaven.com/a/brass_vase_03 | CC0 |
| Латунная лампа (`cq_lh_diya.jpg`) | Poly Haven, «Brass Diya Lantern», https://polyhaven.com/a/brass_diya_lantern | CC0 |
| Керамическая ваза (`cq_lh_urn.jpg`) | Poly Haven, «Antique Ceramic Vase 01», https://polyhaven.com/a/antique_ceramic_vase_01 | CC0 |
| Глиняный горшок (`cq_lh_pot.jpg`) | Poly Haven, «Planter Pot Clay», https://polyhaven.com/a/planter_pot_clay | CC0 |
| Табурет (`cq_lh_stool.jpg`) | Poly Haven, «Chinese Stool», https://polyhaven.com/a/chinese_stool | CC0 |
| Деревянный фонарь (`cq_lh_wlamp.jpg`, `cq_lh_wlamp_1.jpg`) | Poly Haven, «Wooden Lantern 01», https://polyhaven.com/a/wooden_lantern_01 | CC0 |
| Камень (`cq_lh_rock.jpg`) | Poly Haven, «Namaqualand Boulder 03», https://polyhaven.com/a/namaqualand_boulder_03 | CC0 |
| Кресло и чайный столик (`cq_lh_chair.jpg`, `cq_lh_tea.jpg`) | Poly Haven, «Chinese Armchair», «Chinese Tea Table», https://polyhaven.com/a/chinese_armchair, https://polyhaven.com/a/chinese_tea_table | CC0 |
| Курильница во дворе (`cq_lh_censer.jpg`) | Smithsonian Institution, National Museum of Asian Art, «Lidded incense burner (xianglu) with geometric decoration and narrative scenes», F1947.15a-b, https://3d.si.edu/object/3d/lidded-incense-burner-xianglu-geometric-decoration-and-narrative-scenes:ce850625-2cf1-4c6f-9086-0d5845d9a664 | CC0 (на странице предмета: «Restrictions & Rights: CC0») |
| Каменный Будда в саду (`cq_lh_cosmic.jpg`) | Smithsonian Institution, National Museum of Asian Art, «Buddha draped in robes portraying the Realms of Existence» (Cosmic Buddha), F1923.15, https://3d.si.edu/object/3d/buddha-draped-robes-portraying-realms-existence:d8c62be8-4ebc-11ea-b77f-2e728ce88125 | CC0 (Smithsonian Open Access) |

  Smithsonian просит (не требует) указывать источник — он указан здесь. Курильница в игре увеличена до 4,5 м (настоящая — 18 см), каменный Будда — до 6,3 м (настоящий — 1,5 м): это вольность игры, а не сведения о предметах.
- **Сделано в этой работе сценариями** (без чужих материалов): картинка `assets/models/cq_dress.png` (забор, цифры и знак «号» табличек, знак «P», таблички «停车场» и «文明小区», шлагбаум — `tools/cq/cq_dress_tex.py`, шрифт Noto Sans CJK, лицензия OFL); `assets/models/cq_grass.jpg` — уменьшенная копия `assets/textures/grass.jpg`, которая уже была в игре.
- **Машины на стоянках, скамейки, урны, кусты, бамбук, деревья** — модели, которые уже были в игре (их источники — в таблицах ниже).
- **Номера домов условные**: назначены по порядку вдоль улицы и с настоящими адресами не совпадают.

## Шаг 5.77

Чунцин: монастырь 罗汉寺 и четыре здания-модели.

- **Карта.** Контуры зданий, число этажей, названия (地王广场, 大雄宝殿; названия улиц 白象街, 千厮门, набережной 嘉陵江滨江路) — © участники OpenStreetMap, лицензия ODbL 1.0; выгрузка та же, что в шагах 5.75–5.76 (`tools/cq/osm6.json.gz`).
- **Текстуры, нарисованные нейросетью в этой работе** (инструмент рисования Arena): четыре атласа фасадов по разметке `guides/blockout.png` — исходники `tools/cq/src_tex/hero_diwang.jpg`, `hero_baixiang.jpg`, `hero_qiansi.jpg`, `hero_jialing.jpg`; в игре — `assets/models/cq_h_<имя>.jpg`. Снимки настоящих зданий не использовались.
- **Монастырь** (зал, двор, ворота, боковые залы, курильница, фонари, львы, статуя) построен сценарием `tools/cq/cq_temple.py` с нуля; текстура `cq_luohan.png` (32 цвета и две доски с надписями «罗汉寺» и «大雄宝殿») нарисована тем же сценарием; плиты двора — текстура тротуара города `cq_walk.jpg` (собственная, см. раздел про дороги и тротуары ниже). Чертежи, снимки и чужие модели не использовались. Статуя — обобщённая фигура, не копия настоящей.
- **Названия.** «地王广场» — название здания из OSM; «罗汉寺» — название настоящего монастыря в Чунцине; надписи «白象街 / BAIXIANG STREET», «千厮门 / QIANSIMEN», «嘉陵江 / JIALING RIVER» — названия улицы, места и реки рядом с домами, а не самих домов (в OSM дома без названий). Логотипов нет.
- **Шрифты надписей на зданиях** — Noto Serif CJK и Noto Sans CJK, SIL Open Font License 1.1; в игру входят только как нарисованные буквы.
- **Новые и изменённые скрипты**: `tools/cq/build_street11.sh` (новый), `cq_temple.py`, `make_street5.py`, `hero_defs.py`, `hero_fp.py`, `build_heroes.sh` — собственные.

## Шаг 5.76

Чунцин: храмовый зал и пять зданий-моделей.

- **Карта.** Контуры и высоты зданий, названия (联合国际, 重庆万豪行政公寓, 重庆国贸格兰维大酒店, 重庆国贸中心A栋, 烟草大厦, 大雄宝殿) — © участники OpenStreetMap, лицензия ODbL 1.0; выгрузка та же, что в шаге 5.75 (`tools/cq/osm6.json.gz`).
- **Текстуры, нарисованные нейросетью в этой работе** (инструмент рисования Arena): пять атласов фасадов по разметке `guides/blockout.png` — исходники `tools/cq/src_tex/hero_united.jpg`, `hero_marriott.jpg`, `hero_glenview.jpg`, `hero_guomao.jpg`, `hero_yancao.jpg`; в игре — `assets/models/cq_h_<имя>.jpg`. Снимки настоящих зданий не использовались.
- **Храмовый зал** построен сценарием `tools/cq/cq_temple.py` с нуля, цветами палитры `cq_pal.png`; чертежи, снимки и чужие модели не использовались.
- **Названия.** «万豪» (Marriott) и «格兰维» (Glenview) — названия настоящих гостиничных марок, товарные знаки их владельцев; на вывесках — китайское название здания из OSM простым шрифтом и нейтральная английская строка («EXECUTIVE APARTMENTS», «GLENVIEW HOTEL»), логотипов нет. «联合国际», «重庆国贸中心», «烟草大厦» — названия зданий из OSM. Перед публичным выпуском названия гостиничных марок стоит заменить вымышленными.
- **Шрифты надписей на зданиях** — Noto Serif CJK и Noto Sans CJK, SIL Open Font License 1.1; в игру входят только как нарисованные буквы.
- **Новые и изменённые скрипты**: `tools/cq/cq_temple.py`, `build_street10.sh` (новые), `make_street5.py`, `hero_defs.py`, `hero_fp.py`, `build_heroes.sh` — собственные.

## Шаг 5.75

Чунцин: канатная дорога 长江索道 и четыре здания-модели.

- **Карта.** Оси канатной дороги (линии 129498052 и 1499802147), контуры станций (584370214, 584370215), контуры и высоты зданий, названия (长江索道, 新华路, 上新街, 重庆大剧院, 日月光中心, 解放碑中心) — © участники OpenStreetMap, лицензия ODbL 1.0. Ответ Overpass API на запрос `tools/cq/overpass_street9_cable.txt` добавлен к выгрузке шага 5.74 сценарием `tools/cq/make_osm6.py`; результат — `tools/cq/osm6.json.gz`.
- **Текстуры, нарисованные нейросетью в этой работе** (инструмент рисования Arena): четыре атласа фасадов по разметке `guides/blockout.png` — исходники `tools/cq/src_tex/hero_suodao.jpg`, `hero_theatre.jpg`, `hero_riyue.jpg`, `hero_hengda.jpg`; в игре — `assets/models/cq_h_<имя>.jpg`. Снимки настоящих зданий не использовались.
- **Канатная дорога** (канаты, причалы, кабина, южная станция) построена сценарием `tools/cq/cq_cable.py` с нуля; чертежи, снимки и чужие модели не использовались, размеры кроме осей — оценка.
- **Названия.** «长江索道 / YANGTZE CABLEWAY», «重庆大剧院 / GRAND THEATRE» — названия настоящих городских объектов; «日月光中心 / SML CENTRAL SQUARE» и «解放碑中心» — названия настоящих торговых и жилых комплексов, на вывесках простым шрифтом, без логотипов. Перед публичным выпуском торговые названия стоит заменить вымышленными.
- **Шрифты надписей на зданиях** — Noto Serif CJK и Noto Sans CJK, SIL Open Font License 1.1; в игру входят только как нарисованные буквы.
- **Новые и изменённые скрипты**: `tools/cq/cq_cable.py`, `make_osm6.py`, `build_street9.sh` (новые), `make_street5.py`, `hero_defs.py`, `hero_fp.py`, `build_heroes.sh` — собственные.

## Шаг 5.74

Чунцин: мыс 朝天门, две реки, два моста, шесть зданий-моделей.

- **Карта.** Контуры зданий и их частей, оси улиц и мостов, берега рек Цзялин и Янцзы (отношения 12982622 и 9087399), высоты, названия (重庆来福士, 庆隆海客瀛洲, 基良广场, 时代天骄, 海韵大厦, 朝天门广场, 千厮门大桥, 东水门大桥) — © участники OpenStreetMap, лицензия ODbL 1.0. Ответы Overpass API от 30.11.2026 на запросы `tools/cq/overpass_street7.txt` и `tools/cq/overpass_street8_far.txt`, сокращённые сценарием `tools/cq/make_osm5.py`, лежат в `tools/cq/osm5.json.gz` (1 192 линии, 8 121 точка, 126 домов дальних берегов). Файл `osm4.json.gz` шага 5.73 им заменён. Производные данные — `assets/chongqing.txt`, `assets/cq_floor.bin`, модели `cq_b*`, `cq_s5_*`, `cq_s8_land`, `cq_s8_bridges`, `cq_s8_far` — распространяются на тех же условиях ODbL.
- **Текстуры, нарисованные нейросетью в этой работе** (инструмент рисования Arena): шесть атласов фасадов по разметке `guides/blockout.png` — исходники `tools/cq/src_tex/hero_raffles.jpg`, `hero_qinglong.jpg`, `hero_t249.jpg`, `hero_jiliang.jpg`, `hero_shidai.jpg`, `hero_haiyun.jpg`; в игре — `assets/models/cq_h_<имя>.jpg`. Снимки настоящих зданий не использовались.
- **Мосты** построены сценарием `tools/cq/cq_bridge.py` с нуля; чертежи и чужие модели не использовались, размеры кроме оси — оценка.
- **Текстуры воды** `assets/models/cq_water.jpg` и `cq_water2.jpg` нарисованы скриптом `make_street5.py` (сумма синусов), без нейросети и без чужих изображений.
- **Названия.** «重庆来福士 / RAFFLES CITY» — название настоящего торгового комплекса и товарный знак его владельца; на вывеске простым шрифтом, без логотипа. Перед публичным выпуском его стоит заменить вымышленным. «基良广场», «时代天骄», «庆隆海客瀛洲», «海韵大厦» — названия зданий из OSM. «朝天门 / CHAOTIANMEN» на башне 249 м — название района (у здания в OSM названия нет).
- **Шрифты игры** DejaVu Sans и DejaVu Sans Bold (`assets/fonts`) урезаны до нужных знаков программой `pyftsubset` (fontTools): лицензия DejaVu / Bitstream Vera разрешает изменённые версии; текст лицензии — в `licenses/`. Условие лицензии для изменённых версий — в названии не должно быть слов «Bitstream» и «Vera» — выполнено: шрифты называются DejaVu.
- **Шрифты надписей на зданиях** — Noto Serif CJK и Noto Sans CJK, SIL Open Font License 1.1; в игру входят только как нарисованные буквы.
- **Новые и изменённые скрипты**: `tools/cq/make_osm5.py`, `cq_bridge.py`, `rooms_split.py`, `build_street8.sh` (новые), `make_street5.py`, `hero_build.py`, `hero_defs.py`, `hero_fp.py`, `build_heroes.sh` — собственные.

## Шаг 5.73

Чунцин: два новых района, река, шесть зданий-моделей; аэропорт: Чунцин и Швейцария на табло.

- **Карта.** Контуры зданий, оси улиц, высоты, этажность и названия (洪崖洞, 重庆国泰艺术中心, 复星国际中心, 中国人寿大厦, 泛华大厦, 半岛国际大厦, названия улиц и домов) — © участники OpenStreetMap, лицензия ODbL 1.0. Ответ Overpass API от 30.11.2026 на запрос `tools/cq/overpass_street7.txt`, сокращённый до нужных ключей, лежит в `tools/cq/osm4.json.gz` (496 линий, 3 876 точек). Производные данные — `assets/chongqing.txt`, `assets/cq_floor.bin`, модели `cq_b*`, `cq_s5_*`, `cq_s7_river` — распространяются на тех же условиях ODbL.
- **Текстуры, нарисованные нейросетью в этой работе** (инструмент рисования Arena): шесть атласов фасадов по разметке `guides/blockout.png` — исходники `tools/cq/src_tex/hero_hongya.jpg`, `hero_guotaiart.jpg`, `hero_fosun.jpg`, `hero_life.jpg`, `hero_fanhua.jpg`, `hero_bandao.jpg`; в игре — `assets/models/cq_h_<имя>.jpg`. Снимки настоящих зданий не использовались.
- **Текстура воды** `assets/models/cq_water.jpg` нарисована скриптом `make_street5.py` (сумма синусов), без нейросети и без чужих изображений.
- **Комнаты за стеклом**: маски `cq_h_*_m.png` пишет `tools/cq/rooms_mask.py`; атлас комнат `cq_rooms.png` — шага 5.70.
- **Названия.** «洪崖洞 / HONGYADONG», «重庆国泰艺术中心 / GUOTAI ARTS CENTER», «复星国际中心 / FOSUN CENTER», «中国人寿 / CHINA LIFE», «泛华大厦 / FANHUA BUILDING», «半岛国际大厦 / BANDAO INTERNATIONAL» — названия зданий из OSM, на вывесках простым шрифтом, без логотипов и фирменных знаков. Перед публичным выпуском вывески «CHINA LIFE» и «FOSUN» стоит заменить вымышленными: это названия действующих компаний.
- **Табло аэропорта**: названия направлений и номера рейсов вымышлены («Волга-Авиа» VG 401 / 402 / 501 / 502), нарисованы скриптом `tools/make_airport.py`.
- **Шрифты** надписей — Noto Serif CJK и Noto Sans CJK, SIL Open Font License 1.1; в игру входят только как нарисованные буквы.
- **Новые и изменённые скрипты**: `tools/cq/cq_blocks.py`, `tools/cq/build_street7.sh` (новые), `make_street5.py`, `hero_defs.py`, `hero_fp.py`, `build_heroes.sh`, `tools/make_airport.py` — собственные.

## Шаг 5.72

Чунцин: комнаты за стеклом у всех зданий-моделей, шесть новых зданий, рейс в Чунцин вместо Пекина.

- **Карта.** Контуры зданий 412612151, 412612147, 412612146, 1479516695, 412612145, 1446707827, высоты (Westin — 245 м, башня 1479516695 — 145 м) и названия (解放碑威斯汀酒店, 重庆大都会广场, 扬子岛酒店) — © участники OpenStreetMap, лицензия ODbL 1.0 (тот же ответ Overpass, `tools/cq/osm3.json`). Остальные высоты — оценка.
- **Текстуры, нарисованные нейросетью в этой работе** (инструмент рисования Arena): шесть атласов фасадов по разметке `guides/blockout.png` — исходники `tools/cq/src_tex/hero_westin.jpg`, `hero_metro.jpg`, `hero_yangtze.jpg`, `hero_t145.jpg`, `hero_comm.jpg`, `hero_zr.jpg`; в игре — `assets/models/cq_h_<имя>.jpg`. Вывески, экраны и стёкла витрин поверх нарисованы скриптами. Снимки настоящих зданий не использовались.
- **Комнаты за стеклом**: маски `assets/models/cq_h_*_m.png` пишет `tools/cq/rooms_mask.py` (собственный, написан заново); атлас комнат `cq_rooms.png` — шага 5.70, нарисован скриптом без нейросети.
- **Названия.** «THE WESTIN», «解放碑威斯汀酒店», «METROPOLITAN MALL», «重庆大都会广场», «扬子岛酒店», «YANGTZE ISLAND HOTEL» — названия зданий из OSM, на вывесках простым шрифтом, без логотипов. «解放碑购物广场», «邹容路 商务中心», «大都会商厦» и их английские подписи придуманы для зданий без имени в OSM. Перед публичным выпуском названия настоящих гостиниц стоит заменить.
- **Шрифты** надписей — Noto Serif CJK и Noto Sans CJK, SIL Open Font License 1.1; в игру входят только как нарисованные буквы.
- **Новые и изменённые скрипты**: `tools/cq/rooms_mask.py` (новый), `hero_defs.py`, `hero_fp.py`, `hero_build.py`, `build_heroes.sh`, `make_street5.py` — собственные.

## Шаг 5.71

Чунцин: дороги, тротуары, декор, улица 5 (邹容路, восточная часть), два здания-модели.

- **Дороги, тротуары и декор** — собственная работа, без нейросети и без чужих изображений: сетки `assets/models/cq_s5_*.ssm` и сетку высот `assets/cq_floor.bin` строит `tools/cq/make_street5.py`; текстуры `cq_walk.jpg`, `cq_curb.jpg`, `cq_tact.jpg`, `cq_decor.png` рисует `tools/cq/make_street_tex.py`. Асфальт — прежняя текстура `cq_road.jpg`, цвета — прежняя палитра `cq_pal.png`.
- **Карта.** Оси, классы, число полос и названия 66 проезжих улиц, контуры зданий 230583760 и 923829979, высота (137 м) и название (凯悦解放碑), отметки KFC и Bank of China — © участники OpenStreetMap, лицензия ODbL 1.0. Данные запрошены заново через Overpass API (зеркало `maps.mail.ru/osm/tools/overpass`) и лежат в `tools/cq/osm3.json`.
- **Снимки-образцы** (в игру не входят): поиск картинок дал два снимка площади у памятника (news.sina.com.cn, sohu.com); новых зданий на них нет, по ним оценены только цвет мостовой и общий вид квартала.
- **Текстуры, нарисованные нейросетью в этой работе** (инструмент рисования Arena): два атласа фасадов по разметке `guides/style_ref` — исходники `tools/cq/src_tex/hero_hyatt.jpg`, `hero_south.jpg`; в игре — `assets/models/cq_h_hyatt.jpg`, `cq_h_south.jpg`. Вывески поверх нарисованы скриптом.
- **Шрифты** надписей — Noto Serif CJK (вывески зданий) и Noto Sans CJK (знаки, таблички, остановка), SIL Open Font License 1.1; в игру входят только как нарисованные буквы. «HYATT REGENCY» и «重庆解放碑凯悦酒店» — название отеля из OSM; «中国银行» — по отметке банка в OSM; «购物中心», «文明出行», текст экрана и расписание на остановке — условные. Названия улиц на табличках — из OSM. Знаки дорожного движения нарисованы скриптом по общему виду китайских знаков.
- **Новые скрипты**: `tools/cq/make_street5.py`, `tools/cq/make_street_tex.py`, `tools/cq/build_street5.sh`, `tools/cq/build_heroes.sh` — собственные.
- **Сжатие картинок**: `advpng` из пакета AdvanceCOMP (GPL-3.0) использован как инструмент при сборке; в игру не входит.

## Шаг 5.70

Чунцин: комнаты за стеклом, улица 4 (民权路), три здания-модели.

- **Комнаты за стеклом** — собственная работа, без нейросети и без чужих изображений: атлас `assets/models/cq_rooms.png`, витрины `cq_shop.jpg`, стекло `cq_glass_a..d.jpg` и маски `*_m.png` рисует `tools/cq/make_rooms.py` (вместе с `tools/cq/rooms_mask.py`); шейдер `cqRoom` в `src/main.cpp` написан для этого шага. Приём (комната считается в шейдере по лучу взгляда) общеизвестен под названием interior mapping; чужой код не использовался.
- **Карта.** Контуры зданий 486221602, 704026256, 412612160, 1479510814, 1179975775, высоты (239, 288, 300 м), названия (新华国际, 英利国际购物中心, 解放碑时尚文化城), ось улицы 59146776 — © участники OpenStreetMap, лицензия ODbL 1.0 (тот же ответ Overpass, что в шаге 5.67).
- **Снимки-образцы** (в игру не входят): найдены поиском картинок по названиям 新华国际大厦, 英利国际金融中心, 解放碑时尚文化城; по ним оценены цвета и пропорции.
- **Текстуры, нарисованные нейросетью в этой работе** (инструмент рисования Arena): три атласа фасадов по разметке `guides/blockout.png` — исходники `tools/cq/src_tex/hero_xinhua.jpg`, `hero_yingli.jpg`, `hero_fashion.jpg`; в игре — `assets/models/cq_h_*.jpg`. Вывески, экраны и витрины поверх нарисованы скриптом.
- **Шрифт** надписей — Noto Serif CJK (SIL Open Font License 1.1), в игру входит только как нарисованные буквы. «XINHUA INTERNATIONAL» — английское название из OSM; «YINGLI», «FASHION CITY» и тексты экранов — условные.
- **Новые скрипты**: `tools/cq/make_rooms.py`, `tools/cq/rooms_mask.py`, `tools/cq/build_street4.sh` — собственные.

## Шаг 5.69

Чунцин, улица 3 (邹容路 к западу от памятника), четыре здания-модели, прохожие.

- **Карта.** Контуры зданий 1430534886, 64902246, 809713447, 412612153, 704026255 и соседних, высоты (283, 262, 28 м), названия (重庆世界贸易中心, 重庆国泰广场, 重庆百货), оси улиц 59146715, 59146778, 59146772 — © участники OpenStreetMap, лицензия ODbL 1.0 (тот же ответ Overpass, что в шаге 5.67). Названия точек рядом с улицей (重庆书城 / Chongqing Bookstore, Apple Store и другие) — отдельный запрос Overpass в этом шаге, тоже ODbL; в игру из него вошло только название 重庆书城.
- **Снимки-образцы** (в игру не входят, только образец вида зданий): найдены поиском картинок по названиям 重庆世界贸易中心, 重庆国泰广场, 重庆百货大楼, 重庆书城; по ним оценены пропорции и цвета, по ним же взята надпись вывески 重百大楼.
- **Текстуры, нарисованные нейросетью в этой работе** (инструмент рисования Arena): четыре атласа фасадов по разметке `guides/blockout.png` — исходники `tools/cq/src_tex/hero_wtc.jpg`, `hero_guotai.jpg`, `hero_cbest.jpg`, `hero_book.jpg`; в игре — `assets/models/cq_h_*.jpg`. Вывески и экраны поверх нарисованы скриптом `tools/cq/hero_tex.py` (экраны — из `cq_ads.jpg` шага 5.67), маски ночных окон `cq_h_*_m.png` — им же.
- **Шрифт** надписей — Noto Serif CJK (SIL Open Font License 1.1), в игру входит только как нарисованные буквы. «GUOTAI PLAZA» и тексты экранов — условные.
- **Прохожие** — модели людей и анимация, уже входившие в игру (лицензии — в разделах прежних шагов); код `cq::collect` в `src/chongqing.cpp` и расчёт дорожек в `tools/cq/make_street1.py` написаны для этого шага.
- **Новые скрипты**: `tools/cq/hero_fp.py`, `tools/cq/build_street3.sh` — собственные.

## Шаг 5.68

Чунцин, улица 2 (пешеходная 民族路) и четыре здания-модели.

- **Карта.** Контуры зданий 1314075403, 1423606094, 412612144, 439938678, 846586995 и соседних, высоты (340, 195, 228 м) и этажность (28), названия, ось улицы 59146772 — © участники OpenStreetMap, лицензия ODbL 1.0 (тот же ответ Overpass, что в шаге 5.67: `tools/cq/overpass_street1.txt`).
- **Снимки-образцы** (в игру не входят, использованы только как образец вида зданий): найдены поиском картинок по названиям 重庆环球金融中心, 重庆时代广场, 金渝大厦, 民族路步行街; пропорции подиумов, башен и венчаний — оценка по ним.
- **Текстуры, нарисованные нейросетью в этой работе** (инструмент рисования Arena): четыре атласа фасадов по разметке `guides/blockout.png` — исходники `tools/cq/src_tex/hero_wfc.jpg`, `hero_times.jpg`, `hero_jinyu.jpg`, `hero_ochre.jpg`; в игре — `assets/models/cq_h_*.jpg`. Вывески и экраны поверх нарисованы скриптом `tools/cq/hero_tex.py` (экраны — из `cq_ads.jpg` шага 5.67). Маски ночных окон `cq_h_*_m.png` построены тем же скриптом.
- **Шрифт** надписей — Noto Serif CJK (SIL Open Font License 1.1), в игру входит только как нарисованные буквы. Названия 重庆环球金融中心 / WFC, 重庆时代广场 / TIMES SQUARE, 金渝大厦 — настоящие названия зданий; «JINYU TOWER», «民族路 / MINZU ROAD» и тексты экранов — условные.
- **Деревья, скамейки, урны** — модели, уже входившие в игру (лицензии — в разделах прежних шагов).
- **Программа сборки.** Blender 4.3.2 (GPL) — только инструмент; новые скрипты `tools/cq/hero_defs.py`, `hero_build.py`, `hero_tex.py`, `hero_finish.py`, `build_street2.sh` написаны для этого шага и используют модули регламента `skill_mod1.py` … `skill_mod4.py`.
- **Режим для слабого ПК** (`src/hw.cpp`) — собственный код; на Windows вызывает системные функции `EnumDisplayDevicesA` и `GlobalMemoryStatusEx`.

## Шаг 5.67

Чунцин, улица 1 (площадь у памятника «Цзефанбэй»).

- **Карта.** Контуры зданий, их высоты и этажность (там, где они указаны), оси улиц — © участники OpenStreetMap, лицензия ODbL 1.0 (https://www.openstreetmap.org/copyright). Получены через Overpass API (https://overpass-api.de), запрос лежит в `tools/cq/overpass_street1.txt` (прямоугольник 29,5568–29,5634° с. ш., 106,5695–106,5772° в. д.). Производные файлы: `assets/chongqing.txt`, модели `assets/models/cq_b*.ssm`, `cq_s1_ground.ssm`. Названия зданий на вывесках (重庆百货, 重庆时代广场 / Times Square, 扬子岛酒店, 新华国际, 大都会广场) взяты из OSM; это настоящие названия, права на них — у владельцев, перед публичным выпуском их стоит просмотреть. Вывеска «金鹰财富中心» видна на снимках площади, но на каком именно здании она висит, по данным OSM не установлено: в игре она повешена на башню 金渝大厦 предположительно.
- **Размеры памятника** (восьмигранник со стороной 2,55 м, высота 27,5 м, площадка радиусом 10 м и высотой 1,6 м, часы на четырёх гранях, по пять окон на остальных) — из открытых описаний на сайтах dfz.cq.gov.cn (городская летопись Чунцина) и whlyw.cq.gov.cn (комитет по культуре и туризму). Точные адреса страниц не сохранены; при повторной проверке в этом шаге страницы не открылись, так что перепроверить цифры не удалось. Высоты поясов, выступы, цоколь, фонарь и шлем подобраны по снимкам на глаз.
- **Снимки-образцы** памятника и площади найдены поиском картинок и использованы только как образец вида; в игру и в рабочую папку они не входят. Адреса источников этих снимков не сохранены.
- **Текстуры, нарисованные нейросетью в этой работе** (инструмент рисования Arena, по картам-подсказкам развёртки): три четверти атласа памятника `tools/cq/src_tex/mon_q1..3.jpg` (из них собран `assets/models/cq_monument.jpg`), плитка мостовой `pave_raw.jpg`, облицовка `clad_raw.jpg`, картинка с часами для экрана `ad_raw.jpg` (без названий и знаков марок). Остальные текстуры `cq_*` рисует `tools/cq/make_textures.py`. Рекламные экраны выдуманы; настоящих марок на них нет.
- **Шрифт** надписей на текстурах — Noto Serif CJK (SIL Open Font License 1.1), в игру входит только как нарисованные буквы. Надпись на памятнике в жизни — рукописная (Лю Бочэн); в игре набрана шрифтом.
- **Программа сборки.** Blender 4.3.2 (GPL) используется только как инструмент. Файлы `tools/cq/skill_mod1.py` … `skill_mod4.py` — модули из регламента заказчика `TZ_SKILL_Blender_UV_Texturing_ArenaAI.md` (раздел 4), без изменений.

## Шаг 5.66

Новых материалов нет. Песок у бордюров, листья у камня и швы панелей считает шейдер (`src/main.cpp`), лента под песок — геометрия из `src/curbs.h`. Снимки для сравнения (`docs/screenshots/5_66_*.jpg`) — кадры самой игры, подписи набраны шрифтом DejaVu Sans.

## Шаг 5.65

Новых материалов нет. Листья и колеи считает шейдер (`src/main.cpp`), ленты под колеи — геометрия из `src/worldgen.cpp`. Снимки (`docs/screenshots/5_65_*.jpg`; пары сравнения пересняты в шаге 5.66) — кадры самой игры, подписи набраны шрифтом DejaVu Sans (в игру шрифт этим не добавлялся).

## Шаг 5.64

| Что | Откуда | Лицензия |
|---|---|---|
| Надписи из баллончика (`assets/textures/graffiti.png`, 8 надписей) | Нарисованы кодом с нуля: `tools/make_graffiti.py`, шрифт DejaVu Sans Bold (лицензия Bitstream Vera, в игру сам шрифт этим файлом не добавляется). Чужих картинок нет | Свои, как и вся игра |

Потёки, грязь, ржавчина, мох, зерно плёнки — считаются шейдером (`src/main.cpp`), картинок для них нет. Провода и тень вдоль стен — геометрия из `src/worldgen.cpp`.

## Шаг 5.63

Новых материалов нет: гости — те же модели людей, что на улицах (Quaternius, CC0, см. ниже), код свой (`src/home_guests.inc`).

## Шаг 5.62

| Что | Откуда | Лицензия |
|---|---|---|
| Гараж и его ворота (`assets/models/yard_garage.ssm`, `yard_gdoor.ssm`, `yard_brick.png`, `yard_gdoor.png`) | Собраны кодом: `tools/make_yard.py` | Свои, как и вся игра |
| Лестница, второй этаж, подвал | Строятся в игре (`src/hall.cpp`, `src/house.inc`); мебель — модели каталога из прежних шагов | — |

Новых сторонних материалов в шаге 5.62 нет.

## Шаг 5.61

| Что | Откуда | Лицензия |
|---|---|---|
| Кабина вертолёта изнутри, лыжи с палками, лыжня, след заноса, ком снега (`assets/models/heli_cabin.ssm`, `alp_ski.ssm`, `ski_track.ssm`, `ski_scrape.ssm`, `ski_puff.ssm`), текстура с приборами (`heli_cab.jpg`) | построены и нарисованы для проекта скриптом `tools/make_tour.py`, шрифт DejaVu Sans | часть проекта |

Чужих материалов в этом шаге нет. Надписи на приборах и бортовой номер HB-ZSM выдуманы.

## Шаг 5.60

| Что | Откуда | Лицензия |
|---|---|---|
| Моторная лодка (`assets/models/isl_boat.ssm`, `isl_boat2.ssm`, `boat_pal.png`) | «Zodiac boat», автор RedC130, https://sketchfab.com/3d-models/zodiac-boat-a10b7997f1514bd7829ece74f68c681c; файл взят из репозитория https://github.com/bob6664569/open-water. Изменения: упрощена сетка, перекрашена, прозрачная оболочка оставлена только в кокпите, размер 7 м | CC BY 4.0 |
| Яхта (`assets/models/isl_yacht.ssm`) | «motoryacht 35», автор angelo raffaele catalano, https://sketchfab.com/3d-models/motoryacht-35-0bdd7a0de7254426890bb5745bb7da6d; файл взят из того же репозитория. Изменения: сетка упрощена с 773 до 70 тысяч треугольников, перекрашена, стёкла вынесены в отдельную часть, размер 14 м | CC BY 4.0 |
| Корпус подводной лодки (`assets/models/sea_sub.ssm`) | «Ballistic missile submarine», автор Sketlux, https://opengameart.org/content/ballistic-missile-submarine. Изменения: вытянут до 17 м, перекрашен, добавлены стеклянный нос и иллюминаторы | CC0 |
| Стол со стулом во дворе (`assets/models/yard_set.ssm`) | Poly Haven, «Outdoor Table Chair Set 01», https://polyhaven.com/a/outdoor_table_chair_set_01 | CC0 |
| Штакетник, столб калитки, мангал, клумба, цветы в ящик, площадка и навес для машины (`yard_*.ssm`, `yard_coals.png`, `yard_tiles.png`), экраны телевизоров (`tv_pic.ssm`, `tv_dark.ssm`, `tv_off.png`), салон подводной лодки (`sea_sub_in.ssm`) | строятся кодом: `tools/make_yard.py`, `tools/make_chores.py`, `tools/make_sea.py` | часть проекта |

## Шаг 5.59

| Что | Откуда | Лицензия |
|---|---|---|
| Вертолёт (`assets/models/heli.ssm`, `heli_rotor.ssm`) | «Rescue Helicopter (low poly)», автор blueskinrulez (https://sketchfab.com/blueskinrulez, исходная модель https://sketchfab.com/models/0c4d0167c739469a992b5dab8fde510f); взято с OpenGameArt (выложил brylie, https://opengameart.org/content/rescue-helicopter-low-poly). Изменения: масштаб 0,9, цвета материалов перенесены в общую палитру, несущий винт отделён в свою модель; конвертер `tools/make_sea.py` | CC-BY 4.0 |
| Подводная лодка с салоном (`sea_sub`, `sea_sub_in`; с шага 5.60 наружный корпус — готовая модель, см. выше), кабина вертолёта изнутри (`heli_cabin`), подсветка витрин, гирлянды, ёлка, цифра 8 | строятся кодом, `tools/make_sea.py`, `src/shop.cpp` | часть проекта |

## Шаг 5.58

| Что | Откуда | Лицензия |
|---|---|---|
| Рыбы, дельфин, акула, кит, скат (`sea_fish1..3`, `sea_dolphin`, `sea_shark`, `sea_whale`, `sea_manta`) | Quaternius, «Animated Fish Pack», OpenGameArt | CC0 1.0 |
| Затонувший корабль, сундук, якорь (`sea_wreck`, `sea_chest`, `sea_anchor`, `sea_pirate.png`) | Quaternius, «Pirate Kit» (взято с зеркала на GitHub `agentkaerf/FreeModels`) | CC0 1.0 |
| Корова, бык, олень, олениха, лиса (`alp_cow`, `alp_cow_eat`, `alp_bull`, `alp_deer`, `alp_deer_eat`, `alp_stag`, `alp_fox`) | Quaternius, «Ultimate Animated Animals» (то же зеркало) | CC0 1.0 |
| Кораллы, морская звезда, водоросли, лыжи, вывески и указатели `signs58.jpg` (подлодка и вертолёт шага 5.58 заменены в шаге 5.59) | строятся и рисуются кодом, `tools/make_sea.py` | часть проекта |
| Запись и воспроизведение голоса | miniaudio (входит в raylib), сжатие по мю-закону написано в `src/voice.cpp` | miniaudio: общественное достояние или MIT-0 |

Модели Quaternius перенесены в игру без анимации (`tools/make_sea.py`); движение рыб сделано кодом.

## Шаг 5.53

| Что | Источник | Лицензия |
|---|---|---|
| `assets/textures/sky_pano.jpg` - панорама неба (верхняя полусфера, 1024 x 256) | Poly Haven, HDRI `kloofendal_48d_partly_cloudy_puresky` (Greg Zaal; правка неба - Jarod Guest), файл «Tonemapped JPG» | CC0 |
| `assets/textures/berlin_stone.jpg` | Poly Haven, `large_sandstone_blocks_01` (Rob Tuytel), Diffuse 1k | CC0 |
| `assets/textures/beijing_roof.jpg` | Poly Haven, `ceramic_roof_01` (Rob Tuytel), Diffuse 1k, переведён в серый | CC0 |
| `assets/textures/island_sand.jpg` | Poly Haven, `coast_sand_01` (Rob Tuytel), Diffuse 1k | CC0 |
| `assets/textures/island_stucco.jpg` | Poly Haven, `white_rough_plaster` (Rob Tuytel), Diffuse 1k, переведён в серый, контраст снижен | CC0 |
| `assets/textures/island_roof.jpg` | Poly Haven, `clay_roof_tiles_02` (Amal Kumar), Diffuse 1k | CC0 |
| `assets/textures/swiss_height.png` - новая карта высот | `tools/make_terrain.py`, как в шаге 5.52 (fastscapelib 0.3.0, GPL-3.0, в игру не входит) | часть проекта |

Все снимки уменьшены и приведены к среднему цвету прежних текстур скриптом `tools/make_citytex.py`. Водопад, русла и шейдер падающей воды написаны для проекта, чужого кода в них нет.

## Шаг 5.52

| Что | Источник | Лицензия |
|---|---|---|
| `assets/textures/swiss_height.png` - карта высот гор Швейцарии | построена скриптом проекта `tools/make_terrain.py` из высот, которые даёт сама игра (`ShopSim --swdump`) | часть проекта |
| Программа fastscapelib 0.3.0 (Benoît Bovy и др.), которой скрипт считает размыв | https://github.com/fastscape-lem/fastscapelib | GPL-3.0. В игру не входит и с ней не распространяется: ставится отдельно (`pip install fastscapelib`) и нужна только чтобы заново построить карту |
| Библиотеки скрипта: numpy, scipy, pillow | PyPI | BSD / HPND; в игру не входят |

Карта высот - это результат работы программы, а не её код. Это описание того, что откуда взято, а не юридическое заключение.

## Шаг 5.51

| Что | Источник | Лицензия |
|---|---|---|
| `assets/textures/pom_heights.jpg`, канал R: карта смещений «Old Stone Wall» (Charlotte Baglioni) | Poly Haven, https://polyhaven.com/a/old_stone_wall | CC0 |
| `assets/textures/pbr_heights.jpg`: карты смещений (Displacement, 1k) «Asphalt 02», «Red Brick 03», «Yellow Brick» (Rob Tuytel) | Poly Haven, https://polyhaven.com/a/asphalt_02, https://polyhaven.com/a/red_brick_03, https://polyhaven.com/a/yellow_brick | CC0 |
| Тот же файл, каналы G и B: высота получена из текстур игры `pavers.jpg` и `paving.jpg` скриптом `tools/make_pom.py` | производное от текстур проекта | как у исходных текстур |
| Parallax Occlusion Mapping в `FS_MAIN`; шум с производными `vnoiseD`, `eroded` в `src/swiss.cpp` | код проекта, написан заново | часть проекта |

**Про шейдер «Elevated» (Inigo Quilez, shadertoy.com/view/MdX3Rr).** Его код не использован и в проект не попал: в заголовке шейдера автор оставляет все права за собой и запрещает использовать работу в любых продуктах, коммерческих и некоммерческих. Код рельефа (вкладка Buffer A) при работе не читался. Из шейдера взята только идея вида. Приём «шум с производными, гасящий мелкие октавы на крутых склонах» общеизвестен; реализация своя, на своей решётке случайных чисел. Это описание кода, а не юридическое заключение.

## Шаг 5.50

| Что | Источник | Лицензия |
|---|---|---|
| `assets/textures/swiss_ground.jpg`: R - «Leafy Grass» (Charlotte Baglioni), G - «Forest Leaves 02» (Rob Tuytel), B - «Gravel» (Dimitrios Savva); из каждого снимка взята только яркость, скрипт `tools/make_ground.py` | Poly Haven: https://polyhaven.com/a/leafy_grass, https://polyhaven.com/a/forest_leaves_02, https://polyhaven.com/a/gravel | CC0 |
| `assets/textures/swiss_stone.jpg`: «Old Stone Wall» (Charlotte Baglioni), уменьшена до 768 x 768, выровнена по яркости | Poly Haven: https://polyhaven.com/a/old_stone_wall | CC0 |
| Огороды, карта травы с высотой земли, новый рельеф (`gardens`, `lawn`, `rawH` в `src/swiss.cpp`; `grassZoneMapH` в `src/models.cpp`) | код проекта | часть проекта |

## Шаг 5.49

| Что | Источник | Лицензия |
|---|---|---|
| `assets/textures/swiss_rock.jpg` (скала гор Швейцарии; собрана из `rock_face_03_diff_1k.jpg` и `rock_face_03_nor_gl_1k.jpg` скриптом `tools/make_rock.py`: яркость камня и два канала наклона поверхности) | Poly Haven, «Rock Face 03», авторы Dario Barresi (съёмка) и Rico Cilliers (обработка), https://polyhaven.com/a/rock_face_03 | CC0 |
| `assets/textures/rock_boulder.jpg` (валуны и камни, шаг 5.57; сделана из яркости `swiss_rock.jpg` скриптом `tools/make_boulder.py`: серый камень пятнами, лишайник, рыжие потёки) | Poly Haven, «Rock Face 03», авторы Dario Barresi (съёмка) и Rico Cilliers (обработка), https://polyhaven.com/a/rock_face_03 | CC0 |
| Рельеф с полкой и нижней долиной (`rawH`, `crag`, `cragQ` в `src/swiss.cpp`), наложение текстуры скалы в `FS_MAIN` | код проекта, шум свой | часть проекта |

## Шаг 5.48

| Что | Источник | Лицензия |
|---|---|---|
| Рельеф Швейцарии (`mE`, `cliffK`, `rawH` в `src/swiss.cpp`) | код проекта; шум свой (`hashI`, `vnoise`, `fbm`, `ridged` в том же файле — решётка случайных чисел со сглаживанием, свои числа и свой поворот октав) | часть проекта |
| Раскраска гор в `FS_MAIN` (`crownH`, порода, зелень на скале) | код проекта | часть проекта |

**Функции из шейдера «Rainforest» (Inigo Quilez, CC BY-NC-SA 3.0) из проекта удалены:** `iqHash`, `iqNoise`, `iqFbm9`, `iqE`, `cliffStep` в коде больше нет (проверка: `grep -n "iq[A-Z]" src/swiss.cpp` ничего не находит). Сам шейдер остаётся только образцом вида: цвет скал, оливковый полог леса, пояса обрывов. Файл `rainforest-3d.html` в архив игры не входит.

Оговорка: это описание того, что сделано в коде, а не юридическое заключение. Если игра пойдёт в продажу, вопрос «достаточно ли похожего вида без чужого кода» стоит показать юристу.

## Шаг 5.47

| Что | Источник | Лицензия |
|---|---|---|
| Картинка всплеска дождя `assets/textures/rain_splash.png` (20 кадров 4 × 5; переведена из `public/splash.webp` в серую с прозрачностью и уменьшена до 1024 × 720) | raindrops-v2, https://github.com/frmlinn/raindrops-v2 (снимок `6e95911`) | MIT |
| Дождь: форма капли («неровная капсула»), разворот капли к камере, всплески по кадрам — переписано на C++ по `src/simulation/Rain3D.js` (`drawPrecip`, `rainTexInit` в `src/main.cpp`) | raindrops-v2, там же | MIT |
| Раскраска склонов в `FS_MAIN` (скала с промоинами, ковёр крон, синяя даль) | код проекта, написан по виду того же шейдера; шум свой (`vnoise`) | часть проекта |
| Текстуры `swiss_stone.jpg`, `swiss_deco.png` | нарисованы кодом, `tools/make_swiss.py` | часть проекта |

**Про «Rainforest».** В шаге 5.47 функции шума этого шейдера (CC BY-NC-SA 3.0) были перенесены в `src/swiss.cpp`. В шаге 5.48 они удалены и заменены своим шумом — см. раздел «Шаг 5.48».

## Шаг 5.46

Сторонних файлов не добавлено.

| Что | Источник | Лицензия |
|---|---|---|
| Текстуры `swiss_window.jpg`, `swiss_window_mask.png`, `swiss_shop.jpg`, `swiss_shop_mask.png`, `swiss_signs.jpg` (окно шале, витрина, вывески) | нарисованы кодом, `tools/make_swiss.py`; шрифт вывесок — DejaVu Sans Bold, уже входивший в игру | часть проекта; шрифт — лицензия DejaVu (см. ниже) |
| Цвет и рельеф швейцарских склонов, облака на стене | код проекта (`FS_MAIN` в `src/main.cpp`, `src/swiss.cpp`), собственный шум | часть проекта |

Снимок шейдера «Rainforest» служил только образцом вида (цвет скал, зелень на склонах). **Код шейдера не использован.** Названия на вывесках («Bäckerei · Konditorei», «Souvenirs · Alpkäse», «Hotel Alpenblick», «Bahnhof») — обычные слова, не марки.

## Шаг 5.45

Сторонних файлов (моделей, текстур, звуков) не добавлено. Деревья и кусты в Швейцарии — уже имевшиеся модели (см. таблицы ниже).

| Что | Источник | Лицензия |
|---|---|---|
| Швейцарская деревня: горы, река, дома, дороги, карта | код проекта (`src/swiss.cpp`); фотография Гриндельвальда служила только образцом вида, в игру не входит | часть проекта |
| Свет в тенях, воздушная дымка, клочья облаков на скале, рельеф земли | код проекта (`FS_MAIN`, `reliefInit` в `src/main.cpp`), собственный шум | часть проекта |
| Освещение облаков и ореол солнца | правка `FS_SKY`; сами объёмные облака — из shaderbox (Valentin Galea), как и раньше | MIT, указано ниже |

Шейдер «Rainforest» (Inigo Quilez, Shadertoy) распространяется под CC BY-NC-SA 3.0 и для продаваемой игры не подходит: **его код не использован**, ни целиком, ни частями. Шейдер «Raymarching — Primitives» (Shadertoy Xds3zN, лицензия MIT) просмотрен как справочный материал, код из него не взят.

## Шаг 5.44

Сторонних файлов (моделей, текстур, звуков) не добавлено. Новые шейдеры написаны для проекта; использованы общеизвестные опубликованные алгоритмы:

| Что | Источник | Лицензия |
|---|---|---|
| Затенение и отсвет по буферу глубины, контактные тени, свечение, резкость | код проекта (`FS_AO`, `FS_AOBLUR`, `FS_BRIGHT`, `FS_POST` в `src/main.cpp`) | часть проекта |
| Сглаживание по яркости | шейдер проекта по алгоритму FXAA (автор Timothy Lottes, NVIDIA); строение повторяет распространённый короткий вариант этого алгоритма | алгоритм опубликован NVIDIA для свободного использования; точный текст условий исходного FXAA перед публичным выпуском стоит сверить |
| Рельеф по рисунку текстуры | код проекта по методу из статьи M. Mikkelsen, «Bump Mapping Unparametrized Surfaces on the GPU» (2010) | часть проекта (метод, а не чужой код) |

## Шаг 5.43

| Что | Источник | Лицензия |
|---|---|---|
| 22 модели для квартиры (мебель, сантехника, кухня, прихожая) | построены кодом: `tools/items_home2.py`, `tools/items_home.py` | часть проекта |
| Новые обои и полы квартиры | оттенки уже имевшихся материалов (`src/home.inc`) | как у исходных материалов, см. таблицы ниже |
| Шапки, шарф, зонт, позы рук прохожих | построены кодом: `src/people.cpp` | часть проекта |
| Ценники, экран персонала, грузчики, уборщик | код проекта | часть проекта |

Новых сторонних материалов в этом шаге нет.

## Шаг 5.42

| Что | Источник | Лицензия |
|---|---|---|
| Вода (море, каналы, фонтаны), капли на стекле, плоские облака, объёмный свет (`FS_VOL`), зори, радуга | написаны для проекта | часть проекта |
| Разметка полей, мачты освещения, трибуны, баскетбольные щиты, сетки ворот, фонтан, беседки | построены кодом: `src/city.cpp` (`decorateSport`, `decorateParks`), `src/worldgen.cpp` | часть проекта |

В игре не осталось материалов с запретом коммерческого использования. Остаются обязательства: указание авторов моделей CC BY 4.0 (таблицы ниже), текст лицензии MIT для объёмных облаков, упоминание OpenStreetMap (ODbL) для основы карты, тексты лицензий raylib (zlib) и earcut (ISC) — всё это лежит в папке `licenses/` и в этом файле.

## Шаг 5.34

Вода, капли дождя на стекле и плоский слой облаков с шага 5.42 написаны для игры заново и входят в проект без ограничений (`SEA_GLSL`, `FS_WATER`, `FS_DROPS`, `cloudsFlat` в `src/main.cpp`, волны на процессоре — `isl::waveH` в `src/island.cpp`). До шага 5.42 на их месте стояли три шейдера под некоммерческой лицензией CC BY-NC-SA 3.0; их текста в игре больше нет, поэтому запрета на продажу игры с этой стороны не осталось.

| Что | Источник | Лицензия |
|---|---|---|
| Объёмные облака (шаг 5.35, `FS_SKY`: `cloudsVol`) | перенос шейдера «clouds» из valentingalea/shaderbox, https://github.com/valentingalea/shaderbox | MIT — Copyright (c) 2017 Valentin Galea. Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the "Software"), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions: The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software. THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND. |
| Текстура дворцовых стен и крыш Пекина (`assets/textures/beijing_palace.jpg`, шаг 5.35) | сгенерирована нейросетью для этого проекта | своя, без ограничений |
| Атлас Пекина 1024² (вывески, уличные таблички, дорожные знаки, экраны, растяжки), тротуары, новые здания-заполнение | нарисованы и построены кодом: `tools/make_berlin.py`, `tools/build_berlin.py`, `src/streets.inc`, `src/beijing_det.inc` | часть проекта |


## Шаг 5.33

Модели со Sketchfab, все под лицензией Creative Commons Attribution 4.0 (CC BY 4.0, https://creativecommons.org/licenses/by/4.0/). Модели изменены: упрощены, перекрашены, текстуры сведены в листы (скрипт `tools/make_sketchfab.py`).

| Что | Источник | Лицензия |
|---|---|---|
| Деревья `tree_a..i`, кусты `bush_a..e`, клевер и цветы в траве | «Shapespark low poly exterior plants kit», автор Shapespark: https://sketchfab.com/models/de9e79fc07b748d1a6ac055b49ee5c67 | CC BY 4.0 |
| Пальмы `palm_a..d` | «Palm Trees», автор YadroGames: https://sketchfab.com/models/55690379305145488e20afb05fc687e6 | CC BY 4.0 |
| Бамбук `bamboo_a..c`, `bamboo_bush` | «Free Bamboo Set», автор JonhGillessen: https://sketchfab.com/models/e9f9fa5397814f81bf85ad06acf5bf30 | CC BY 4.0 |
| Новогодняя ёлка `xmas_tree` | «2.5k Followers Christmas Special», автор SpatialNeglect: https://sketchfab.com/models/1fd1cdc4c2d94ecfa8d80a25f1818e8c | CC BY 4.0 |
| Растения в траве `plant_*` (карточки, отрисованные с моделей) | «Plants Ready», автор Marbles studio: https://sketchfab.com/models/7cb66b15705447f9a3fb533a33e2d73f | CC BY 4.0 |
| Пучки травы `grass_tuft.png` | «Realtime Grass», автор mfhscoobydoo: https://sketchfab.com/models/07d38555cae844f7abdeace9d19c4777 | CC BY 4.0 |
| Шейдеры воды, облаков, капель на стекле | написаны для игры заново | своё |

## Шаг 5.32

| Что | Источник | Лицензия |
|---|---|---|
| Танк Т-34-85 (`assets/models/ber_tank.ssm`) | OpenGameArt, «T-34/85», автор Lotnik, файл `Rudy.blend`: https://opengameart.org/content/t-3485 | CC0 1.0 |
| Гаубица (`assets/models/ber_howitzer.ssm`) | OpenGameArt, «Blender models for Freeciv units» (набор Cimpletoon), файл `howitzer.blend`: https://opengameart.org/content/blender-models-for-freeciv-units | CC0 1.0 |
| Фасады, черепица и атлас Пекина (`assets/textures/beijing_*`) | нарисованы скриптом `tools/make_berlin.py`; иероглифы набраны шрифтом Noto Serif CJK (SIL OFL 1.1) — сам шрифт в игру не входит | часть проекта |

## Шаг 5.31

| Что | Источник | Лицензия |
|---|---|---|
| Солдат, конь, фонтан, двухэтажный автобус, фургон с едой, велосипед (`assets/models/ber_*.ssm`, `ber_props.png`) | grab3d.com: `soldier`, `horse`, `fountain`, `double-decker-bus`, `food-truck`, `bicycle`; упрощены и перекрашены скриптом `tools/make_landmarks.py` | CC0 1.0 |
| Фасады Берлина с масками окон (`berlin_fac_a…d.jpg`, `*_mask.png`), стела «BER» | `tools/make_berlin.py` | часть проекта |

## Шаг 5.30

| Что | Источник | Лицензия |
|---|---|---|
| Фасады, Рейхстаг, песчаник, вода, атлас флагов и вывесок (`assets/textures/berlin_*.jpg`, `berlin_atlas.png`) | нарисованы скриптом `tools/make_berlin.py`, шрифт DejaVu Sans | часть проекта |
| Рейхстаг, Бранденбургские ворота, советский мемориал, стелы, телебашня, колонна Победы | построены кодом игры (`src/berlin_lm.inc`) по общеизвестным размерам | часть проекта |
| Табло рейсов над стойками 2, 4 и 5 (`assets/textures/airport_atlas.jpg`) | `tools/make_airport.py` | часть проекта |

## Шаг 5.29

| Что | Источник | Лицензия |
|---|---|---|
| Электрокар, скутер, дверь гостиничного номера (`assets/models/isl_cart.ssm`, `isl_scooter.ssm`, `isl_door.ssm`) | сделаны для проекта скриптом `tools/make_island.py` | часть проекта |
| Новый атлас островов 2048 × 1024: окна со ставнями, балконные и арочные двери, витрины, ограждение, лифт, ворота, цифры номеров, картины, 20 вывесок (`assets/textures/island_atlas.png`) | нарисован тем же скриптом, шрифт DejaVu Sans | часть проекта |

## Шаг 5.28

| Что | Источник | Лицензия |
|---|---|---|
| Буй, щит «For sale» (`assets/models/isl_*.ssm`, `isl_models.jpg`; лодка и яхта с шага 5.60 — готовые модели, см. «Шаг 5.60») | сделаны для проекта скриптом `tools/make_island.py` | часть проекта |
| Вывески, окна, двери, листья пальм, зонты, маркизы, солома, дно бассейна (`assets/textures/island_atlas.png`) | нарисованы тем же скриптом, шрифт DejaVu Sans | часть проекта |
| Черепица, штукатурка, песок (`island_roof.jpg`, `island_stucco.jpg`, `island_sand.jpg`) | созданы тем же скриптом | часть проекта |
| Шум прибоя (`assets/sound/sea.ogg`) | синтезирован тем же скриптом | часть проекта |

Острова Исла-Дорада и Исла-Перла, отель, виллы и рейсы VG 205 / VG 206 выдуманы и не повторяют настоящих мест. Чужих материалов в этом шаге нет.

## Шаг 5.27

| Что | Источник | Лицензия |
|---|---|---|
| Самолёты и чемоданы (`assets/models/air_plane_*.ssm`, `air_plane_*.jpg`, `air_bag_*.ssm`, `air_bag.jpg`) | сделаны для проекта скриптом `tools/make_airport.py` | часть проекта |
| Вывески, табло, витрины, плакаты аэропорта (`assets/textures/airport_atlas.jpg`) | нарисованы тем же скриптом, шрифт DejaVu Sans | часть проекта; шрифт — лицензия DejaVu |
| Гул двигателей (`assets/sound/jet.ogg`) | синтезирован тем же скриптом | часть проекта |

Авиакомпании «Волга-Авиа», «Самарские авиалинии», «Жигули Эйр», номера рейсов и кафе «Взлёт» выдуманы. Аэропорт не повторяет настоящий аэропорт Самары (Курумоч).

## Шаг 5.26

| Что | Источник | Лицензия |
|---|---|---|
| Скамейка и уличная урна (`assets/models/bench.ssm`, `bench_wood.ssm`, `bin_street.ssm`, `bench_street.jpg`, `bench_street_dark.jpg`) | loafbrr, «Lamp Post, Bench, Trashcan», https://opengameart.org/content/lamp-post-bench-trashcan (https://loafbrr.itch.io/) | CC0 1.0; указание автора не обязательно, приведено из благодарности. Преобразовано `tools/make_bench.py` |
| Эталон «советский микрорайон сверху» (`refs/new3/soviet_district_top.jpg`) | сгенерирован нейросетью для проекта | в игру не входит |

## Шаг 5.25

Новых сторонних материалов нет: зал банка и двери строит код игры (`src/bank.inc`) из уже имеющихся текстур мрамора, гранита и дуба (Poly Haven / ambientCG, CC0), люди — прежние модели Quaternius (CC0).

## Шаг 5.24

Новых сторонних материалов нет. Фасад банка (`assets/textures/bank_facade.jpg`) целиком нарисован скриптом `tools/make_bank.py`; присланная пользователем фотография здания Банка России служила только образцом и в игру не входит. Надпись набрана шрифтом DejaVu (лицензия — в `licenses/`). Модель антикражных рамок (`assets/models/antitheft_gate.ssm`) строит `tools/items_extra.py`.

## Шаг 5.23

Новых сторонних материалов нет: заборы частного сектора строит код игры из уже имеющихся текстур дерева и профлиста.

## Шаг 5.22

Новых сторонних материалов нет. Модели кассового бокса с лентой и кассы самообслуживания (`assets/models/checkout_belt.ssm`, `self_checkout.ssm`, текстуры `x_pos_*.jpg`) построены скриптом `tools/items_extra.py`; крыльцо, сени и прочие детали частных домов строит код игры.

## Шаг 5.21

| Что | Откуда | Лицензия |
|---|---|---|
| Фотографии окон и застеклённых лоджий, плитка стены в `assets/textures/facade_panel.jpg`, `facade_panel5.jpg`, `facade_brick_red.jpg`, `facade_brick_white.jpg`, `facade_stair.jpg` (файлы набора `my16wins1…7.png`, `balkons1…4.png`, `whiteplitka.png`) | «Residential building lowpoly apartment block», Mixazzz, opengameart.org/content/residential-building-lowpoly-apartment-block; собрано в фасады `tools/make_facades.py` | CC0 1.0 |
| Стены тех же фасадов: `concrete_wall_008`, `red_brick_03`, `yellow_brick` | Poly Haven, polyhaven.com | CC0 1.0 |

Фотографии настоящих домов (серии 1-464, 1-447, самарские девятиэтажки), найденные поиском, служили только образцом для сравнения; в игру они не входят.

## Шаг 5.20

**С версии 0.5.20 модель ниже в игру не входит** (файлы `bld_*` удалены); запись оставлена для истории.

| Что | Откуда | Лицензия |
|---|---|---|
| Жилые дома `assets/models/bld_4…16.ssm`, `bld_ggb.jpg`, маска окон `bld_ggb_m.png` | «Soviet Panel Apartment House 3D», GGBotNet, opengameart.org/content/soviet-panel-apartment-house-3d; секции на другое число этажей и маска окон сделаны `tools/make_buildings.py` | CC0 1.0 |

## Шаг 5.7

| Что | Откуда | Лицензия |
|---|---|---|
| Фонарь, пожарный гидрант, светофор, конус, барьер (`assets/models/lamp_street.ssm`, `hydrant.ssm`, `tlight.ssm`, `cone.ssm`, `barrier.ssm`, `q_zombie_*.png`) | Quaternius, набор «Zombie Apocalypse Kit» (зеркало github.com/agentkaerf/FreeModels) | CC0 1.0 |
| Секции ограды и балконное ограждение (`fence_metal.ssm`, `fence_ornate.ssm`, `balcony_rail.ssm`, `q_medieval_*.png`) — лежат в ресурсах, в игре пока не расставлены | Quaternius, набор «Medieval Village MegaKit» | CC0 1.0 |
| Автобус (`bus.ssm`, `bus_open.ssm`, `bus_*.png`, `bus_floor.jpg`) | собственная модель, `tools/make_bus.py` | часть проекта |

## Шаг 5.18

Звуки `assets/sound/*.ogg` — записи Joseph Sardin с BigSoundBank.com. Сайт распространяет их под Creative Commons CC0 1.0 (общественное достояние): можно использовать без указания автора и без отчислений, в том числе в играх. Записи нарезаны, сведены в моно 24 кГц и закольцованы (`tools/make_sounds.py`).

| Запись | Откуда | Лицензия |
|---|---|---|
| № 0165 — «Footsteps on wooden floor» | bigsoundbank.com, файл `UPLOAD/ogg/0165.ogg` | CC0 1.0 |
| № 0189 — «Car start (Citroen Saxo)» | bigsoundbank.com, файл `UPLOAD/ogg/0189.ogg` | CC0 1.0 |
| № 0258 — «Car horn» | bigsoundbank.com, файл `UPLOAD/ogg/0258.ogg` | CC0 1.0 |
| № 0339 — «Coin in cup #1» | bigsoundbank.com, файл `UPLOAD/ogg/0339.ogg` | CC0 1.0 |
| № 0608 — «Crossroads ambience» | bigsoundbank.com, файл `UPLOAD/ogg/0608.ogg` | CC0 1.0 |
| № 0659 — «Wind in a tree» | bigsoundbank.com, файл `UPLOAD/ogg/0659.ogg` | CC0 1.0 |
| № 0682 — «Barking of a small dog» | bigsoundbank.com, файл `UPLOAD/ogg/0682.ogg` | CC0 1.0 |
| № 0792 — «Metal drawer» | bigsoundbank.com, файл `UPLOAD/ogg/0792.ogg` | CC0 1.0 |
| № 0886 — «Two-tone siren» | bigsoundbank.com, файл `UPLOAD/ogg/0886.ogg` | CC0 1.0 |
| № 0999 — «Countryside morning birds» | bigsoundbank.com, файл `UPLOAD/ogg/0999.ogg` | CC0 1.0 |
| № 1145 — «Iveco Daily diesel engine» | bigsoundbank.com, файл `UPLOAD/ogg/1145.ogg` | CC0 1.0 |
| № 1289 — «Rain on concrete» | bigsoundbank.com, файл `UPLOAD/ogg/1289.ogg` | CC0 1.0 |
| № 1318 — «Footsteps on concrete» | bigsoundbank.com, файл `UPLOAD/ogg/1318.ogg` | CC0 1.0 |
| № 1417 — «Supermarket checkout beep» | bigsoundbank.com, файл `UPLOAD/ogg/1417.ogg` | CC0 1.0 |
| № 1526 — «Peugeot 107 door» | bigsoundbank.com, файл `UPLOAD/ogg/1526.ogg` | CC0 1.0 |
| № 1703 — «Apartment door opening» | bigsoundbank.com, файл `UPLOAD/ogg/1703.ogg` | CC0 1.0 |
| № 1704 — «Apartment door closing» | bigsoundbank.com, файл `UPLOAD/ogg/1704.ogg` | CC0 1.0 |
| № 1711 — «Small elevator» | bigsoundbank.com, файл `UPLOAD/ogg/1711.ogg` | CC0 1.0 |
| № 2387 — «Ground-floor apartment ambience» | bigsoundbank.com, файл `UPLOAD/ogg/2387.ogg` | CC0 1.0 |
| № 2890 — «Footsteps in the snow» | bigsoundbank.com, файл `UPLOAD/ogg/2890.ogg` | CC0 1.0 |
| № 2955 — «Barking dog #3» | bigsoundbank.com, файл `UPLOAD/ogg/2955.ogg` | CC0 1.0 |
| № 3113 — «Thunder #2» | bigsoundbank.com, файл `UPLOAD/ogg/3113.ogg` | CC0 1.0 |
| № 3114 — «Thunder #3» | bigsoundbank.com, файл `UPLOAD/ogg/3114.ogg` | CC0 1.0 |

## Шаг 5.17

| Что | Откуда | Лицензия |
|---|---|---|
| Собаки `assets/models/dog_husky.sdg`, `dog_shiba.sdg` (Husky, ShibaInu) | Quaternius, «Ultimate Animated Animals», quaternius.com; конвертер `tools/make_dogs.py` | CC0 1.0 |
| `assets/music/guitar1.ogg` — «Apple Cider» | Zane Little Music, opengameart.org/content/apple-cider | CC0 1.0 |
| `assets/music/guitar2.ogg` — «A Small Fire Will Do (Calming Loop)» | Trex0n, opengameart.org/content/a-small-fire-will-do-calming-loop | CC0 1.0 |
| `assets/music/guitar3.ogg` — «Etirwer» | Kistol, opengameart.org/content/etirwer | CC0 1.0 |
| `assets/music/accordion1.ogg` — «The Accordion Sample» | Spring Spring, opengameart.org/content/the-accordion-sample | CC0 1.0 |
| `assets/music/accordion2.ogg` — «The Accordion Sample IV» | Spring Spring, opengameart.org/content/the-accordion-sample-iv | CC0 1.0 (также OGA-BY 3.0) |

Записи укорочены до 60–85 секунд, сведены в моно и закольцованы (`tools/make_music.py`). CC0 не требует указывать авторов; они названы из уважения к их работе.

## Шаг 5.16

| Что | Откуда | Лицензия |
|---|---|---|
| Звуки и музыка (сканер, касса, монеты, лай, гитара, аккордеон, голос) | синтезируются программой при запуске, `src/snd.cpp`; мелодии сочинены для игры | часть проекта |
| Шапки, шарфы, капюшоны, зонты, гитара, аккордеон, собаки, чехол для гитары | сетки строятся кодом, `src/people.cpp`, `src/life.cpp` | часть проекта |
| Машины в объявлениях и у игрока | те же модели Grab3D, что и в уличном движении | CC0 1.0 |

## Шаг 5.15

| Что | Откуда | Лицензия |
|---|---|---|
| Мебель и вещи для квартиры (`assets/models`): GothicBed_01, vintage_day_bed, sofa_02, sofa_03, ArmChair_01, GreenChair_01, modern_arm_chair_01, mid_century_lounge_chair, Rockingchair_01, Ottoman_01, GothicCabinet_01, GothicCommode_01, ClassicConsole_01, WoodenTable_03, modern_wooden_cabinet, ClassicNightstand_01, painted_wooden_nightstand, round_wooden_table_02, dining_table, wooden_table_02, modern_coffee_table_01, coffee_table_round_01, side_table_01, painted_wooden_chair_02, painted_wooden_stool, chinese_screen_panels, lantern_chandelier_01, classic_laptop, gaming_console, vintage_electric_kettle, alarm_clock_01, vintage_grandfather_clock_01, fancy_picture_frame_01, ornate_mirror_01, dartboard, ceramic_vase_01, ceramic_vase_02, ceramic_vase_03, throw_pillows_01, standing_picture_frame_01, rubber_duck_toy | Poly Haven, https://polyhaven.com | CC0 |
| Ковры, шторы, «стенка», шкаф-купе, кровати, письменный стол, стиральная машина, плоский телевизор, лампы, люстра, бра, полка, книги, две картины (`h_*.jpg`, `h_*.png` и модели) | нарисованы и построены кодом, `tools/items_home.py` | часть проекта |
| Обои `wallpaper.jpg`, атлас балконов и подъездов `yard_atlas.png` | нарисованы кодом, `tools/make_home_tex.py` | часть проекта |
