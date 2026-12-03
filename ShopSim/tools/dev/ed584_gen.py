import re
p = "/home/user/ShopSim/tools/cq/make_street5.py"; s = open(p, encoding="utf-8").read()
def rep(a, b, n=1):
    global s
    assert s.count(a) == n, (a[:60], s.count(a)); s = s.replace(a, b)
rep("# Шаг 5.83: «весь остров» - юг полуострова", """# Шаг 5.84: «весь остров», второй район - запад полуострова от прежней кромки (x = -560 м) до x = -1500 м, от Цзялин до Янцзы:
# площадка игрока x -1500..1750, z -1400..1130 м; данные - tools/cq/osm8.json (osm7 + дома и дороги запада, вода до x = -2050 м,
# см. tools/cq/make_osm8.py). Мосты 黄花园大桥 и 重庆长江大桥 - «только вид»: полотно с опорами от берега до берега, без входа
# (строка VB карты нужна проверке игры «с берега на мост не зайти»). Дома полуострова за новой кромкой - силуэты, как за рекой.
# Большие стоянки: до семи в прежнем центре, до четырёх на юге и до пяти на западе.
#   сборка: bash tools/cq/build_street18.sh <assets>
# Шаг 5.83: «весь остров» - юг полуострова""")
rep("PLAY = (-560.0, -1400.0, 1750.0, 1130.0)      # шаг 5.75: площадка игрока (в 5.74 было -300 -1400 1750 230)", "PLAY = (-1500.0, -1400.0, 1750.0, 1130.0)     # шаг 5.84: площадка игрока (в 5.83 было -560 -1400 1750 1130)")
rep("CLIP = (-650.0, -1450.0, 1800.0, 1180.0)", "CLIP = (-1590.0, -1450.0, 1800.0, 1180.0)")
rep("FRAME = sbox(-1100.0, -1750.0, 1850.0, 2000.0)", "FRAME = sbox(-2050.0, -1750.0, 1850.0, 2000.0)")
rep("cut_ = LineString([(-1200.0, 100.0), (300.0, -100.0),", "cut_ = LineString([(-2300.0, 246.67), (300.0, -100.0),")       # та же прямая, продолженная на запад
# стоянки: три района
rep("""LOTS = []; LOT_GEO = []; OLD_S = 480.0
def _lot_pieces(z0_, z1_):
    c_ = FREE.intersection(sbox(PLAY[0] + 8, z0_, PLAY[2] - 8, z1_)).buffer(-5.0, quad_segs=2).buffer(4.0, quad_segs=2).simplify(0.4)
    return sorted([q for q in polys(c_) if q.area >= 260.0], key=lambda q: -q.area)
LOT_PASS = [(_lot_pieces(PLAY[1] + 8, min(PLAY[3], OLD_S) - 8), 7)] + ([(_lot_pieces(OLD_S - 8, PLAY[3] - 8), 4)] if PLAY[3] > OLD_S else [])""",
"""LOTS = []; LOT_GEO = []; OLD_S = 480.0; OLD_W = -560.0      # шаг 5.84: запад (x < OLD_W) - третий район со своим пределом
def _lot_pieces(z0_, z1_, x0_=None, x1_=None):
    c_ = FREE.intersection(sbox(OLD_W + 8 if x0_ is None else x0_, z0_, PLAY[2] - 8 if x1_ is None else x1_, z1_)).buffer(-5.0, quad_segs=2).buffer(4.0, quad_segs=2).simplify(0.4)
    return sorted([q for q in polys(c_) if q.area >= 260.0], key=lambda q: -q.area)
LOT_PASS = [(_lot_pieces(PLAY[1] + 8, min(PLAY[3], OLD_S) - 8), 7)] + ([(_lot_pieces(OLD_S - 8, PLAY[3] - 8), 4)] if PLAY[3] > OLD_S else []) \\
           + ([(_lot_pieces(PLAY[1] + 8, PLAY[3] - 8, PLAY[0] + 8, OLD_W + 8), 5)] if PLAY[0] < OLD_W else [])""")
