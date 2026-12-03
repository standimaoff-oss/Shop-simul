    // ======================= шаг 5.29: городок, аэровокзал и отель с интерьером =======================
    // Включается внутрь buildIsland() (island.inc). Расстановка - island_town.inc; окна, двери, вывески - атлас островов.
    static const IslUV* SIGN[20] = {&IT_CAFE, &IT_BAKERY, &IT_PHARM, &IT_SOUV, &IT_ICE, &IT_BANK, &IT_REST, &IT_MARKET, &IT_RENT, &IT_BOATS,
                                    &IT_FARO, &IT_FIRE, &IT_RECEP, &IT_HREST, &IT_LOUNGE, &IT_ARRIV, &IT_BAGG, &IT_TOWN, &IT_DIVE, &IT_APART};
    static const IslUV* WINS[3] = {&IT_WIN, &IT_WINA, &IT_WINB};
    static const IslUV* AWNS[3] = {&IT_AWN0, &IT_AWN1, &IT_AWN2};
    static const IslUV* SHOPWS[3] = {&IT_SHOPW0, &IT_SHOPW1, &IT_SHOPW2};
    const Color TINT[7] = {rgb(252, 248, 238), rgb(250, 226, 170), rgb(244, 198, 170), rgb(206, 226, 238), rgb(252, 236, 156), rgb(226, 238, 208), rgb(244, 208, 204)};
    const Color white = rgb(254, 252, 246), plinthC = rgb(210, 196, 174), inner = rgb(250, 245, 234), navy = rgb(20, 44, 78);
    // точка на фасаде: side 0 - перед (+f), 1 - зад (-f), 2 - торец +r, 3 - торец -r; s - вдоль стены, d - наружу от стены
    auto fpt = [&](const Frame& F, int side, float dist, float s, float d, float y) {
        switch (side) { case 0: return F.at(dist + d, y, s); case 1: return F.at(-dist - d, y, s); case 2: return F.at(s, y, dist + d); default: return F.at(s, y, -dist - d); }
    };
    auto fnr = [&](const Frame& F, int side) { return side == 0 ? F.dir(1, 0, 0) : side == 1 ? F.dir(-1, 0, 0) : side == 2 ? F.dir(0, 0, 1) : F.dir(0, 0, -1); };
    // кусок атласа на вертикальном прямоугольнике от a до b (по низу), высотой h
    auto aq = [&](const IslUV& t, Vector3 a, Vector3 b, float h, Vector3 n, bool two = false) {
        if ((b.x - a.x) * n.z - (b.z - a.z) * n.x < 0) std::swap(a, b);
        mb.set(L_3D, M_ISLAND, WHITE);
        mb.quad(a, b, {b.x, b.y + h, b.z}, {a.x, a.y + h, a.z}, {t.u0, t.v1}, {t.u1, t.v1}, {t.u1, t.v0}, {t.u0, t.v0}, n);
        if (two) mb.quad(a, b, {b.x, b.y + h, b.z}, {a.x, a.y + h, a.z}, {t.u0, t.v1}, {t.u1, t.v1}, {t.u1, t.v0}, {t.u0, t.v0}, {-n.x, -n.y, -n.z});
    };
    auto deco = [&](const IslUV& t, const Frame& F, int side, float dist, float s, float y, float w, float h, float off = 0.025f) {
        aq(t, fpt(F, side, dist, s - w * 0.5f, off, y - h * 0.5f), fpt(F, side, dist, s + w * 0.5f, off, y - h * 0.5f), h, fnr(F, side));
    };
    auto fbox = [&](const Frame& F, int side, float dist, float s0, float s1, float d0, float d1, float y0, float y1, int mat, Color c) {
        switch (side) {
        case 0: bxF(F, dist + d0, s0, dist + d1, s1, y0, y1, mat, c, 2.0f, true); break;
        case 1: bxF(F, -dist - d1, s0, -dist - d0, s1, y0, y1, mat, c, 2.0f, true); break;
        case 2: bxF(F, s0, dist + d0, s1, dist + d1, y0, y1, mat, c, 2.0f, true); break;
        default: bxF(F, s0, -dist - d1, s1, -dist - d0, y0, y1, mat, c, 2.0f, true); break;
        }
    };
    // кованое ограждение: рисунок повторяется каждые 1,3 м
    auto railQ = [&](Vector3 a, Vector3 b, Vector3 n, bool two) {
        float len = std::hypot(b.x - a.x, b.z - a.z);
        int ns = std::max(1, (int)std::lround(len / 1.3f));
        for (int i = 0; i < ns; i++) {
            Vector3 p = Vector3Lerp(a, b, (float)i / ns), q = Vector3Lerp(a, b, (float)(i + 1) / ns);
            aq(IT_RAIL, p, q, 1.0f, n, two);
        }
    };
    auto balcony = [&](const Frame& F, int side, float dist, float s, float y, float w, float dep, bool two = false) {
        fbox(F, side, dist, s - w * 0.5f, s + w * 0.5f, 0, dep, y - 0.14f, y, M_ISL_WALL, white);
        Vector3 n = fnr(F, side);
        Vector3 a0 = fpt(F, side, dist, s - w * 0.5f + 0.03f, 0, y), b0 = fpt(F, side, dist, s + w * 0.5f - 0.03f, 0, y);
        Vector3 a = fpt(F, side, dist, s - w * 0.5f + 0.03f, dep - 0.04f, y), b = fpt(F, side, dist, s + w * 0.5f - 0.03f, dep - 0.04f, y);
        railQ(a, b, n, two);
        Vector3 sn = Vector3Normalize(Vector3Subtract(a, b));
        railQ(a0, a, sn, true); railQ(b0, b, Vector3Negate(sn), true);
    };
    auto awning = [&](const IslUV& aw, const Frame& F, int side, float dist, float s0, float s1, float y, float out) {
        Vector3 a = fpt(F, side, dist, s0, 0.03f, y), b = fpt(F, side, dist, s1, 0.03f, y), c = fpt(F, side, dist, s1, out, y - 0.55f), d = fpt(F, side, dist, s0, out, y - 0.55f);
        Vector3 n = fnr(F, side);
        float rep = std::max(1.0f, std::round((s1 - s0) / 2.8f));
        float u1 = aw.u0 + (aw.u1 - aw.u0) * std::min(1.0f, (s1 - s0) / (2.8f * rep));
        mb.set(L_3D, M_ISLAND, WHITE);
        for (float sg : {1.0f, -1.0f}) mb.quad(a, b, c, d, {aw.u0, aw.v0}, {u1, aw.v0}, {u1, aw.v1}, {aw.u0, aw.v1}, {n.x * 0.4f * sg, sg, n.z * 0.4f * sg});
        for (float sg : {1.0f, -1.0f}) mb.quad(d, c, {c.x, c.y - 0.22f, c.z}, {d.x, d.y - 0.22f, d.z}, {aw.u0, aw.v0}, {u1, aw.v0}, {u1, aw.v1}, {aw.u0, aw.v1}, {n.x * sg, 0, n.z * sg});
    };
    // двускатная черепичная крыша: конёк вдоль r (alongR) или вдоль f; фронтоны закрыты штукатуркой
    auto gable = [&](const Frame& F, bool alongR, float half, float len0, float len1, float y0, float rise, float over, Color wallC, float overL = 0.5f) {
        auto P = [&](float across, float y, float along) { return alongR ? F.at(across, y, along) : F.at(along, y, across); };
        const float s = 1.6f, sl = std::hypot(half + over, rise * (half + over) / half) / s, ln = (len1 - len0 + 2 * overL) / s;
        const float yo = y0 - rise * over / half;
        mb.set(L_3D, M_ISL_ROOF, terra);
        for (float sg : {-1.0f, 1.0f}) {
            Vector3 a = P(sg * (half + over), yo, len0 - overL), b = P(sg * (half + over), yo, len1 + overL), c = P(0, y0 + rise, len1 + overL), d = P(0, y0 + rise, len0 - overL);
            mb.quad(a, b, c, d, {0, 0}, {ln, 0}, {ln, sl}, {0, sl}, UP);
            Vector3 dn = alongR ? F.dir(-sg * 0.3f, -1, 0) : F.dir(0, -1, -sg * 0.3f);
            mb.set(L_3D, M_ISL_WALL, wallC); mb.quad(a, b, c, d, {0, 0}, {ln, 0}, {ln, sl}, {0, sl}, dn);          // подшивка снизу
            mb.set(L_3D, M_ISL_ROOF, terra);
        }
        mb.set(L_3D, M_ISL_WALL, wallC);
        for (float e : {len0, len1}) {
            Vector3 n = alongR ? F.dir(0, 0, e == len0 ? -1.0f : 1.0f) : F.dir(e == len0 ? -1.0f : 1.0f, 0, 0);
            mb.tri(P(-half, y0, e), P(half, y0, e), P(0, y0 + rise, e), {0, 0}, {2 * half / 3, 0}, {half / 3, rise / 3}, n);
        }
    };
    // плоская крыша с парапетом
    auto flatRoof = [&](const Frame& F, float hd, float hw, float y, Color c) {
        flatF(F, L_3D, M_CONCRETE, rgb(228, 220, 206), -hd + 0.2f, -hw + 0.2f, hd - 0.2f, hw - 0.2f, y + 0.02f, 3.0f);
        bxF(F, -hd, -hw, -hd + 0.22f, hw, y, y + 0.7f, M_ISL_WALL, c, 3.0f); bxF(F, hd - 0.22f, -hw, hd, hw, y, y + 0.7f, M_ISL_WALL, c, 3.0f);
        bxF(F, -hd + 0.22f, -hw, hd - 0.22f, -hw + 0.22f, y, y + 0.7f, M_ISL_WALL, c, 3.0f); bxF(F, -hd + 0.22f, hw - 0.22f, hd - 0.22f, hw, y, y + 0.7f, M_ISL_WALL, c, 3.0f);
    };
    // черепичная кайма вокруг плоской крыши
    auto fringe = [&](const Frame& F, float e, float g, float y0, float y1, float o) {
        mb.set(L_3D, M_ISL_ROOF, terra);
        mb.quad(F.at(-e - o, y0, -g - o), F.at(e + o, y0, -g - o), F.at(e, y1, -g), F.at(-e, y1, -g), {0, 0}, {2 * e / 1.6f, 0}, {2 * e / 1.6f, 1}, {0, 1}, UP);
        mb.quad(F.at(e + o, y0, g + o), F.at(-e - o, y0, g + o), F.at(-e, y1, g), F.at(e, y1, g), {0, 0}, {2 * e / 1.6f, 0}, {2 * e / 1.6f, 1}, {0, 1}, UP);
        mb.quad(F.at(e + o, y0, -g - o), F.at(e + o, y0, g + o), F.at(e, y1, g), F.at(e, y1, -g), {0, 0}, {2 * g / 1.6f, 0}, {2 * g / 1.6f, 1}, {0, 1}, UP);
        mb.quad(F.at(-e - o, y0, g + o), F.at(-e - o, y0, -g - o), F.at(-e, y1, -g), F.at(-e, y1, g), {0, 0}, {2 * g / 1.6f, 0}, {2 * g / 1.6f, 1}, {0, 1}, UP);
        flatF(F, L_3D, M_ISL_WALL, stucco, -e - o, -g - o, e + o, g + o, y0, 3.0f, false);
    };
    auto tub = [&](const Frame& F, float lf, float lr, float y, float sz, int col) {
        bxF(F, lf - sz, lr - sz, lf + sz, lr + sz, y, y + 0.5f, M_CONCRETE, stone, 1.0f);
        mb.set(L_3D, M_WHITE, WHITE);
        static const Color BL[4] = {{230, 60, 120, 255}, {250, 200, 60, 255}, {240, 90, 50, 255}, {200, 80, 200, 255}};
        for (int k = 0; k < 5; k++) flowerTuft(mb, F, lf + rng.range(-sz, sz) * 0.7f, lr + rng.range(-sz, sz) * 0.7f, y + 0.5f, rng.range(0.3f, 0.55f), rgb(50, 120, 50), BL[(col + k) % 4]);
    };
    // круглый столик с двумя стульями (внутри помещения - интерьерные материалы)
    auto cafeTable = [&](const Frame& F, float lf, float lr, float y, bool indoor, Color cloth, bool chairsF = true) {
        const int mt = indoor ? M_INT_FLAT : M_WHITE, mw = indoor ? M_INT_WOOD : M_WOOD;
        mb.set(L_3D, mt, cloth); mb.cyl(F, lf, lr, y + 0.7f, y + 0.74f, 0.45f, 0.45f, 10, 1.0f, true);
        mb.set(L_3D, mt, rgb(70, 70, 76)); mb.cyl(F, lf, lr, y, y + 0.7f, 0.05f, 0.05f, 5, 1.0f, false);
        for (float sg : {-1.0f, 1.0f}) {
            float cf = lf + (chairsF ? sg * 0.78f : 0.0f), cr = lr + (chairsF ? 0.0f : sg * 0.78f);
            bxF(F, cf - 0.2f, cr - 0.2f, cf + 0.2f, cr + 0.2f, y + 0.4f, y + 0.45f, mw, indoor ? WHITE : wood, 1.0f, true);
            for (float a : {-0.17f, 0.17f}) for (float b : {-0.17f, 0.17f}) bxF(F, cf + a - 0.02f, cr + b - 0.02f, cf + a + 0.02f, cr + b + 0.02f, y, y + 0.4f, mw, indoor ? WHITE : darkWood, 1.0f);
            if (chairsF) bxF(F, cf + sg * 0.17f, cr - 0.2f, cf + sg * 0.21f, cr + 0.2f, y + 0.45f, y + 0.9f, mw, indoor ? WHITE : wood, 1.0f);
            else bxF(F, cf - 0.2f, cr + sg * 0.17f, cf + 0.2f, cr + sg * 0.21f, y + 0.45f, y + 0.9f, mw, indoor ? WHITE : wood, 1.0f);
        }
    };
    struct Op { float s0, s1, y0, y1; int glass; };
    // стена с проёмами: alongR - стена идёт вдоль r и занимает f от a0 до a1 (иначе вдоль f, r от a0 до a1); line: 1 - отделка со стороны a0, 2 - со стороны a1
    auto wallOp = [&](const Frame& F, bool alongR, float a0, float a1, float s0, float s1, float y0, float y1, int mat, Color c, const std::vector<Op>& ops, int line) {
        auto bx = [&](float sa, float sb, float ya, float yb) {
            if (sb - sa < 0.01f || yb - ya < 0.01f) return;
            if (alongR) bxF(F, a0, sa, a1, sb, ya, yb, mat, c, 3.0f, true); else bxF(F, sa, a0, sb, a1, ya, yb, mat, c, 3.0f, true);
            for (int sd = 0; sd < 2; sd++) if (line & (1 << sd)) {
                float a = sd == 0 ? a0 - 0.03f : a1 + 0.03f, n = sd == 0 ? -1.0f : 1.0f;
                mb.set(L_3D, M_INT_FLAT, inner);
                if (alongR) mb.quad(F.at(a, ya, sa), F.at(a, ya, sb), F.at(a, yb, sb), F.at(a, yb, sa), {0, 0}, {1, 0}, {1, 1}, {0, 1}, F.dir(n, 0, 0));
                else mb.quad(F.at(sa, ya, a), F.at(sb, ya, a), F.at(sb, yb, a), F.at(sa, yb, a), {0, 0}, {1, 0}, {1, 1}, {0, 1}, F.dir(0, 0, n));
            }
        };
        float cur = s0;
        for (const Op& o : ops) {
            bx(cur, o.s0, y0, y1); bx(o.s0, o.s1, y0, o.y0); bx(o.s0, o.s1, o.y1, y1);
            if (o.glass) {
                float m = (a0 + a1) * 0.5f;
                mb.set(L_3D, M_GLASS, cGlass);
                for (float n : {-1.0f, 1.0f}) {
                    if (alongR) mb.quad(F.at(m, o.y0, o.s0), F.at(m, o.y0, o.s1), F.at(m, o.y1, o.s1), F.at(m, o.y1, o.s0), {0, 0}, {1, 0}, {1, 1}, {0, 1}, F.dir(n, 0, 0));
                    else mb.quad(F.at(o.s0, o.y0, m), F.at(o.s1, o.y0, m), F.at(o.s1, o.y1, m), F.at(o.s0, o.y1, m), {0, 0}, {1, 0}, {1, 1}, {0, 1}, F.dir(0, 0, n));
                }
                if (o.glass == 2) {             // переплёт: стойки каждые ~1,5 м и горизонталь
                    int nm = std::max(1, (int)std::lround((o.s1 - o.s0) / 1.55f));
                    mb.set(L_3D, M_WHITE, white);
                    for (int i = 1; i < nm; i++) { float sm = o.s0 + (o.s1 - o.s0) * i / nm; Vector3 p = alongR ? F.at(m, o.y0, sm) : F.at(sm, o.y0, m); mb.beam(p, {p.x, o.y1, p.z}, 0.06f, 0.06f); }
                    float ym = o.y0 + (o.y1 - o.y0) * 0.62f;
                    Vector3 p = alongR ? F.at(m, ym, o.s0) : F.at(o.s0, ym, m), q = alongR ? F.at(m, ym, o.s1) : F.at(o.s1, ym, m);
                    mb.beam(p, q, 0.06f, 0.06f);
                }
            }
            cur = o.s1;
        }
        bx(cur, s1, y0, y1);
    };
    auto lamp = [&](const Frame& F, float lf, float lr, float y, float sz = 0.3f) { bxF(F, lf - sz, lr - sz, lf + sz, lr + sz, y - 0.04f, y, M_INT_LIGHT, WHITE, 1.0f, true); };

    // ---------------------------------------------------------------- аэровокзал
    {
        Frame F(IX + TERM_U, IZ + TERM_V, 0);
        const float e = TERM_HU, g = TERM_HV, H = TERM_H, t = 0.3f;
        flatF(F, L_FOOT, M_PAVING, rgb(240, 232, 218), -e - 3.0f, -g - 0.5f, e + 3.0f, g + 4.0f, 0, 2.0f);
        flatF(F, L_3D, M_INT_MARBLE, WHITE, -e + 0.02f, -g + 0.02f, e - 0.02f, g - 0.02f, 0.02f, 2.4f);
        flatF(F, L_3D, M_INT_FLAT, rgb(250, 248, 242), -e + t, -g + t, e - t, g - t, H, 2.0f, false);
        for (float lu = -14.0f; lu < 15.0f; lu += 5.6f) for (float lv : {-3.2f, 3.2f}) bxF(F, lu - 0.9f, lv - 0.14f, lu + 0.9f, lv + 0.14f, H - 0.05f, H, M_INT_LIGHT, WHITE, 1.0f, true);
        // стеклянные стены к перрону и к улице, глухие торцы с верхними окнами
        for (float sv : {-1.0f, 1.0f}) {
            float a0 = sv < 0 ? -g : g - t;
            wallOp(F, false, a0, a0 + t, -e, e, 0, H, M_ISL_WALL, stucco, {{-e + 1.2f, -1.9f, 0.35f, 4.2f, 2}, {-1.6f, 1.6f, 0, 2.7f, 0}, {1.9f, e - 1.2f, 0.35f, 4.2f, 2}}, sv < 0 ? 2 : 1);
        }
        wallOp(F, true, -e, -e + t, -g + t, g - t, 0, H, M_ISL_WALL, stucco, {{-4.0f, 4.0f, 2.9f, 4.3f, 2}}, 2);
        wallOp(F, true, e - t, e, -g + t, g - t, 0, H, M_ISL_WALL, stucco, {}, 1);
        // крыша: плита, черепичная кайма, название к перрону и к улице
        bxF(F, -e - 0.6f, -g - 0.6f, e + 0.6f, g + 0.6f, H + 0.02f, H + 0.5f, M_ISL_WALL, stucco, 3.0f, true);
        fringe(F, e + 0.6f, g + 0.6f, H - 0.15f, H + 0.5f, 1.4f);
        for (float sv : {-1.0f, 1.0f}) {
            bxF(F, -6.2f, sv * (g - 0.4f) - 0.08f, 6.2f, sv * (g - 0.4f) + 0.08f, H + 0.5f, H + 2.2f, M_WHITE, navy, 1.0f);
            sgF(IT_AIRPORT, F, 0, H + 1.35f, sv * (g - 0.4f) + sv * 0.09f, 0, sv, 11.6f, 1.5f);
        }
        // козырьки над входами, таблички
        for (float sv : {-1.0f, 1.0f}) {
            bxF(F, -2.6f, sv > 0 ? g : -g - 1.8f, 2.6f, sv > 0 ? g + 1.8f : -g, 2.9f, 3.05f, M_ISL_WALL, stucco, 2.0f, true);
            for (float cu : {-2.4f, 2.4f}) { mb.set(L_3D, M_WHITE, rgb(230, 230, 226)); mb.cyl(F, cu, sv * (g + 1.6f), 0, 2.9f, 0.07f, 0.07f, 6, 1.0f, false); }
        }
        sgF(IT_ARRIV, F, 0, 3.55f, -g - 0.03f, 0, -1, 2.9f, 0.72f);
        sgF(IT_WELCOME, F, 0, 3.55f, g + 0.03f, 0, 1, 3.6f, 0.68f);
        bxF(F, -1.2f, -g + 0.9f, 1.2f, -g + 0.98f, 3.0f, 3.7f, M_INT_FLAT, navy, 1.0f, true);
        sgF(IT_DEPART, F, 0, 3.35f, -g + 1.0f, 0, 1, 2.2f, 0.68f);
        for (float r : {-1.1f, 1.1f}) { mb.set(L_3D, M_INT_FLAT, black); mb.beam(F.at(r, 3.7f, -g + 0.94f), F.at(r, H, -g + 0.94f), 0.03f, 0.03f); }
        // мебель зала
        for (int i = 0; i < NTERMF; i++) {
            const Furn& q = TERMF[i];
            switch (q.kind) {
            case 20:
                bxF(F, q.f0, q.r0, q.f1, q.r1, 0, q.h, M_INT_WOOD, WHITE, 1.4f); bxF(F, q.f0 - 0.05f, q.r0 - 0.05f, q.f1 + 0.05f, q.r1 + 0.05f, q.h, q.h + 0.05f, M_INT_FLAT, rgb(40, 44, 52), 1.0f, true);
                bxF(F, q.f0 + 0.36f, -1.2f, q.f0 + 0.44f, 1.2f, 3.0f, 3.7f, M_INT_FLAT, navy, 1.0f, true);
                sgF(IT_TICKETS, F, q.f0 + 0.34f, 3.35f, 0, -1, 0, 2.2f, 0.68f);
                for (float r : {-1.1f, 1.1f}) { mb.set(L_3D, M_INT_FLAT, black); mb.beam(F.at(q.f0 + 0.4f, 3.7f, r), F.at(q.f0 + 0.4f, H, r), 0.03f, 0.03f); }
                bxF(F, q.f0 + 0.2f, -0.5f, q.f0 + 0.5f, 0.0f, q.h + 0.05f, q.h + 0.4f, M_INT_FLAT, rgb(30, 32, 38), 1.0f);            // монитор
                break;
            case 21:
                bxF(F, q.f0, q.r0, q.f1, q.r1, 0, q.h, M_INT_FLAT, inner, 2.0f);
                sgF(IT_WELCOME, F, q.f0 - 0.02f, 2.3f, 0, -1, 0, 4.6f, 0.86f);
                sgF(IT_ART0, F, q.f1 + 0.02f, 1.8f, -1.4f, 1, 0, 1.3f, 1.0f); sgF(IT_ART1, F, q.f1 + 0.02f, 1.8f, 1.4f, 1, 0, 1.3f, 1.0f);
                break;
            case 22: {          // лента выдачи багажа
                bxF(F, q.f0, q.r0, q.f1, q.r1, 0, q.h - 0.06f, M_INT_FLAT, rgb(186, 190, 196), 1.0f);
                bxF(F, q.f0 + 0.1f, q.r0 + 0.1f, q.f1 - 0.1f, q.r1 - 0.1f, q.h - 0.06f, q.h, M_INT_FLAT, rgb(46, 48, 54), 1.0f);
                bxF(F, q.f0 + 0.7f, q.r0 + 0.7f, q.f1 - 0.7f, q.r1 - 0.7f, q.h, q.h + 0.35f, M_INT_FLAT, rgb(200, 204, 210), 1.0f);
                static const Color BG[5] = {{190, 50, 50, 255}, {40, 90, 160, 255}, {40, 40, 46, 255}, {230, 170, 40, 255}, {60, 140, 90, 255}};
                for (int k = 0; k < 5; k++) { float bu = q.f0 + 0.7f + k * 1.35f, bv = k % 2 ? q.r0 + 0.38f : q.r1 - 0.38f; bxF(F, bu - 0.32f, bv - 0.2f, bu + 0.32f, bv + 0.2f, q.h, q.h + 0.42f + 0.06f * (k % 3), M_INT_FLAT, BG[k], 1.0f); }
                float mu = (q.f0 + q.f1) * 0.5f, mv = (q.r0 + q.r1) * 0.5f;
                bxF(F, mu - 1.5f, mv - 0.04f, mu + 1.5f, mv + 0.04f, 3.0f, 3.8f, M_INT_FLAT, navy, 1.0f, true);
                sgF(IT_BAGG, F, mu, 3.4f, mv + 0.05f, 0, 1, 2.9f, 0.72f); sgF(IT_BAGG, F, mu, 3.4f, mv - 0.05f, 0, -1, 2.9f, 0.72f);
                for (float r : {-1.4f, 1.4f}) { mb.set(L_3D, M_INT_FLAT, black); mb.beam(F.at(mu + r, 3.8f, mv), F.at(mu + r, H, mv), 0.03f, 0.03f); }
                break; }
            case 23:            // ряд кресел
                bxF(F, q.f0, q.r0 + 0.2f, q.f1, q.r0 + 0.3f, 0.2f, 0.3f, M_INT_FLAT, rgb(70, 72, 80), 1.0f);
                for (float su = q.f0 + 0.05f; su < q.f1 - 0.5f; su += 0.7f) {
                    bxF(F, su, q.r0, su + 0.6f, q.r1, 0.36f, q.h, M_INT_FLAT, rgb(40, 110, 150), 1.0f, true);
                    bxF(F, su, q.r0, su + 0.6f, q.r0 + 0.08f, q.h, 0.95f, M_INT_FLAT, rgb(40, 110, 150), 1.0f);
                }
                for (float su : {q.f0 + 0.3f, q.f1 - 0.3f}) bxF(F, su - 0.04f, q.r0 + 0.1f, su + 0.04f, q.r1 - 0.1f, 0, 0.36f, M_INT_FLAT, rgb(70, 72, 80), 1.0f);
                break;
            case 24:            // кофейня у торцевой стены
                bxF(F, q.f0, q.r0, q.f1, q.r1, 0, q.h - 0.05f, M_INT_WOOD, WHITE, 1.4f); bxF(F, q.f0 - 0.06f, q.r0 - 0.04f, q.f1 + 0.04f, q.r1 + 0.04f, q.h - 0.05f, q.h, M_INT_FLAT, rgb(250, 248, 240), 1.0f, true);
                bxF(F, q.f0 + 0.15f, -0.4f, q.f0 + 0.6f, 0.4f, q.h, q.h + 0.5f, M_INT_FLAT, rgb(190, 60, 50), 1.0f);
                bxF(F, q.f0 + 0.1f, 2.0f, q.f0 + 0.7f, 3.4f, q.h, q.h + 0.4f, M_GLASS, cGlass, 1.0f);
                sgF(IT_CAFE, F, e - t - 0.05f, 3.6f, 0, -1, 0, 4.4f, 1.1f);
                break;
            case 25: cafeTable(F, (q.f0 + q.f1) * 0.5f, (q.r0 + q.r1) * 0.5f, 0.02f, true, rgb(250, 250, 246), false); break;
            }
        }
        for (float cu : {-e + 0.9f, e - 0.9f}) for (float cv : {-g + 0.9f, g - 0.9f}) if (!(cu > 0 && cv < 0)) tub(F, cu, cv, 0.02f, 0.34f, (int)cu);
        for (float cu : {-7.0f, 7.0f}) tub(F, cu, g + 1.2f, 0, 0.4f, 1);
        // арка «добро пожаловать» над началом главной улицы
        float av = g + 7.0f;
        for (float au : {-4.7f, 4.7f}) { mb.set(L_3D, M_ISL_WALL, stucco); mb.cyl(F, au, av, 0, 4.4f, 0.24f, 0.2f, 8, 2.0f, true); }
        bxF(F, -5.1f, av - 0.14f, 5.1f, av + 0.14f, 3.5f, 4.7f, M_ISL_WALL, stucco, 2.0f, true);
        sgF(IT_WELCOME, F, 0, 4.1f, av - 0.15f, 0, -1, 6.2f, 1.14f);
        sgF(IT_PASEO, F, 0, 4.1f, av + 0.15f, 0, 1, 4.6f, 1.0f);
        // стоянка проката
        flatF(F0, L_FOOT, M_PAVING, rgb(232, 224, 210), -11.0f, -14.2f, -3.6f, -1.8f, 0, 2.0f);
    }

    // ---------------------------------------------------------------- дома городка
    for (size_t bi = 0; bi < L.blds.size(); bi++) {
        const Bld& b = L.blds[bi];
        Frame F(IX + b.u, IZ + b.v, b.ang);
        const float hd = b.hd, hw = b.hw;
        const Color c = TINT[b.tint % 7];
        const int wv = (int)(bi % 3);
        auto plinth = [&](float h = 0.55f) { bxF(F, -hd - 0.06f, -hw - 0.06f, hd + 0.06f, hw + 0.06f, 0, h, M_ISL_WALL, plinthC, 2.0f); };
        auto band = [&](float y, bool all = true) { for (int sd = 0; sd < (all ? 4 : 2); sd++) fbox(F, sd, sd < 2 ? hd : hw, sd < 2 ? -hw : -hd, sd < 2 ? hw : hd, 0, 0.07f, y - 0.07f, y + 0.07f, M_ISL_WALL, white); };
        switch (b.kind) {
        case BK_TOWN: {
            const float G = 3.7f, FL = 3.0f, H = G + (b.floors - 1) * FL;
            bxF(F, -hd, -hw, hd, hw, 0, H, M_ISL_WALL, c, 3.0f);
            bxF(F, -hd - 0.06f, -hw, hd + 0.06f, hw, 0, 0.5f, M_ISL_WALL, plinthC, 2.0f);
            // первый этаж: дверь с аркой, две витрины, вывеска, маркиза
            deco(bi % 2 ? IT_ADOORB : IT_ADOOR, F, 0, hd, -3.6f, 1.2f, 1.45f, 2.4f, 0.08f);
            deco(*SHOPWS[wv], F, 0, hd, -0.9f, 1.55f, 2.7f, 2.4f, 0.08f); deco(*SHOPWS[(wv + 1) % 3], F, 0, hd, 2.5f, 1.55f, 2.7f, 2.4f, 0.08f);
            if (b.sign >= 0) deco(*SIGN[b.sign], F, 0, hd, 0.8f, 3.22f, 3.4f, 0.82f, 0.04f);
            if (bi % 2 == 0) awning(*AWNS[wv], F, 0, hd, -2.35f, 3.95f, 2.82f, 1.25f);
            fbox(F, 0, hd, -hw, hw, 0, 0.08f, G - 0.08f, G + 0.08f, M_ISL_WALL, white); fbox(F, 1, hd, -hw, hw, 0, 0.08f, G - 0.08f, G + 0.08f, M_ISL_WALL, white);
            // верхние этажи: окна со ставнями, балконы
            for (int fl = 1; fl < b.floors; fl++) {
                const float y = G + (fl - 1) * FL;
                const bool longB = (bi + fl) % 3 == 0;
                for (int k = -1; k <= 1; k++) {
                    const float s = k * 3.2f;
                    if (longB || k == 0) deco(wv == 1 ? IT_BALCB : IT_BALC, F, 0, hd, s, y + 1.2f, 1.36f, 2.24f);
                    else deco(*WINS[wv], F, 0, hd, s, y + 1.6f, 1.45f, 1.8f);
                    deco(*WINS[(wv + 1) % 3], F, 1, hd, s, y + 1.6f, 1.45f, 1.8f);
                }
                if (longB) balcony(F, 0, hd, 0, y + 0.08f, 8.6f, 0.9f); else balcony(F, 0, hd, 0, y + 0.08f, 2.3f, 0.8f);
                for (int sd : {2, 3}) deco(*WINS[wv], F, sd, hw, 0, y + 1.6f, 1.45f, 1.8f);
            }
            deco(IT_DOOR, F, 1, hd, -2.0f, 1.08f, 0.95f, 2.1f, 0.08f); deco(*WINS[wv], F, 1, hd, 2.0f, 1.9f, 1.45f, 1.8f);
            // карниз и крыша: через дом - двускатная черепица или плоская с парапетом
            fbox(F, 0, hd, -hw, hw, 0, 0.16f, H - 0.2f, H, M_ISL_WALL, white); fbox(F, 1, hd, -hw, hw, 0, 0.16f, H - 0.2f, H, M_ISL_WALL, white);
            if (bi % 3 == 2) flatRoof(F, hd, hw, H, c);
            else gable(F, true, hd, -hw, hw, H, 2.0f, 0.5f, c, 0.0f);
            // у входа: кадки, у кафе и мороженого - столики под зонтом
            tub(F, hd + 0.5f, -4.55f, 0, 0.3f, (int)bi); tub(F, hd + 0.5f, 4.5f, 0, 0.3f, (int)bi + 2);
            if (b.sign == 0 || b.sign == 4) for (float sr : {-2.3f, 2.3f}) {
                cafeTable(F, hd + 2.4f, sr, 0, false, rgb(250, 250, 246), false);
                Vector3 q = F.at(hd + 2.4f, 0, sr); parasol(q.x - IX, q.z - IZ, (int)bi % 3);
            }
            break; }
        case BK_APART: {
            const float FL = 3.0f, H = b.floors * FL + 0.4f;
            bxF(F, -hd, -hw, hd, hw, 0, H, M_ISL_WALL, c, 3.0f); plinth(0.7f);
            for (int fl = 0; fl < b.floors; fl++) {
                const float y = 0.4f + fl * FL;
                for (int k = -2; k <= 2; k++) {
                    const float s = k * 3.6f;
                    if (fl == 0 && k == 0) { deco(IT_ADOORB, F, 0, hd, 0, 1.6f, 1.6f, 2.6f, 0.08f); continue; }
                    if (fl > 0 && (k == -1 || k == 1)) { deco(wv == 1 ? IT_BALCB : IT_BALC, F, 0, hd, s, y + 1.18f, 1.36f, 2.24f); balcony(F, 0, hd, s, y + 0.06f, 2.7f, 1.0f); }
                    else deco(*WINS[wv], F, 0, hd, s, y + 1.6f, 1.45f, 1.8f);
                    deco(*WINS[wv], F, 1, hd, s, y + 1.6f, 1.45f, 1.8f);
                }
                for (int sd : {2, 3}) for (float s : {-2.8f, 2.8f}) deco(*WINS[wv], F, sd, hw, s, y + 1.6f, 1.45f, 1.8f);
                if (fl > 0) band(y - 0.02f);
            }
            bxF(F, hd, -1.7f, hd + 1.5f, 1.7f, 3.05f, 3.2f, M_ISL_WALL, white, 2.0f, true);                // козырёк подъезда
            for (float r : {-1.5f, 1.5f}) { mb.set(L_3D, M_ISL_WALL, white); mb.cyl(F, hd + 1.3f, r, 0, 3.05f, 0.11f, 0.11f, 6, 1.0f, false); }
            bxF(F, hd, -1.7f, hd + 1.5f, 1.7f, 0, 0.38f, M_CONCRETE, stone, 2.0f);
            if (b.sign >= 0) deco(*SIGN[b.sign], F, 0, hd + 1.5f, 0, 3.62f, 3.0f, 0.74f, 0.03f);
            hip(F, -hd - 0.8f, -hw - 0.8f, hd + 0.8f, hw + 0.8f, H, 2.3f);
            flatF(F, L_3D, M_ISL_WALL, c, -hd - 0.8f, -hw - 0.8f, hd + 0.8f, hw + 0.8f, H, 3.0f, false);
            flatF(F, L_FOOT, M_PAVING, rgb(236, 226, 208), hd, -2.2f, hd + 6.0f, 2.2f, 0, 2.0f);
            for (float r : {-5.4f, 5.4f}) tub(F, hd + 0.7f, r, 0, 0.36f, (int)bi);
            break; }
        case BK_BUNGALOW: {
            const float H = 2.9f;
            bxF(F, -hd, -hw, hd, hw, 0, H, M_ISL_WALL, c, 3.0f); plinth(0.4f);
            bxF(F, hd, -hw, hd + 2.6f, hw, 0, 0.16f, M_WOOD, wood, 1.2f);                                  // веранда к морю
            for (float r : {-hw + 0.15f, -1.6f, 1.6f, hw - 0.15f}) { mb.set(L_3D, M_WOOD, darkWood); mb.cyl(F, hd + 2.45f, r, 0.16f, H - 0.3f, 0.07f, 0.07f, 6, 1.0f, false); }
            railQ(F.at(hd + 2.5f, 0.16f, -hw + 0.15f), F.at(hd + 2.5f, 0.16f, -1.6f), F.dir(1, 0, 0), true); railQ(F.at(hd + 2.5f, 0.16f, 1.6f), F.at(hd + 2.5f, 0.16f, hw - 0.15f), F.dir(1, 0, 0), true);
            deco(IT_BALCB, F, 0, hd, 0, 1.3f, 1.36f, 2.24f, 0.07f); for (float s : {-3.0f, 3.0f}) deco(*WINS[wv], F, 0, hd, s, 1.62f, 1.45f, 1.8f);
            deco(IT_DOOR, F, 1, hd, 0, 1.1f, 0.95f, 2.1f, 0.07f); for (float s : {-3.0f, 3.0f}) deco(*WINS[wv], F, 1, hd, s, 1.62f, 1.45f, 1.8f);
            for (int sd : {2, 3}) deco(*WINS[wv], F, sd, hw, 0, 1.62f, 1.45f, 1.8f);
            hip(F, -hd - 0.7f, -hw - 0.7f, hd + 2.9f, hw + 0.7f, H - 0.25f, 2.1f);
            flatF(F, L_3D, M_WOOD, wood, -hd - 0.7f, -hw - 0.7f, hd + 2.9f, hw + 0.7f, H - 0.25f, 1.5f, false);
            cafeTable(F, hd + 1.3f, 3.0f, 0.16f, false, wood, false);
            { Vector3 q = F.at(hd + 5.0f, 0, -1.2f); lounger(q.x - IX, q.z - IZ, b.ang + 3.14159f, c); q = F.at(hd + 5.0f, 0, 1.2f); lounger(q.x - IX, q.z - IZ, b.ang + 3.14159f, rgb(250, 250, 246)); }
            tub(F, -hd - 0.5f, 1.2f, 0, 0.3f, (int)bi);
            break; }
        case BK_CHURCH: {
            const float H = 8.0f, tw = 2.5f, TH = 16.5f;
            bxF(F, -hd, -hw, hd, hw, 0, H, M_ISL_WALL, white, 3.0f); plinth(0.8f);
            gable(F, false, hw, -hd, hd, H, 3.4f, 0.5f, white);
            for (float s = -hd + 2.6f; s < hd - 4.0f; s += 4.3f) for (int sd : {2, 3}) {                    // контрфорсы и высокие окна
                fbox(F, sd, hw, s - 2.15f - 0.3f, s - 2.15f + 0.3f, 0, 0.7f, 0, H - 1.2f, M_ISL_WALL, white);
                deco(IT_ADOORB, F, sd, hw, s, 4.2f, 1.5f, 3.4f);
            }
            // колокольня над входом
            bxF(F, hd - 2 * tw + 0.5f, -tw, hd + 0.5f, tw, 0, TH - 3.2f, M_ISL_WALL, white, 3.0f);
            Frame Ft(F.at(hd - tw + 0.5f, 0, 0).x, F.at(hd - tw + 0.5f, 0, 0).z, b.ang);
            bxF(Ft, -tw - 0.15f, -tw - 0.15f, tw + 0.15f, tw + 0.15f, TH - 3.3f, TH - 3.0f, M_ISL_WALL, white, 3.0f, true);
            for (float a : {-1.0f, 1.0f}) for (float bb : {-1.0f, 1.0f}) bxF(Ft, a * (tw - 0.35f) - 0.35f, bb * (tw - 0.35f) - 0.35f, a * (tw - 0.35f) + 0.35f, bb * (tw - 0.35f) + 0.35f, TH - 3.0f, TH - 0.4f, M_ISL_WALL, white, 3.0f);
            bxF(Ft, -tw - 0.15f, -tw - 0.15f, tw + 0.15f, tw + 0.15f, TH - 0.4f, TH, M_ISL_WALL, white, 3.0f, true);
            mb.set(L_3D, M_WHITE, rgb(196, 150, 60)); mb.cyl(Ft, 0, 0, TH - 2.3f, TH - 1.1f, 0.62f, 0.3f, 10, 1.0f, true);       // колокол
            mb.set(L_3D, M_WHITE, black); mb.beam(Ft.at(0, TH - 1.1f, 0), Ft.at(0, TH - 0.4f, 0), 0.06f, 0.06f);
            mb.set(L_3D, M_ISL_ROOF, terra);
            { Vector3 ap = Ft.at(0, TH + 2.6f, 0); const float o = tw + 0.45f;
              const float cx[5] = {-o, o, o, -o, -o}, cz[5] = {-o, -o, o, o, -o};
              for (int k = 0; k < 4; k++) mb.tri(Ft.at(cx[k], TH, cz[k]), Ft.at(cx[k + 1], TH, cz[k + 1]), ap, {0, 0}, {2 * o / 1.6f, 0}, {o / 1.6f, 2.0f}, UP);
              mb.set(L_3D, M_WHITE, rgb(210, 170, 70));
              mb.beam(ap, {ap.x, ap.y + 1.5f, ap.z}, 0.09f, 0.09f); mb.beam(Ft.at(0, TH + 3.6f, -0.45f), Ft.at(0, TH + 3.6f, 0.45f), 0.09f, 0.09f); }
            deco(IT_ADOOR, F, 0, hd + 0.5f, 0, 2.0f, 2.3f, 3.9f, 0.03f);
            deco(IT_ROSE, F, 0, hd + 0.5f, 0, 7.4f, 2.4f, 2.4f, 0.03f);
            deco(IT_ADOORB, F, 0, hd + 0.5f, 0, 11.2f, 1.1f, 2.2f, 0.03f);
            for (float s : {-4.6f, 4.6f}) deco(IT_ADOORB, F, 0, hd, s, 3.6f, 1.3f, 3.0f);
            deco(IT_ROSE, F, 1, hd, 0, 6.2f, 2.6f, 2.6f);
            bxF(F, hd + 0.5f, -3.4f, hd + 2.0f, 3.4f, 0, 0.3f, M_CONCRETE, stone, 2.0f); bxF(F, hd + 2.0f, -3.8f, hd + 2.6f, 3.8f, 0, 0.15f, M_CONCRETE, stone, 2.0f);
            flatF(F, L_FOOT, M_PAVING, rgb(240, 230, 212), hd, -6.5f, hd + 12.0f, 6.5f, 0, 2.2f);
            for (float r : {-4.6f, 4.6f}) tub(F, hd + 3.4f, r, 0, 0.45f, 1);
            break; }
        case BK_MARKET: {
            const float H = 7.2f;
            bxF(F, -hd, -hw, hd, hw, 0, H, M_ISL_WALL, c, 3.0f); plinth(0.6f);
            for (float s : {-5.6f, 0.0f, 5.6f}) deco(s == 0 ? IT_ADOOR : IT_ADOORB, F, 0, hd, s, 2.3f, 2.9f, 4.6f, 0.08f);
            for (float s : {-2.8f, 2.8f}) deco(*SHOPWS[s < 0 ? 0 : 2], F, 0, hd, s, 1.7f, 2.0f, 1.8f, 0.08f);
            deco(IT_MARKET, F, 0, hd, 0, 6.0f, 6.4f, 1.55f);
            for (float s : {-6.4f, 6.4f}) deco(IT_ROSE, F, 0, hd, s, 5.9f, 1.5f, 1.5f);
            for (int sd : {2, 3}) for (float s : {-4.8f, 0.0f, 4.8f}) { deco(*SHOPWS[1], F, sd, hw, s, 1.8f, 2.9f, 2.5f, 0.08f); deco(*WINS[1], F, sd, hw, s, 5.3f, 1.45f, 1.8f); }
            for (float s : {-5.4f, 0.0f, 5.4f}) deco(*WINS[1], F, 1, hd, s, 5.3f, 1.45f, 1.8f);
            deco(IT_GARAGE, F, 1, hd, 0, 1.6f, 3.2f, 3.2f, 0.08f);
            band(4.3f);
            hip(F, -hd - 0.9f, -hw - 0.9f, hd + 0.9f, hw + 0.9f, H, 2.6f);
            flatF(F, L_3D, M_ISL_WALL, c, -hd - 0.9f, -hw - 0.9f, hd + 0.9f, hw + 0.9f, H, 3.0f, false);
            flatF(F, L_FOOT, M_PAVING, rgb(240, 230, 212), hd, -hw, hd + 8.0f, hw, 0, 2.2f);
            // прилавки с фруктами под полосатыми навесами
            static const Color FR[6] = {{240, 150, 30, 255}, {220, 50, 40, 255}, {250, 214, 50, 255}, {90, 170, 60, 255}, {150, 60, 130, 255}, {240, 110, 60, 255}};
            int si = 0;
            for (float sr : {-5.5f, 5.5f}) {
                const float sf = hd + 3.0f;
                bxF(F, sf - 0.5f, sr - 1.2f, sf + 0.5f, sr + 1.2f, 0, 0.8f, M_WOOD, wood, 1.0f);
                for (int k = 0; k < 4; k++) { float kr = sr - 0.9f + k * 0.6f; bxF(F, sf - 0.42f, kr - 0.26f, sf + 0.42f, kr + 0.26f, 0.8f, 0.98f, M_WHITE, FR[(si * 3 + k) % 6], 1.0f); }
                for (float a : {-0.55f, 0.55f}) for (float bb : {-1.25f, 1.25f}) { mb.set(L_3D, M_WOOD, darkWood); mb.beam(F.at(sf + a, 0, sr + bb), F.at(sf + a, 2.3f, sr + bb), 0.05f, 0.05f); }
                const IslUV& aw = *AWNS[si % 3];
                mb.set(L_3D, M_ISLAND, WHITE);
                for (float sg : {1.0f, -1.0f}) mb.quad(F.at(sf - 0.9f, 2.45f, sr - 1.5f), F.at(sf - 0.9f, 2.45f, sr + 1.5f), F.at(sf + 1.0f, 2.1f, sr + 1.5f), F.at(sf + 1.0f, 2.1f, sr - 1.5f), {aw.u0, aw.v0}, {aw.u1, aw.v0}, {aw.u1, aw.v1}, {aw.u0, aw.v1}, {0, sg, 0});
                si++;
            }
            break; }
        case BK_REST: {
            const float G = 3.7f, H = b.floors > 1 ? G + 3.0f : G;
            bxF(F, -hd, -hw, hd, hw, 0, H, M_ISL_WALL, c, 3.0f); plinth(0.5f);
            deco(IT_ADOOR, F, 0, hd, 0, 1.25f, 1.5f, 2.5f, 0.08f);
            const float ws = hw > 5 ? 2.6f : 2.3f;
            for (float s = ws - 0.2f; s < hw - 1.0f; s += ws + 0.5f) for (float sg : {-1.0f, 1.0f}) deco(*SHOPWS[2], F, 0, hd, sg * (s + 0.3f), 1.55f, ws, 2.3f, 0.08f);
            if (b.sign >= 0) deco(*SIGN[b.sign], F, 0, hd, 0, 3.2f, 3.6f, 0.86f, 0.04f);
            for (int sd : {2, 3}) deco(*SHOPWS[2], F, sd, hw, 0, 1.55f, 2.6f, 2.3f, 0.08f);
            deco(IT_DOOR, F, 1, hd, 1.5f, 1.08f, 0.95f, 2.1f, 0.08f);
            if (b.floors > 1) {
                band(G);
                for (float s = -hw + 1.8f; s < hw - 1.0f; s += 3.5f) { deco(IT_BALCB, F, 0, hd, s, G + 1.2f, 1.36f, 2.24f); deco(*WINS[2], F, 1, hd, s, G + 1.6f, 1.45f, 1.8f); }
                balcony(F, 0, hd, 0, G + 0.08f, 2 * hw - 1.0f, 1.0f);
                for (int sd : {2, 3}) for (float s : {-2.6f, 2.6f}) deco(*WINS[2], F, sd, hw, s, G + 1.6f, 1.45f, 1.8f);
            }
            hip(F, -hd - 0.8f, -hw - 0.8f, hd + 0.8f, hw + 0.8f, H, hd > 4 ? 2.3f : 1.5f);
            flatF(F, L_3D, M_ISL_WALL, c, -hd - 0.8f, -hw - 0.8f, hd + 0.8f, hw + 0.8f, H, 3.0f, false);
            flatF(F, L_FOOT, M_PAVING, rgb(240, 230, 212), hd, -hw, hd + 4.6f, hw, 0, 2.2f);
            for (float sr : {-(hw - 2.5f), hw - 2.5f}) {
                cafeTable(F, hd + 2.5f, sr, 0, false, rgb(250, 250, 246), false);
                Vector3 q = F.at(hd + 2.5f, 0, sr); parasol(q.x - IX, q.z - IZ, (int)bi % 3);
            }
            for (float r : {-1.4f, 1.4f}) tub(F, hd + 0.5f, r, 0, 0.3f, (int)bi);
            break; }
        case BK_OFFICE: {
            const float H = 3.1f;
            bxF(F, -hd, -hw, hd, hw, 0, H, M_ISL_WALL, c, 3.0f); plinth(0.45f);
            deco(*SHOPWS[b.sign == 9 ? 0 : 2], F, 0, hd, -1.2f, 1.5f, 2.7f, 2.2f, 0.08f); deco(IT_DOOR, F, 0, hd, 2.4f, 1.08f, 0.95f, 2.1f, 0.08f);
            awning(*AWNS[b.sign == 9 ? 1 : 0], F, 0, hd, -hw + 0.3f, hw - 0.3f, 2.95f, 1.3f);
            for (int sd : {2, 3}) deco(*WINS[b.sign == 9 ? 0 : 2], F, sd, hw, 0, 1.7f, 1.45f, 1.8f);
            bxF(F, -hd - 0.3f, -hw - 0.3f, hd + 0.3f, hw + 0.3f, H, H + 0.3f, M_ISL_WALL, white, 3.0f, true);
            fringe(F, hd + 0.3f, hw + 0.3f, H - 0.1f, H + 0.3f, 0.8f);
            bxF(F, hd - 0.1f, -2.4f, hd + 0.02f, 2.4f, H + 0.3f, H + 1.6f, M_WHITE, white, 1.0f);
            if (b.sign >= 0) { deco(*SIGN[b.sign], F, 0, hd, 0, H + 0.95f, 4.6f, 1.15f, 0.04f); }
            if (b.sign == 9) {              // у лодочного проката - доски для сёрфа у стены и спасательные круги
                static const Color SB[3] = {{240, 90, 50, 255}, {40, 150, 190, 255}, {250, 210, 60, 255}};
                for (int k = 0; k < 3; k++) { mb.set(L_3D, M_WHITE, SB[k]); Vector3 a = F.at(-1.6f + k * 1.0f, 0, hw + 0.55f), t2 = F.at(-1.6f + k * 1.0f, 2.3f, hw + 0.1f); mb.beam(a, t2, 0.5f, 0.07f); }
                for (float s : {-3.2f, 3.4f}) { mb.set(L_3D, M_WHITE, rgb(240, 80, 40)); Vector3 q = fpt(F, 0, hd, s, 0.1f, 1.6f); mb.beam({q.x, 1.3f, q.z}, {q.x, 1.9f, q.z}, 0.6f, 0.1f); }
            }
            tub(F, hd + 0.5f, -hw + 0.4f, 0, 0.3f, (int)bi);
            break; }
        case BK_BOATHOUSE: {        // шаг 5.58: морской прокат - лодки, яхты, подводные лодки. Контора в два этажа и терраса с подлодкой-вывеской
            const float H = 3.6f, H2 = 6.7f;
            auto s58q = [&](const s58::UV& t, Vector3 a, Vector3 b, float h, Vector3 n) {
                if ((b.x - a.x) * n.z - (b.z - a.z) * n.x < 0) std::swap(a, b);
                mb.set(L_3D, M_SIGN58, WHITE);
                mb.quad(a, b, {b.x, b.y + h, b.z}, {a.x, a.y + h, a.z}, {t.u0, t.v1}, {t.u1, t.v1}, {t.u1, t.v0}, {t.u0, t.v0}, n);
            };
            bxF(F, -hd, -hw, hd, hw, 0, H, M_ISL_WALL, c, 3.0f); plinth(0.45f);
            bxF(F, -hd, -hw, hd - 1.4f, 0.4f, H, H2, M_ISL_WALL, white, 3.0f);                                    // второй этаж над левой половиной
            bxF(F, -hd - 0.3f, -hw - 0.3f, hd + 0.3f, hw + 0.3f, H, H + 0.25f, M_ISL_WALL, white, 3.0f, true);    // перекрытие с карнизом
            bxF(F, -hd - 0.3f, -hw - 0.3f, hd - 1.1f, 0.7f, H2, H2 + 0.25f, M_WHITE, navy, 3.0f, true);            // крыша конторы
            fringe(F, hd + 0.3f, hw + 0.3f, H - 0.1f, H + 0.25f, 0.8f);
            deco(*SHOPWS[0], F, 0, hd, -3.9f, 1.5f, 2.9f, 2.3f, 0.08f); deco(*SHOPWS[0], F, 0, hd, 4.3f, 1.5f, 2.9f, 2.3f, 0.08f);
            deco(IT_DOOR, F, 0, hd, -0.6f, 1.08f, 1.0f, 2.1f, 0.08f);
            for (int sd : {2, 3}) deco(*WINS[0], F, sd, hw, 0, 1.7f, 1.45f, 1.8f);
            for (float s : {-4.7f, -1.5f}) deco(*WINS[0], F, 0, hd - 1.4f, s, H + 1.75f, 1.3f, 1.6f);
            deco(*WINS[0], F, 3, hw, 0, H + 1.75f, 1.3f, 1.6f);
            // вывеска во всю ширину фасада и доска с ценами у двери
            bxF(F, hd + 0.02f, -4.9f, hd + 0.16f, 4.9f, H + 0.30f, H + 1.86f, M_WHITE, navy, 1.0f, true);
            s58q(s58::RENT, fpt(F, 0, hd, -4.8f, 0.18f, H + 0.36f), fpt(F, 0, hd, 4.8f, 0.18f, H + 0.36f), 1.44f, fnr(F, 0));
            s58q(s58::PRICES, fpt(F, 0, hd, 0.45f, 0.05f, 1.15f), fpt(F, 0, hd, 2.55f, 0.05f, 1.15f), 0.66f, fnr(F, 0));
            // перила террасы, флагшток
            { Vector3 a = fpt(F, 0, hd, 0.6f, 0.2f, H + 0.25f), b2 = fpt(F, 0, hd, hw + 0.2f, 0.2f, H + 0.25f), c2 = fpt(F, 1, hd, hw + 0.2f, 0.2f, H + 0.25f);
              (void)a; railQ(b2, c2, fnr(F, 2), true); railQ(c2, fpt(F, 1, hd, 0.6f, 0.2f, H + 0.25f), fnr(F, 1), true); }
            { Vector3 q = F.at(hd - 0.3f, H2 + 0.25f, -hw + 0.6f); mb.set(L_3D, M_WHITE, rgb(236, 236, 236)); mb.beam(q, {q.x, q.y + 4.2f, q.z}, 0.07f, 0.07f);
              mb.set(L_3D, M_WHITE, rgb(240, 196, 40)); Vector3 e = F.at(hd - 0.3f, H2 + 3.4f, -hw + 2.2f);
              for (float sg : {1.0f, -1.0f}) { Vector3 n = F.dir(sg, 0, 0); mb.quad({q.x, q.y + 3.3f, q.z}, {e.x, e.y + 0.15f, e.z}, {e.x, e.y + 0.75f, e.z}, {q.x, q.y + 4.2f, q.z}, {0, 0}, {1, 0}, {1, 1}, {0, 1}, n); } }
            {   // доски для сёрфа у торца и спасательные круги у входа
                static const Color SB[3] = {{240, 90, 50, 255}, {40, 150, 190, 255}, {250, 210, 60, 255}};
                for (int k = 0; k < 3; k++) { mb.set(L_3D, M_WHITE, SB[k]); Vector3 a = F.at(-1.6f + k * 1.0f, 0, hw + 0.55f), t2 = F.at(-1.6f + k * 1.0f, 2.3f, hw + 0.1f); mb.beam(a, t2, 0.5f, 0.07f); }
                for (float s : {-5.9f, 6.1f}) { mb.set(L_3D, M_WHITE, rgb(240, 80, 40)); Vector3 q = fpt(F, 0, hd, s, 0.1f, 1.6f); mb.beam({q.x, 1.3f, q.z}, {q.x, 1.9f, q.z}, 0.6f, 0.1f); }
            }
            // подставка под жёлтую подлодку на террасе
            for (float dr : {-1.2f, 1.2f}) bxF(F, 1.2f, 3.6f + dr - 0.12f, 2.0f, 3.6f + dr + 0.12f, H + 0.25f, H + 0.95f, M_WHITE, navy, 1.0f, true);
            tub(F, hd + 0.5f, -hw + 0.4f, 0, 0.3f, (int)bi); tub(F, hd + 0.5f, hw - 0.4f, 0, 0.3f, (int)bi + 1);
            break; }
        case BK_HOUSE: {            // частный дом с садиком: один или два этажа, черепица, балкон, низкая ограда
            const float G = 3.0f, H = b.floors > 1 ? G + 2.9f : G + 0.3f;
            bxF(F, -hd, -hw, hd, hw, 0, H, M_ISL_WALL, c, 3.0f); plinth(0.45f);
            const float ds = bi % 2 ? -2.6f : 2.6f;
            deco(bi % 2 ? IT_ADOOR : IT_ADOORB, F, 0, hd, ds, 1.18f, 1.4f, 2.36f, 0.08f);
            deco(*WINS[wv], F, 0, hd, -ds, 1.7f, 1.45f, 1.8f, 0.08f); deco(*WINS[wv], F, 0, hd, 0, 1.7f, 1.45f, 1.8f, 0.08f);
            for (float s : {-2.8f, 2.8f}) deco(*WINS[wv], F, 1, hd, s, 1.7f, 1.45f, 1.8f, 0.08f);
            deco(IT_DOOR, F, 1, hd, 0, 1.08f, 0.95f, 2.1f, 0.08f);
            for (int sd : {2, 3}) deco(*WINS[wv], F, sd, hw, 0.6f, 1.7f, 1.45f, 1.8f, 0.08f);
            if (b.floors > 1) {
                band(G);
                deco(wv == 1 ? IT_BALCB : IT_BALC, F, 0, hd, -ds * 0.5f, G + 1.2f, 1.36f, 2.24f); balcony(F, 0, hd, -ds * 0.5f, G + 0.08f, 3.2f, 0.9f);
                deco(*WINS[wv], F, 0, hd, ds, G + 1.55f, 1.45f, 1.8f);
                for (float s : {-2.8f, 2.8f}) deco(*WINS[wv], F, 1, hd, s, G + 1.55f, 1.45f, 1.8f);
                for (int sd : {2, 3}) deco(*WINS[wv], F, sd, hw, -0.6f, G + 1.55f, 1.45f, 1.8f);
            }
            if (bi % 4 == 3) gable(F, true, hd, -hw, hw, H, 1.9f, 0.55f, c, 0.5f);
            else { hip(F, -hd - 0.6f, -hw - 0.6f, hd + 0.6f, hw + 0.6f, H, 1.8f); flatF(F, L_3D, M_ISL_WALL, c, -hd - 0.6f, -hw - 0.6f, hd + 0.6f, hw + 0.6f, H, 3.0f, false); }
            awning(*AWNS[bi % 3], F, 0, hd, ds - 1.1f, ds + 1.1f, 2.85f, 1.0f);
            // садик: дорожка к двери, низкая ограда с проходом, кадки
            flatF(F, L_FOOT, M_PAVING, rgb(236, 226, 208), hd, ds - 0.9f, hd + 4.6f, ds + 0.9f, 0, 2.0f);
            for (float s0 : {-hw - 0.6f, ds + 1.0f}) { float s1 = s0 < ds ? ds - 1.0f : hw + 0.6f; if (s1 - s0 > 0.3f) bxF(F, hd + 4.3f, s0, hd + 4.5f, s1, 0, 0.7f, M_ISL_WALL, white, 2.0f); }
            for (float sr : {-hw - 0.6f, hw + 0.4f}) bxF(F, hd, sr, hd + 4.5f, sr + 0.2f, 0, 0.7f, M_ISL_WALL, white, 2.0f);
            tub(F, hd + 0.5f, ds + 1.5f * (ds > 0 ? -1.0f : 1.0f), 0, 0.3f, (int)bi); tub(F, hd + 3.6f, -ds, 0, 0.36f, (int)bi + 1);
            if (bi % 2) { Vector3 q = F.at(hd + 2.4f, 0, -ds * 0.9f); lounger(q.x - IX, q.z - IZ, b.ang + 1.2f, c); }
            break; }
        case BK_PITCH: {            // футбольное поле: полосатый газон, разметка, ворота, скамейки
            for (int k = 0; k < 8; k++) flatF(F, L_GREEN, M_GRASS, k % 2 ? rgb(214, 244, 200) : rgb(236, 255, 222), -hd + k * hd / 4, -hw, -hd + (k + 1) * hd / 4, hw, 0, 4.0f);
            mb.set(L_MARK, M_WHITE, rgb(248, 248, 244));
            auto line = [&](float f0, float r0, float f1, float r1) { mb.quad(F.at(f0, 0, r0), F.at(f1, 0, r0), F.at(f1, 0, r1), F.at(f0, 0, r1), {0, 0}, {1, 0}, {1, 1}, {0, 1}, UP); };
            const float e = 0.12f, a = hd - 2.0f, bq = hw - 2.0f;
            line(-a, -bq, a, -bq + e); line(-a, bq - e, a, bq); line(-a, -bq, -a + e, bq); line(a - e, -bq, a, bq); line(-e * 0.5f, -bq, e * 0.5f, bq);
            for (int k = 0; k < 24; k++) { float a0 = k * 0.2618f, a1 = a0 + 0.2618f; mb.quad(F.at(std::cos(a0) * 6.0f, 0, std::sin(a0) * 6.0f), F.at(std::cos(a1) * 6.0f, 0, std::sin(a1) * 6.0f), F.at(std::cos(a1) * 6.12f, 0, std::sin(a1) * 6.12f), F.at(std::cos(a0) * 6.12f, 0, std::sin(a0) * 6.12f), {0, 0}, {1, 0}, {1, 1}, {0, 1}, UP); }
            for (float sg : {-1.0f, 1.0f}) {
                line(sg * a - (sg > 0 ? 11.0f : 0.0f), -9.0f, sg * a + (sg > 0 ? 0.0f : 11.0f), -9.0f + e); line(sg * a - (sg > 0 ? 11.0f : 0.0f), 9.0f - e, sg * a + (sg > 0 ? 0.0f : 11.0f), 9.0f);
                line(sg * (a - 11.0f) - e * 0.5f, -9.0f, sg * (a - 11.0f) + e * 0.5f, 9.0f);
                mb.set(L_3D, M_WHITE, rgb(250, 250, 250));
                mb.beam(F.at(sg * a, 0, -3.66f), F.at(sg * a, 2.44f, -3.66f), 0.1f, 0.1f); mb.beam(F.at(sg * a, 0, 3.66f), F.at(sg * a, 2.44f, 3.66f), 0.1f, 0.1f); mb.beam(F.at(sg * a, 2.44f, -3.66f), F.at(sg * a, 2.44f, 3.66f), 0.1f, 0.1f);
                mb.beam(F.at(sg * (a + 1.6f), 0, -3.66f), F.at(sg * a, 2.44f, -3.66f), 0.05f, 0.05f); mb.beam(F.at(sg * (a + 1.6f), 0, 3.66f), F.at(sg * a, 2.44f, 3.66f), 0.05f, 0.05f);
                mb.set(L_MARK, M_WHITE, rgb(248, 248, 244));
            }
            for (float r : {-hw + 0.6f, hw - 0.6f}) for (float f = -12.0f; f <= 12.1f; f += 12.0f) { bxF(F, f - 1.6f, r - 0.22f, f + 1.6f, r + 0.22f, 0.4f, 0.48f, M_WOOD, wood, 1.0f, true); for (float q : {-1.4f, 1.4f}) bxF(F, f + q - 0.05f, r - 0.2f, f + q + 0.05f, r + 0.2f, 0, 0.4f, M_WHITE, black, 1.0f); }
            for (float f : {-hd + 1.0f, hd - 1.0f}) for (float r : {-hw + 1.0f, hw - 1.0f}) { mb.set(L_3D, M_WHITE, rgb(210, 214, 220)); mb.beam(F.at(f, 0, r), F.at(f, 9.0f, r), 0.16f, 0.16f); bxF(F, f - 0.5f, r - 0.3f, f + 0.5f, r + 0.3f, 9.0f, 9.5f, M_EMISSIVE, rgb(255, 250, 230), 1.0f, true); }
            break; }
        case BK_GARDEN: {           // сквер: круглая площадка с беседкой, лучи дорожек, цветники
            mb.set(L_FOOT, M_PAVING, rgb(244, 234, 214));
            for (int k = 0; k < 24; k++) { float a0 = k * 0.2618f, a1 = a0 + 0.2618f; Vector3 c0 = F.at(0, 0, 0), p = F.at(std::cos(a0) * 7.5f, 0, std::sin(a0) * 7.5f), q = F.at(std::cos(a1) * 7.5f, 0, std::sin(a1) * 7.5f);
                mb.tri(c0, p, q, {c0.x / 2.5f, c0.z / 2.5f}, {p.x / 2.5f, p.z / 2.5f}, {q.x / 2.5f, q.z / 2.5f}, UP); }
            for (int k = 0; k < 4; k++) { float an = k * 1.5708f + 0.7854f; Frame Fp(F.at(0, 0, 0).x, F.at(0, 0, 0).z, an); flatF(Fp, L_FOOT, M_PAVING, rgb(240, 230, 210), 7.0f, -1.1f, 19.0f, 1.1f, 0, 2.5f); }
            for (int k = 0; k < 8; k++) { float an = k * 0.7854f; mb.set(L_3D, M_ISL_WALL, white); mb.cyl(F, std::cos(an) * 3.6f, std::sin(an) * 3.6f, 0, 3.0f, 0.16f, 0.14f, 8, 1.0f, false); }
            mb.set(L_3D, M_ISL_WALL, white); mb.cyl(F, 0, 0, 3.0f, 3.25f, 4.1f, 4.1f, 16, 2.0f, true); mb.cyl(F, 0, 0, 0, 0.18f, 4.2f, 4.2f, 16, 2.0f, true);
            cone(IT_THATCH, F.at(0, 5.4f, 0), 3.2f, 4.6f, 12);
            for (int k = 0; k < 4; k++) { float an = k * 1.5708f; bxF(F, std::cos(an) * 5.6f - 0.9f, std::sin(an) * 5.6f - 0.25f, std::cos(an) * 5.6f + 0.9f, std::sin(an) * 5.6f + 0.25f, 0.4f, 0.48f, M_WOOD, wood, 1.0f, true); }
            for (int k = 0; k < 8; k++) { float an = k * 0.7854f + 0.39f; tub(F, std::cos(an) * 10.5f, std::sin(an) * 10.5f, 0, 0.5f, k); }
            for (int k = 0; k < 4; k++) { float an = k * 1.5708f; Vector3 q = F.at(std::cos(an) * 13.0f, 0, std::sin(an) * 13.0f); parasol(q.x - IX, q.z - IZ, k % 3); lounger(q.x - IX + 1.4f, q.z - IZ, an, rgb(250, 250, 246)); }
            break; }
        case BK_TOWER: {
            const float H = 12.0f, R = 3.7f;
            bxF(F, -hd, -hw, hd, hw, 0, H, M_ISL_WALL, white, 3.0f); plinth(0.6f);
            for (int sd = 0; sd < 4; sd++) { fbox(F, sd, hd, -hw, hw, 0, 0.05f, 9.6f, 10.6f, M_WHITE, rgb(214, 60, 44)); for (float y : {2.6f, 5.4f, 8.2f}) if (sd != 1) deco(IT_WIN, F, sd, hd, 0, y, 1.1f, 1.4f); }
            deco(IT_DOOR, F, 1, hd, 0, 1.08f, 0.95f, 2.1f, 0.08f);
            mb.set(L_3D, M_ISL_WALL, white); mb.cyl(F, 0, 0, H, H + 0.5f, hd * 1.1f, R + 0.3f, 8, 2.0f, true);
            mb.set(L_3D, M_WHITE, rgb(60, 64, 72)); mb.cyl(F, 0, 0, H + 0.5f, H + 1.3f, R, R + 0.15f, 8, 2.0f, false);
            mb.set(L_3D, M_GLASS, Color{120, 200, 190, 96});
            for (int k = 0; k < 8; k++) { float a0 = k * 0.7854f, a1 = a0 + 0.7854f;
                Vector3 p = F.at(std::cos(a0) * (R + 0.15f), H + 1.3f, std::sin(a0) * (R + 0.15f)), q = F.at(std::cos(a1) * (R + 0.15f), H + 1.3f, std::sin(a1) * (R + 0.15f));
                Vector3 p2 = F.at(std::cos(a0) * (R + 0.6f), H + 3.1f, std::sin(a0) * (R + 0.6f)), q2 = F.at(std::cos(a1) * (R + 0.6f), H + 3.1f, std::sin(a1) * (R + 0.6f));
                mb.quad(p, q, q2, p2, {0, 0}, {1, 0}, {1, 1}, {0, 1}, F.dir(std::cos(a0 + 0.39f), 0, std::sin(a0 + 0.39f)));
                mb.set(L_3D, M_WHITE, white); mb.beam(p, p2, 0.09f, 0.09f); mb.set(L_3D, M_GLASS, Color{120, 200, 190, 96}); }
            mb.set(L_3D, M_WHITE, rgb(50, 54, 60)); mb.cyl(F, 0, 0, H + 0.5f, H + 1.5f, 1.6f, 1.6f, 8, 1.0f, true);               // пульты
            mb.set(L_3D, M_ISL_WALL, white); mb.cyl(F, 0, 0, H + 3.1f, H + 3.5f, R + 0.9f, R + 0.5f, 8, 2.0f, true);
            mb.set(L_3D, M_WHITE, rgb(220, 60, 44)); mb.cyl(F, 0, 0, H + 3.5f, H + 3.7f, 1.2f, 1.0f, 8, 1.0f, true);
            mb.set(L_3D, M_WHITE, rgb(230, 230, 230)); mb.beam(F.at(0, H + 3.7f, 0), F.at(0, H + 7.4f, 0), 0.08f, 0.08f); mb.beam(F.at(1.4f, H + 3.5f, 0.8f), F.at(1.4f, H + 5.2f, 0.8f), 0.05f, 0.05f);
            mb.set(L_3D, M_EMISSIVE, rgb(255, 60, 40)); mb.cyl(F, 0, 0, H + 7.4f, H + 7.65f, 0.12f, 0.12f, 6, 1.0f, true);
            break; }
        case BK_HANGAR: {
            const float H = 5.2f, R = 3.6f; const int NS = 8;
            const Color metal = rgb(214, 220, 226), door = rgb(96, 128, 160);
            bxF(F, -hd, -hw, hd, hw, 0, H, M_METAL_GRAY, metal, 3.0f);
            // сводчатая крыша
            for (int k = 0; k < NS; k++) {
                float a0 = 3.14159f * k / NS, a1 = 3.14159f * (k + 1) / NS;
                float r0 = -std::cos(a0) * hw, y0 = H + std::sin(a0) * R, r1 = -std::cos(a1) * hw, y1 = H + std::sin(a1) * R;
                mb.set(L_3D, M_METAL_GRAY, rgb(196, 204, 212));
                mb.quad(F.at(-hd - 0.3f, y0, r0), F.at(hd + 0.3f, y0, r0), F.at(hd + 0.3f, y1, r1), F.at(-hd - 0.3f, y1, r1), {0, r0 / 3}, {(2 * hd) / 3, r0 / 3}, {(2 * hd) / 3, r1 / 3}, {0, r1 / 3}, UP);
                mb.set(L_3D, M_METAL_GRAY, metal);
                for (float e : {-hd, hd}) mb.tri(F.at(e, H, 0), F.at(e, y0, r0), F.at(e, y1, r1), {0, 0}, {r0 / 3, y0 / 3}, {r1 / 3, y1 / 3}, F.dir(e < 0 ? -1.0f : 1.0f, 0, 0));
            }
            // ворота: четыре створки, две сдвинуты, внутри темно
            fbox(F, 0, hd, -hw + 1.0f, hw - 1.0f, 0, 0.03f, 0, H - 0.4f, M_WHITE, rgb(26, 28, 34));
            for (int k = 0; k < 4; k++) { float s0 = -hw + 1.0f + k * (2 * hw - 2.0f) / 4, wdt = (2 * hw - 2.0f) / 4; if (k == 1) s0 -= wdt * 0.8f; if (k == 2) s0 += wdt * 0.8f;
                fbox(F, 0, hd, s0 + 0.05f, s0 + wdt - 0.05f, (k == 1 || k == 2) ? 0.2f : 0.05f, (k == 1 || k == 2) ? 0.32f : 0.17f, 0, H - 0.4f, M_METAL_GRAY, door); }
            fbox(F, 0, hd, -hw, hw, 0, 0.4f, H - 0.4f, H - 0.15f, M_WHITE, rgb(70, 74, 82));
            for (int sd : {2, 3}) for (float s = -hd + 2.5f; s < hd; s += 5.0f) deco(IT_WIN, F, sd, hw, s, 3.4f, 1.3f, 1.6f);
            deco(IT_DOOR, F, 2, hw, hd - 1.5f, 1.05f, 0.95f, 2.1f);
            flatF(F, L_ROAD, M_ASPHALT, rgb(222, 220, 216), hd, -hw, hd + 9.5f, hw, 0, 5.0f);
            break; }
        case BK_GARAGE: {
            const float H = 4.8f;
            bxF(F, -hd, -hw, hd, hw, 0, H, M_ISL_WALL, white, 3.0f); plinth(0.5f);
            for (float s : {-2.9f, 2.9f}) deco(IT_GARAGE, F, 0, hd, s, 1.85f, 4.2f, 3.7f, 0.08f);
            for (int sd = 0; sd < 4; sd++) fbox(F, sd, sd < 2 ? hd : hw, sd < 2 ? -hw : -hd, sd < 2 ? hw : hd, 0, 0.04f, 3.85f, 4.05f, M_WHITE, rgb(206, 44, 36));
            if (b.sign >= 0) deco(*SIGN[b.sign], F, 0, hd, 0, 4.42f, 2.6f, 0.64f, 0.05f);
            for (int sd : {2, 3}) { deco(IT_WIN, F, sd, hw, -1.5f, 2.0f, 1.3f, 1.6f); deco(IT_WIN, F, sd, hw, 1.8f, 2.0f, 1.3f, 1.6f); }
            deco(IT_DOOR, F, 1, hd, 0, 1.08f, 0.95f, 2.1f, 0.08f);
            flatRoof(F, hd, hw, H, white);
            flatF(F, L_ROAD, M_ASPHALT, rgb(222, 220, 216), hd, -hw, hd + 7.0f, hw, 0, 5.0f);
            break; }
        }
    }

    // ---------------------------------------------------------------- отель
    {
        Frame F(IX + L.hotelU, IZ + L.hotelV, L.hotelAng);
        const float hd = L.hotelHD, hw = L.hotelHW, G = HT_G, FL = HT_FL, IN = HT_IN, cw = HT_COR + 0.16f;
        const float top = G + HT_FLOORS * FL;
        const float GC = 3.72f;                                         // потолок первого этажа
        const Color part = rgb(246, 240, 228), carpet = rgb(150, 56, 60), sofa = rgb(60, 110, 140), gold = rgb(214, 180, 110);
        // ---- первый этаж: полы, потолок, наружные стены с окнами и дверями
        flatF(F, L_3D, M_INT_MARBLE, WHITE, -hd + 0.02f, -hw + 0.02f, hd - 0.02f, hw - 0.02f, FLOOR, 2.4f);
        flatF(F, L_3D, M_INT_PARQUET, WHITE, -IN, -hw + 0.3f, IN, -12.15f, FLOOR + 0.03f, 1.6f);
        flatF(F, L_3D, M_INT_FLAT, rgb(252, 250, 244), -IN, -hw + 0.3f, IN, hw - 0.3f, GC, 2.0f, false);
        bxF(F, -IN, -hw + 0.3f, IN, hw - 0.3f, GC + 0.02f, G + 0.04f, M_ISL_WALL, cream, 3.0f);
        std::vector<Op> og = {{-28.0f, -23.6f, 0.5f, 3.0f, 2}, {-22.6f, -18.2f, 0.5f, 3.0f, 2}, {-17.2f, -12.8f, 0.5f, 3.0f, 2}, {-10.4f, -3.0f, 0.5f, 3.0f, 2}, {-1.5f, 1.5f, 0, 2.7f, 0},
                              {3.0f, 5.2f, 0.5f, 3.0f, 2}, {12.8f, 17.2f, 0.5f, 3.0f, 2}, {18.2f, 22.6f, 0.5f, 3.0f, 2}, {23.6f, 28.0f, 0.5f, 3.0f, 2}};
        wallOp(F, true, -hd, -IN, -hw, hw, 0, G + 0.05f, M_ISL_WALL, cream, og, 2);
        og[5] = {3.0f, 10.4f, 0.5f, 3.0f, 2};
        for (Op& o : og) if (o.glass) o.y0 = 0.12f;
        wallOp(F, true, IN, hd, -hw, hw, 0, G + 0.05f, M_ISL_WALL, cream, og, 1);
        wallOp(F, false, -hw, -hw + 0.3f, -IN, IN, 0, G + 0.05f, M_ISL_WALL, cream, {{-4.5f, 4.5f, 0.5f, 3.0f, 2}}, 2);
        wallOp(F, false, hw - 0.3f, hw, -IN, IN, 0, G + 0.05f, M_ISL_WALL, cream, {{-4.5f, 4.5f, 0.5f, 3.0f, 2}}, 1);
        // перегородки: ресторан, лобби-бар, служебный блок с лифтом
        wallOp(F, false, -12.15f, -12.0f, -IN, IN, 0, GC, M_INT_FLAT, part, {{2.0f, 5.0f, 0, 2.7f, 0}}, 0);
        wallOp(F, false, 12.0f, 12.15f, -HT_COR, IN, 0, GC, M_INT_FLAT, part, {{2.0f, 5.0f, 0, 2.7f, 0}}, 0);
        bxF(F, -IN, 6.0f, -HT_COR, 12.0f, 0, GC, M_INT_FLAT, part, 2.0f);
        sgF(IT_LIFT, F, -HT_COR + 0.03f, 1.2f, HT_LIFT_R, 1, 0, 1.5f, 2.4f);
        sgF(IT_ART0, F, -HT_COR + 0.03f, 1.8f, 7.4f, 1, 0, 1.2f, 0.9f);
        sgF(IT_HREST, F, 3.5f, 3.18f, -12.0f + 0.03f, 0, 1, 3.0f, 0.75f);
        sgF(IT_LOUNGE, F, 3.5f, 3.18f, 12.0f - 0.03f, 0, -1, 3.0f, 0.75f);
        sgF(IT_RECEP, F, -3.5f, 2.9f, -12.0f + 0.03f, 0, 1, 3.2f, 0.8f);
        sgF(IT_ART1, F, -6.3f, 1.9f, -12.0f + 0.03f, 0, 1, 1.2f, 0.9f);
        for (float lr = -27.0f; lr < 28.0f; lr += 4.5f) for (float lf : {-4.0f, 4.0f}) if (!(lr > 6.0f && lr < 12.0f && lf < 0)) lamp(F, lf, lr, GC, 0.34f);
        for (float lr : {-5.0f, 0.0f, 5.0f}) { bxF(F, -0.5f, lr - 0.5f, 0.5f, lr + 0.5f, GC - 0.5f, GC - 0.36f, M_INT_LIGHT, WHITE, 1.0f, true); mb.set(L_3D, M_INT_FLAT, gold); mb.beam(F.at(0, GC - 0.36f, lr), F.at(0, GC, lr), 0.04f, 0.04f); }
        flatF(F, L_3D, M_INT_FLAT, carpet, -1.4f, -6.0f, 1.4f, 5.6f, FLOOR + 0.03f, 1.0f);                  // ковровая дорожка от входа к саду
        // мебель первого этажа
        for (int i = 0; i < NHGROUND; i++) {
            const Furn& q = HGROUND[i];
            const float y = FLOOR;
            if ((q.kind == 11 || q.kind == 12 || q.kind == 13 || q.kind == 16) && furnModels()) continue;      // шаг 5.36: модели
            switch (q.kind) {
            case 10:
                bxF(F, q.f0, q.r0, q.f1, q.r1, y, q.h - 0.05f, M_INT_WOOD, WHITE, 1.4f); bxF(F, q.f0 - 0.05f, q.r0 - 0.05f, q.f1 + 0.05f, q.r1 + 0.08f, q.h - 0.05f, q.h, M_INT_MARBLE, WHITE, 1.2f, true);
                bxF(F, q.f0 + 1.0f, q.r0 + 0.1f, q.f0 + 1.5f, q.r0 + 0.4f, q.h, q.h + 0.34f, M_INT_FLAT, rgb(30, 32, 38), 1.0f);
                mb.set(L_3D, M_INT_FLAT, gold); mb.cyl(F, q.f1 - 0.8f, q.r0 + 0.4f, q.h, q.h + 0.1f, 0.09f, 0.03f, 8, 1.0f, true);     // звонок
                break;
            case 11: {
                const bool lowF = q.f0 < 4.5f;          // спинка - с дальней от столика стороны
                bxF(F, q.f0, q.r0, q.f1, q.r1, y, 0.42f, M_INT_FLAT, sofa, 1.0f);
                if (lowF) bxF(F, q.f0, q.r0, q.f0 + 0.22f, q.r1, 0.42f, q.h, M_INT_FLAT, rgb(50, 98, 128), 1.0f); else bxF(F, q.f1 - 0.22f, q.r0, q.f1, q.r1, 0.42f, q.h, M_INT_FLAT, rgb(50, 98, 128), 1.0f);
                for (float e : {q.r0, q.r1 - 0.2f}) bxF(F, q.f0, e, q.f1, e + 0.2f, 0.42f, 0.62f, M_INT_FLAT, rgb(50, 98, 128), 1.0f);
                break; }
            case 12: bxF(F, q.f0, q.r0, q.f1, q.r1, q.h - 0.05f, q.h, M_INT_WOOD, WHITE, 1.0f, true); bxF(F, q.f0 + 0.2f, q.r0 + 0.3f, q.f1 - 0.2f, q.r1 - 0.3f, y, q.h - 0.05f, M_INT_FLAT, rgb(60, 60, 64), 1.0f); break;
            case 13: cafeTable(F, (q.f0 + q.f1) * 0.5f, (q.r0 + q.r1) * 0.5f, y, true, rgb(252, 252, 250), true); break;
            case 14: {
                bxF(F, q.f0, q.r0, q.f1, q.r1, y, q.h - 0.05f, M_INT_WOOD, WHITE, 1.4f); bxF(F, q.f0 - 0.04f, q.r0 - 0.05f, q.f1 + 0.1f, q.r1 + 0.05f, q.h - 0.05f, q.h, M_INT_MARBLE, WHITE, 1.2f, true);
                for (float sr = q.r0 + 0.8f; sr < q.r1; sr += 1.5f) { mb.set(L_3D, M_INT_FLAT, rgb(70, 70, 76)); mb.cyl(F, q.f1 + 0.6f, sr, y, 0.74f, 0.04f, 0.04f, 5, 1.0f, false); mb.set(L_3D, M_INT_FLAT, rgb(150, 56, 60)); mb.cyl(F, q.f1 + 0.6f, sr, 0.74f, 0.8f, 0.2f, 0.2f, 8, 1.0f, true); }
                break; }
            case 15:
                bxF(F, q.f0, q.r0, q.f1, q.r1, y, q.h, M_INT_FLAT, rgb(252, 252, 250), 1.0f);
                { static const Color DS[5] = {{230, 150, 40, 255}, {200, 60, 50, 255}, {110, 170, 70, 255}, {240, 220, 150, 255}, {150, 90, 60, 255}};
                  int k = 0; for (float sf = q.f0 + 0.6f; sf < q.f1 - 0.3f; sf += 1.1f, k++) { mb.set(L_3D, M_INT_FLAT, rgb(200, 204, 210)); mb.cyl(F, sf, (q.r0 + q.r1) * 0.5f, q.h, q.h + 0.08f, 0.24f, 0.3f, 8, 1.0f, false); mb.set(L_3D, M_INT_FLAT, DS[k % 5]); mb.cyl(F, sf, (q.r0 + q.r1) * 0.5f, q.h + 0.06f, q.h + 0.16f, 0.24f, 0.12f, 8, 1.0f, true); } }
                break;
            case 16:
                mb.set(L_3D, M_INT_FLAT, rgb(214, 200, 178)); mb.cyl(F, (q.f0 + q.f1) * 0.5f, (q.r0 + q.r1) * 0.5f, y, q.h, 0.24f, 0.3f, 8, 1.0f, false);
                mb.set(L_3D, M_ISLAND, WHITE);
                for (int k = 0; k < 6; k++) { float a = k * 1.047f + i; Vector3 o = F.at((q.f0 + q.f1) * 0.5f, q.h, (q.r0 + q.r1) * 0.5f); Vector3 d = F.dir(std::cos(a), 0, std::sin(a)), sd2 = {-d.z * 0.26f, 0, d.x * 0.26f};
                    Vector3 tip = {o.x + d.x * 0.75f, o.y + 1.25f, o.z + d.z * 0.75f};
                    for (float sg : {1.0f, -1.0f}) mb.quad({o.x - sd2.x, o.y, o.z - sd2.z}, {o.x + sd2.x, o.y, o.z + sd2.z}, {tip.x + sd2.x, tip.y, tip.z + sd2.z}, {tip.x - sd2.x, tip.y, tip.z - sd2.z},
                                                         {IT_FROND.u0, IT_FROND.v1}, {IT_FROND.u1, IT_FROND.v1}, {IT_FROND.u1, IT_FROND.v0}, {IT_FROND.u0, IT_FROND.v0}, {d.x * sg, 0.3f * sg, d.z * sg}); }
                break;
            case 17: {
                bxF(F, q.f0, q.r0, q.f1, q.r1, y, q.h, M_INT_WOOD, WHITE, 1.4f);
                static const Color BT[5] = {{60, 120, 60, 255}, {170, 100, 40, 255}, {220, 220, 230, 255}, {150, 40, 50, 255}, {40, 80, 140, 255}};
                int k = 0; for (float sh : {1.2f, 1.65f}) for (float sr = q.r0 + 0.3f; sr < q.r1 - 0.2f; sr += 0.42f, k++) bxF(F, q.f1, sr - 0.05f, q.f1 + 0.1f, sr + 0.05f, sh, sh + 0.3f, M_INT_FLAT, BT[(k * 7 + 3) % 5], 1.0f);
                for (float sh : {1.17f, 1.62f}) bxF(F, q.f1, q.r0, q.f1 + 0.16f, q.r1, sh, sh + 0.03f, M_INT_FLAT, rgb(250, 250, 246), 1.0f, true);
                break; }
            }
        }
        // ---- жилые этажи
        for (int fl = 0; fl < HT_FLOORS; fl++) {
            const float y = G + fl * FL + 0.05f, yc = y + HT_CLEAR, yt = y + FL;       // пол, потолок, пол следующего этажа
            flatF(F, L_3D, M_INT_OAK, WHITE, -IN, -hw + 0.3f, hd, hw - 0.3f, y, 1.8f);
            flatF(F, L_3D, M_INT_FLAT, carpet, -HT_COR, -hw + 0.3f, HT_COR, hw - 0.3f, y + 0.03f, 1.0f);
            flatF(F, L_3D, M_INT_FLAT, rgb(252, 250, 244), -IN, -hw + 0.3f, IN, hw - 0.3f, yc, 2.0f, false);
            if (fl + 1 < HT_FLOORS) bxF(F, -IN, -hw + 0.3f, IN, hw - 0.3f, yc + 0.02f, yt - 0.02f, M_ISL_WALL, cream, 3.0f);
            // наружные стены: к аллее - окна, к морю - стекло и проём на балкон, торцы - окно в конце коридора
            std::vector<Op> oa, os;
            for (int j = 0; j < HT_ROW; j++) {
                const float r0 = -hw + j * HT_SLOT;
                if (j != HT_LIFT_SLOT) oa.push_back({r0 + 2.6f, r0 + 5.2f, y + 0.85f, y + 2.35f, 2});
                os.push_back({r0 + 0.5f, r0 + 3.6f, y + 0.1f, y + 2.5f, 2}); os.push_back({r0 + 3.6f, r0 + 5.0f, y - 0.01f, y + 2.2f, 0});
            }
            wallOp(F, true, -hd, -IN, -hw, hw, y - 0.05f, yt - 0.05f, M_ISL_WALL, cream, oa, 2);
            wallOp(F, true, IN, hd, -hw, hw, y - 0.05f, yt - 0.05f, M_ISL_WALL, cream, os, 1);
            wallOp(F, false, -hw, -hw + 0.3f, -IN, IN, y - 0.05f, yt - 0.05f, M_ISL_WALL, cream, {{-0.8f, 0.8f, y + 0.85f, y + 2.35f, 1}}, 2);
            wallOp(F, false, hw - 0.3f, hw, -IN, IN, y - 0.05f, yt - 0.05f, M_ISL_WALL, cream, {{-0.8f, 0.8f, y + 0.85f, y + 2.35f, 1}}, 1);
            for (int j = 0; j < HT_ROW; j++) if (j != HT_LIFT_SLOT) { const float r0 = -hw + j * HT_SLOT; fbox(F, 1, hd, r0 + 2.5f, r0 + 5.3f, 0, 0.1f, y + 0.77f, y + 0.85f, M_ISL_WALL, white); }
            fbox(F, 1, hd, -hw, hw, 0, 0.06f, y - 0.12f, y, M_ISL_WALL, white);
            // балконы: плита, перегородки, стеклянное ограждение с поручнем
            bxF(F, hd, -hw + 0.3f, HT_BALC, hw - 0.3f, y - 0.2f, y - 0.01f, M_ISL_WALL, stucco, 3.0f, true);
            for (int j = 0; j <= HT_ROW; j++) { float r = std::clamp(-hw + j * HT_SLOT, -hw + 0.36f, hw - 0.36f); bxF(F, hd, r - 0.06f, HT_BALC, r + 0.06f, y, yt - 0.25f, M_ISL_WALL, stucco, 3.0f); }
            mb.set(L_3D, M_GLASS, cGlass);
            for (float n : {-1.0f, 1.0f}) mb.quad(F.at(HT_BALC - 0.03f, y, -hw + 0.4f), F.at(HT_BALC - 0.03f, y, hw - 0.4f), F.at(HT_BALC - 0.03f, y + 1.0f, hw - 0.4f), F.at(HT_BALC - 0.03f, y + 1.0f, -hw + 0.4f), {0, 0}, {1, 0}, {1, 1}, {0, 1}, F.dir(n, 0, 0));
            mb.set(L_3D, M_WHITE, rgb(236, 236, 232)); mb.beam(F.at(HT_BALC - 0.03f, y + 1.03f, -hw + 0.4f), F.at(HT_BALC - 0.03f, y + 1.03f, hw - 0.4f), 0.06f, 0.05f);
            // стены коридора с дверными проёмами, перегородки между номерами
            std::vector<Op> oc, ol;
            for (int j = 0; j < HT_ROW; j++) { const float r0 = -hw + j * HT_SLOT; oc.push_back({r0 + 0.5f, r0 + 1.5f, y - 0.01f, y + 2.1f, 0}); if (j != HT_LIFT_SLOT) ol.push_back({r0 + 0.5f, r0 + 1.5f, y - 0.01f, y + 2.1f, 0}); }
            wallOp(F, true, HT_COR, cw, -hw + 0.3f, hw - 0.3f, y, yc, M_INT_FLAT, part, oc, 0);
            wallOp(F, true, -cw, -HT_COR, -hw + 0.3f, hw - 0.3f, y, yc, M_INT_FLAT, part, ol, 0);
            for (int j = 1; j < HT_ROW; j++) { const float r0 = -hw + j * HT_SLOT; bxF(F, cw, r0 - 0.08f, IN, r0 + 0.08f, y, yc, M_INT_FLAT, part, 2.0f); bxF(F, -IN, r0 - 0.08f, -cw, r0 + 0.08f, y, yc, M_INT_FLAT, part, 2.0f); }
            sgF(IT_LIFT, F, -HT_COR + 0.03f, y + 1.2f, HT_LIFT_R, 1, 0, 1.5f, 2.4f);
            sgF(fl % 2 ? IT_ART1 : IT_ART0, F, -HT_COR + 0.03f, y + 1.7f, 7.4f, 1, 0, 1.1f, 0.82f);
            for (float lr = -27.0f; lr < 28.0f; lr += 6.0f) lamp(F, 0, lr, yc, 0.22f);
            // номера
            for (int n = 1; n <= HT_ROOMS; n++) {
                int sd, j; roomSlot(n, sd, j);
                const float r0 = -hw + j * HT_SLOT, s = (float)sd;
                auto X = [&](float lf) { return s * (cw + lf); };
                const int cls = roomClass(fl + 2, n);       // шаг 5.31: 0 эконом, 1 бизнес, 2 президентский
                const Color gold = rgb(206, 170, 90), wine = rgb(120, 36, 48);
                auto rb = [&](float f0, float ra, float f1, float rc, float y0, float y1, int mat, Color c, bool bottom = false) { bxF(F, std::min(X(f0), X(f1)), r0 + ra, std::max(X(f0), X(f1)), r0 + rc, y + y0, y + y1, mat, c, 1.2f, bottom); };
                // табличка с номером у двери
                { const int no = roomNo(fl + 2, n); const int dg[3] = {no / 100, no / 10 % 10, no % 10};
                  const float pf = s * (HT_COR - 0.03f), pr = r0 + 1.82f, py = y + 1.55f, dw = 0.1f, dh = 0.14f;
                  mb.set(L_3D, M_INT_FLAT, cls == 2 ? rgb(120, 86, 16) : cls == 1 ? rgb(24, 40, 70) : rgb(70, 74, 82));      // табличка: золото - президентский, синий - бизнес, серый - эконом
                  mb.quad(F.at(pf, py - 0.03f, pr - 0.2f), F.at(pf, py - 0.03f, pr + 0.2f), F.at(pf, py + dh + 0.03f, pr + 0.2f), F.at(pf, py + dh + 0.03f, pr - 0.2f), {0, 0}, {1, 0}, {1, 1}, {0, 1}, F.dir(-s, 0, 0));
                  for (int k = 0; k < 3; k++) { IslUV t = IT_DIGITS; const float du = (IT_DIGITS.u1 - IT_DIGITS.u0) / 10.0f; t.u0 = IT_DIGITS.u0 + du * dg[k] + du * 0.06f; t.u1 = IT_DIGITS.u0 + du * (dg[k] + 1) - du * 0.06f;
                      float kr = pr + (k - 1) * dw * (sd > 0 ? 1.0f : -1.0f);
                      sgF(t, F, pf - s * 0.02f, py + dh * 0.5f, kr, -s, 0, dw, dh); } }
                lamp(F, X(3.6f), r0 + 3.0f, yc, 0.26f); lamp(F, X(1.0f), r0 + 1.0f, yc, 0.16f);
                for (int i = 0; i < NHROOM; i++) {
                    const Furn& q = HROOM[i];
                    if (q.kind != 5 && furnModels()) {          // шаг 5.36: мебель номера - модели; от прежнего остаётся картина над кроватью
                        if (q.kind == 0 && cls > 0) sgF(n % 2 ? IT_ART0 : IT_ART1, F, X((q.f0 + q.f1) * 0.5f), y + (cls == 2 ? 2.25f : 1.75f), r0 + q.r1 + 0.05f, 0, -1, cls == 2 ? 0.9f : 1.1f, cls == 2 ? 0.5f : 0.82f);
                        continue;
                    }
                    switch (q.kind) {
                    case 0: {
                        const float f0 = cls == 0 ? q.f0 + 0.55f : q.f0, f1 = cls == 0 ? q.f1 - 0.25f : q.f1;      // эконом: кровать узкая
                        rb(f0, q.r0, f1, q.r1, 0, 0.3f, M_INT_WOOD, WHITE); rb(f0 + 0.04f, q.r0 + 0.04f, f1 - 0.04f, q.r1 - 0.04f, 0.3f, q.h, M_INT_FLAT, rgb(252, 252, 250));
                        rb(f0 + 0.04f, q.r0 + 0.04f, f1 - 0.04f, q.r0 + (cls == 2 ? 1.2f : 0.8f), q.h, q.h + 0.03f, M_INT_FLAT, cls == 2 ? wine : cls == 0 ? rgb(150, 154, 160) : n % 2 ? rgb(60, 130, 160) : rgb(200, 150, 70));
                        rb(f0 + 0.15f, q.r1 - 0.6f, f0 + 0.85f, q.r1 - 0.15f, q.h, q.h + 0.12f, M_INT_FLAT, rgb(244, 244, 240));
                        if (cls > 0) rb(f1 - 0.85f, q.r1 - 0.6f, f1 - 0.15f, q.r1 - 0.15f, q.h, q.h + 0.12f, M_INT_FLAT, rgb(244, 244, 240));
                        if (cls == 2) {             // президентский: высокое мягкое изголовье, балдахин, панель за кроватью
                            rb(f0 - 0.1f, q.r1, f1 + 0.1f, q.r1 + 0.07f, 0, 1.9f, M_INT_FLAT, wine);
                            for (float a : {f0 + 0.06f, f1 - 0.06f}) for (float bb : {q.r0 + 0.06f, q.r1 - 0.1f}) rb(a - 0.035f, bb - 0.035f, a + 0.035f, bb + 0.035f, 0.3f, 2.5f, M_INT_FLAT, gold);
                            rb(f0, q.r0, f1, q.r1, 2.5f, 2.56f, M_INT_FLAT, rgb(250, 246, 236), true);
                            rb(f0 + 0.3f, q.r0 + 0.3f, f1 - 0.3f, q.r1 - 0.3f, 2.6f, 2.66f, M_INT_LIGHT, WHITE, true);
                        } else rb(f0 - 0.05f, q.r1, f1 + 0.05f, q.r1 + 0.07f, 0, 1.15f, M_INT_WOOD, WHITE);
                        if (cls > 0) sgF(n % 2 ? IT_ART0 : IT_ART1, F, X((q.f0 + q.f1) * 0.5f), y + (cls == 2 ? 2.25f : 1.75f), r0 + q.r1 + (cls == 2 ? 0.09f : 0.05f), 0, -1, cls == 2 ? 0.9f : 1.1f, cls == 2 ? 0.5f : 0.82f);
                        break; }
                    case 1: if (cls == 0 && i == 4) break;      // эконом: одна тумбочка
                            rb(q.f0, q.r0, q.f1, q.r1, 0, q.h, M_INT_WOOD, WHITE); rb(q.f0 + 0.12f, q.r0 + 0.12f, q.f1 - 0.12f, q.r1 - 0.12f, q.h + 0.16f, q.h + 0.36f, M_INT_LIGHT, WHITE, true);
                            rb(q.f0 + 0.19f, q.r0 + 0.19f, q.f1 - 0.19f, q.r1 - 0.19f, q.h, q.h + 0.16f, M_INT_FLAT, rgb(190, 160, 100)); break;
                    case 2: rb(q.f0, q.r0, q.f1, q.r1, q.h - 0.05f, q.h, M_INT_WOOD, WHITE, true);
                            for (float lf : {q.f0 + 0.05f, q.f1 - 0.05f}) rb(lf - 0.03f, q.r0 + 0.03f, lf + 0.03f, q.r1 - 0.03f, 0, q.h - 0.05f, M_INT_WOOD, WHITE); break;
                    case 3: rb(q.f0, q.r0, q.f1, q.r1, 0, q.h, M_INT_WOOD, WHITE); break;
                    case 4: if (cls == 0) break;                // эконом: без кресла
                            rb(q.f0, q.r0, q.f1, q.r1, 0, 0.42f, M_INT_FLAT, cls == 2 ? wine : sofa); rb(q.f0, q.r0, q.f1, q.r0 + 0.16f, 0.42f, q.h, M_INT_FLAT, rgb(50, 98, 128)); break;
                    case 5:
                        rb(q.f0, q.r0, q.f1, q.r1, 0, HT_CLEAR - 0.01f, M_INT_FLAT, part);
                        sgF(IT_DOOR, F, X(1.1f), y + 1.03f, r0 + q.r0 - 0.03f, 0, -1, 0.9f, 2.06f);
                        break;
                    case 6: if (cls == 0) rb(q.f0 + 0.25f, q.r0, q.f1 - 0.25f, q.r1 + 0.02f, 1.2f, q.h - 0.1f, M_INT_FLAT, rgb(24, 26, 32));
                            else if (cls == 2) { rb(q.f0 - 0.4f, q.r0, q.f1 + 0.4f, q.r1 + 0.02f, 1.05f, q.h + 0.25f, M_INT_FLAT, rgb(24, 26, 32)); rb(q.f0 - 0.5f, q.r0, q.f1 + 0.5f, q.r1 + 0.012f, 0.95f, q.h + 0.35f, M_INT_FLAT, gold); }
                            else rb(q.f0, q.r0, q.f1, q.r1 + 0.02f, 1.15f, q.h, M_INT_FLAT, rgb(24, 26, 32));
                            break;
                    case 7: rb(q.f0, q.r0, q.f1, q.r1, q.h - 0.05f, q.h, M_INT_WOOD, WHITE, true); rb(q.f0 + 0.03f, q.r1 - 0.05f, q.f1 - 0.03f, q.r1, q.h, 0.92f, M_INT_WOOD, WHITE);
                            for (float a : {q.f0 + 0.04f, q.f1 - 0.04f}) for (float bb : {q.r0 + 0.04f, q.r1 - 0.04f}) rb(a - 0.02f, bb - 0.02f, a + 0.02f, bb + 0.02f, 0, q.h - 0.05f, M_INT_WOOD, WHITE); break;
                    }
                }
                // коврик у кровати; на балконе номеров с видом на море - столик и два стула
                if (cls > 0) { mb.set(L_3D, M_INT_FLAT, cls == 2 ? wine : n % 2 ? rgb(196, 170, 120) : rgb(120, 150, 170)); float f0 = X(cls == 2 ? 2.6f : 5.3f), f1 = X(6.3f), ra = cls == 2 ? 0.9f : 2.4f;
                  mb.quad(F.at(f0, y + 0.03f, r0 + ra), F.at(f1, y + 0.03f, r0 + ra), F.at(f1, y + 0.03f, r0 + 5.3f), F.at(f0, y + 0.03f, r0 + 5.3f), {0, 0}, {1, 0}, {1, 1}, {0, 1}, UP);
                  if (cls == 2) { mb.set(L_3D, M_INT_FLAT, gold); float e = 0.12f;       // золотая кайма ковра
                      mb.quad(F.at(f0 - s * e, y + 0.025f, r0 + ra - e), F.at(f1 + s * e, y + 0.025f, r0 + ra - e), F.at(f1 + s * e, y + 0.025f, r0 + 5.3f + e), F.at(f0 - s * e, y + 0.025f, r0 + 5.3f + e), {0, 0}, {1, 0}, {1, 1}, {0, 1}, UP); } }
                if (cls == 2) {                 // президентский: люстра, бар у стены, ваза, джакузи на балконе
                    for (float a : {-0.35f, 0.0f, 0.35f}) for (float bb : {-0.35f, 0.0f, 0.35f}) if (a == 0 || bb == 0) lamp(F, X(4.3f) + a, r0 + 2.2f + bb, yc - 0.25f, 0.12f);
                    mb.set(L_3D, M_INT_FLAT, gold); mb.beam(F.at(X(4.3f), yc - 0.29f, r0 + 2.2f), F.at(X(4.3f), yc, r0 + 2.2f), 0.04f, 0.04f);
                    rb(2.4f, 0.08f, 3.3f, 0.5f, 0, 1.05f, M_INT_WOOD, WHITE); rb(2.4f, 0.08f, 3.3f, 0.5f, 1.05f, 1.1f, M_INT_MARBLE, WHITE, true);
                    for (int k = 0; k < 4; k++) rb(2.5f + k * 0.2f, 0.2f, 2.58f + k * 0.2f, 0.28f, 1.1f, 1.38f, M_INT_FLAT, k % 2 ? rgb(60, 120, 60) : rgb(170, 100, 40));
                    mb.set(L_3D, M_INT_FLAT, rgb(250, 250, 250)); mb.cyl(F, hd + 0.66f, r0 + 1.75f, y, y + 0.62f, 0.62f, 0.62f, 14, 1.0f, false);
                    mb.set(L_3D, M_ISLAND, WHITE);
                    for (int k = 0; k < 14; k++) { float a0 = k * 0.4488f, a1 = a0 + 0.4488f; float uc = (IT_POOL.u0 + IT_POOL.u1) * 0.5f, vc = (IT_POOL.v0 + IT_POOL.v1) * 0.5f;
                        mb.tri(F.at(hd + 0.66f, y + 0.56f, r0 + 1.75f), F.at(hd + 0.66f + std::cos(a0) * 0.56f, y + 0.56f, r0 + 1.75f + std::sin(a0) * 0.56f), F.at(hd + 0.66f + std::cos(a1) * 0.56f, y + 0.56f, r0 + 1.75f + std::sin(a1) * 0.56f), {uc, vc}, {uc + 0.01f, vc}, {uc, vc + 0.01f}, UP); }
                } else if (sd > 0 && fl % 2 == n % 2) cafeTable(F, hd + 0.62f, r0 + 1.9f, y - 0.01f, false, white, false);
            }
        }
        // ---- крыша и фасад
        hip(F, -hd - 0.9f, -hw - 0.9f, HT_BALC + 0.6f, hw + 0.9f, top + 0.05f, 2.6f);
        flatF(F, L_3D, M_ISL_WALL, cream, -hd - 0.9f, -hw - 0.9f, HT_BALC + 0.6f, hw + 0.9f, top + 0.05f, 3.0f, false);
        flatF(F, L_3D, M_INT_FLAT, rgb(252, 250, 244), -IN, -hw + 0.3f, IN, hw - 0.3f, top + 0.05f - 0.3f + 0.01f, 2.0f, false);
        bxF(F, -hd - 0.06f, -hw - 0.06f, -hd, hw + 0.06f, 0, 0.5f, M_ISL_WALL, plinthC, 2.0f);
        // вход со стороны аллеи: козырёк на колоннах, вывеска; большая вывеска над морским фасадом
        bxF(F, -hd - 4.0f, -4.5f, -hd, 4.5f, 3.6f, 3.9f, M_ISL_WALL, stucco, 3.0f, true);
        for (float r : {-4.0f, 4.0f}) { mb.set(L_3D, M_ISL_WALL, stucco); mb.cyl(F, -hd - 3.6f, r, 0, 3.6f, 0.26f, 0.22f, 10, 2.0f, false); }
        bxF(F, -hd - 4.06f, -4.0f, -hd - 3.94f, 4.0f, 3.9f, 5.3f, M_ISL_WALL, cream, 2.0f);
        sgF(IT_HOTEL, F, -hd - 4.07f, 4.6f, 0, -1, 0, 7.4f, 1.4f);
        flatF(F, L_FOOT, M_PAVING, rgb(240, 228, 208), -hd - 5.0f, -6.0f, -hd, 6.0f, 0, 2.0f);
        for (float r : {-2.4f, 2.4f}) tub(F, -hd - 0.6f, r, 0, 0.4f, 0);
        bxF(F, hd - 0.1f, -9.0f, hd + 0.1f, 9.0f, top + 0.6f, top + 3.9f, M_ISL_WALL, cream, 3.0f);
        sgF(IT_HOTEL, F, hd + 0.11f, top + 2.25f, 0, 1, 0, 17.6f, 3.3f);
        // сад отеля: плитка, бассейн, лежаки
        flatF(F, L_FOOT, M_PAVING, rgb(240, 228, 208), hd, -hw + 4.0f, hd + 13.0f, hw - 4.0f, 0, 2.0f);
        pool(F, hd + 5.0f, -9.0f, hd + 11.0f, 9.0f);
        for (int j = 0; j < 8; j++) { Vector3 q = F.at(hd + 3.2f, 0, -10.5f + j * 3.0f); lounger(q.x - IX, q.z - IZ, L.hotelAng + 3.14159f, j % 2 ? rgb(250, 250, 246) : rgb(60, 150, 180)); }
        for (int j = 0; j < 4; j++) { Vector3 q = F.at(hd + 2.4f, 0, -9.0f + j * 6.0f); parasol(q.x - IX, q.z - IZ, 2); }
    }

    // ---------------------------------------------------------------- три магазина: черепичный свес, цветной пояс, пилястры, фонари
    for (int i = 0; i < NSHOP; i++) {
        const ShopDef& sd = SHOPS[i];
        Frame F(IX + (sd.u0 + sd.u1) * 0.5f, IZ + (sd.v0 + sd.v1) * 0.5f, 0);
        const float e = (sd.u1 - sd.u0) * 0.5f + 0.42f, g = (sd.v1 - sd.v0) * 0.5f + 0.42f, H = sd.ceil;
        const Color tc = TINT[i == 0 ? 3 : i == 1 ? 2 : 1];
        fringe(F, e, g, H + 0.55f, H + 1.16f, 1.0f);
        for (int side = 0; side < 4; side++) {
            const float dist = side < 2 ? e - 0.12f : g - 0.12f, half = side < 2 ? g - 0.12f : e - 0.12f;
            fbox(F, side, dist, -half, half, 0, 0.05f, H + 0.02f, H + 0.5f, M_ISL_WALL, tc);
            fbox(F, side, dist, -half, half, 0, 0.09f, H - 0.06f, H + 0.04f, M_ISL_WALL, white);
            const bool front = (sd.door == 0 && side == 0) || (sd.door == 1 && side == 1);
            if (!front) {            // глухие стены: пилястры и цоколь
                int np = std::max(2, (int)std::lround(2 * half / 5.0f));
                for (int k = 0; k <= np; k++) { float sp = -half + 0.3f + (2 * half - 0.6f) * k / np; fbox(F, side, dist, sp - 0.28f, sp + 0.28f, 0, 0.1f, 0, H, M_ISL_WALL, tc); }
                fbox(F, side, dist, -half, half, 0, 0.07f, 0, 0.5f, M_ISL_WALL, plinthC);
            }
        }
    }
