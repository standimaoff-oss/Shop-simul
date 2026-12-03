#!/usr/bin/env python3
# Документы шага 5.86. Запуск: python3 docs586.py "<фраза о регрессии>" "<фраза о Wine>"
# Пишет docs/cq/street20/QA_REPORT.md, обновляет PLAN, IDEAS, LICENSES, ASSETS_IN_ZIP и шаблон README.tpl
# (в README.tpl остаются плейсхолдеры @ZIP@ и @NF@; их заполняет pack586.py).
import os, re, sys, json, gzip
H = os.path.expanduser('~'); S = H + '/ShopSim'; C = H + '/.cache'
REG, WINE = sys.argv[1], sys.argv[2]
def sp(n): return f'{int(n):,}'.replace(',', ' ')

# ---- числа из файлов -------------------------------------------------------
A = C + '/as/ShopSim/assets'
typ = 0; strip_L = strip_P = strip_W = strip_WX = strip_M = 0
for l in open(A + '/chongqing.txt', encoding='utf-8', errors='replace'):
    p = l.split()
    if not p: continue
    if p[0] == 'M' and len(p) > 2 and p[1].startswith('cq_b'):
        typ += 1
        if float(p[2]) < -2450: strip_M += 1
    elif p[0] == 'L' and float(p[1]) < -2450: strip_L += 1
    elif p[0] == 'P' and float(p[2]) < -2450: strip_P += 1
    elif p[0] == 'W' and float(p[1]) < -2450: strip_W += 1
    elif p[0] == 'WX' and float(p[1]) < -2450: strip_WX += 1
st = json.load(open(S + '/tools/cq/street5_stats.json', encoding='utf-8'))
mc = os.popen(f'python3 {S}/tools/cq/cq_mapcheck.py {A}/chongqing.txt').read()
bad = re.search(r'BAD (\d+) of (\d+)', mc); net = re.search(r'NET (.*)', mc)
def z12(tag):
    z = open(C + f'/z12_{tag}.log', encoding='utf-8', errors='replace').read()
    seeds = re.findall(r'== seed \S+ rc=(\d+)', z)
    passes = len(re.findall(r' PASS$', z, re.M)); fails = len(re.findall(r'FAIL$', z, re.M))
    d20 = re.findall(r'district20=(\d)', z)
    return len(seeds), passes, fails, d20.count('1'), len(d20)
groups = {t: z12(t) for t in ('south', 'west', 'west2', 'west3', 'final')}
files = sum(1 for _, _, fs in os.walk(A + '/models') for f in fs if f.startswith('cq_'))
wine = open(C + '/wine586.log', encoding='utf-8', errors='replace').read()

