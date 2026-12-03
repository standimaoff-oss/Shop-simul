// ShopSim, шаг 5.14: здания экстренных служб «как на фото» - три разных постройки с настоящими стенами, проёмами,
// крыльцом, воротами, вышкой и КПП. Включается в worldgen.cpp (использует его помощники glow, mul, rgb).
// Местные координаты участка: f - вглубь от края дороги, r - вправо, если смотреть с улицы на здание.
// Стена задаётся своей системой W: W.f - наружу, W.r - вдоль стены слева направо для зрителя снаружи.

struct SUV { float u0, v0, u1, v1; };
static SUV svcUV(float x, float y, float w, float h) { return {(x + 1.5f) / 1024.0f, (y + 1.5f) / 1024.0f, (x + w - 1.5f) / 1024.0f, (y + h - 1.5f) / 1024.0f}; }

enum { SO_WIN = 0, SO_WIN_BARS, SO_DOOR, SO_DOOR2, SO_GATE, SO_GATE_FIRE, SO_GATE_OPEN, SO_SLIT };
struct SOpn { float s, w, y, h; int type; Color c; };

static Frame svcWallFrame(const Frame& F, float f0, float r0, float nf, float nr) {
    Frame W; W.o = F.at(f0, 0, r0); W.f = F.dir(nf, 0, nr); W.r = F.dir(nr, 0, -nf); W.s = 1;
    return W;
}
// прямоугольный корпус: стороны 0 - фасад (к улице), 1 - правая, 2 - задняя, 3 - левая
struct SBlk {
    Frame F; float d0, d1, r0, r1;
    Frame face(int k) const {
        switch (k) {
        case 0: return svcWallFrame(F, d0, r0, -1, 0);
        case 1: return svcWallFrame(F, d0, r1, 0, 1);
        case 2: return svcWallFrame(F, d1, r1, 1, 0);
        default: return svcWallFrame(F, d1, r0, 0, -1);
        }
    }
    float len(int k) const { return (k % 2 == 0) ? r1 - r0 : d1 - d0; }
};

static void svcQuad(MeshBuilder& mb, const Frame& W, float out, float s0, float y0, float s1, float y1, Vector2 t00, Vector2 t11) {
    mb.quad(W.at(out, y0, s0), W.at(out, y0, s1), W.at(out, y1, s1), W.at(out, y1, s0), {t00.x, t00.y}, {t11.x, t00.y}, {t11.x, t11.y}, {t00.x, t11.y}, W.f);
}
// табличка из атласа служб (центр sc, yc)
static void svcPlate(MeshBuilder& mb, const Frame& W, float sc, float yc, float w, float h, SUV uv, float out = 0.05f, bool backing = true) {
    if (backing) {
        mb.set(L_3D, M_WHITE, rgb(52, 54, 58));
        mb.box(W, 0, yc - h / 2 - 0.03f, sc - w / 2 - 0.03f, out - 0.005f, yc + h / 2 + 0.03f, sc + w / 2 + 0.03f, 1.0f, true);
    }
    mb.set(L_3D, M_SVC);
    svcQuad(mb, W, out, sc - w / 2, yc - h / 2, sc + w / 2, yc + h / 2, {uv.u0, uv.v1}, {uv.u1, uv.v0});
}

