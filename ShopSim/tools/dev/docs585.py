#!/usr/bin/env python3
# Документы шага 5.85. Запуск: python3 docs585.py "<фраза о регрессии>" "<фраза о Wine>".
# Числа берутся из карт, osm8/osm9, street5_stats.json, cq_mapcheck и четырёх журналов z12.
import os, re, sys, json, gzip, math, collections
H = os.path.expanduser('~'); S = H + '/ShopSim'; C = H + '/.cache'; X = C + '/x85'
REG, WINE = sys.argv[1], sys.argv[2]
def rows(f): return [l.split() for l in open(f, encoding='utf-8', errors='replace') if l.strip()]
def sp(n): return f'{int(n):,}'.replace(',', ' ')
old = rows(X + '/chongqing_584.txt'); new = rows(C + '/as/ShopSim/assets/chongqing.txt')
def cnt(R, k, f=lambda p: True): return sum(1 for p in R if p[0] == k and f(p))
def typ(p): return p[0] == 'M' and p[1].startswith('cq_b')
def rowx(p):
    if p[0] in ('M', 'PK'): return float(p[2] if p[0] == 'M' else p[1])
    if p[0] == 'T': return float(p[2])
    if p[0] in ('W', 'WX'): return (float(p[1]) + float(p[3])) / 2.0
    if p[0] == 'R':
        n = int(p[13]); xx = [float(p[14 + 2*i]) for i in range(n)]
        return sum(xx) / len(xx) if xx else 1e9
    return 1e9
ob = {p[1] for p in old if typ(p)}; nb = [p for p in new if typ(p)]
added = [p for p in nb if p[1] not in ob]; added_w = sum(rowx(p) < -1500.0 for p in added)
W2 = lambda p: rowx(p) < -1500.0
v = dict(typ0=len(ob), typ1=len(nb), add=len(added), add_w=added_w, add_o=len(added)-added_w,
         r0=cnt(old,'R'), r1=cnt(new,'R'), wx0=cnt(old,'WX'), wx1=cnt(new,'WX'),
         wxs0=cnt(old,'WX',lambda p:p[7] != '-1'), wxs1=cnt(new,'WX',lambda p:p[7] != '-1'),
         w0=cnt(old,'W'), w1=cnt(new,'W'), rx0=cnt(old,'RX'), rx1=cnt(new,'RX'),
         pk0=cnt(old,'PK'), pk1=cnt(new,'PK'), pk_w=cnt(new,'PK',W2),
         sc0=cnt(old,'SC'), sc1=cnt(new,'SC'), t0=cnt(old,'T'), t1=cnt(new,'T'),
         far_old=json.load(gzip.open(S+'/tools/cq/osm8.json.gz','rt',encoding='utf-8'))['far'].__len__())
# Exact row comparisons, separately for the previous western band and the long-standing centre/south.
def same(k, key, pred):
    a = collections.Counter(key(p) for p in old if p[0] == k and pred(p))
    b = collections.Counter(key(p) for p in new if p[0] == k and pred(p))
    return sum(a.values()), sum(b.values()), sum((a & b).values())
def east(p): return rowx(p) > -420.0
def oldwest(p): return -1500.0 < rowx(p) < -560.0
E_M = same('M',lambda p:tuple(p[1:]),east); E_R = same('R',lambda p:tuple(p[3:7])+tuple(p[13:]),east)
E_WX = same('WX',lambda p:tuple(p[1:7]),east); E_PK = same('PK',lambda p:tuple(p[1:]),east); E_T=same('T',lambda p:tuple(p[1:4]),east)
P_M=same('M',lambda p:tuple(p[1:]),oldwest); P_R=same('R',lambda p:tuple(p[3:7])+tuple(p[13:]),oldwest)
P_WX=same('WX',lambda p:tuple(p[1:7]),oldwest); P_PK=same('PK',lambda p:tuple(p[1:]),oldwest); P_T=same('T',lambda p:tuple(p[1:4]),oldwest)
st = json.load(open(S+'/tools/cq/street5_stats.json', encoding='utf-8'))
models_dir=C+'/as/ShopSim/assets/models'
v.update(ways=st['veh_ways'], km=('%.1f'%(st['veh_len_m']/1000)).replace('.',','), junc=st['junctions'],
         files=len([f for f in os.listdir(models_dir) if f.startswith('cq_')]), far=st['far_buildings'],
         paths=st['paths'], paths_m=st['paths_m'], trees=st['trees'], pk=cnt(new,'PK'), pk2=cnt(new,'PK',W2))