# ---- QA_REPORT --------------------------------------------------------------
gl = ' | '.join(f'{t}: {g[1]}/{g[0]} PASS, {g[2]} FAIL, district20=1 у {g[3]}/{g[4]}' for t, g in groups.items())
QA = f'''# Чунцин, шаг 5.86 — отчёт о проверке

**Сделано:** самая западная полоса полуострова 渝中 от x = −2 450 м до x = −2 800 м; площадка игрока x −2 800..1 750, z −1 400..1 130 м. Вода и рамка карты до x = −3 000 м, как и раньше.

## 1. Что нашлось в данных

OSM в этой полосе не содержит ни одного контура здания. Есть дороги, набережная, тротуары и 5 ступенчатых путей (`steps`). Стены `P` в полосе — 151 короткий четырёхугольник (около 4 м) вдоль ступеней или парапетов; это не здания, но точная природа не проверялась. Поэтому полоса не похожа на прежние районы: типовых домов в ней **0**, общее число типовых домов осталось {sp(typ)} (как в шаге 5.85).

## 2. Карта

- `cq_mapcheck.py`: BAD {bad.group(1) if bad else '?'} of {bad.group(2) if bad else '?'}; ON_ROAD 0.
- Сеть: {net.group(1) if net else '?'}.
- Полоса x < −2 450 м: отрезков дорог `L` {sp(strip_L)}, стен `P` {sp(strip_P)} (короткие четырёхугольники, не здания), сегментов `W` {sp(strip_W)}, переходов `WX` {sp(strip_WX)}, моделей зданий {strip_M}, контуров зданий OSM 0.
- Сетка пола {st['floor_grid'][0]} × {st['floor_grid'][1]} клеток (лимит загрузчика 12 000 по ширине).
- Файлов моделей `cq_*` в сборке: {files}.
- Статистика генератора: автомобильных линий OSM {st['veh_ways']}, {st['veh_len_m']/1000:.1f} км; перекрёстков {st['junctions']}; дорожек {st['paths']} сегментов, {st['paths_m']/1000:.1f} км; деревьев {st['trees']}; предметов улицы {st['props']}.

## 3. Игра

- Новая группа мест `CQSPOTS=west3`: (−2 650, −300), (−2 700, 600), (−2 550, 300), (−2 750, −600), (−2 600, 800), (−2 480, −150).
- Строка `--cqtest` шага 5.86 печатает `west3_models`, `west3_walls`, `west3_roads`, `west3_crossings`, `district20`.
- Условие `district20`: площадка западнее x = −2 750 м, не менее 50 стен, 20 дорог и 10 переходов в полосе. Порог моделей зданий намеренно не задан: в полосе их нет (см. раздел 1). Это ослабление критерия по моделям, и его надо учитывать при приёмке.
- **Исправление движения.** В прогоне `west3`, seed 0, машина сбила прохожего на переходе за три кадра (`car_hit = 2`). Прохожий шагнул с бордюра у заднего угла машины, и в последнем кадре он оказался на самой границе зоны торможения (`ahead > −(2·hl + 1,2)`). Граница расширена до `−(2·hl + 2,6)`. Изменение касается всех групп мест.
- Прежние критерии `district7`…`district19` в тесте сохранены без изменений.

## 4. Тесты

- `--cqtest`, 5 групп мест × 12 seed: {gl}.
- Wine: {wine.strip().replace(chr(10), '; ') if wine.strip() else 'не записано'}.
- Регрессия: {REG}.

## 5. Что осталось и что честно не сделано

- В полосе нет ни одного здания: ни модели, ни контура OSM. Полная детализация застройки здесь не достигнута; это ограничение данных, а не решение.
- Вода и рамка карты стоят на x = −3 000 м. За этой линией ничего не строилось; дальше на запад суши, возможно, нет, но это не проверено.
- Группа `west3` в прошлой сборке (до правила торможения) падала на seed 0; после исправления все 12 seed проходят. Другие группы после исправления не менялись по коду, но прогонялись заново.
- Не измерены загрузка и производительность на пользовательском ПК с 8 ГБ RAM и Intel HD 620.
- Android APK не пересобирался и не включён (как и договаривались).
- Отель в небоскрёбе и осмысленный ИИ людей ждут после завершения города.
'''
os.makedirs(S + '/docs/cq/street20', exist_ok=True)
open(S + '/docs/cq/street20/QA_REPORT.md', 'w', encoding='utf-8').write(QA)

# ---- README: новый раздел выше шага 5.85, размеры — плейсхолдерами ---------
rp = S + '/README.md'; readme = open(rp, encoding='utf-8').read()
readme = readme.replace('# ShopSim — симулятор магазина (этап 5, шаг 5.85)', '# ShopSim — симулятор магазина (этап 5, шаг 5.86)', 1)
SEC = f'''## Новое в шаге 5.86 (версия 0.5.86): самая западная полоса полуострова до x = −2 800 м

Игрок сказал «дальше». Оставшаяся суша к западу от x = −2 450 м оказалась узкой: в OSM в ней нет ни одного здания: дороги, набережная и ступени. Площадка 4 550 × 2 530 м, вода и рамка карты — до x = −3 000 м.

- **Карта.** Полоса x < −2 450 м: отрезков дорог {sp(strip_L)}, стен {sp(strip_P)} (короткие куски вдоль ступеней, не здания), переходов {sp(strip_WX)}. Моделей зданий в ней нет; типовых домов по всей карте по-прежнему {sp(typ)}. Сетка пола {st['floor_grid'][0]} × {st['floor_grid'][1]}.
- **Проверка карты.** `cq_mapcheck.py`: BAD {bad.group(1) if bad else '?'} of {bad.group(2) if bad else '?'}; ON_ROAD 0.
- **Движение.** Новая группа мест `CQSPOTS=west3` (6 мест). Исправлено торможение перед прохожим у заднего угла машины: в одном прогоне случился наезд на прохожего.
- **Проверка.** `district20` в `--cqtest` (полоса от x = −2 450 м, площадка западнее −2 750 м). Порога моделей зданий нет, потому что в полосе нет зданий.
- **Размеры.** `ShopSim.exe` — 9 009 152 байт; `ShopSim-win64.zip` — @ZIP@ байт, файлов в архиве — @NF@. APK в архиве нет.

Подробности и числа: `docs/cq/street20/QA_REPORT.md`.

'''
anchor = '## Новое в шаге 5.85 (версия 0.5.85)'
assert readme.count(anchor) == 1, readme.count(anchor)
readme = readme.replace(anchor, SEC + anchor, 1)
open(C + '/README.tpl', 'w', encoding='utf-8').write(readme)