static void svcOpening(MeshBuilder& mb, const Frame& W, const SOpn& o, int mat, Color col, Color trim, uint32_t seed) {
    const float s0 = o.s, s1 = o.s + o.w, ya = o.y, yb = o.y + o.h;
    const bool gate = o.type == SO_GATE || o.type == SO_GATE_FIRE || o.type == SO_GATE_OPEN;
    const float rev = gate ? 0.24f : 0.15f;
    const float k = 1.0f / 1.6f;
    mb.set(L_3D, mat, mul(col, 0.78f));                                     // откосы проёма
    mb.quad(W.at(0, ya, s0), W.at(-rev, ya, s0), W.at(-rev, yb, s0), W.at(0, yb, s0), {0, -ya * k}, {rev * k, -ya * k}, {rev * k, -yb * k}, {0, -yb * k}, W.r);
    mb.quad(W.at(0, ya, s1), W.at(-rev, ya, s1), W.at(-rev, yb, s1), W.at(0, yb, s1), {0, -ya * k}, {rev * k, -ya * k}, {rev * k, -yb * k}, {0, -yb * k}, Vector3Negate(W.r));
    mb.quad(W.at(0, yb, s0), W.at(0, yb, s1), W.at(-rev, yb, s1), W.at(-rev, yb, s0), {s0 * k, 0}, {s1 * k, 0}, {s1 * k, rev * k}, {s0 * k, rev * k}, {0, -1, 0});
    if (o.type == SO_WIN || o.type == SO_WIN_BARS) {
        static const int cells[10][2] = {{0, 0}, {3, 0}, {0, 1}, {3, 1}, {0, 2}, {1, 2}, {3, 2}, {0, 3}, {1, 3}, {3, 3}};
        uint32_t h = seed * 2654435761u; h ^= h >> 15;
        const int* c = cells[h % 10];
        float u0 = (c[0] + 0.5f - 0.7f / 3.2f) / 4.0f, u1 = (c[0] + 0.5f + 0.7f / 3.2f) / 4.0f;
        float v0 = (c[1] + 0.66f / 3.0f) / 4.0f, v1 = (c[1] + 2.08f / 3.0f) / 4.0f;
        mb.set(L_3D, M_FAC_BRICK_WHITE, WHITE);
        svcQuad(mb, W, -rev, s0, ya, s1, yb, {u0, v1}, {u1, v0});
        mb.set(L_3D, M_METAL_GRAY, rgb(214, 216, 220));                     // отлив
        mb.box(W, -rev, ya - 0.035f, s0 - 0.05f, 0.08f, ya, s1 + 0.05f, 1.0f, true);
        mb.set(L_3D, M_PLASTER, trim);                                      // перемычка
        mb.box(W, 0, yb, s0 - 0.14f, 0.03f, yb + 0.2f, s1 + 0.14f, 2.0f, true);
        if (o.type == SO_WIN_BARS) {                                        // решётка
            mb.set(L_3D, M_FENCE_BARS, rgb(120, 120, 126));
            svcQuad(mb, W, 0.05f, s0 - 0.04f, ya - 0.02f, s1 + 0.04f, yb + 0.04f, {0, 1}, {1, 0});
        }
    } else if (o.type == SO_DOOR || o.type == SO_DOOR2) {
        mb.set(L_3D, M_DOOR, o.c);
        if (o.type == SO_DOOR) svcQuad(mb, W, -rev, s0, ya, s1, yb, {0, 1}, {1, 0});
        else {
            float sm = (s0 + s1) * 0.5f;
            svcQuad(mb, W, -rev, s0, ya, sm, yb, {1, 1}, {0, 0});
            svcQuad(mb, W, -rev, sm, ya, s1, yb, {0, 1}, {1, 0});
        }
        mb.set(L_3D, M_METAL_GRAY, rgb(120, 124, 130));                     // порог и обрамление
        mb.box(W, -rev, ya, s0, 0.02f, ya + 0.03f, s1, 1.0f);
        mb.set(L_3D, M_WHITE, mul(trim, 0.9f));
        mb.box(W, 0, yb, s0 - 0.1f, 0.03f, yb + 0.14f, s1 + 0.1f, 1.0f, true);
    } else if (o.type == SO_SLIT) {
        mb.set(L_3D, M_WHITE, rgb(52, 66, 84));
        svcQuad(mb, W, -rev, s0, ya, s1, yb, {0, 0}, {1, 1});
        mb.set(L_3D, M_WHITE, rgb(226, 226, 222));
        mb.box(W, -rev, (ya + yb) * 0.5f - 0.02f, s0, -rev + 0.03f, (ya + yb) * 0.5f + 0.02f, s1);
        mb.box(W, -rev, ya, (s0 + s1) * 0.5f - 0.02f, -rev + 0.03f, yb, (s0 + s1) * 0.5f + 0.02f);
        mb.set(L_3D, M_CONCRETE, trim);
        mb.box(W, 0, ya - 0.06f, s0 - 0.05f, 0.05f, ya, s1 + 0.05f, 2.0f, true);
    } else if (o.type == SO_GATE_OPEN) {
        // открытый бокс: пол, стены, потолок и свёрнутое полотно под перемычкой
        const float dp = 6.2f;
        mb.set(L_3D, M_CONCRETE, rgb(150, 148, 142));
        mb.quad(W.at(0, 0.01f, s0), W.at(0, 0.01f, s1), W.at(-dp, 0.01f, s1), W.at(-dp, 0.01f, s0), {0, 0}, {o.w / 3, 0}, {o.w / 3, dp / 3}, {0, dp / 3}, {0, 1, 0});
        mb.set(L_3D, M_PLASTER, rgb(168, 170, 166));
        mb.quad(W.at(-rev, 0, s0), W.at(-dp, 0, s0), W.at(-dp, yb, s0), W.at(-rev, yb, s0), {0, 0}, {dp / 3, 0}, {dp / 3, -yb / 3}, {0, -yb / 3}, W.r);
        mb.quad(W.at(-rev, 0, s1), W.at(-dp, 0, s1), W.at(-dp, yb, s1), W.at(-rev, yb, s1), {0, 0}, {dp / 3, 0}, {dp / 3, -yb / 3}, {0, -yb / 3}, Vector3Negate(W.r));
        svcQuad(mb, W, -dp, s0, 0, s1, yb, {0, 0}, {o.w / 3, -yb / 3});
        mb.set(L_3D, M_PLASTER, rgb(120, 122, 120));
        mb.quad(W.at(-rev, yb, s0), W.at(-rev, yb, s1), W.at(-dp, yb, s1), W.at(-dp, yb, s0), {0, 0}, {1, 0}, {1, 1}, {0, 1}, {0, -1, 0});
        mb.set(L_3D, M_WHITE, rgb(60, 110, 70));                           // панель по низу стен, стеллаж и бочка
        mb.box(W, -dp + 0.02f, 0, s0 + 0.02f, -dp + 0.05f, 1.4f, s1 - 0.02f);
        mb.set(L_3D, M_METAL_GRAY, rgb(150, 154, 160));
        mb.box(W, -dp + 0.1f, 0, s0 + 0.25f, -dp + 0.6f, 1.9f, s0 + 1.7f, 1.0f);
        mb.set(L_3D, M_WHITE, rgb(190, 60, 44));
        mb.box(W, -dp + 0.14f, 1.2f, s0 + 0.35f, -dp + 0.56f, 1.5f, s0 + 0.8f);
        mb.set(L_3D, M_WHITE, rgb(48, 84, 150));
        mb.cyl(W, -dp + 0.6f, s1 - 0.6f, 0, 0.9f, 0.3f, 0.3f, 8, 1.0f, true);
        mb.set(L_3D, M_SHUTTER, o.c);
        mb.box(W, -rev - 0.3f, yb - 0.42f, s0, -rev, yb, s1, 1.6f, true);
        mb.set(L_3D, M_EMISSIVE, rgb(244, 240, 220));                      // светильник в боксе
        mb.box(W, -dp * 0.5f - 0.6f, yb - 0.1f, (s0 + s1) * 0.5f - 0.08f, -dp * 0.5f + 0.6f, yb - 0.04f, (s0 + s1) * 0.5f + 0.08f, 1.0f, true);
    } else {
        // секционные ворота
        const bool fire = o.type == SO_GATE_FIRE;
        mb.set(L_3D, fire ? M_PROFNASTIL : M_SHUTTER, o.c);
        svcQuad(mb, W, -rev, s0, ya, s1, yb, {0, 0}, {o.w / 1.6f, -o.h / 1.6f});
        const float g0 = ya + (fire ? 1.55f : 1.7f), g1 = ya + (fire ? 2.75f : 2.15f);
        mb.set(L_3D, M_WHITE, rgb(70, 92, 112));                           // остекление
        svcQuad(mb, W, -rev + 0.012f, s0 + 0.25f, g0, s1 - 0.25f, g1, {0, 0}, {1, 1});
        mb.set(L_3D, M_WHITE, fire ? rgb(238, 236, 228) : rgb(56, 60, 66));
        const int n = fire ? 4 : 5;
        for (int j = 0; j <= n; j++) {
            float s = s0 + 0.25f + (o.w - 0.5f) * j / n;
            mb.box(W, -rev, g0 - 0.04f, s - 0.035f, -rev + 0.03f, g1 + 0.04f, s + 0.035f);
        }
        mb.box(W, -rev, g0 - 0.06f, s0 + 0.2f, -rev + 0.03f, g0, s1 - 0.2f);
        mb.box(W, -rev, g1, s0 + 0.2f, -rev + 0.03f, g1 + 0.06f, s1 - 0.2f);
        if (fire) {                                                         // створки и белая полоса
            mb.box(W, -rev, (g0 + g1) * 0.5f - 0.025f, s0 + 0.25f, -rev + 0.03f, (g0 + g1) * 0.5f + 0.025f, s1 - 0.25f);
            mb.box(W, -rev, ya + 0.75f, s0, -rev + 0.02f, ya + 0.95f, s1);
            mb.set(L_3D, M_WHITE, rgb(60, 20, 18));
            for (int j = 1; j < 4; j++) { float s = s0 + o.w * j / 4; mb.box(W, -rev, ya, s - 0.02f, -rev + 0.025f, yb, s + 0.02f); }
        }
        mb.set(L_3D, M_WHITE, fire ? rgb(240, 238, 230) : rgb(70, 74, 80)); // рама
        mb.box(W, -0.02f, ya, s0 - 0.12f, 0.04f, yb, s0, 1.0f);
        mb.box(W, -0.02f, ya, s1, 0.04f, yb, s1 + 0.12f, 1.0f);
        mb.box(W, -0.02f, yb, s0 - 0.12f, 0.04f, yb + 0.14f, s1 + 0.12f, 1.0f, true);
        mb.set(L_3D, M_WHITE, rgb(236, 190, 40));                           // жёлто-чёрные отбойники у пола
        mb.box(W, 0.0f, 0, s0 - 0.18f, 0.16f, 0.7f, s0 - 0.02f, 1.0f);
        mb.box(W, 0.0f, 0, s1 + 0.02f, 0.16f, 0.7f, s1 + 0.18f, 1.0f);
        mb.set(L_3D, M_WHITE, rgb(30, 30, 32));
        mb.box(W, -0.005f, 0.22f, s0 - 0.185f, 0.165f, 0.42f, s0 - 0.015f, 1.0f);
        mb.box(W, -0.005f, 0.22f, s1 + 0.015f, 0.165f, 0.42f, s1 + 0.185f, 1.0f);
    }
}

static void svcWall(MeshBuilder& mb, const Frame& W, float len, float y0, float y1, std::vector<SOpn> ops, int mat, Color col, Color trim, uint32_t seed, float uvS = 1.6f) {
    std::sort(ops.begin(), ops.end(), [](const SOpn& a, const SOpn& b) { return a.s < b.s; });
    auto piece = [&](float s0, float s1, float ya, float yb) {
        if (s1 - s0 < 1e-3f || yb - ya < 1e-3f) return;
        mb.quad(W.at(0, ya, s0), W.at(0, ya, s1), W.at(0, yb, s1), W.at(0, yb, s0),
                {s0 / uvS, -ya / uvS}, {s1 / uvS, -ya / uvS}, {s1 / uvS, -yb / uvS}, {s0 / uvS, -yb / uvS}, W.f);
    };
    mb.set(L_3D, mat, col);
    float cur = 0;
    for (const SOpn& o : ops) {
        piece(cur, o.s, y0, y1); piece(o.s, o.s + o.w, y0, o.y); piece(o.s, o.s + o.w, o.y + o.h, y1);
        cur = o.s + o.w;
    }
    piece(cur, len, y0, y1);
    for (const SOpn& o : ops) { svcOpening(mb, W, o, mat, col, trim, seed); seed += 7; }
}