# OSM diff: osm9 is osm8 plus the third district and silhouettes beyond its new edge.
o8=json.load(gzip.open(S+'/tools/cq/osm8.json.gz','rt',encoding='utf-8')); o9=json.load(gzip.open(S+'/tools/cq/osm9.json.gz','rt',encoding='utf-8'))
h8={e['id'] for e in o8['elements'] if e['type']=='way'}; nd={e['id']:e for e in o9['elements'] if e['type']=='node'}
def xy(e): return ((e['lon']-106.57336)*math.cos(math.radians(29.5601))*111320.0, -(e['lat']-29.5601)*110540.0)
def wlen(e):
    p=[xy(nd[n]) for n in e['nodes'] if n in nd]
    return sum(math.hypot(b[0]-a[0],b[1]-a[1]) for a,b in zip(p,p[1:]))
addw=[e for e in o9['elements'] if e['type']=='way' and e['id'] not in h8]
ab=[e for e in addw if 'building' in e.get('tags',{})]; ah=[e for e in addw if 'highway' in e.get('tags',{})]
tun=[e for e in ah if e['tags'].get('tunnel')]; trunk=[e for e in ah if e['tags'].get('highway') in ('trunk','trunk_link')]
f8={f['id'] for f in o8['far']}; f9={f['id'] for f in o9['far']}
v.update(o_b=len(ab),o_h=len(ah),o_tun=len(tun),o_tun_m=int(round(sum(wlen(e) for e in tun))),
         o_trunk=len(trunk),o_trunk_m=int(round(sum(wlen(e) for e in trunk))),far8=len(f8),far9=len(f9),
         far_new=len(f9-f8),far_gone=len(f8-f9),osm9gz=os.path.getsize(S+'/tools/cq/osm9.json.gz'))
mc=os.popen(f'python3 {S}/tools/cq/cq_mapcheck.py {C}/as/ShopSim/assets/chongqing.txt').read()
_m=re.search(r'BAD (\d+) of (\d+)',mc); assert _m,mc
v['bad']=_m.group(1)+' из '+sp(int(_m.group(2)))
net=re.search(r'NET parts=(\d+) main=([\d.]+)% dead_ends=(\d+).*length_m=(\d+)',mc)
assert net,mc
# Four sets of six test spots; no run is counted until its final PASS line is present.
def runs_of(tag, mark=None):
    z=open(C+f'/z12_{tag}.log',encoding='utf-8',errors='replace').read(); r=z.split('== seed ')[1:]
    assert len(r)==12 and z.count(' PASS\n')==12 and 'FAIL' not in z and 'Z12_DONE' in z,(tag,len(r),z.count(' PASS\n'),z.count('FAIL'))
    assert mark is None or z.count(mark)==12,(tag,mark)
    return r
RC=runs_of('final'); RS=runs_of('south','CQSPOTS=south'); RW=runs_of('west','CQSPOTS=west'); RW2=runs_of('west2','CQSPOTS=west2')
def rng(k,R,mean=False,f='%g'):
    xs=[float(re.search(r'\b%s=(-?[0-9.]+)'%k,r).group(1)) for r in R]
    fm=(lambda q:sp(int(q))) if f=='%g' else (lambda q:(f%q).replace('.',','))
    a,b=fm(min(xs)),fm(max(xs)); out=a if a==b else a+'–'+b
    return out+(', в среднем '+sp(int(round(sum(xs)/len(xs)))) if mean else '')