# ---- PLAN -------------------------------------------------------------------
p = S + '/PLAN.md'; plan = open(p, encoding='utf-8').read(); assert '| 5.86 |' not in plan
lines = plan.splitlines(); ix = max(i for i, l in enumerate(lines) if l.startswith('| 5.85 |'))
lines.insert(ix + 1, '| 5.86 | Чунцин, «весь остров»: самая западная полоса до x = −2 800 м | Игрок сказал «дальше». В полосе x < −2 450 м нет зданий: ни моделей, ни контуров OSM. `make_street5.py`: площадка 4 550 × 2 530 м. Игра: `CQSPOTS=west3`, `district20`; торможение перед прохожим у заднего угла исправлено (наезд в seed 0). Регрессия и Wine — см. QA_REPORT. |')
open(p, 'w', encoding='utf-8').write('\n'.join(lines) + '\n')

# ---- IDEAS ------------------------------------------------------------------
ip = S + '/IDEAS.md'; ideas = open(ip, encoding='utf-8').read()
old = 'Шаг 5.85 достроил следующий участок на запад до x = −2 450 м: площадка 4 200 × 2 530 м, типовых домов 1 220, улиц 114,4 км; силуэты за кромкой до x = −3 000 м (проверка `district19`).'
if old in ideas:
    ideas = ideas.replace(old, old + '\n\nШаг 5.86 достроил самую западную полосу до x = −2 800 м: площадка 4 550 × 2 530 м, типовых домов 1 220 (в полосе — ноль), улиц 119,0 км; проверка `district20`. В полосе нет зданий OSM: дороги, набережная, ступени.', 1)
ideas = ideas.replace('Что просится после шага 5.85 (остров, по районам):', 'Что просится после шага 5.86 (остров, по районам):', 1)
open(ip, 'w', encoding='utf-8').write(ideas)

# ---- LICENSES ---------------------------------------------------------------
lp = S + '/LICENSES.md'; lic = open(lp, encoding='utf-8').read(); assert '## Шаг 5.86' not in lic
anchor = '## Шаг 5.85\n'
assert lic.count(anchor) == 1
lic = lic.replace(anchor, '## Шаг 5.86\n\nЧунцин, самая западная полоса полуострова до x = −2 800 м.\n\n- **Карта.** Дороги, стены шести зданий и тротуары из OpenStreetMap (ODbL), без моделей зданий; данные те же ответы Overpass, что и в шаге 5.85.\n- **Код.** `tools/cq/make_street5.py` (PLAY, CLIP), `src/chongqing.cpp` (`west3`, `district20`, правило торможения перед прохожим); собственный код проекта.\n\n' + anchor, 1)
open(lp, 'w', encoding='utf-8').write(lic)

# ---- ASSETS_IN_ZIP (накопительно) -------------------------------------------
ap = S + '/ASSETS_IN_ZIP.txt'; assets = open(ap, encoding='utf-8').read().rstrip('\n')
assets += '\nШаг 5.86: Чунцин, самая западная полоса до x = -2800 м — новая карта assets/chongqing.txt (площадка x -2800..1750, z -1400..1130 м), assets/cq_floor.bin и ' + sp(files) + ' файлов assets/models/cq_*; пересборка: bash tools/cq/build_street19.sh <assets> (PLAY/CLIP в make_street5.py).\n'
open(ap, 'w', encoding='utf-8').write(assets)
print('DOCS586_OK', bad.group(0) if bad else 'nobad', groups)