// плоская кровля с парапетом и металлическим фартуком
static void svcRoof(MeshBuilder& mb, const SBlk& B, float yRoof, float yTop, Color capC) {
    mb.set(L_3D, M_ROOF, rgb(214, 214, 214));
    mb.quad(B.F.at(B.d0, yRoof, B.r0), B.F.at(B.d1, yRoof, B.r0), B.F.at(B.d1, yRoof, B.r1), B.F.at(B.d0, yRoof, B.r1),
            {B.d0 / 6, B.r0 / 6}, {B.d1 / 6, B.r0 / 6}, {B.d1 / 6, B.r1 / 6}, {B.d0 / 6, B.r1 / 6}, {0, 1, 0});
    for (int k = 0; k < 4; k++) {
        Frame W = B.face(k); float L = B.len(k);
        mb.set(L_3D, M_CONCRETE, rgb(170, 168, 162));
        mb.quad(W.at(-0.26f, yRoof, 0), W.at(-0.26f, yRoof, L), W.at(-0.26f, yTop, L), W.at(-0.26f, yTop, 0), {0, 0}, {L / 3, 0}, {L / 3, 0.2f}, {0, 0.2f}, Vector3Negate(W.f));
        mb.set(L_3D, M_METAL_GRAY, capC);
        mb.box(W, -0.3f, yTop, -0.04f, 0.06f, yTop + 0.05f, L + 0.04f, 2.0f, true);
    }
}
static void svcBand(MeshBuilder& mb, const SBlk& B, int sides, float y0, float y1, int mat, Color c, float out = 0.04f) {
    mb.set(L_3D, mat, c);
    for (int k = 0; k < 4; k++) if (sides & (1 << k)) { Frame W = B.face(k); mb.box(W, -0.01f, y0, -out, out, y1, B.len(k) + out, 2.5f, true); }
}
static void svcPipe(MeshBuilder& mb, const Frame& W, float s, float y0, float y1, Color c) {
    mb.set(L_3D, M_METAL_GRAY, c);
    mb.cyl(W, 0.09f, s, y0 + 0.3f, y1, 0.055f, 0.055f, 6, 1.0f, false);
    mb.box(W, 0.02f, y1 - 0.02f, s - 0.1f, 0.2f, y1 + 0.16f, s + 0.1f, 1.0f, true);       // воронка
    mb.beam(W.at(0.09f, y0 + 0.3f, s), W.at(0.3f, y0 + 0.1f, s), 0.1f, 0.1f);             // отмёт
}
static void svcAC(MeshBuilder& mb, const Frame& W, float s, float y) {
    mb.set(L_3D, M_WHITE, rgb(226, 226, 220));
    mb.box(W, 0.03f, y, s, 0.33f, y + 0.55f, s + 0.8f, 1.0f, true);
    mb.set(L_3D, M_WHITE, rgb(70, 74, 78));
    mb.box(W, 0.33f, y + 0.07f, s + 0.08f, 0.34f, y + 0.48f, s + 0.5f, 1.0f);
    mb.set(L_3D, M_METAL_GRAY, rgb(120, 122, 126));
    mb.box(W, 0, y - 0.05f, s + 0.1f, 0.3f, y, s + 0.14f); mb.box(W, 0, y - 0.05f, s + 0.66f, 0.3f, y, s + 0.7f);
}
static void svcCamera(MeshBuilder& mb, const Frame& W, float s, float y) {
    mb.set(L_3D, M_WHITE, rgb(232, 232, 228));
    mb.box(W, 0, y, s - 0.03f, 0.22f, y + 0.05f, s + 0.03f, 1.0f, true);
    mb.box(W, 0.14f, y - 0.14f, s - 0.06f, 0.42f, y - 0.01f, s + 0.06f, 1.0f, true);
    mb.set(L_3D, M_WHITE, rgb(20, 20, 24));
    mb.box(W, 0.42f, y - 0.12f, s - 0.04f, 0.43f, y - 0.03f, s + 0.04f, 1.0f);
}
static void svcLamp(MeshBuilder& mb, const Frame& W, float s, float y, float reach, Color c) {
    mb.set(L_3D, M_METAL_GRAY, rgb(90, 94, 100));
    mb.box(W, 0, y, s - 0.05f, 0.45f, y + 0.06f, s + 0.05f, 1.0f, true);
    mb.set(L_3D, M_EMISSIVE, c);
    mb.box(W, 0.2f, y - 0.07f, s - 0.16f, 0.5f, y, s + 0.16f, 1.0f, true);
    glow(mb, W.at(reach * 0.45f, 0, s), reach, W.at(0.35f, y - 0.04f, s), 0.8f, c);
}
// крыльцо: площадка, ступени, перила, козырёк на стойках; ramp: +1 пандус вправо, -1 влево
static void svcPorch(MeshBuilder& mb, const Frame& W, float sc, float wid, float dep, float h, float canopyY, Color canopy, int ramp, Color rail) {
    const float s0 = sc - wid / 2, s1 = sc + wid / 2;
    mb.set(L_3D, M_CONCRETE, rgb(196, 194, 188));
    mb.box(W, 0, 0, s0, dep, h, s1, 2.0f);
    int n = std::max(1, (int)std::lround(h / 0.17f));
    for (int i = 1; i < n; i++) mb.box(W, dep + (i - 1) * 0.3f, 0, s0 + 0.1f, dep + i * 0.3f, h - i * h / n, s1 - 0.1f, 2.0f);
    if (ramp) {
        float L = h * 7.0f, a = ramp > 0 ? s1 : s0, b = a + ramp * L;
        mb.set(L_3D, M_CONCRETE, rgb(180, 178, 172));
        mb.quad(W.at(0.1f, h, a), W.at(1.3f, h, a), W.at(1.3f, 0, b), W.at(0.1f, 0, b), {0, 0}, {0.6f, 0}, {0.6f, L / 2}, {0, L / 2}, {0, 1, 0});
        mb.tri(W.at(1.3f, 0, a), W.at(1.3f, h, a), W.at(1.3f, 0, b), {0, 0}, {0, 0.3f}, {L / 2, 0}, W.f);
        mb.set(L_3D, M_METAL_GRAY, rail);
        for (int j = 0; j <= 3; j++) {
            float t = j / 3.0f, s = a + (b - a) * t, y = h * (1 - t);
            mb.beam(W.at(1.3f, y, s), W.at(1.3f, y + 0.9f, s), 0.045f, 0.045f);
        }
        mb.beam(W.at(1.3f, h + 0.9f, a), W.at(1.3f, 0.9f, b), 0.045f, 0.045f);
        mb.beam(W.at(1.3f, h + 0.5f, a), W.at(1.3f, 0.5f, b), 0.03f, 0.03f);
    }
    mb.set(L_3D, M_METAL_GRAY, rail);                                       // перила по бокам площадки и вдоль ступеней
    for (int sg = -1; sg <= 1; sg += 2) {
        float s = sg < 0 ? s0 + 0.06f : s1 - 0.06f;
        if (ramp == sg) continue;
        float endOut = dep + (n - 1) * 0.3f;
        mb.beam(W.at(0.1f, h, s), W.at(0.1f, h + 0.9f, s), 0.045f, 0.045f);
        mb.beam(W.at(dep - 0.06f, h, s), W.at(dep - 0.06f, h + 0.9f, s), 0.045f, 0.045f);
        mb.beam(W.at(endOut, 0.1f, s), W.at(endOut, 1.0f, s), 0.045f, 0.045f);
        mb.beam(W.at(0.1f, h + 0.9f, s), W.at(dep - 0.06f, h + 0.9f, s), 0.05f, 0.05f);
        mb.beam(W.at(dep - 0.06f, h + 0.9f, s), W.at(endOut, 1.0f, s), 0.05f, 0.05f);
        mb.beam(W.at(0.1f, h + 0.45f, s), W.at(dep - 0.06f, h + 0.45f, s), 0.03f, 0.03f);
    }
    if (canopyY > 0) {
        mb.set(L_3D, M_METAL_GRAY, mul(rail, 0.9f));
        mb.cyl(W, dep - 0.12f, s0 + 0.1f, h, canopyY, 0.05f, 0.05f, 6, 1.0f, false);
        mb.cyl(W, dep - 0.12f, s1 - 0.1f, h, canopyY, 0.05f, 0.05f, 6, 1.0f, false);
        mb.set(L_3D, M_WHITE, canopy);
        mb.box(W, 0, canopyY, s0 - 0.25f, dep + 0.45f, canopyY + 0.16f, s1 + 0.25f, 1.0f, true);
        mb.set(L_3D, M_WHITE, mul(canopy, 0.75f));
        mb.box(W, dep + 0.45f, canopyY - 0.1f, s0 - 0.27f, dep + 0.49f, canopyY + 0.2f, s1 + 0.27f, 1.0f, true);
        mb.set(L_3D, M_EMISSIVE, rgb(255, 244, 214));
        mb.box(W, dep * 0.5f - 0.15f, canopyY - 0.05f, sc - 0.15f, dep * 0.5f + 0.15f, canopyY, sc + 0.15f, 1.0f, true);
        glow(mb, W.at(dep + 0.6f, 0, sc), 5.5f, W.at(dep * 0.5f, canopyY - 0.03f, sc), 0.6f, rgb(255, 232, 190));
    }
}
// полотнище из атласа, видно с двух сторон
static void svcFlag(MeshBuilder& mb, Vector3 a, Vector3 b, Vector3 c, Vector3 d, SUV uv, Vector3 n) {
    mb.set(L_3D, M_SVC);
    mb.quad(a, b, c, d, {uv.u0, uv.v1}, {uv.u1, uv.v1}, {uv.u1, uv.v0}, {uv.u0, uv.v0}, n);
    mb.quad(a, b, c, d, {uv.u0, uv.v1}, {uv.u1, uv.v1}, {uv.u1, uv.v0}, {uv.u0, uv.v0}, Vector3Negate(n));
}
static void svcFlagpole(MeshBuilder& mb, const Frame& F, float f, float r, float h, SUV uv) {
    mb.set(L_3D, M_CONCRETE, rgb(190, 188, 182));
    mb.box(F, f - 0.25f, 0, r - 0.25f, f + 0.25f, 0.25f, r + 0.25f, 1.0f);
    mb.set(L_3D, M_METAL_GRAY, rgb(206, 208, 212));
    mb.cyl(F, f, r, 0.25f, h, 0.055f, 0.035f, 6, 1.0f, true);
    svcFlag(mb, F.at(f, h - 1.15f, r + 0.05f), F.at(f, h - 1.15f, r + 1.65f), F.at(f, h - 0.1f, r + 1.65f), F.at(f, h - 0.1f, r + 0.05f), uv, F.dir(-1, 0, 0));
}
// шлагбаум с поднятой стрелой (проезд свободен: служебные машины выезжают без остановки)
static void svcBarrier(MeshBuilder& mb, const Frame& F, float f, float r, float dirR, Color cab) {
    mb.set(L_3D, M_WHITE, cab);
    mb.box(F, f - 0.2f, 0, r - 0.2f, f + 0.2f, 1.05f, r + 0.2f, 1.0f);
    mb.set(L_3D, M_WHITE, rgb(40, 42, 46));
    mb.box(F, f - 0.22f, 1.05f, r - 0.22f, f + 0.22f, 1.1f, r + 0.22f, 1.0f, true);
    const float ang = 80.0f * DEG2RAD, L = 4.4f;
    Vector3 p0 = F.at(f - 0.24f, 0.9f, r), dv = {F.r.x * dirR * std::cos(ang), std::sin(ang), F.r.z * dirR * std::cos(ang)};
    for (int k = 0; k < 9; k++) {
        float t0 = L * k / 9, t1 = L * (k + 1) / 9;
        mb.set(L_3D, M_WHITE, k % 2 ? rgb(240, 240, 236) : rgb(206, 36, 36));
        mb.beam(Vector3Add(p0, Vector3Scale(dv, t0)), Vector3Add(p0, Vector3Scale(dv, t1)), 0.09f, 0.06f);
    }
    mb.set(L_3D, M_WHITE, rgb(60, 62, 66));
    mb.beam(Vector3Subtract(p0, Vector3Scale(dv, 0.7f)), p0, 0.16f, 0.12f);                // противовес
}
// стенд на двух стойках с табличкой из атласа (лицом к -f, то есть к улице)
static void svcStand(MeshBuilder& mb, const Frame& F, float f, float r, float w, float h, float yc, SUV uv, Color post, bool roof) {
    Frame W = svcWallFrame(F, f, r - w / 2, -1, 0);
    mb.set(L_3D, M_METAL_GRAY, post);
    mb.box(W, -0.06f, 0, -0.08f, 0.0f, yc + h / 2 + 0.1f, -0.02f, 1.0f);
    mb.box(W, -0.06f, 0, w + 0.02f, 0.0f, yc + h / 2 + 0.1f, w + 0.08f, 1.0f);
    mb.set(L_3D, M_WHITE, mul(post, 0.8f));
    mb.box(W, -0.05f, yc - h / 2 - 0.03f, -0.02f, -0.01f, yc + h / 2 + 0.03f, w + 0.02f, 1.0f, true);
    mb.set(L_3D, M_SVC);
    svcQuad(mb, W, 0.0f, 0, yc - h / 2, w, yc + h / 2, {uv.u0, uv.v1}, {uv.u1, uv.v0});
    if (roof) {
        mb.set(L_3D, M_METAL_GRAY, rgb(150, 40, 34));
        mb.box(W, -0.3f, yc + h / 2 + 0.1f, -0.2f, 0.3f, yc + h / 2 + 0.15f, w + 0.2f, 1.0f, true);
    }
}