r0=RC[0]; g=lambda k:re.search(r'\b%s=(-?[0-9.]+)'%k,r0).group(1)
line19=re.search(r'CQTEST шаг 5\.85: [^\n]*',r0).group(0).strip(); line18=re.search(r'CQTEST шаг 5\.84: [^\n]*',r0).group(0).strip()
exe=os.path.getsize(C+'/bw/game/ShopSim.exe')
T=dict(LINE19=line19,LINE18=line18,EXE=sp(exe),REG=REG,WINE=WINE,
       NET_P=net.group(1),NET_M=net.group(2).replace('.',','),NET_D=net.group(3),NET_KM=('%.1f'%(int(net.group(4))/1000)).replace('.',','),
       BAD=v['bad'],MAPCHECK=mc.strip(),DIST_MDL=g('west2_models'),DIST_WALL=g('west2_walls'),DIST_ROAD=g('west2_roads'),DIST_X=g('west2_crossings'),
       D19=g('district19'),D18=g('district18'),PLAY_WEST=g('play_west'),VBR=g('view_bridges'),SHORE=g('shore_walks'),ONTO=g('onto_bridge').replace('.',','),
       E_M=f'{E_M[2]} из {E_M[0]}',E_R=f'{E_R[2]} из {E_R[0]}',E_WX=f'{E_WX[2]} из {E_WX[0]}',E_PK=f'{E_PK[2]} из {E_PK[0]}',E_T=f'{sp(E_T[2])} из {sp(E_T[0])}',E_T1=sp(E_T[1]),
       P_M=f'{P_M[2]} из {P_M[0]}',P_R=f'{P_R[2]} из {P_R[0]}',P_WX=f'{P_WX[2]} из {P_WX[0]}',P_PK=f'{P_PK[2]} из {P_PK[0]}',P_T=f'{sp(P_T[2])} из {sp(P_T[0])}',P_T1=sp(P_T[1]))
for pre,R in (('C',RC),('S',RS),('W',RW),('W2',RW2)):
    T.update({pre+'_ZEB':rng('on_zebra_s',R,True),pre+'_ZEBW':rng('on_zebra_walk_s',R,True),pre+'_V':rng('car_v',R,f='%.1f'),
              pre+'_TURNS':rng('turns',R,True),pre+'_JAM':rng('jam',R),pre+'_GAVE':rng('gave_up',R),pre+'_OVER':rng('car_overlap',R,True),
              pre+'_THRU':rng('through_car',R),pre+'_WAIT':rng('wait_mean',R,f='%.1f'),pre+'_LATE':rng('late',R),
              pre+'_RED':rng('red_run',R),pre+'_ONRED':rng('on_red',R),pre+'_HIT':rng('car_hit',R)})
BADALL=all(T[p+k]=='0' for p in ('C','S','W','W2') for k in ('_RED','_ONRED','_HIT'))
_late=[int(re.search(r'\blate=(\d+)',r).group(1)) for r in RC]
T['C_LATE_N']=('ненулевое число в %d из 12 прогонов, самое большое — %d шагов (%.1f с)'%(sum(x>0 for x in _late),max(_late),max(_late)*0.05)).replace('.',',') if max(_late)>0 else 'во всех 12 прогонах ноль'
T['BAD3']='ни одного во всех 48 прогонах' if BADALL else 'есть; см. таблицу ниже'
for k,x in v.items(): T[k.upper()]=sp(x) if isinstance(x,int) else str(x)
def fill(t):
    for k in sorted(T,key=len,reverse=True): t=t.replace('{'+k+'}',T[k])
    assert not re.search(r'\{[A-Z0-9_]+\}',t),re.findall(r'\{[A-Z0-9_]+\}',t)
    return t