# мосты «только вид»
rep("""DECK = unary_union(DECKS)
""", """DECK = unary_union(DECKS)
# ---- шаг 5.84: мосты «только вид» (黄花园大桥 через Цзялин, 重庆长江大桥 через Янцзы). Ось и ширина - OSM (см. make_osm8.py); балочный мост:
# полотно на уровне улиц, опоры в воде через 90 м, ограждение и фонари - оценка. Входа нет: парапет набережной у моста не разрывается.
vbridge_info = []
for vb_ in d.get("vbridges", []):
    A_ = np.array(vb_["A"], float); B_ = np.array(vb_["B"], float); L_ = float(np.linalg.norm(B_ - A_)); u_ = (B_ - A_) / L_; n_ = np.array([-u_[1], u_[0]])
    A_ = A_ + n_ * vb_.get("off", 0.0); B_ = B_ + n_ * vb_.get("off", 0.0); hf_ = float(vb_["half"])
    ax_ = LineString([tuple(A_), tuple(B_)]); iw_ = ax_.intersection(WATER); ss_ = [ax_.project(Point(c_)) for g_ in getattr(iw_, "geoms", [iw_]) for c_ in g_.coords]
    wa_, wb_ = min(ss_), max(ss_); s0_ = wa_ + 0.6; s1_ = min(L_, wb_ + 60.0)
    U3 = np.array([u_[0], 0.0, u_[1]]); N3 = np.array([n_[0], 0.0, n_[1]])
    def at_(s, o=0.0, y=0.0): q_ = A_ + u_ * s + n_ * o; return (q_[0], y, q_[1])
    sm_ = (s0_ + s1_) / 2; hl_ = (s1_ - s0_) / 2
    cq_cable.obox(bm_, "stone", at_(sm_, 0.0, -0.9), U3, UP, N3, hl_, 1.1, hf_)                          # плита полотна, верх на высоте тротуара
    cq_cable.obox(bm_, "dark", at_(sm_, 0.0, 0.215), U3, UP, N3, hl_, 0.02, hf_ - 3.0, skip="-y")           # асфальт
    cq_cable.obox(bm_, "grey", at_(sm_, 0.0, 0.6), U3, UP, N3, hl_, 0.4, 0.3, skip="-y")                    # разделитель
    for sg_ in (1.0, -1.0):
        cq_cable.obox(bm_, "cream", at_(sm_, sg_ * (hf_ - 0.2), 0.75), U3, UP, N3, hl_, 0.55, 0.2, skip="-y")      # парапет
        cq_cable.obox(bm_, "steel", at_(sm_, sg_ * (hf_ - 0.2), 1.42), U3, UP, N3, hl_, 0.05, 0.08)              # поручень
        for s_ in np.arange(s0_ + 20.0, s1_ - 5.0, 45.0):                                                       # фонари
            cq_cable.obox(bm_, "steel", at_(s_, sg_ * (hf_ - 0.6), 4.7), U3, UP, N3, 0.09, 4.5, 0.09, skip="-y")
            cq_cable.obox(bm_, "steel", at_(s_, sg_ * (hf_ - 1.6), 9.1), U3, UP, N3, 0.07, 0.07, 1.1)
            cq_cable.obox(bm_, "glow", at_(s_, sg_ * (hf_ - 2.5), 9.0), U3, UP, N3, 0.3, 0.06, 0.45)
    np_ = max(1, int(round((wb_ - wa_) / 90.0))); piers_ = [wa_ + (wb_ - wa_) * (k_ + 0.5) / np_ for k_ in range(np_)]
    for s_ in piers_:
        cq_cable.obox(bm_, "grey", at_(s_, 0.0, (WY - 0.5 - 3.8) / 2), U3, UP, N3, 2.4, (-3.8 - (WY - 0.5)) / 2, hf_ * 0.7, skip="+y-y")     # опора
        cq_cable.obox(bm_, "stone", at_(s_, 0.0, -2.9), U3, UP, N3, 16.0, 0.9, hf_ * 0.85, skip="+y")                                          # утолщение балки над опорой
    lines.append("VB %.2f %.2f %.5f %.5f %.2f %.2f %.2f" % (A_[0], A_[1], u_[0], u_[1], wa_, s1_, hf_))
    lines.append(f"N {at_((wa_ + wb_) / 2)[0]:.1f} {at_((wa_ + wb_) / 2)[2]:.1f} {vb_['name']}")
    vbridge_info.append(dict(name=vb_["name"], water=[round(wa_, 1), round(wb_, 1)], deck=[round(s0_, 1), round(s1_, 1)], half=hf_, piers=len(piers_)))
""")
rep("far_buildings=far_n,", "far_buildings=far_n, vbridges=vbridge_info,")
open(p, "w", encoding="utf-8").write(s); print("ED1_OK")