// ------------------------------------------------------------------------------------------------ полиция
static void stationPolice(MeshBuilder& mb, const Frame& F) {
    const Color brick = rgb(206, 206, 202), trim = rgb(214, 212, 206), blue = rgb(36, 78, 168), dark = rgb(60, 64, 72);
    const float PL = 0.7f, FL = 3.1f, TOP = PL + 2 * FL, PAR = TOP + 0.4f;
    SBlk M{F, 12.0f, 21.0f, -12.5f, 3.5f};
    const SOpn wb1{0, 1.4f, PL + 0.9f, 1.42f, SO_WIN_BARS, WHITE}, w2{0, 1.4f, PL + FL + 0.9f, 1.42f, SO_WIN, WHITE};
    auto at = [](SOpn o, float s) { o.s = s; return o; };
    // фасад: по этажам, чтобы окна первого и второго этажей не делили один столбец проёма
    Frame W0 = M.face(0);
    svcWall(mb, W0, 16.0f, 0, PL + FL, {at(wb1, 0.9f), at(wb1, 3.5f), {6.6f, 1.6f, PL, 2.25f, SO_DOOR2, rgb(150, 160, 190)}, at(wb1, 10.4f), at(wb1, 13.3f)}, M_BRICK_WHITE, brick, trim, 11);
    svcWall(mb, W0, 16.0f, PL + FL, PAR, {at(w2, 0.9f), at(w2, 3.5f), at(w2, 6.7f), at(w2, 10.4f), at(w2, 13.3f)}, M_BRICK_WHITE, brick, trim, 23);
    Frame W3 = M.face(3), W2 = M.face(2), W1 = M.face(1);
    svcWall(mb, W3, 9.0f, 0, PL + FL, {at(wb1, 1.4f), at(wb1, 5.8f)}, M_BRICK_WHITE, brick, trim, 31);
    svcWall(mb, W3, 9.0f, PL + FL, PAR, {at(w2, 1.4f), at(w2, 5.8f)}, M_BRICK_WHITE, brick, trim, 37);
    svcWall(mb, W2, 16.0f, 0, PL + FL, {at(wb1, 1.5f), at(wb1, 5.0f), at(wb1, 9.2f), at(wb1, 12.8f)}, M_BRICK_WHITE, brick, trim, 41);
    svcWall(mb, W2, 16.0f, PL + FL, PAR, {at(w2, 1.5f), at(w2, 5.0f), at(w2, 9.2f), at(w2, 12.8f)}, M_BRICK_WHITE, brick, trim, 47);
    svcWall(mb, W1, 9.0f, 0, PAR, {at(w2, 0.4f)}, M_BRICK_WHITE, brick, trim, 53);
    svcRoof(mb, M, TOP, PAR, rgb(120, 126, 134));
    svcBand(mb, M, 15, 0, PL, M_PLASTER, rgb(64, 104, 186), 0.06f);                         // синий цоколь
    svcBand(mb, M, 15, PL + FL - 0.28f, PL + FL + 0.14f, M_WHITE, blue, 0.035f);            // синий пояс
    // гаражное крыло
    SBlk G{F, 13.5f, 21.0f, 3.5f, 12.5f};
    const float GT = 3.9f, GP = 4.2f;
    Frame G0 = G.face(0);
    svcWall(mb, G0, 9.0f, 0, GP, {{0.8f, 3.3f, 0, 3.05f, SO_GATE, rgb(150, 166, 196)}, {4.9f, 3.3f, 0, 3.05f, SO_GATE, rgb(150, 166, 196)}}, M_BRICK_WHITE, brick, trim, 61);
    svcWall(mb, G.face(1), 7.5f, 0, GP, {{2.6f, 1.4f, 1.6f, 1.42f, SO_WIN_BARS, WHITE}}, M_BRICK_WHITE, brick, trim, 67);
    svcWall(mb, G.face(2), 9.0f, 0, GP, {}, M_BRICK_WHITE, brick, trim, 71);
    svcRoof(mb, G, GT, GP, rgb(120, 126, 134));
    svcBand(mb, G, 7, 0, 0.35f, M_PLASTER, rgb(64, 104, 186), 0.05f);
    svcBand(mb, G, 3, 3.42f, 3.7f, M_WHITE, blue, 0.035f);
    // крыльцо, вывеска, таблички
    svcPorch(mb, W0, 7.4f, 3.6f, 2.0f, PL, PL + 2.55f, rgb(40, 80, 170), -1, rgb(70, 96, 150));
    svcPlate(mb, W0, 7.4f, PL + FL - 0.06f + 0.55f, 6.4f, 0.8f, svcUV(0, 0, 1024, 128), 0.09f);
    svcPlate(mb, W0, 9.0f, PL + 1.55f, 0.62f, 0.62f, svcUV(256, 512, 256, 256), 0.04f);
    svcPlate(mb, W0, 5.9f, PL + 1.6f, 0.9f, 0.45f, svcUV(256, 384, 256, 128), 0.04f);
    svcPlate(mb, G0, 4.5f, 3.56f + 0.36f, 1.5f, 0.75f, svcUV(768, 896, 256, 128), 0.05f);
    // флаг на кронштейне у входа
    {
        Vector3 a = W0.at(0.05f, PL + FL + 0.5f, 5.2f), b = W0.at(1.25f, PL + FL + 1.7f, 5.2f);
        mb.set(L_3D, M_METAL_GRAY, rgb(200, 202, 206));
        mb.beam(a, b, 0.04f, 0.04f);
        Vector3 m = Vector3Lerp(a, b, 0.3f);
        SUV uv = svcUV(256, 768, 256, 128);
        svcFlag(mb, {m.x, m.y - 1.05f, m.z}, {b.x, b.y - 1.05f, b.z}, b, m, uv, W0.r);
    }
    svcAC(mb, W0, 2.5f, PL + FL + 0.2f); svcAC(mb, W0, 12.3f, PL + FL + 0.2f); svcAC(mb, W3, 4.2f, PL + FL + 0.2f);
    svcCamera(mb, W0, 0.3f, PL + FL - 0.5f); svcCamera(mb, W0, 15.7f, PL + FL - 0.5f); svcCamera(mb, G0, 8.7f, 3.3f);
    svcPipe(mb, W0, 0.14f, 0, TOP, dark); svcPipe(mb, W2, 0.14f, 0, TOP, dark); svcPipe(mb, G0, 8.86f, 0, GT, dark);
    svcLamp(mb, G0, 2.45f, 3.4f, 7.0f, rgb(225, 236, 255)); svcLamp(mb, G0, 6.55f, 3.4f, 7.0f, rgb(225, 236, 255));
    svcLamp(mb, W0, 13.0f, PL + FL - 0.45f, 7.5f, rgb(225, 236, 255)); svcLamp(mb, W0, 1.9f, PL + FL - 0.45f, 7.5f, rgb(225, 236, 255));
    // мачта связи на крыше с растяжками, вентшахты
    {
        const float mf = 17.5f, mr = -7.0f, H = 6.5f;
        mb.set(L_3D, M_CONCRETE, rgb(170, 168, 162));
        mb.box(F, mf - 0.3f, TOP, mr - 0.3f, mf + 0.3f, TOP + 0.3f, mr + 0.3f, 1.0f);
        mb.set(L_3D, M_METAL_GRAY, rgb(170, 174, 180));
        mb.cyl(F, mf, mr, TOP + 0.3f, TOP + H, 0.05f, 0.03f, 5, 1.0f, true);
        for (int k = 0; k < 3; k++) {
            float y = TOP + H - 0.5f - k * 0.7f, w = 0.9f - k * 0.2f;
            mb.beam(F.at(mf, y, mr - w), F.at(mf, y, mr + w), 0.03f, 0.03f);
            for (int j = -2; j <= 2; j++) if (j) mb.beam(F.at(mf - 0.25f, y, mr + j * w / 2), F.at(mf + 0.25f, y, mr + j * w / 2), 0.02f, 0.02f);
        }
        mb.set(L_3D, M_WHITE, rgb(60, 62, 66));
        const float gx[3] = {-3.6f, 3.2f, 0.0f}, gz[3] = {-2.6f, -2.6f, 4.2f};
        for (int k = 0; k < 3; k++) mb.beam(F.at(mf, TOP + H - 1.2f, mr), F.at(mf + gx[k] * 0.9f, TOP + 0.05f, mr + gz[k]), 0.018f, 0.018f);
        mb.set(L_3D, M_METAL_GRAY, rgb(200, 202, 204));
        for (int k = 0; k < 2; k++) {
            float vf = 15.0f + k * 3.5f, vr = 0.5f - k * 9.0f;
            mb.box(F, vf - 0.35f, TOP, vr - 0.35f, vf + 0.35f, TOP + 0.9f, vr + 0.35f, 2.0f);
            mb.box(F, vf - 0.5f, TOP + 0.9f, vr - 0.5f, vf + 0.5f, TOP + 0.98f, vr + 0.5f, 2.0f, true);
        }
        mb.set(L_3D, M_WHITE, rgb(236, 236, 232));                                          // спутниковая тарелка
        mb.cyl(F, 13.2f, -10.5f, TOP + 0.9f, TOP + 1.0f, 0.5f, 0.38f, 8, 1.0f, true);
        mb.set(L_3D, M_METAL_GRAY, rgb(120, 124, 130));
        mb.cyl(F, 13.2f, -10.5f, TOP, TOP + 0.9f, 0.04f, 0.04f, 5, 1.0f, false);
    }
    // КПП у въезда: будка из того же кирпича, окно, дверь, козырёк, табличка, шлагбаум
    {
        SBlk K{F, 1.6f, 4.0f, 10.3f, 12.7f};
        const float KT = 2.6f;
        svcWall(mb, K.face(3), 2.4f, 0, KT, {{0.5f, 1.4f, 0.95f, 1.2f, SO_WIN, WHITE}}, M_BRICK_WHITE, brick, trim, 83);
        svcWall(mb, K.face(0), 2.4f, 0, KT, {{0.5f, 1.4f, 0.95f, 1.2f, SO_WIN, WHITE}}, M_BRICK_WHITE, brick, trim, 89);
        svcWall(mb, K.face(2), 2.4f, 0, KT, {{0.7f, 0.9f, 0.05f, 2.05f, SO_DOOR, rgb(170, 176, 196)}}, M_BRICK_WHITE, brick, trim, 97);
        svcWall(mb, K.face(1), 2.4f, 0, KT, {}, M_BRICK_WHITE, brick, trim, 101);
        mb.set(L_3D, M_METAL_BLUE, rgb(210, 216, 230));
        mb.box(F, 1.25f, KT, 9.95f, 4.35f, KT + 0.12f, 13.05f, 2.0f, true);
        svcBand(mb, K, 15, 0, 0.3f, M_PLASTER, rgb(64, 104, 186), 0.04f);
        svcPlate(mb, K.face(3), 1.2f, 2.33f, 0.7f, 0.35f, svcUV(0, 384, 256, 128), 0.04f);
        svcLamp(mb, K.face(3), 0.25f, 2.35f, 5.0f, rgb(255, 236, 200));
        svcBarrier(mb, F, 2.8f, 9.7f, -1.0f, rgb(236, 124, 40));
        mb.set(L_3D, M_WHITE, rgb(236, 124, 40));                                           // стойка-ловитель по другую сторону проезда
        mb.box(F, 2.72f, 0, 4.9f, 2.88f, 0.95f, 5.06f, 1.0f);
    }
    svcStand(mb, F, 10.6f, -11.3f, 1.3f, 1.3f, 1.55f, svcUV(512, 512, 256, 256), rgb(70, 96, 150), false);
}