SPOTS='(−2 425, 718), (−2 366, 392), (−2 208, −781), (−1 990, −398), (−1 758, 136), (−1 516, 387)'
ALT='Кадр из игры: улица третьего западного района Чунцина, разметка, тротуары, ограждения, деревья и типовые дома по обе стороны улицы'
SEC='''## Новое в шаге 5.85 (версия 0.5.85): следующий район на запад до x = −2 450 м

!['''+ALT+'''](docs/screenshots/5_85_west.jpg)

Вы написали «дальше». Докуда строить на запад, вы пока не уточнили; я понимаю это как ещё один район по тому же порядку — с полной детализацией, а не как лёгкие модели. Добавил 950 м к прошлой кромке: x = −1 500…−2 450 м. Это выбор на мой риск, не подтверждённый вами.

**Что сделано.** Третий участок полуострова 渝中 от Цзялин до Янцзы: новые улицы, дома, тротуары, переходы, светофоры, машины, деревья и прохожие. За новой кромкой до x = −3 000 м — лёгкие силуэты и продолжение рек. Два моста шага 5.84 «только вид» сохранены.

| | Шаг 5.84 | Шаг 5.85 |
|---|---|---|
| Площадка игрока | 3 250 × 2 530 м | 4 200 × 2 530 м |
| Типовые дома по контурам OSM | {TYP0} | {TYP1} (+{ADD}: {ADD_W} западнее x = −1 500 м) |
| Улицы для машин | 458 линий, 82,6 км | {WAYS} линий, {KM} км |
| Перекрёстки | 398 | {JUNC} |
| Светофорные объекты | 225 | {SC1} |
| Переходы | 535 (419 со светофором) | {WX1} ({WXS1} со светофором) |
| Дорожки прохожих, отрезков | 6 076 | {W1} |
| Предметы улицы: деревья, скамейки, урны, кусты | 6 205 | {T1} |
| Машины на стоянках | 834 | {PK1} ({PK_W} в новой полосе) |
| Лёгкие силуэты домов | 383 | {FAR} |
| Мосты «только вид» | 2 | 2 |
| Земля и вода нарисованы до | x = −2 050 м | x = −3 000 м |

- **Новая западная полоса — полноценный район:** проезжая часть с разметкой, тротуары, ограждения, фонари, деревья, уличная мебель, переходы ({DIST_X} в новой полосе), светофоры, стоянки, машины и прохожие. Контуры улиц и домов — OpenStreetMap; детали тротуаров и улицы там, где их нет в данных, расставляет сценарий.
- **За кромкой — силуэты**, как за реками: дома полуострова западнее x = −2 450 м упрощены до лёгких коробок; перейти границу нельзя.
- **Прежние два моста «только вид» сохранены** без машин; в этом шаге новые мосты не добавлялись.
- **Починена загрузка высот пола.** Сетка новой карты шириной 8 397 клеток превышала старое ограничение 8 192; из-за этого игра не загружала `cq_floor.bin`. Предел расширен до 12 000; тесты старых дорог и тротуаров снова получают правильные высоты.

Посмотреть: `ShopSim.exe --cq {SHOT}` — улица нового района (снимок выше); `ShopSim.exe --cq -2 425 718 -2 366 392` — западная кромка района.

**Что стоит знать**

- **Граница выбрана без вашего ответа.** После этой кромки до перешейка 鹅岭, по прежней грубой оценке, осталось около 1,75 км. Если вы имели в виду весь 渝中 до другой границы, напишите, какой именно; продолжу по районам.
- **Нет тоннелей и магистралей `trunk`.** Эти типы дорог сценарий не строит; подъезды, которые в OSM уходят в тоннель или относятся к `trunk`, могут оканчиваться тупиком. Город плоский, второй уровень развязок не реализован.
- **Новые дома типовые.** Отдельных моделей заметных зданий этого участка нет; кварталы без контуров OSM — плитка.
- **Город и реки упрощены.** Рельефа нет; набережные, высоты большинства дальних силуэтов и детали улиц — оценка. Силуэты за кромкой заметно проще домов района.
- **Скорость на Intel HD 620 не измерялась.** Моделей и улиц стало больше, загрузка может быть дольше.
- **APK не пересобирался и не включён.** Сборка Android вернётся, когда попросите.
- **Отель в небоскрёбе и ИИ людей** (заказ шага 5.76) ждут своей очереди после города.

Отчёт с данными и оговорками — `docs/cq/street19/QA_REPORT.md`.

**Проверки.** {REG}

Движение проверено на 12 наборах случайных чисел в четырёх наборах мест — центр, юг, прежний запад и новый запад (`CQSPOTS=west2`): всего 48 прогонов по 12 минут, сборка Linux; все `PASS`, `FAIL` нет. В новом западном районе: средняя скорость {W2_V} м/с, проездов перекрёстков {W2_TURNS}, машины на «зебрах» {W2_ZEB} с, машины друг в друге {W2_OVER} шагов проверки, прохожий прошёл сквозь машину {W2_THRU} раз за прогон, заторов {W2_JAM}. Проезды на красный, выходы на красный и наезды — {BAD3}.

`ShopSim.exe` под Wine: {WINE}. На настоящем ПК с Windows шаг не запускался. Снимок сделан из игры на новой карте; качество и скорость на Intel HD 620 не проверялись.

**Размеры.** `ShopSim.exe` — {EXE} байт; `ShopSim-win64.zip` — @ZIP@ байт, файлов в архиве — @NF@. APK в архиве нет.
'''
# QA: complete record, with exact map/test output rather than inferred prose.
QA='''# Чунцин, шаг 5.85 — отчёт о проверке

**Сделано:** третий участок «всего острова», запад полуострова 渝中 от прежней кромки x = −1 500 м до x = −2 450 м; за ним до x = −3 000 м — силуэты и река. Граница участка выбрана мной: ответа на вопрос, докуда строить, по-прежнему нет.

## 1. Объём и допущения

Игрок написал «дальше». Сохраняются его прежние указания: сам полуостров целиком, за рекой и за мостами — неигровые лёгкие модели, река и мосты; районы строятся по очереди и с полной детализацией. Шаг продолжает площадку 5.84 ещё на 950 м к западу. Это интерпретация, а не согласованный конечный предел. До перешейка 鹅岭 от новой кромки остаётся около 1,75 км по прежней оценке.

## 2. Данные OSM

Четыре запроса сохранены в `tools/cq/overpass_street19_{bld,hw,water,far}.txt`; ответы Overpass использованы для сборки и остаются во временном кэше, а производная выгрузка хранится в `tools/cq/osm9.json.gz` ({OSM9GZ} байт). Сценарий `tools/cq/make_osm9.py` взял за основу `osm8.json.gz`.

| Приращение относительно `osm8` | Результат |
|---|---|
| OSM-способы `building` | {O_B} новых линий зданий и отношения; в контуры типовых зданий попадает часть по условиям сценария |
| `highway` | {O_H} линий; {DUP_H} геометрический повтор отброшен |
| `tunnel` среди новых линий дорог | {O_TUN} линий, примерно {O_TUN_M} м; игра их не строит |
| `trunk` / `trunk_link` | {O_TRUNK} линий, примерно {O_TRUNK_M} м; игра их не строит |
| Силуэты | {FAR8} → {FAR9}; добавлено {FAR_NEW}, снято {FAR_GONE} тех, что стали настоящими зданиями |
| Вода | прежняя береговая геометрия + продолжение Янцзы и Цзялин по отношениям OSM 9087399 и 12982622; площадь воды в рамке — {RIVER_M2} м² |

Из выгрузки в активный район включаются дома и дороги, чьи центры/точки попали на сушу и в новую игровую рамку; не все объекты широкого запроса стали игровыми объектами. Ширина тротуаров, точное положение фонарей, ограждений и уличной мебели, высота зданий без тега высоты — оценка сценария.

## 3. Карта и сборка

`tools/cq/make_street5.py`: `PLAY=(-2450,-1400,1750,1130)`, `CLIP` расширен до x = −2 540 м, `FRAME` — до x = −3 000 м. Линия раздела цветов рек продолжена на запад. Стоянки считаются раздельно для четырёх зон, чтобы новая западная полоса не забрала места у центра, юга и района шага 5.84. Два объекта `VB` шага 5.84 сохранены; новых мостов нет. Полная сборка в песочнице заняла около 18 минут; на пике процесса использовался swap.

Полная карта: типовых домов {TYP1} (в шаге 5.84 — {TYP0}); автомобильных линий OSM {WAYS}, суммарно {KM} км; перекрёстков {JUNC}; переходов `WX` {WX1}; сегментов дорожек {W1}; предметов улицы `T` {T1}; машин на стоянках {PK1}; силуэтов {FAR9}; файлов моделей `cq_*` — {FILES}. Новая полоса x < −1 500 м добавила {ADD_W} типовых домов в игровую карту.

`tools/cq/cq_mapcheck.py`: {BAD}; дорожки на проезжей части — 0; сеть — {NET_P} частей, {NET_KM} км, доля самой большой части {NET_M} %, тупиков {NET_D}. Проверка качества `district15` остаётся правилом шага 5.84, в этом шаге она не менялась.

## 4. Код игры

Версия `0.5.85` (предыдущая `0.5.84`); в исходниках Android-строка `0.5.85-android1`, `versionCode=88` для будущей сборки; APK не создавался. Лимит прохожих 2 400 и исправление просмотра дороги перед резким изгибом из шага 5.84 сохранены; новых правил движения машин и прохожих в 5.85 не добавлял. Сетка `cq_floor.bin` получилась 8 397 × 4 497 клеток; прежний предел загрузчика был 8 192 по ширине, поэтому он молча отбрасывал сетку. Предел ширины поднят до 12 000 (высота по-прежнему ограничена 8 192). После исправления `road_y=0.06`, `walk_y=0.20`, `bridge_y=0.20`, а проверки храма и монастыря снова проходят.

Добавлены `CQSPOTS=west2` и условие `district19`. Последнее требует площадку западнее x = −2 400 м, не менее 450 типовых домов, 800 стен, 250 дорог и 130 переходов в полосе x < −1 500 м, а также прохождение прежней проверки `district18` (включая два моста «только вид»). На тестовой карте в новой полосе: домов {DIST_MDL}, стен {DIST_WALL}, дорог {DIST_ROAD}, переходов {DIST_X}; обе проверки — {D19}/{D18}.

Шесть мест движения нового района (`CQSPOTS=west2`): {SPOTS}. Предыдущие `CQSPOTS=south`, `west` и центр оставлены; всего проверяется 48 наборов «место × seed» по 12 минут.

Строки из `--cqtest` (seed по умолчанию):

```
{LINE18}
{LINE19}
```

## 5. Результаты движения

Все 12 прогонов каждого набора завершились `PASS`; `FAIL` нет. Числа — диапазон по 12 случайным наборам, если не указано среднее.

| Показатель за 12 минут | Центр | Юг | Запад шага 5.84 | Новый запад |
|---|---:|---:|---:|---:|
| Машины стоят на «зебрах», с (в среднем) | {C_ZEB} | {S_ZEB} | {W_ZEB} | {W2_ZEB} |
| Из них — когда у людей зелёный, с (в среднем) | {C_ZEBW} | {S_ZEBW} | {W_ZEBW} | {W2_ZEBW} |
| Средняя скорость, м/с | {C_V} | {S_V} | {W_V} | {W2_V} |
| Проездов перекрёстков (в среднем) | {C_TURNS} | {S_TURNS} | {W_TURNS} | {W2_TURNS} |
| Заторы / ушедшие, не дождавшись | {C_JAM} / {C_GAVE} | {S_JAM} / {S_GAVE} | {W_JAM} / {W_GAVE} | {W2_JAM} / {W2_GAVE} |
| Машины друг в друге, шагов проверки (в среднем) | {C_OVER} | {S_OVER} | {W_OVER} | {W2_OVER} |
| Прохожий прошёл сквозь машину, раз за прогон | {C_THRU} | {S_THRU} | {W_THRU} | {W2_THRU} |
| Среднее ожидание прохожего, с | {C_WAIT} | {S_WAIT} | {W_WAIT} | {W2_WAIT} |
| Проход на красный / выход на красный / наезд | {C_RED}/{C_ONRED}/{C_HIT} | {S_RED}/{S_ONRED}/{S_HIT} | {W_RED}/{W_ONRED}/{W_HIT} | {W2_RED}/{W2_ONRED}/{W2_HIT} |

В центре при зелёном машины счётчик `late` был ненулевым: {C_LATE_N}. Это диагностический счётчик шагов прохожего на переходе при зелёном машины, а не наезд; зарегистрированные наезды во всех четырёх наборах — {BAD3}.

## 6. Linux, Wine, регрессия и взгляд

- `tools/regress.sh` (Linux): {REG}
- `ShopSim.exe` под Wine: {WINE}
- `cq_mapcheck.py`: см. раздел 3.
- На настоящем ПК с Windows и на Intel HD 620 не запускал. Визуальная проверка здесь ограничена кадром из игры, сохранённым как `docs/screenshots/5_85_west.jpg`; это не измерение FPS и не проверка поведения за длительный игровой сеанс.

## 7. Что осталось

- Докуда строить полуостров, не решено; нынешняя новая граница — мой выбор. За x = −2 450 м стоят лишь упрощённые силуэты.
- Мосты «только вид» шага 5.84 без машин; новых мостов в этом шаге нет.
- `trunk`, тоннели, сложные многоуровневые развязки и рельеф не поддерживаются; возможны тупики у мест, где настоящая дорога уходит в тоннель.
- Все новые дома типовые; уличные детали и часть высот — оценка.
- Не измерены загрузка и производительность на пользовательском ПК с 8 ГБ RAM и Intel HD 620.
- Android APK не пересобирался и не включён (как и договаривались).
- Отель в небоскрёбе и осмысленный ИИ людей ждут после завершения города.
'''
# Values used by the templates.
T.update({
 'SHOT':'{SHOT}', 'SPOTS':SPOTS, 'TYP0':sp(v['typ0']), 'TYP1':sp(v['typ1']), 'ADD':sp(v['add']), 'ADD_W':sp(v['add_w']),
 'SC1':sp(v['sc1']), 'WX1':sp(v['wx1']), 'WXS1':sp(v['wxs1']), 'W1':sp(v['w1']), 'T1':sp(v['t1']), 'PK1':sp(v['pk1']), 'PK_W':sp(v['pk_w']), 'FAR':sp(v['far']),
 'O_B':sp(v['o_b']), 'O_H':sp(v['o_h']), 'DUP_H':sp(int(re.search(r'повторов дорог отброшено (\d+)',open(X+'/gen.log',encoding='utf-8').read()).group(1))), 'O_TUN':sp(v['o_tun']), 'O_TUN_M':sp(v['o_tun_m']), 'O_TRUNK':sp(v['o_trunk']), 'O_TRUNK_M':sp(v['o_trunk_m']),
 'FAR8':sp(v['far8']), 'FAR9':sp(v['far9']), 'FAR_NEW':sp(v['far_new']), 'FAR_GONE':sp(v['far_gone']), 'RIVER_M2':sp(st['river_m2']),
 'OSM9GZ':sp(v['osm9gz']), 'FILES':sp(v['files']), 'ADD_W':sp(v['add_w']), 'DIST_MDL':sp(int(g('west2_models'))), 'DIST_WALL':sp(int(g('west2_walls'))),
 'DIST_ROAD':sp(int(g('west2_roads'))), 'DIST_X':sp(int(g('west2_crossings'))), 'D19':g('district19'), 'D18':g('district18'),
 'SHOT':open(X+'/shot_cmd.txt',encoding='utf-8').read().strip() if os.path.exists(X+'/shot_cmd.txt') else '-2 000 250 -1 900 300',
 'E_M':f'{E_M[2]} из {E_M[0]}', 'E_R':f'{E_R[2]} из {E_R[0]}', 'E_WX':f'{E_WX[2]} из {E_WX[0]}', 'E_PK':f'{E_PK[2]} из {E_PK[0]}', 'E_T':f'{sp(E_T[2])} из {sp(E_T[0])}', 'E_T1':sp(E_T[1]),
 'P_M':f'{P_M[2]} из {P_M[0]}', 'P_R':f'{P_R[2]} из {P_R[0]}', 'P_WX':f'{P_WX[2]} из {P_WX[0]}', 'P_PK':f'{P_PK[2]} из {P_PK[0]}', 'P_T':f'{sp(P_T[2])} из {sp(P_T[0])}', 'P_T1':sp(P_T[1]),
})
# fill uses all uppercase keys; values may intentionally include @ZIP@/@NF@ for the packer.
SEC=fill(SEC.replace('{SHOT}',T['SHOT']))
QA=fill(QA)
open(S+'/docs/cq/street19/QA_REPORT.md','w',encoding='utf-8').write(QA)
# Insert the new section above the 5.84 history and keep all earlier readme sections intact.
rp=S+'/README.md'; readme=open(rp,encoding='utf-8').read()
readme=readme.replace('# ShopSim — симулятор магазина (этап 5, шаг 5.84)','# ShopSim — симулятор магазина (этап 5, шаг 5.85)',1)
readme=readme.replace('Файл `ShopSim.apk`: Android 5.0 или новее, OpenGL ES 3.0 (почти любой телефон с 2015 года), 64- и 32-битные ARM. Экран только альбомный.','Android 5.0 или новее, OpenGL ES 3.0 (почти любой телефон с 2015 года), 64- и 32-битные ARM; экран только альбомный. APK в этой поставке нет — сборка для Android вернётся по запросу.',1)
anchor='## Новое в шаге 5.84 (версия 0.5.83)'
assert readme.count(anchor)==1
readme=readme.replace(anchor,SEC+'\n\n'+anchor,1)
open(C+'/README.tpl','w',encoding='utf-8').write(readme)
# PLAN: add an entry after 5.84.
p=S+'/PLAN.md'; plan=open(p,encoding='utf-8').read(); assert '| 5.85 |' not in plan
lines=plan.splitlines(); ix=max(i for i,l in enumerate(lines) if l.startswith('| 5.84 |'))
lines.insert(ix+1,fill('| 5.85 | Чунцин, «весь остров»: следующий западный район до x = −2 450 м | Игрок сказал «дальше»; предел запада остаётся неуточнён. OSM: `make_osm9.py` → `osm9.json.gz` (+{O_B} building ways, +{O_H} highway ways; вода до x = −3 000 м). `make_street5.py`: площадка 4 200 × 2 530 м; за кромкой силуэты; два моста `VB` шага 5.84 сохранены. Игра: `CQSPOTS=west2`, условие `district19`, предел прохожих и правила движения прежние. {WAYS} автомобильных линий OSM, {KM} км, {TYP1} типовых домов; `trunk` и тоннели не строятся. Отчёт: `docs/cq/street19/QA_REPORT.md` | сделано |'))
open(p,'w',encoding='utf-8').write('\n'.join(lines)+'\n')
# Update the active western item in IDEAS without deleting historical ideas.
ip=S+'/IDEAS.md'; ideas=open(ip,encoding='utf-8').read()
ideas=ideas.replace('Шаг 5.84 достроил запад полуострова до x = −1 500 м: площадка 3 250 × 2 530 м, типовых домов 736, улиц 82,6 км; мосты 黄花园大桥 и 重庆长江大桥 — только вид (проверка `district18`).',
                    'Шаг 5.85 достроил следующий участок на запад до x = −2 450 м: площадка 4 200 × 2 530 м, типовых домов '+sp(v['typ1'])+', улиц '+str(v['km'])+' км; силуэты за кромкой до x = −3 000 м (проверка `district19`).')
ideas=ideas.replace('Что просится после шага 5.84 (остров, по районам):','Что просится после шага 5.85 (остров, по районам):',1)
ideas=ideas.replace('**Следующий район на запад** (x < −1 500 м): сейчас там силуэты. До перешейка 鹅岭 — около 2,7 км; докуда строить, решает игрок.',
                    '**Следующий район на запад** (x < −2 450 м): сейчас там силуэты. До перешейка 鹅岭 — около 1,75 км по прежней оценке; докуда строить, решает игрок.')
open(ip,'w',encoding='utf-8').write(ideas)
# Add license/data provenance note for the new OSM cut and in-project assets.
lp=S+'/LICENSES.md'; lic=open(lp,encoding='utf-8').read(); assert '## Шаг 5.85' not in lic
anchor='## Шаг 5.84\n'
lic=lic.replace(anchor,'## Шаг 5.85\n\nЧунцин, запад полуострова до x = −2 450 м.\n\n- **Карта.** Контуры и высоты зданий, линии улиц и дорожек, названия и берега Цзялин/Янцзы (отношения 9087399 и 12982622) — © участники OpenStreetMap, ODbL 1.0, https://www.openstreetmap.org/copyright. Запросы Overpass: `tools/cq/overpass_street19_*.txt`; обработка `tools/cq/make_osm9.py`, выгрузка `tools/cq/osm9.json.gz`.\n- **Модели и текстуры.** Новые дома типовые, уличные детали и силуэты построены скриптами проекта из прежних текстур; новых чужих моделей, текстур и звуков не добавлено.\n\n'+anchor,1)
open(lp,'w',encoding='utf-8').write(lic)
# Asset summary is cumulative.
ap=S+'/ASSETS_IN_ZIP.txt'; assets=open(ap,encoding='utf-8').read().rstrip('\n')
assets+='\nШаг 5.85: Чунцин, запад полуострова до x = -2450 м — новая карта assets/chongqing.txt (площадка x -2450..1750, z -1400..1130 м), assets/cq_floor.bin и '+sp(v['files'])+' файлов assets/models/cq_*; пересборка: bash tools/cq/build_street19.sh <assets>\n'
open(ap,'w',encoding='utf-8').write(assets)
print('DOCS_OK')