// ------------------------------------------------------------------------------------------------ скорая помощь
static void stationAmbulance(MeshBuilder& mb, const Frame& F) {
    const Color brick = rgb(238, 212, 164), trim = rgb(236, 232, 222), white = rgb(240, 238, 230), dark = rgb(110, 104, 96);
    const float PL = 0.6f, FL = 3.1f, TOP = PL + 2 * FL, PAR = TOP + 0.4f;
    SBlk M{F, 12.0f, 21.0f, -12.5f, 0.5f};
    const SOpn w1{0, 1.4f, PL + 0.9f, 1.42f, SO_WIN, WHITE}, w2{0, 1.4f, PL + FL + 0.9f, 1.42f, SO_WIN, WHITE};
    auto at = [](SOpn o, float s) { o.s = s; return o; };
    Frame W0 = M.face(0), W1 = M.face(1), W2 = M.face(2), W3 = M.face(3);
    svcWall(mb, W0, 13.0f, 0, PL + FL, {at(w1, 0.8f), at(w1, 3.2f), {5.7f, 1.6f, PL, 2.25f, SO_DOOR2, rgb(236, 232, 224)}, at(w1, 8.5f), at(w1, 10.9f)}, M_BRICK_WHITE, brick, trim, 111);
    svcWall(mb, W0, 13.0f, PL + FL, PAR, {at(w2, 0.8f), at(w2, 3.2f), at(w2, 5.8f), at(w2, 8.5f), at(w2, 10.9f)}, M_BRICK_WHITE, brick, trim, 123);
    svcWall(mb, W3, 9.0f, 0, PL + FL, {at(w1, 1.4f), at(w1, 5.8f)}, M_BRICK_WHITE, brick, trim, 131);
    svcWall(mb, W3, 9.0f, PL + FL, PAR, {at(w2, 1.4f), at(w2, 5.8f)}, M_BRICK_WHITE, brick, trim, 137);
    svcWall(mb, W2, 13.0f, 0, PL + FL, {at(w1, 1.2f), at(w1, 4.6f), at(w1, 8.0f), {10.6f, 1.0f, PL, 2.1f, SO_DOOR, rgb(200, 200, 196)}}, M_BRICK_WHITE, brick, trim, 141);
    svcWall(mb, W2, 13.0f, PL + FL, PAR, {at(w2, 1.2f), at(w2, 4.6f), at(w2, 8.0f)}, M_BRICK_WHITE, brick, trim, 147);
    svcWall(mb, W1, 9.0f, 0, PAR, {at(w2, 0.3f)}, M_BRICK_WHITE, brick, trim, 153);
    svcRoof(mb, M, TOP, PAR, rgb(150, 150, 148));
    svcBand(mb, M, 15, 0, PL, M_CONCRETE, rgb(214, 212, 204), 0.06f);
    svcBand(mb, M, 15, PL + FL - 0.34f, PL + FL + 0.5f, M_WHITE, white, 0.035f);          // белый пояс между этажами
    // гараж на три бокса, средний открыт
    SBlk G{F, 13.0f, 21.0f, 0.5f, 12.5f};
    const float GT = 4.0f, GP = 4.3f;
    const Color gc = rgb(150, 132, 116);
    Frame G0 = G.face(0);
    svcWall(mb, G0, 12.0f, 0, GP, {{0.7f, 3.1f, 0, 3.1f, SO_GATE, gc}, {4.45f, 3.1f, 0, 3.1f, SO_GATE_OPEN, gc}, {8.2f, 3.1f, 0, 3.1f, SO_GATE, gc}}, M_BRICK_WHITE, brick, trim, 161);
    svcWall(mb, G.face(1), 8.0f, 0, GP, {{1.2f, 1.4f, 1.5f, 1.42f, SO_WIN, WHITE}, {4.8f, 1.4f, 1.5f, 1.42f, SO_WIN, WHITE}}, M_BRICK_WHITE, brick, trim, 167);
    svcWall(mb, G.face(2), 12.0f, 0, GP, {}, M_BRICK_WHITE, brick, trim, 171);
    svcRoof(mb, G, GT, GP, rgb(150, 150, 148));
    svcBand(mb, G, 7, 0, 0.3f, M_CONCRETE, rgb(214, 212, 204), 0.05f);
    svcBand(mb, G, 3, 3.45f, 3.95f, M_WHITE, white, 0.035f);
    svcPorch(mb, W0, 6.5f, 3.6f, 2.0f, PL, PL + 2.6f, rgb(206, 208, 212), 1, rgb(150, 154, 160));
    svcPlate(mb, W0, 7.9f, PL + FL + 0.08f, 6.0f, 0.75f, svcUV(0, 128, 1024, 128), 0.09f);
    svcPlate(mb, W0, 3.9f, PL + FL + 0.08f, 0.8f, 0.8f, svcUV(0, 512, 256, 256), 0.09f);
    svcPlate(mb, W0, 5.0f, PL + 1.6f, 0.9f, 0.45f, svcUV(512, 384, 256, 128), 0.04f);
    svcPlate(mb, G0, 6.0f, 3.7f, 1.0f, 0.5f, svcUV(768, 896, 256, 128), 0.05f);
    svcAC(mb, W0, 2.3f, PL + FL + 0.55f + 0.02f); svcAC(mb, W3, 4.2f, PL + FL + 0.6f);
    svcPipe(mb, W0, 0.14f, 0, TOP, dark); svcPipe(mb, W2, 0.14f, 0, TOP, dark); svcPipe(mb, G0, 11.86f, 0, GT, dark);
    svcLamp(mb, G0, 2.25f, 3.38f, 7.0f, rgb(255, 240, 214)); svcLamp(mb, G0, 9.75f, 3.38f, 7.0f, rgb(255, 240, 214));
    svcLamp(mb, W0, 1.9f, PL + FL - 0.5f, 7.0f, rgb(255, 240, 214));
    mb.set(L_3D, M_METAL_GRAY, rgb(200, 202, 204));                                          // вентиляция на крыше
    for (int k = 0; k < 2; k++) {
        float vf = 15.5f + k * 2.5f, vr = -9.0f + k * 6.0f;
        mb.box(F, vf - 0.35f, TOP, vr - 0.35f, vf + 0.35f, TOP + 0.9f, vr + 0.35f, 2.0f);
        mb.box(F, vf - 0.5f, TOP + 0.9f, vr - 0.5f, vf + 0.5f, TOP + 0.98f, vr + 0.5f, 2.0f, true);
    }
    mb.cyl(F, 17.0f, 6.5f, GT, GT + 1.1f, 0.16f, 0.16f, 7, 1.0f, true);
    svcBarrier(mb, F, 1.3f, 10.6f, -1.0f, rgb(240, 240, 236));
    mb.set(L_3D, M_WHITE, rgb(240, 240, 236));
    mb.box(F, 1.22f, 0, 5.4f, 1.38f, 0.95f, 5.56f, 1.0f);
}

// ------------------------------------------------------------------------------------------------ пожарная часть
static void stationFire(MeshBuilder& mb, const Frame& F) {
    const Color brick = rgb(196, 160, 150), trim = rgb(232, 228, 216), red = rgb(196, 44, 36), dark = rgb(70, 40, 36);
    // депо на четыре выезда
    SBlk H{F, 12.0f, 21.0f, -9.3f, 6.3f};
    const float HT = 5.3f, HP = 5.65f;
    Frame H0 = H.face(0);
    std::vector<SOpn> gates;
    for (int k = 0; k < 4; k++) gates.push_back({0.3f + k * 3.9f, 3.3f, 0, 3.9f, SO_GATE_FIRE, rgb(214, 60, 50)});
    svcWall(mb, H0, 15.6f, 0, HP, gates, M_BRICK_RED, brick, trim, 211);
    svcWall(mb, H.face(2), 15.6f, 0, HP, {{2.0f, 1.4f, 2.2f, 1.42f, SO_WIN, WHITE}, {7.0f, 1.4f, 2.2f, 1.42f, SO_WIN, WHITE}, {12.0f, 1.4f, 2.2f, 1.42f, SO_WIN, WHITE}}, M_BRICK_RED, brick, trim, 217);
    svcWall(mb, H.face(3), 9.0f, 0, HP, {}, M_BRICK_RED, brick, trim, 219);
    svcRoof(mb, H, HT, HP, rgb(96, 60, 54));
    svcBand(mb, H, 15, 0, 0.35f, M_CONCRETE, rgb(150, 146, 140), 0.05f);
    svcBand(mb, H, 1, 4.25f, 4.5f, M_WHITE, trim, 0.04f);
    for (int k = 0; k < 4; k++) svcPlate(mb, H0, 0.3f + k * 3.9f + 1.65f, 4.92f, 0.5f, 0.5f, svcUV(512 + (k % 2) * 128, 768 + (k / 2) * 128, 128, 128), 0.04f);
    for (int k = 0; k < 4; k++) svcLamp(mb, H0, k * 3.9f + 0.02f + (k == 0 ? 0.12f : 0), 4.1f, 8.0f, rgb(255, 238, 205));
    // административный корпус
    SBlk A{F, 11.2f, 21.0f, 6.3f, 12.5f};
    const float PL = 0.5f, FL = 3.1f, TOP = PL + 2 * FL, PAR = TOP + 0.4f;
    const SOpn w1{0, 1.4f, PL + 0.9f, 1.42f, SO_WIN, WHITE}, w2{0, 1.4f, PL + FL + 0.9f, 1.42f, SO_WIN, WHITE};
    auto at = [](SOpn o, float s) { o.s = s; return o; };
    Frame A0 = A.face(0), A1 = A.face(1);
    svcWall(mb, A0, 6.2f, 0, PL + FL, {{0.8f, 1.0f, PL, 2.1f, SO_DOOR, rgb(170, 110, 96)}, at(w1, 3.6f)}, M_BRICK_RED, brick, trim, 223);
    svcWall(mb, A0, 6.2f, PL + FL, PAR, {at(w2, 0.6f), at(w2, 3.6f)}, M_BRICK_RED, brick, trim, 227);
    svcWall(mb, A1, 9.8f, 0, PL + FL, {at(w1, 1.2f), at(w1, 4.2f), at(w1, 7.2f)}, M_BRICK_RED, brick, trim, 229);
    svcWall(mb, A1, 9.8f, PL + FL, PAR, {at(w2, 1.2f), at(w2, 4.2f), at(w2, 7.2f)}, M_BRICK_RED, brick, trim, 233);
    svcWall(mb, A.face(2), 6.2f, 0, PAR, {at(w2, 2.4f)}, M_BRICK_RED, brick, trim, 239);
    svcWall(mb, A.face(3), 9.8f, 0, PAR, {}, M_BRICK_RED, brick, trim, 241);
    svcRoof(mb, A, TOP, PAR, rgb(96, 60, 54));
    svcBand(mb, A, 15, 0, PL, M_CONCRETE, rgb(150, 146, 140), 0.05f);
    svcBand(mb, A, 3, PL + FL - 0.1f, PL + FL + 0.1f, M_WHITE, trim, 0.04f);
    svcPorch(mb, A0, 1.3f, 2.0f, 1.3f, PL, PL + 2.5f, rgb(110, 36, 30), 0, rgb(90, 50, 44));
    svcPlate(mb, A0, 3.1f, PL + FL + 0.42f, 5.6f, 0.7f, svcUV(0, 256, 1024, 128), 0.07f);
    svcPlate(mb, A1, 0.7f, 2.3f, 0.9f, 0.45f, svcUV(0, 768, 256, 128), 0.04f);
    svcPipe(mb, A0, 6.06f, 0, TOP, dark); svcPipe(mb, H0, 0.14f, 0, HT, dark);
    svcAC(mb, A1, 5.6f, PL + FL + 0.25f);
    // каланча: кирпичная башня с площадкой, ограждением, навесом, сиреной и лестницей
    {
        SBlk T{F, 15.0f, 18.2f, -12.5f, -9.3f};
        const float TH = 12.6f;
        for (int k = 0; k < 4; k++) {
            std::vector<SOpn> ops;
            if (k == 0 || k == 3) for (int j = 0; j < 3; j++) ops.push_back({1.15f, 0.9f, 2.6f + j * 3.3f, 1.3f, SO_SLIT, WHITE});
            if (k == 2) ops.push_back({1.1f, 1.0f, 0.1f, 2.05f, SO_DOOR, rgb(170, 110, 96)});
            svcWall(mb, T.face(k), 3.2f, 0, TH, ops, M_BRICK_RED, brick, trim, 251 + k * 13);
        }
        svcBand(mb, T, 15, TH - 0.9f, TH - 0.7f, M_WHITE, trim, 0.06f);
        mb.set(L_3D, M_CONCRETE, rgb(196, 192, 184));                                        // плита площадки с вылетом
        mb.box(F, 14.5f, TH, -13.0f, 18.7f, TH + 0.18f, -8.8f, 2.0f, true);
        mb.set(L_3D, M_METAL_GRAY, rgb(70, 60, 58));
        const float e0 = 14.56f, e1 = 18.64f, q0 = -12.94f, q1 = -8.86f, RY = TH + 0.18f;
        for (int k = 0; k <= 4; k++) {
            float t = k / 4.0f, ff = e0 + (e1 - e0) * t, rr = q0 + (q1 - q0) * t;
            mb.beam(F.at(ff, RY, q0), F.at(ff, RY + 1.1f, q0), 0.04f, 0.04f); mb.beam(F.at(ff, RY, q1), F.at(ff, RY + 1.1f, q1), 0.04f, 0.04f);
            if (k > 0 && k < 4) { mb.beam(F.at(e0, RY, rr), F.at(e0, RY + 1.1f, rr), 0.04f, 0.04f); mb.beam(F.at(e1, RY, rr), F.at(e1, RY + 1.1f, rr), 0.04f, 0.04f); }
        }
        for (float y : {RY + 1.1f, RY + 0.55f}) {
            mb.beam(F.at(e0, y, q0), F.at(e1, y, q0), 0.04f, 0.04f); mb.beam(F.at(e0, y, q1), F.at(e1, y, q1), 0.04f, 0.04f);
            mb.beam(F.at(e0, y, q0), F.at(e0, y, q1), 0.04f, 0.04f); mb.beam(F.at(e1, y, q0), F.at(e1, y, q1), 0.04f, 0.04f);
        }
        // фонарь наблюдателя: четыре стойки и шатровая крыша
        mb.set(L_3D, M_BRICK_RED, brick);
        for (int a = 0; a < 2; a++) for (int b = 0; b < 2; b++) {
            float ff = a ? 17.9f : 15.3f, rr = b ? -9.6f : -12.2f;
            mb.box(F, ff - 0.18f, RY, rr - 0.18f, ff + 0.18f, RY + 2.3f, rr + 0.18f, 1.6f);
        }
        mb.set(L_3D, M_METAL_GRAY, rgb(104, 60, 52));
        const float y0 = RY + 2.3f, y1 = RY + 3.5f, cf = 16.6f, cr = -10.9f;
        const float cf0 = 14.8f, cf1 = 18.4f, cr0 = -12.7f, cr1 = -9.1f;
        Vector3 ap = F.at(cf, y1, cr), c00 = F.at(cf0, y0, cr0), c10 = F.at(cf1, y0, cr0), c11 = F.at(cf1, y0, cr1), c01 = F.at(cf0, y0, cr1);
        mb.tri(c00, c10, ap, {0, 0}, {1, 0}, {0.5f, 1}, F.dir(0, 0.6f, -1)); mb.tri(c10, c11, ap, {0, 0}, {1, 0}, {0.5f, 1}, F.dir(1, 0.6f, 0));
        mb.tri(c11, c01, ap, {0, 0}, {1, 0}, {0.5f, 1}, F.dir(0, 0.6f, 1)); mb.tri(c01, c00, ap, {0, 0}, {1, 0}, {0.5f, 1}, F.dir(-1, 0.6f, 0));
        mb.quad(c00, c10, c11, c01, {0, 0}, {1, 0}, {1, 1}, {0, 1}, {0, -1, 0});
        mb.set(L_3D, M_METAL_GRAY, rgb(190, 192, 196));                                      // шпиль, сирена, прожектор
        mb.cyl(F, cf, cr, y1 - 0.1f, y1 + 2.2f, 0.035f, 0.02f, 5, 1.0f, true);
        mb.set(L_3D, M_WHITE, rgb(200, 44, 36));
        mb.cyl(F, 15.3f, -12.2f, y0 - 0.55f, y0 - 0.15f, 0.2f, 0.3f, 8, 1.0f, true);
        mb.set(L_3D, M_EMISSIVE, rgb(255, 240, 210));
        mb.box(F, 14.6f, RY + 1.95f, -11.1f, 14.75f, RY + 2.2f, -10.7f, 1.0f, true);
        glow(mb, F.at(8.0f, 0, -6.0f), 11.0f, F.at(14.6f, RY + 2.07f, -10.9f), 1.2f, rgb(255, 238, 205));
        // наружная лестница по фасаду башни
        Frame TW = T.face(0);
        mb.set(L_3D, M_METAL_GRAY, rgb(70, 60, 58));
        mb.beam(TW.at(0.22f, 0.3f, 2.45f), TW.at(0.22f, RY + 1.1f, 2.45f), 0.04f, 0.04f);
        mb.beam(TW.at(0.22f, 0.3f, 2.95f), TW.at(0.22f, RY + 1.1f, 2.95f), 0.04f, 0.04f);
        for (float y = 0.5f; y < RY; y += 0.42f) mb.beam(TW.at(0.22f, y, 2.45f), TW.at(0.22f, y, 2.95f), 0.028f, 0.028f);
        for (float y = 1.5f; y < RY; y += 3.0f) { mb.beam(TW.at(0, y, 2.45f), TW.at(0.22f, y, 2.45f), 0.03f, 0.03f); mb.beam(TW.at(0, y, 2.95f), TW.at(0.22f, y, 2.95f), 0.03f, 0.03f); }
    }
    // на газоне слева: флагштоки, пожарный щит, ящик с песком, гидрант
    svcFlagpole(mb, F, 3.2f, -12.4f, 8.0f, svcUV(256, 768, 256, 128));
    svcFlagpole(mb, F, 3.2f, -10.6f, 8.0f, svcUV(256, 896, 256, 128));
    svcStand(mb, F, 9.6f, -11.4f, 1.5f, 1.5f, 1.45f, svcUV(768, 512, 256, 256), rgb(150, 40, 34), true);
    {
        Frame W = svcWallFrame(F, 9.6f, -12.15f, -1, 0);
        svcPlate(mb, W, 0.75f, 2.45f, 1.1f, 0.45f, svcUV(768, 384, 256, 128), 0.01f, false);
    }
    mb.set(L_3D, M_WHITE, red);
    mb.box(F, 6.6f, 0, -12.3f, 7.4f, 0.7f, -11.1f, 1.0f);                                    // ящик с песком
    mb.set(L_3D, M_WHITE, rgb(150, 30, 26));
    mb.box(F, 6.55f, 0.7f, -12.35f, 7.45f, 0.76f, -11.05f, 1.0f, true);
    mb.set(L_3D, M_WHITE, red);                                                              // гидрант
    mb.cyl(F, 1.6f, -10.3f, 0, 0.62f, 0.11f, 0.1f, 8, 1.0f, false);
    mb.cyl(F, 1.6f, -10.3f, 0.62f, 0.78f, 0.13f, 0.05f, 8, 1.0f, true);
    mb.box(F, 1.42f, 0.36f, -10.36f, 1.78f, 0.48f, -10.24f, 1.0f, true);
    svcStand(mb, F, 0.9f, 11.6f, 1.4f, 0.7f, 2.1f, svcUV(768, 768, 256, 128), rgb(120, 124, 130), false);
}

static void propStation(MeshBuilder& mb, const Obj& o) {
    Frame F(o.x, o.z, o.ang);
    int svc = (int)(o.param + 0.5f);
    if (svc == 0) stationPolice(mb, F);
    else if (svc == 1) stationAmbulance(mb, F);
    else stationFire(mb, F);
}
