// Шаг 5.30: Берлин, правительственный квартал - сетка. Земля с руслом Шпрее и набережными, газоны и лес Тиргартена,
// улицы с разметкой и переходами, площади, здания по настоящим контурам с фасадами по этажам, изгороди и ограды,
// флагштоки, указатели улиц, входы в метро, остановки, щиты, стелы мемориала. Рейхстаг, Бранденбургские ворота,
// советский мемориал, телебашня и колонна Победы - berlin_lm.inc. Данные - berlin.txt,
// текстуры - tools/make_berlin.py. Включается в worldgen.cpp после island.inc.
void buildBerlin(City& city, MeshBuilder& mb) {
    using namespace ber;
    const ber::Layout& L = layout();
    if (!L.ok) return;
    auto P3 = [&](V2 p, float y) { return Vector3{BX + p.x, y, BZ + p.z}; };
    auto toW = [&](const std::vector<V2>& p) { std::vector<V2> w; w.reserve(p.size()); for (V2 q : p) w.push_back({BX + q.x, BZ + q.z}); return w; };
    auto polyW = [&](const std::vector<std::vector<V2>>& rings) { Poly pg; for (const auto& r : rings) pg.rings.push_back(toW(r)); return pg; };
    // плоский многоугольник с дырами на высоте y; down - лицом вниз
    auto flat = [&](const std::vector<std::vector<V2>>& rings, float y, float uvS, bool down = false) {
        Tris t = triangulate(polyW(rings));
        for (size_t i = 0; i + 2 < t.idx.size(); i += 3) {
            V2 a = t.v[t.idx[i]], b = t.v[t.idx[i + 1]], c = t.v[t.idx[i + 2]];
            mb.tri({a.x, y, a.z}, {b.x, y, b.z}, {c.x, y, c.z}, {a.x / uvS, a.z / uvS}, {b.x / uvS, b.z / uvS}, {c.x / uvS, c.z / uvS}, down ? Vector3{0, -1, 0} : UP);
        }
    };
    auto bxF = [&](const Frame& F, float f0, float r0, float f1, float r1, float y0, float y1, int mat, Color c, float uvS = 2.0f, bool bottom = false) {
        mb.set(L_3D, mat, c);
        mb.box(F, f0, y0, r0, f1, y1, r1, uvS, bottom);
    };
    // кусок атласа Берлина на вертикальном прямоугольнике от a до b (по низу), высотой h, с обеих сторон
    auto aq = [&](const BerUV& t, Vector3 a, Vector3 b, float h, bool two = true) {
        Vector3 n = Vector3Normalize({-(b.z - a.z), 0, b.x - a.x});       // с этой стороны a - слева, надпись читается
        mb.set(L_3D, M_BER_ATLAS, WHITE);
        mb.quad(a, b, {b.x, b.y + h, b.z}, {a.x, a.y + h, a.z}, {t.u0, t.v1}, {t.u1, t.v1}, {t.u1, t.v0}, {t.u0, t.v0}, n);
        if (two) {                      // обратная сторона - свой прямоугольник в 3 см позади: материал двусторонний, ближний закрывает дальний
            Vector3 o = Vector3Scale(n, -0.03f); a = Vector3Add(a, o); b = Vector3Add(b, o);
            mb.quad(b, a, {a.x, a.y + h, a.z}, {b.x, b.y + h, b.z}, {t.u0, t.v1}, {t.u1, t.v1}, {t.u1, t.v0}, {t.u0, t.v0}, Vector3Negate(n));
        }
    };
    const Color stoneC = rgb(250, 244, 230), darkM = rgb(52, 56, 62), steel = rgb(170, 176, 182);
    RNG rng(53001);

    // ---------------------------------------------------------------- земля: плитки 40 м, у реки - с вырезом под русло
    {
        std::vector<unsigned char> special((size_t)L.gnx * L.gnz, 0);
        for (const ber::GTile& g : L.gtiles) if (g.ix >= 0 && g.iz >= 0 && g.ix < L.gnx && g.iz < L.gnz) special[(size_t)g.iz * L.gnx + g.ix] = 1;
        mb.set(L_GROUND, M_PAVING, rgb(232, 228, 220));
        for (int iz = 0; iz < L.gnz; iz++) for (int ix = 0; ix < L.gnx; ix++) {
            if (special[(size_t)iz * L.gnx + ix]) continue;
            float x0 = L.gx0 + ix * L.gs, z0 = L.gz0 + iz * L.gs, x1 = x0 + L.gs, z1 = z0 + L.gs;
            Vector3 a = P3({x0, z0}, 0), b = P3({x0, z1}, 0), c = P3({x1, z1}, 0), d = P3({x1, z0}, 0);
            mb.quad(a, b, c, d, {a.x / 3, a.z / 3}, {b.x / 3, b.z / 3}, {c.x / 3, c.z / 3}, {d.x / 3, d.z / 3}, UP);
        }
        for (const ber::GTile& g : L.gtiles) for (const auto& part : g.parts) flat(part, 0, 3.0f);
        // окраины за краем карты: ровная земля до горизонта
        mb.set(L_GROUND, M_GRASS, rgb(190, 204, 176));
        const float X0 = L.gx0, Z0 = L.gz0, X1 = L.gx0 + L.gnx * L.gs, Z1 = L.gz0 + L.gnz * L.gs, FAR = 2600.0f, T = 260.0f;
        for (float z = -FAR; z < FAR; z += T) for (float x = -FAR; x < FAR; x += T) {
            float xa = x, xb = x + T, za = z, zb = z + T;
            if (xa >= X0 - 1 && xb <= X1 + 1 && za >= Z0 - 1 && zb <= Z1 + 1) continue;
            // плитки, перекрывающие карту, режем по её краю
            std::vector<std::array<float, 4>> rc;
            if (xb <= X0 || xa >= X1 || zb <= Z0 || za >= Z1) rc.push_back({xa, za, xb, zb});
            else {
                if (za < Z0) rc.push_back({xa, za, xb, Z0});
                if (zb > Z1) rc.push_back({xa, Z1, xb, zb});
                float zc0 = std::max(za, Z0), zc1 = std::min(zb, Z1);
                if (xa < X0) rc.push_back({xa, zc0, X0, zc1});
                if (xb > X1) rc.push_back({X1, zc0, xb, zc1});
            }
            for (auto& q : rc) { Vector3 a = P3({q[0], q[1]}, -0.02f), b = P3({q[0], q[3]}, -0.02f), c = P3({q[2], q[3]}, -0.02f), d = P3({q[2], q[1]}, -0.02f);
                mb.quad(a, b, c, d, {a.x / 6, a.z / 6}, {b.x / 6, b.z / 6}, {c.x / 6, c.z / 6}, {d.x / 6, d.z / 6}, UP); }
        }
    }
    // ---------------------------------------------------------------- Шпрее: вода ниже набережных, стенки, перила
    struct DeckSeg { V2 a, b; float hw; };
    std::vector<DeckSeg> deckSegs;
    for (const ber::Road& r : L.roads) if (r.bridge) for (size_t i = 0; i + 1 < r.pts.size(); i++) deckSegs.push_back({r.pts[i], r.pts[i + 1], r.w * 0.5f + 1.5f});
    auto onDeck = [&](V2 c) {
        for (const DeckSeg& d : deckSegs) {
            float ex = d.b.x - d.a.x, ez = d.b.z - d.a.z, l2 = ex * ex + ez * ez, t = l2 > 1e-6f ? std::clamp(((c.x - d.a.x) * ex + (c.z - d.a.z) * ez) / l2, 0.0f, 1.0f) : 0.0f;
            if (std::hypot(c.x - d.a.x - ex * t, c.z - d.a.z - ez * t) < d.hw) return true;
        }
        for (const ber::Area& a : L.areas) {
            if (a.kind != 6) continue;
            bool in = false;
            for (const auto& r : a.rings) { size_t n = r.size(); for (size_t i = 0; i < n; i++) { V2 p = r[i], q = r[(i + 1) % n]; if ((p.z > c.z) != (q.z > c.z) && c.x < p.x + (q.x - p.x) * (c.z - p.z) / (q.z - p.z)) in = !in; } }
            if (in) return true;
        }
        return false;
    };
    for (const ber::Area& a : L.areas) {
        if (a.kind != 2 || a.surf != 9) continue;
        mb.set(L_GROUND, M_BER_WATER, rgb(255, 255, 255));
        flat(a.rings, WATER_Y, 9.0f);
        for (const auto& r : a.rings) {
            size_t n = r.size();
            for (size_t i = 0; i < n; i++) {
                V2 p = r[i], q = r[(i + 1) % n];
                float dx = q.x - p.x, dz = q.z - p.z, len = std::hypot(dx, dz);
                if (len < 0.05f || std::fabs(p.x) > 715 || p.z < -615 || p.z > 795) continue;
                Vector3 nrm = {-dz / len, 0, dx / len};           // внутрь русла
                Vector3 A = P3(p, WATER_Y - 0.4f), B = P3(q, WATER_Y - 0.4f), C = P3(q, 0.02f), D = P3(p, 0.02f);
                mb.set(L_3D, M_BER_STONE, rgb(214, 210, 204));
                mb.quad(A, B, C, D, {0, 0}, {len / 2.4f, 0}, {len / 2.4f, 1.5f}, {0, 1.5f}, nrm);
                mb.quad(A, B, C, D, {0, 0}, {len / 2.4f, 0}, {len / 2.4f, 1.5f}, {0, 1.5f}, Vector3Negate(nrm));
                bool play = p.x > L.px0 - 30 && p.x < L.px1 + 30 && p.z > L.pz0 - 30 && p.z < L.pz1 + 30;
                if (!play) continue;
                mb.set(L_3D, M_WHITE, darkM);                       // перила
                int np = std::max(1, (int)std::ceil(len / 1.3f));     /* шаг 5.35: перила кусками - там, где берег пересекает мост, их нет */
                for (int k = 0; k < np; k++) {
                    V2 m0 = {p.x + dx * k / np, p.z + dz * k / np}, m1 = {p.x + dx * (k + 1) / np, p.z + dz * (k + 1) / np};
                    if (onDeck({(m0.x + m1.x) * 0.5f, (m0.z + m1.z) * 0.5f})) continue;
                    mb.beam(P3(m0, 1.02f), P3(m1, 1.02f), 0.07f, 0.07f); mb.beam(P3(m0, 0.55f), P3(m1, 0.55f), 0.04f, 0.04f);
                    if (k % 2 == 0) mb.beam(P3(m0, 0), P3(m0, 1.02f), 0.06f, 0.06f);
                }
            }
        }
    }
    // ---------------------------------------------------------------- газоны, лес, площади, стоянки, пруды
    for (int pass = 0; pass < 2; pass++)
        for (const ber::Area& a : L.areas) {
            if ((a.kind == 1) != (pass == 0)) continue;
            switch (a.kind) {
            case 0: mb.set(L_GREEN, M_GRASS, rgb(236, 250, 226)); flat(a.rings, 0, 4.0f); break;
            case 1: mb.set(L_GREEN, M_GRASS, rgb(176, 196, 160)); flat(a.rings, 0, 4.0f); break;
            case 2: if (a.surf != 9) { mb.set(L_HARD, M_BER_WATER, rgb(210, 236, 246)); flat(a.rings, 0, 6.0f); } break;
            case 3: if (a.surf == 2) mb.set(L_HARD, M_PAVERS, rgb(236, 230, 220)); else if (a.surf == 0) mb.set(L_HARD, M_ASPHALT_YARD, rgb(226, 226, 226)); else mb.set(L_HARD, M_PAVING, rgb(250, 244, 232));
                    flat(a.rings, 0, a.surf == 2 ? 2.5f : 3.0f); break;
            case 4: mb.set(L_HARD, M_ASPHALT_YARD, rgb(214, 214, 216)); flat(a.rings, 0, 5.0f); break;
            case 5: mb.set(L_GREEN, M_GRASS, rgb(214, 244, 190)); flat(a.rings, 0, 4.0f); break;        // шаг 5.34: цветник - зелень, а не голая земля
            case 7: mb.set(L_HARD, M_SAND, rgb(250, 240, 214)); flat(a.rings, 0, 3.0f); break;
            case 8: mb.set(L_HARD, M_CONCRETE, rgb(204, 200, 192)); flat(a.rings, 0, 4.0f); break;      // пустырь: щебень
            default: break;
            }
        }
    // мосты: настил пишет глубину, чтобы стенки набережной под ним не просвечивали; парапеты
    for (const ber::Area& a : L.areas) if (a.kind == 6) { mb.set(L_GROUND, M_CONCRETE, rgb(214, 212, 206)); flat(a.rings, 0.03f, 3.0f); }
    for (const ber::Road& r : L.roads) {
        if (!r.bridge || r.kind > 5) continue;
        std::vector<V2> w = toW(r.pts);
        mb.set(L_GROUND, M_CONCRETE, rgb(214, 212, 206));
        for (size_t i = 0; i + 1 < r.pts.size(); i++) {
            V2 p = r.pts[i], q = r.pts[i + 1]; float dx = q.x - p.x, dz = q.z - p.z, len = std::hypot(dx, dz); if (len < 0.05f) continue;
            float hw = r.w * 0.5f + 1.3f, nx = -dz / len * hw, nz = dx / len * hw;
            Vector3 A = P3({p.x + nx, p.z + nz}, 0.03f), B = P3({p.x - nx, p.z - nz}, 0.03f), C = P3({q.x - nx, q.z - nz}, 0.03f), D = P3({q.x + nx, q.z + nz}, 0.03f);
            mb.quad(A, B, C, D, {0, 0}, {2 * hw / 3, 0}, {2 * hw / 3, len / 3}, {0, len / 3}, UP);
            if (ber::onWater((p.x + q.x) * 0.5f, (p.z + q.z) * 0.5f)) {
                for (float sg : {-1.0f, 1.0f}) { Vector3 a0 = P3({p.x + nx * sg, p.z + nz * sg}, 0), b0 = P3({q.x + nx * sg, q.z + nz * sg}, 0);
                    mb.set(L_3D, M_BER_STONE, rgb(206, 202, 196));
                    mb.beam({a0.x, 0.5f, a0.z}, {b0.x, 0.5f, b0.z}, 0.3f, 1.0f);
                    mb.beam({a0.x, -0.6f, a0.z}, {b0.x, -0.6f, b0.z}, 0.4f, 1.2f); }
                mb.set(L_GROUND, M_CONCRETE, rgb(214, 212, 206));
            }
        }
    }
    // ---------------------------------------------------------------- дорожки, тротуары, улицы
    {   // шаг 5.55: бортовой камень вдоль улиц и поребрик вдоль мощёных дорожек (curbs.h)
        curb::Index ix;
        for (size_t i = 0; i < L.roads.size(); i++) if (L.roads[i].kind <= 3) ix.add(toW(L.roads[i].pts), L.roads[i].w * 0.5f, (int)i);
        int made = 0;
        for (size_t i = 0; i < L.roads.size(); i++) {
            const ber::Road& r = L.roads[i];
            if (r.bridge || r.steps) continue;
            if (r.kind <= 2) { mb.set(L_3D, M_CONCRETE, rgb(200, 197, 190)); made += curb::emit(mb, toW(r.pts), r.w * 0.5f + 0.03f, 0.19f, 0.13f, ix, (int)i, 0.35f); }
            else if ((r.kind == 4 || r.kind == 5) && (r.surf == 1 || r.surf == 2) && r.lanes >= 0) { mb.set(L_3D, M_CONCRETE, rgb(176, 172, 164)); made += curb::emit(mb, toW(r.pts), r.w * 0.5f - 0.03f, 0.09f, 0.06f, ix, (int)i + 100000, 0.12f); }
        }
        printf("CURBS berlin: %d pieces\n", made);
    }
    for (const ber::Road& r : L.roads) {
        std::vector<V2> w = toW(r.pts);
        switch (r.kind) {
        case 4: case 5: case 7: case 9:
            if (r.surf == 3) mb.set(L_PATH, M_CONCRETE, rgb(240, 230, 206)); else if (r.surf == 2) mb.set(L_PATH, M_PAVERS, rgb(236, 230, 220));
            else if (r.surf == 0) mb.set(L_PATH, M_ASPHALT_YARD, rgb(228, 228, 228)); else mb.set(L_PATH, M_PAVING, rgb(246, 240, 230));
            strip(mb, w, r.w, 2.5f, true);
            if (r.steps) { mb.set(L_MARK, M_WHITE, rgb(150, 146, 140)); float acc = 0;
                for (size_t i = 0; i + 1 < r.pts.size(); i++) { V2 p = r.pts[i], q = r.pts[i + 1]; float dx = q.x - p.x, dz = q.z - p.z, len = std::hypot(dx, dz); if (len < 0.05f) continue;
                    for (float s = 0.2f - acc; s < len; s += 0.45f) { if (s < 0) continue; V2 m = {p.x + dx * s / len, p.z + dz * s / len}; float nx = -dz / len * r.w * 0.5f, nz = dx / len * r.w * 0.5f, ex = dx / len * 0.05f, ez = dz / len * 0.05f;
                        mb.quad(P3({m.x + nx - ex, m.z + nz - ez}, 0), P3({m.x - nx - ex, m.z - nz - ez}, 0), P3({m.x - nx + ex, m.z - nz + ez}, 0), P3({m.x + nx + ex, m.z + nz + ez}, 0), {0, 0}, {1, 0}, {1, 1}, {0, 1}, UP); }
                    acc = std::fmod(acc + len, 0.45f); } }
            break;
        case 6: mb.set(L_PATH, M_ASPHALT_YARD, rgb(226, 150, 140)); strip(mb, w, r.w, 2.5f, true); break;
        case 3: mb.set(L_YARD, r.surf == 2 ? M_PAVERS : r.surf == 1 ? M_PAVING : M_ASPHALT_YARD, r.surf == 2 ? rgb(230, 224, 214) : r.surf == 1 ? rgb(236, 230, 220) : rgb(222, 222, 222)); strip(mb, w, r.w, 3.0f, true); break;
        case 0: case 1: case 2:
            mb.set(L_KERB, M_CONCRETE, rgb(214, 210, 204)); strip(mb, w, r.w + 1.4f, 3.0f, true);      // шаг 5.34: бордюр и полоса под столбы
            if (r.surf == 2) mb.set(L_ROAD, M_PAVERS, rgb(214, 210, 204)); else mb.set(L_ROAD, M_ASPHALT, rgb(214, 214, 218));
            strip(mb, w, r.w, 5.0f, true);
            break;
        default: break;
        }
    }
    // разметка: осевая на двусторонних улицах, границы полос на односторонних
    mb.set(L_MARK, M_WHITE, rgb(240, 240, 236));
    for (const ber::Road& r : L.roads) {
        if (r.kind > 1 || r.lanes < 2 || r.surf == 2) continue;
        std::vector<float> offs;
        if (r.oneway) for (int k = 1; k < r.lanes; k++) offs.push_back((k - r.lanes * 0.5f) * (r.w - 0.6f) / r.lanes);
        else offs.push_back(0.0f);
        float acc = 0;
        for (size_t i = 0; i + 1 < r.pts.size(); i++) {
            V2 p = r.pts[i], q = r.pts[i + 1]; float dx = q.x - p.x, dz = q.z - p.z, len = std::hypot(dx, dz); if (len < 0.05f) continue;
            float ux = dx / len, uz = dz / len;
            for (float s = (acc > 0 ? 9.0f - acc : 3.0f); s + 3.0f < len - 3.0f; s += 9.0f)
                for (float off : offs) { V2 m = {p.x + ux * s - uz * off, p.z + uz * s + ux * off};
                    mb.quad(P3({m.x - uz * 0.07f, m.z + ux * 0.07f}, 0), P3({m.x + uz * 0.07f, m.z - ux * 0.07f}, 0), P3({m.x + ux * 3 + uz * 0.07f, m.z + uz * 3 - ux * 0.07f}, 0), P3({m.x + ux * 3 - uz * 0.07f, m.z + uz * 3 + ux * 0.07f}, 0), {0, 0}, {1, 0}, {1, 1}, {0, 1}, UP); }
            acc = std::fmod(acc + len, 9.0f);
        }
    }
    // переходы: «зебра» или две прерывистые линии у светофора
    mb.set(L_ZEBRA, M_WHITE, rgb(244, 244, 240));
    for (const ber::Pt& c : L.crossings) {
        float w = (float)(c.k / 2) / 10.0f; bool sig = c.k & 1;
        float ux = std::cos(c.a), uz = std::sin(c.a), vx = -uz, vz = ux;      // u - вдоль улицы, v - поперёк
        if (!sig) {
            for (float s = -w * 0.5f + 0.35f; s < w * 0.5f - 0.3f; s += 1.0f) {
                V2 m = {c.x + vx * s, c.z + vz * s};
                mb.quad(P3({m.x - ux * 1.8f, m.z - uz * 1.8f}, 0), P3({m.x - ux * 1.8f + vx * 0.5f, m.z - uz * 1.8f + vz * 0.5f}, 0), P3({m.x + ux * 1.8f + vx * 0.5f, m.z + uz * 1.8f + vz * 0.5f}, 0), P3({m.x + ux * 1.8f, m.z + uz * 1.8f}, 0), {0, 0}, {1, 0}, {1, 1}, {0, 1}, UP);
            }
        } else {
            for (float e : {-2.0f, 2.0f}) for (float s = -w * 0.5f + 0.2f; s < w * 0.5f - 0.4f; s += 1.0f) {
                V2 m = {c.x + ux * e + vx * s, c.z + uz * e + vz * s};
                mb.quad(P3({m.x - ux * 0.06f, m.z - uz * 0.06f}, 0), P3({m.x - ux * 0.06f + vx * 0.5f, m.z - uz * 0.06f + vz * 0.5f}, 0), P3({m.x + ux * 0.06f + vx * 0.5f, m.z + uz * 0.06f + vz * 0.5f}, 0), P3({m.x + ux * 0.06f, m.z + uz * 0.06f}, 0), {0, 0}, {1, 0}, {1, 1}, {0, 1}, UP);
            }
        }
    }

    // ---------------------------------------------------------------- здания: стены полосами по этажам, карниз, крыша с надстройками
    struct Band { float y0, y1, v0, v1; };
    // стена по контуру: n = (dz, -dx) - наружу (наружный контур против часовой, дворы - по часовой).
    // Текстура фасада - сетка 4 x 4 пролёта: по ней шейдер показывает комнаты за стёклами (как у домов Самары).
    auto walls = [&](const std::vector<V2>& ring, int mat, Color tint, const std::vector<Band>& bands, float bayW, float yBase) {
        size_t n = ring.size();
        for (size_t i = 0; i < n; i++) {
            V2 a = ring[i], b = ring[(i + 1) % n];
            float dx = b.x - a.x, dz = b.z - a.z, len = std::hypot(dx, dz);
            if (len < 0.05f) continue;
            Vector3 nrm = {dz / len, 0, -dx / len};
            if (len < 1.7f) {               // простенок: гладкий камень без окон
                float top = bands.back().y1;
                mb.set(L_3D, M_BER_STONE, tint);
                mb.quad(P3(a, yBase), P3(b, yBase), P3(b, top), P3(a, top), {0, 0}, {len / 2.4f, 0}, {len / 2.4f, (top - yBase) / 2.4f}, {0, (top - yBase) / 2.4f}, nrm);
                continue;
            }
            mb.set(L_3D, mat, tint);
            float u1 = std::max(1.0f, std::round(len / bayW)) * 0.25f;
            for (const Band& bd : bands)
                mb.quad(P3(a, bd.y0), P3(b, bd.y0), P3(b, bd.y1), P3(a, bd.y1), {0, bd.v1}, {u1, bd.v1}, {u1, bd.v0}, {0, bd.v0}, nrm);
        }
    };
    auto bandV = [](int k, float& v0, float& v1) { v0 = (k * 256 + 2.0f) / 1024.0f; v1 = ((k + 1) * 256 - 2.0f) / 1024.0f; };
    // карниз: полка по верху стены
    auto cornice = [&](const std::vector<V2>& ring, float y, float out, float hgt, Color c) {
        size_t n = ring.size();
        mb.set(L_3D, M_BER_STONE, c);
        for (size_t i = 0; i < n; i++) {
            V2 a = ring[i], b = ring[(i + 1) % n];
            float dx = b.x - a.x, dz = b.z - a.z, len = std::hypot(dx, dz);
            if (len < 1.7f) continue;
            V2 o = {dz / len * out, -dx / len * out};
            V2 a2 = {a.x + o.x, a.z + o.z}, b2 = {b.x + o.x, b.z + o.z};
            mb.quad(P3(a2, y - hgt), P3(b2, y - hgt), P3(b2, y), P3(a2, y), {0, 0}, {len / 2.4f, 0}, {len / 2.4f, 0.2f}, {0, 0.2f}, {o.x, 0, o.z});
            mb.quad(P3(a, y - hgt), P3(b, y - hgt), P3(b2, y - hgt), P3(a2, y - hgt), {0, 0}, {len / 2.4f, 0}, {len / 2.4f, 0.2f}, {0, 0.2f}, {0, -1, 0});
            mb.quad(P3(a, y), P3(b, y), P3(b2, y), P3(a2, y), {0, 0}, {len / 2.4f, 0}, {len / 2.4f, 0.2f}, {0, 0.2f}, UP);
        }
    };
    auto inRing = [](const std::vector<V2>& r, float x, float z) { bool in = false; size_t n = r.size(); for (size_t i = 0; i < n; i++) { V2 p = r[i], q = r[(i + 1) % n]; if ((p.z > z) != (q.z > z) && x < p.x + (q.x - p.x) * (z - p.z) / (q.z - p.z)) in = !in; } return in; };
    int wallQuads = 0;
    for (const ber::Bld& b : L.blds) {
        if (b.special) continue;
        int mat = M_BER_FACA, up = 0, gr = 1, topBand = -1; float bay = 3.3f, flH = 3.6f, grH = 4.6f; Color tint = WHITE; bool single = false, ledge = false;
        static const Color T0[4] = {{255, 250, 238, 255}, {244, 232, 214, 255}, {236, 228, 214, 255}, {250, 244, 230, 255}};
        static const Color T1[6] = {{255, 246, 214, 255}, {250, 226, 206, 255}, {236, 236, 230, 255}, {232, 240, 222, 255}, {255, 255, 255, 255}, {226, 232, 244, 255}};
        switch (b.style) {
        case 0: if (b.seed % 3 == 0) { mat = M_BER_FACC; up = 0; gr = 1; tint = T0[b.seed % 4]; } else { up = 0; gr = b.seed % 2 ? 1 : 2; tint = T0[(b.seed / 3) % 4]; topBand = 3; ledge = true; } break;
        case 1: mat = M_BER_FACB; up = 0; gr = 2; tint = T1[b.seed % 6]; flH = 3.6f; grH = 4.2f; topBand = 3; ledge = true; break;
        case 2: mat = M_BER_FACC; up = 2; gr = 3; bay = 3.6f; flH = 2.9f; grH = 3.8f; tint = b.seed % 2 ? rgb(250, 246, 238) : rgb(236, 240, 244); break;
        case 3: mat = M_BER_FACD; up = 0; gr = 1; bay = 4.5f; flH = 3.6f; grH = 4.6f; tint = b.seed % 2 ? WHITE : rgb(226, 240, 244); break;
        case 4: mat = M_BER_FACD; up = 2; gr = 2; bay = 5.5f; flH = 3.8f; grH = 3.8f; break;
        case 7: mat = M_BER_FACD; up = 2; gr = 2; bay = 6.0f; flH = 4.0f; grH = 4.0f; break;
        case 5: mat = M_BER_FACD; up = 3; gr = 3; bay = 8.0f; single = true; break;
        default: mat = M_BER_FACA; up = 3; gr = 3; bay = 5.0f; single = true; tint = b.seed % 2 ? rgb(226, 226, 222) : rgb(214, 208, 198); break;
        }
        const float fpArea = (b.maxx - b.minx) * (b.maxz - b.minz);
        // шаг 5.34: большие дома без подробностей на карте - с окнами, а не глухой стеной; навесы и будки - отдельно
        if (single && b.style != 5 && b.style != 6 && b.h > 7.5f && fpArea > 140.0f && b.minh < 2.5f) { single = false; mat = M_BER_FACC; up = 0; gr = 1; bay = 3.6f; tint = T0[b.seed % 4]; }
        if (b.style == 6 && b.minh < 2.5f && fpArea > 36.0f && b.h < 7.0f) {     // навес: плита на стальных стойках
            const float hh = std::max(2.8f, b.h);
            mb.set(L_3D, M_CONCRETE, rgb(214, 216, 220)); flat(b.rings, hh, 4.0f); flat(b.rings, hh - 0.28f, 4.0f, true);
            const auto& r0 = b.rings[0]; size_t n = r0.size();
            mb.set(L_3D, M_WHITE, rgb(70, 76, 84));
            for (size_t i = 0; i < n; i++) { V2 a = r0[i], c = r0[(i + 1) % n]; float len = std::hypot(c.x - a.x, c.z - a.z); if (len < 0.3f) continue;
                mb.beam(P3(a, hh - 0.14f), P3(c, hh - 0.14f), 0.1f, 0.28f);
                int np = std::max(1, (int)(len / 6.0f)); for (int k = 0; k < np; k++) { V2 m = {a.x + (c.x - a.x) * k / np, a.z + (c.z - a.z) * k / np}; mb.beam(P3(m, 0), P3(m, hh - 0.28f), 0.16f, 0.16f); } }
            continue;
        }
        float h = std::max(2.6f, b.h), y0 = b.minh > 2.5f ? b.minh : 0.0f;
        std::vector<Band> bands;
        float v0, v1;
        if (single) {
            if (b.style == 5) { bandV(3, v0, v1); bands.push_back({y0, h, v0, v1}); }
            else bands.push_back({y0, h, (3 * 256 + 124.0f) / 1024.0f, (4 * 256 - 2.0f) / 1024.0f});      // гладкая кладка без окон
        } else if (h - y0 < grH + 2.0f) { bandV(gr, v0, v1); bands.push_back({y0, h, v0, v1}); }
        else {
            float top = (mat == M_BER_FACA && topBand == 3) ? 1.5f : 0.0f;
            if (y0 < 0.1f) { bandV(gr, v0, v1); bands.push_back({0, grH, v0, v1}); y0 = grH; }
            int nf = std::max(1, (int)std::lround((h - top - y0) / flH));
            float fh = (h - top - y0) / nf;
            for (int k = 0; k < nf; k++) {
                int bd = up;
                if (mat == M_BER_FACB) bd = (k == nf - 1 && nf >= 3) ? 3 : ((k + b.seed) % 2 ? 1 : 0);      // верхний этаж доходного дома - мансарда
                bandV(bd, v0, v1);
                bands.push_back({y0 + k * fh, y0 + (k + 1) * fh, v0, v1});
            }
            if (top > 0) bands.push_back({h - top, h, (3 * 256 + 2.0f) / 1024.0f, (3 * 256 + 118.0f) / 1024.0f});      // аттик с балюстрадой
        }
        if (single && b.style != 5) {                 // гладкий камень без окон: будки, переходы между корпусами
            mb.set(L_3D, M_BER_STONE, b.seed % 2 ? rgb(230, 228, 222) : rgb(220, 216, 208));
            for (const auto& r : b.rings) { size_t n = r.size(); for (size_t i = 0; i < n; i++) { V2 a = r[i], c = r[(i + 1) % n]; float dx = c.x - a.x, dz = c.z - a.z, len = std::hypot(dx, dz); if (len < 0.05f) continue;
                mb.quad(P3(a, y0), P3(c, y0), P3(c, h), P3(a, h), {0, 0}, {len / 2.4f, 0}, {len / 2.4f, (h - y0) / 2.4f}, {0, (h - y0) / 2.4f}, {dz / len, 0, -dx / len}); } }
        } else
        for (const auto& r : b.rings) { walls(r, mat, tint, bands, bay, b.minh > 2.5f ? b.minh : 0.0f); wallQuads += (int)(r.size() * bands.size()); }
        // шаг 5.34: мансарда у старых домов (скат по краю крыши), парапет у остальных
        if (b.minh < 2.5f && b.h > 6.0f && b.style != 5 && b.style != 6) {
            const bool old = b.style == 0 || b.style == 1;
            const float in = old ? 1.5f : 0.0f, up2 = old ? 1.7f : 0.0f;
            const Color mc = b.style == 1 ? (b.seed % 3 ? rgb(108, 112, 120) : rgb(150, 84, 66)) : rgb(124, 128, 134);
            for (size_t q = 0; q < b.rings.size(); q++) {
                const auto& r = b.rings[q]; size_t n = r.size(); if (n < 3) continue;
                if (!old) { mb.set(L_3D, M_BER_STONE, rgb(216, 212, 204)); for (size_t i = 0; i < n; i++) { V2 a = r[i], c = r[(i + 1) % n]; if (std::hypot(c.x - a.x, c.z - a.z) > 0.6f) mb.beam(P3(a, h + 0.25f), P3(c, h + 0.25f), 0.24f, 0.5f, 2.0f); } continue; }
                std::vector<V2> ins(n);
                for (size_t i = 0; i < n; i++) {
                    V2 p0 = r[(i + n - 1) % n], p1 = r[i], p2 = r[(i + 1) % n];
                    float ax = p1.x - p0.x, az = p1.z - p0.z, bx = p2.x - p1.x, bz = p2.z - p1.z, la = std::hypot(ax, az), lb = std::hypot(bx, bz);
                    if (la < 1e-3f || lb < 1e-3f) { ins[i] = p1; continue; }
                    // внутрь: нормаль наружу (dz, -dx), значит внутрь (-dz, dx)
                    float n1x = -az / la, n1z = ax / la, n2x = -bz / lb, n2z = bx / lb, mx = n1x + n2x, mz = n1z + n2z, ml = std::hypot(mx, mz);
                    if (ml < 0.2f) { ins[i] = {p1.x + n1x * in, p1.z + n1z * in}; continue; }
                    float k = in / std::max(0.35f, (mx * n1x + mz * n1z) / ml);
                    ins[i] = {p1.x + mx / ml * std::min(k, in * 2.5f), p1.z + mz / ml * std::min(k, in * 2.5f)};
                }
                mb.set(L_3D, M_BJ_ROOF, mc);
                for (size_t i = 0; i < n; i++) { V2 a = r[i], c = r[(i + 1) % n], a2 = ins[i], c2 = ins[(i + 1) % n]; float dx = c.x - a.x, dz = c.z - a.z, len = std::hypot(dx, dz); if (len < 0.3f) continue;
                    Vector3 nrm = {dz / len * 0.7f, 0.7f, -dx / len * 0.7f};
                    mb.quad(P3(a, h), P3(c, h), P3(c2, h + up2), P3(a2, h + up2), {0, 0}, {len / 2, 0}, {len / 2, 1.1f}, {0, 1.1f}, nrm);
                    mb.quad(P3(a2, h), P3(c2, h), P3(c2, h + up2), P3(a2, h + up2), {0, 0}, {len / 2, 0}, {len / 2, 0.8f}, {0, 0.8f}, {-dz / len, 0, dx / len}); }
            }
        }
        if (ledge && b.minh < 2.5f) {
            float yl = (mat == M_BER_FACA) ? h - 1.5f : (bands.size() >= 4 ? bands[bands.size() - 2].y1 : h);
            cornice(b.rings[0], yl, 0.42f, 0.3f, tint);
        }
        // шаг 5.34: кровли - тёмный рубероид, светлый гравий, у новых домов кое-где зелёная крыша
        { const int rk = b.seed % 7; const bool modern = b.style >= 2 && b.style != 6;
          if (modern && rk == 0 && b.h > 9.0f) mb.set(L_3D, M_GRASS, rgb(170, 190, 150));
          else if (rk < 3) mb.set(L_3D, M_ASPHALT_YARD, rgb(150, 152, 158));
          else if (rk < 5) mb.set(L_3D, M_ASPHALT_YARD, rgb(196, 196, 200));
          else mb.set(L_3D, M_CONCRETE, rgb(176, 178, 184));
          flat(b.rings, h, 4.0f); }
        if (b.minh > 2.5f) { mb.set(L_3D, M_CONCRETE, rgb(206, 204, 200)); flat(b.rings, b.minh, 4.0f, true); }
        // надстройки на крыше: лифтовые будки, вентиляция, световые фонари
        float area = (b.maxx - b.minx) * (b.maxz - b.minz);
        if (b.style != 5 && b.style != 6 && area > 500.0f && b.h > 9.0f) {
            RNG rr((uint32_t)b.seed * 131u + 7u);
            int want = std::min(6, 1 + (int)(area / 900.0f));
            for (int k = 0, tries = 0; k < want && tries < 40; tries++) {
                float x = rr.range(b.minx + 3.0f, b.maxx - 3.0f), z = rr.range(b.minz + 3.0f, b.maxz - 3.0f);
                float sx = rr.range(1.2f, 3.2f), sz = rr.range(1.2f, 2.6f);
                bool ok = inRing(b.rings[0], x - sx, z - sz) && inRing(b.rings[0], x + sx, z - sz) && inRing(b.rings[0], x + sx, z + sz) && inRing(b.rings[0], x - sx, z + sz);
                for (size_t q = 1; q < b.rings.size() && ok; q++) ok = !inRing(b.rings[q], x, z) && !inRing(b.rings[q], x - sx, z - sz) && !inRing(b.rings[q], x + sx, z + sz);
                if (!ok) continue;
                Frame Fr(BX + x, BZ + z, 0);
                if (k % 3 == 2) { mb.set(L_3D, M_GLASS, Color{170, 210, 230, 110}); mb.box(Fr, -sx, h, -sz, sx, h + 0.7f, sz, 2.0f, false); }
                else bxF(Fr, -sx, -sz, sx, sz, h, h + rr.range(1.2f, 2.6f), M_CONCRETE, k % 2 ? rgb(200, 200, 198) : rgb(186, 190, 196), 2.0f);
                k++;
            }
        }
    }

    // за краем карты город продолжается: кварталы-фон на севере, востоке и юге (на западе - лес Тиргартена)
    {
        RNG br(7301);
        auto block = [&](float x0, float z0, float x1, float z1) {
            float h = br.range(17.0f, 27.0f); int sd = br.irange(0, 999);
            std::vector<V2> ring = {{x0, z0}, {x1, z0}, {x1, z1}, {x0, z1}};
            float v0, v1; std::vector<Band> bands;
            const int mat = sd % 3 == 0 ? M_BER_FACC : sd % 3 == 1 ? M_BER_FACB : M_BER_FACA;
            bandV(mat == M_BER_FACC ? 1 : 2, v0, v1); bands.push_back({0, 4.4f, v0, v1});
            int nf = std::max(1, (int)((h - 4.4f) / 3.6f));
            for (int k = 0; k < nf; k++) { bandV(mat == M_BER_FACB ? (k == nf - 1 ? 3 : k % 2) : 0, v0, v1); bands.push_back({4.4f + k * (h - 4.4f) / nf, 4.4f + (k + 1) * (h - 4.4f) / nf, v0, v1}); }
            static const Color TB[4] = {{255, 250, 238, 255}, {244, 232, 214, 255}, {236, 228, 214, 255}, {250, 240, 220, 255}};
            walls(ring, mat, TB[sd % 4], bands, 3.3f, 0);
            mb.set(L_3D, M_CONCRETE, rgb(172, 170, 166)); flat({ring}, h, 4.0f);
        };
        const float SX = 82.0f, SZ = 66.0f;
        for (float z = -980.0f; z < 1120.0f; z += SZ) for (float x = -620.0f; x < 1120.0f; x += SX) {
            bool east = x > 735.0f, north = z < -640.0f - SZ && x > -560.0f, south = z > 820.0f && x > 70.0f;
            if (!east && !north && !south) continue;
            if (east && std::fabs(z + SZ * 0.5f - (209.0f - (x - 516.0f) * 0.106f)) < 52.0f) continue;      // створ Унтер-ден-Линден: вдали видна телебашня
            float jx = br.range(0, 6.0f), jz = br.range(0, 6.0f);
            block(x + jx, z + jz, x + SX - 16.0f - br.range(0, 5.0f), z + SZ - 15.0f - br.range(0, 4.0f));
        }
    }
    // ---------------------------------------------------------------- изгороди, ограды, стены
    for (const ber::Line& l : L.lines) {
        for (size_t i = 0; i + 1 < l.pts.size(); i++) {
            V2 p = l.pts[i], q = l.pts[i + 1]; float dx = q.x - p.x, dz = q.z - p.z, len = std::hypot(dx, dz); if (len < 0.1f) continue;
            if ((p.x < L.px0 - 60 || p.x > L.px1 + 60 || p.z < L.pz0 - 60 || p.z > L.pz1 + 60)) continue;
            Frame F(BX + p.x, BZ + p.z, std::atan2(dz, dx));
            if (l.kind == 0) { float h = l.h > 0.2f ? std::min(l.h, 2.2f) : 1.1f; bxF(F, -0.1f, -0.45f, len + 0.1f, 0.45f, 0, h, M_GRASS, rgb(120, 150, 100), 1.5f); }
            else if (l.kind == 2) { float h = l.h > 0.2f ? std::min(l.h, 3.0f) : 0.9f; bxF(F, 0, -0.16f, len, 0.16f, 0, h, M_BER_STONE, rgb(226, 222, 214), 2.0f); }
            else {
                float h = l.h > 0.2f ? std::min(l.h, 2.4f) : 1.3f;
                mb.set(L_3D, M_WHITE, darkM);
                mb.beam(P3(p, h), P3(q, h), 0.05f, 0.05f); mb.beam(P3(p, 0.25f), P3(q, 0.25f), 0.04f, 0.04f);
                int np = std::max(1, (int)(len / 1.2f));
                for (int k = 0; k <= np; k++) { V2 m = {p.x + dx * k / np, p.z + dz * k / np}; mb.beam(P3(m, 0), P3(m, k % 3 == 0 ? h + 0.12f : h), k % 3 == 0 ? 0.06f : 0.025f, k % 3 == 0 ? 0.06f : 0.025f); }
            }
        }
    }
    // ---------------------------------------------------------------- мемориал: поле стел. Высота растёт к середине поля и идёт волнами
    {
        float cx = 0, cz = 0; for (const Box& s : L.steles) { cx += s.x; cz += s.z; }
        if (!L.steles.empty()) { cx /= L.steles.size(); cz /= L.steles.size(); }
        mb.set(L_3D, M_CONCRETE, rgb(128, 130, 134));
        for (const Box& s : L.steles) {
            float d = std::hypot((s.x - cx) / 62.0f, (s.z - cz) / 58.0f);
            float h = std::clamp(0.25f + 4.3f * (1.0f - d * d) * (0.72f + 0.28f * std::sin(s.x * 0.21f) * std::cos(s.z * 0.17f)), 0.2f, 4.7f);
            Frame F(BX + s.x, BZ + s.z, s.ang);
            mb.box(F, -s.hf, 0, -s.hr, s.hf, h, s.hr, 2.0f, false);
        }
    }
    // ---------------------------------------------------------------- уличная мелочь
    auto nearLabel = [&](float x, float z, const char* word, float r) { for (const ber::Label& l : L.labels) if (l.cls == 1 && l.text.find(word) != std::string::npos && std::hypot(l.x - x, l.z - z) < r) return true; return false; };
    for (const ber::Pt& p : L.flags) {              // флагштоки: у посольств - флаги стран
        const BerUV* fl = p.k == 1 ? &BT_FLAG_EU : p.k == 2 ? &BT_FLAG_BERLIN : &BT_FLAG_DE;
        if (nearLabel(p.x, p.z, "Vereinigten Staaten", 70)) fl = &BT_FLAG_US; else if (nearLabel(p.x, p.z, "Vereinigten Königreichs", 60)) fl = &BT_FLAG_UK;
        else if (nearLabel(p.x, p.z, "Französischen", 60)) fl = &BT_FLAG_FR; else if (nearLabel(p.x, p.z, "Polen", 50)) fl = &BT_FLAG_PL; else if (nearLabel(p.x, p.z, "Russischen", 80)) fl = &BT_FLAG_RU;
        else if (p.k == 0 && ((int)(p.x * 7 + p.z * 3) & 3) == 0) fl = &BT_FLAG_EU;
        mb.set(L_3D, M_WHITE, steel); mb.beam(P3({p.x, p.z}, 0), P3({p.x, p.z}, 9.5f), 0.1f, 0.1f);
        float a = 0.5f + 0.4f * std::sin(p.x * 0.7f);
        aq(*fl, P3({p.x + 0.06f * std::cos(a), p.z + 0.06f * std::sin(a)}, 7.9f), P3({p.x + 2.5f * std::cos(a), p.z + 2.5f * std::sin(a)}, 7.9f), 1.5f);
    }
    for (const ber::Pt& p : L.bollards) {
        Frame F(BX + p.x, BZ + p.z, 0);
        if (p.k) bxF(F, -0.4f, -0.4f, 0.4f, 0.4f, 0, 0.6f, M_CONCRETE, rgb(200, 198, 192), 1.0f);
        else { mb.set(L_3D, M_WHITE, darkM); mb.cyl(F, 0, 0, 0, 0.95f, 0.09f, 0.07f, 6, 1.0f, true); }
    }
    for (const ber::Pt& p : L.info) {
        mb.set(L_3D, M_WHITE, darkM);
        for (float e : {-0.55f, 0.55f}) mb.beam(P3({p.x + e, p.z}, 0), P3({p.x + e, p.z}, 2.0f), 0.06f, 0.06f);
        aq(BT_INFO, P3({p.x - 0.55f, p.z}, 0.8f), P3({p.x + 0.55f, p.z}, 0.8f), 1.15f);
    }
    for (const ber::Pt& p : L.bikes) {
        mb.set(L_3D, M_WHITE, steel);
        for (int k = -1; k <= 1; k++) { float x = p.x + k * 0.8f; mb.beam(P3({x, p.z - 0.35f}, 0), P3({x, p.z - 0.35f}, 0.8f), 0.04f, 0.04f); mb.beam(P3({x, p.z + 0.35f}, 0), P3({x, p.z + 0.35f}, 0.8f), 0.04f, 0.04f); mb.beam(P3({x, p.z - 0.35f}, 0.8f), P3({x, p.z + 0.35f}, 0.8f), 0.04f, 0.04f); }
    }
    for (const ber::Pt& p : L.posts) {
        Frame F(BX + p.x, BZ + p.z, 0);
        if (p.k) {                  // афишная тумба
            mb.set(L_3D, M_CONCRETE, rgb(214, 210, 200)); mb.cyl(F, 0, 0, 0, 0.5f, 0.78f, 0.78f, 10, 1.0f, false); mb.cyl(F, 0, 0, 3.1f, 3.5f, 0.86f, 0.3f, 10, 1.0f, true);
            for (int k = 0; k < 8; k++) { float a0 = k * 0.7854f, a1 = a0 + 0.7854f;
                Vector3 A = F.at(std::cos(a0) * 0.72f, 0.5f, std::sin(a0) * 0.72f), B = F.at(std::cos(a1) * 0.72f, 0.5f, std::sin(a1) * 0.72f);
                BerUV t = BT_POSTERS; float du = (t.u1 - t.u0) / 6.0f; t.u0 += du * (k % 6); t.u1 = t.u0 + du;
                aq(t, B, A, 2.6f, true); }
        } else {                    // почтовый ящик
            bxF(F, -0.25f, -0.2f, 0.25f, 0.2f, 0.7f, 1.5f, M_WHITE, rgb(250, 204, 20), 1.0f, true);
            mb.set(L_3D, M_WHITE, darkM); mb.beam(F.at(0, 0, 0), F.at(0, 0.7f, 0), 0.08f, 0.08f);
        }
    }
    for (const ber::Label& u : L.subway) {           // вход в метро: ограждение лестницы и знаки на столбе
        if (u.x < L.px0 - 40 || u.x > L.px1 + 40 || u.z < L.pz0 - 40 || u.z > L.pz1 + 40) continue;
        Frame F(BX + u.x, BZ + u.z, 0);
        bxF(F, -0.5f, -0.5f, 0.5f, 0.5f, 0, 1.0f, M_BER_STONE, rgb(206, 204, 198), 1.5f);
        mb.set(L_3D, M_WHITE, darkM); mb.beam(F.at(0, 1.0f, 0), F.at(0, 4.2f, 0), 0.09f, 0.09f);
        const bool sbahn = u.text.find("S+U") != std::string::npos;
        aq(BT_SIGN_U, F.at(sbahn ? -0.92f : -0.45f, 3.3f, 0.06f), F.at(sbahn ? -0.02f : 0.45f, 3.3f, 0.06f), 0.9f);
        if (sbahn) aq(BT_SIGN_S, F.at(0.02f, 3.3f, 0.06f), F.at(0.92f, 3.3f, 0.06f), 0.9f);
        if (std::hypot(u.x - 409.4f, u.z - 223.7f) < 2.0f) {       // станция, с которой ездят в аэропорт
            aq(BT_STATION, F.at(-1.2f, 2.55f, 0.06f), F.at(1.2f, 2.55f, 0.06f), 0.36f);
            aq(BT_AIRPORT, F.at(-1.2f, 2.15f, 0.06f), F.at(1.2f, 2.15f, 0.06f), 0.36f);
        }
    }
    for (const ber::Label& q : L.stops) {            // остановка автобуса
        if (q.x < L.px0 - 40 || q.x > L.px1 + 40 || q.z < L.pz0 - 40 || q.z > L.pz1 + 40) continue;
        Frame F(BX + q.x, BZ + q.z, 0);
        mb.set(L_3D, M_WHITE, rgb(240, 214, 40)); mb.beam(F.at(0, 0, 0), F.at(0, 2.9f, 0), 0.07f, 0.07f);
        aq(BT_SIGN_H, F.at(-0.3f, 2.3f, 0.05f), F.at(0.3f, 2.3f, 0.05f), 0.6f);
    }
    for (const ber::Pt& p : L.fountains) {
        Frame F(BX + p.x, BZ + p.z, 0);
        mb.set(L_3D, M_BER_STONE, rgb(224, 220, 212)); mb.cyl(F, 0, 0, 0, 0.5f, 1.4f, 1.3f, 12, 1.5f, true);
        for (int k = 0; k < 2; k++) { float a = k * 1.5708f; aq(BT_JET, F.at(-0.5f * std::cos(a), 0.5f, -0.5f * std::sin(a)), F.at(0.5f * std::cos(a), 0.5f, 0.5f * std::sin(a)), 1.6f); }
    }
    // фонтаны-чаши, нарисованные на карте кругом (Парижская площадь): струя в середине
    for (const ber::Area& a : L.areas) {
        if (a.kind != 2 || a.surf == 9 || a.rings[0].size() < 8) continue;
        float cx = 0, cz = 0, r = 0; for (V2 p : a.rings[0]) { cx += p.x; cz += p.z; } cx /= a.rings[0].size(); cz /= a.rings[0].size();
        for (V2 p : a.rings[0]) r = std::max(r, std::hypot(p.x - cx, p.z - cz));
        if (r > 9.0f) continue;
        Frame F(BX + cx, BZ + cz, 0);
        mb.set(L_3D, M_BER_STONE, rgb(224, 220, 212));
        size_t n = a.rings[0].size();
        for (size_t i = 0; i < n; i++) { V2 p = a.rings[0][i], q = a.rings[0][(i + 1) % n]; mb.beam(P3(p, 0.2f), P3(q, 0.2f), 0.35f, 0.4f); }
        for (int k = 0; k < 2; k++) { float an = k * 1.5708f; aq(BT_JET, F.at(-0.9f * std::cos(an), 0.1f, -0.9f * std::sin(an)), F.at(0.9f * std::cos(an), 0.1f, 0.9f * std::sin(an)), 3.2f); }
    }
    for (const ber::Pt& p : L.memorials) {            // памятные камни и скульптуры
        if (p.x < L.px0 || p.x > L.px1 || p.z < L.pz0 || p.z > L.pz1 || ber::blocked(BX + p.x, BZ + p.z, 0.1f)) continue;
        if (std::hypot(p.x - L.soviet.x, p.z - L.soviet.z) < 45.0f) continue;
        Frame F(BX + p.x, BZ + p.z, rng.range(0, 3.1f));
        if (p.k == 2) bxF(F, -0.35f, -0.16f, 0.35f, 0.16f, 0, 1.3f, M_BER_STONE, rgb(180, 178, 174), 1.0f);
        else { bxF(F, -0.4f, -0.4f, 0.4f, 0.4f, 0, 0.5f, M_BER_STONE, rgb(214, 210, 204), 1.0f); mb.set(L_3D, M_WHITE, rgb(92, 110, 96)); mb.cyl(F, 0, 0, 0.5f, 1.9f, 0.22f, 0.12f, 6, 1.0f, true); }
    }
    // указатели улиц: белая табличка на столбе у начала названной улицы
    {
        std::vector<V2> placed;
        for (int k = 0; k < (int)(sizeof(BT_STREET) / sizeof(BT_STREET[0])); k++) {
            int cnt = 0;
            for (const ber::Label& l : L.labels) {
                if (l.cls != 0 || l.text != BT_STREET_NAME[k] || cnt >= 3) continue;
                if (l.x < L.px0 + 5 || l.x > L.px1 - 5 || l.z < L.pz0 + 5 || l.z > L.pz1 - 5) continue;
                bool close = false; for (V2 q : placed) if (std::hypot(q.x - l.x, q.z - l.z) < 60.0f) close = true;
                if (close) continue;
                // ближайшая улица: столб ставим у её края
                float best = 1e9f; V2 at = {l.x, l.z}; float ang = 0;
                for (const ber::Road& r : L.roads) { if (r.kind > 4) continue; for (size_t i = 0; i + 1 < r.pts.size(); i++) { V2 p = r.pts[i], q = r.pts[i + 1]; float dx = q.x - p.x, dz = q.z - p.z, len = std::hypot(dx, dz); if (len < 0.5f) continue;
                    float t = std::clamp(((l.x - p.x) * dx + (l.z - p.z) * dz) / (len * len), 0.0f, 1.0f); float cx2 = p.x + dx * t, cz2 = p.z + dz * t, d = std::hypot(l.x - cx2, l.z - cz2);
                    if (d < best) { best = d; at = {cx2 - dz / len * (r.w * 0.5f + 1.2f), cz2 + dx / len * (r.w * 0.5f + 1.2f)}; ang = std::atan2(dz, dx); } } }
                if (best > 12.0f || ber::blocked(BX + at.x, BZ + at.z, 0.2f)) continue;
                Frame F(BX + at.x, BZ + at.z, ang);
                mb.set(L_3D, M_WHITE, steel); mb.beam(F.at(0, 0, 0), F.at(0, 3.0f, 0), 0.06f, 0.06f);
                aq(*BT_STREET[k], F.at(-0.02f, 2.6f, 0), F.at(1.45f, 2.6f, 0), 0.2f);
                placed.push_back({l.x, l.z}); cnt++;
            }
        }
    }
    // рельсы городской железной дороги на виадуке
    for (const ber::Line& l : L.rails) {
        for (size_t i = 0; i + 1 < l.pts.size(); i++) {
            V2 p = l.pts[i], q = l.pts[i + 1]; float dx = q.x - p.x, dz = q.z - p.z, len = std::hypot(dx, dz); if (len < 0.5f) continue;
            float nx = -dz / len * 0.72f, nz = dx / len * 0.72f;
            mb.set(L_3D, M_WHITE, rgb(70, 66, 62));
            for (float sg : {-1.0f, 1.0f}) mb.beam(P3({p.x + nx * sg, p.z + nz * sg}, 7.2f), P3({q.x + nx * sg, q.z + nz * sg}, 7.2f), 0.08f, 0.14f);
        }
    }
    // ---------------------------------------------------------------- шаг 5.31: свет фонарей, указатели «в аэропорт», столики кафе, подсветка памятников
    for (const ber::Pt& p : L.lamps) if (p.k == 0 && p.x > L.px0 - 80 && p.x < L.px1 + 80 && p.z > L.pz0 - 80 && p.z < L.pz1 + 80)
        glow(mb, {BX + p.x, 0, BZ + p.z}, 7.5f, {BX + p.x, 7.0f, BZ + p.z}, 0.9f, rgb(255, 214, 150));
    for (size_t e = 0; e < L.exits.size(); e++) {
        V2 q = L.exits[e];
        float bx = q.x + 1.6f, bz = q.z;
        for (float rr = 1.6f; rr < 4.0f; rr += 0.6f) { bool ok = false; for (int k = 0; k < 8 && !ok; k++) { float a = k * 0.7854f; if (!ber::blocked(BX + q.x + std::cos(a) * rr, BZ + q.z + std::sin(a) * rr, 0.5f)) { bx = q.x + std::cos(a) * rr; bz = q.z + std::sin(a) * rr; ok = true; } } if (ok) break; }
        Frame F(BX + bx, BZ + bz, 0.4f);
        bxF(F, -0.42f, -0.2f, 0.42f, 0.2f, 0, 5.2f, M_WHITE, rgb(20, 70, 160), 1.0f);
        aq(BT_TOTEM, F.at(-0.42f, 1.0f, 0.215f), F.at(0.42f, 1.0f, 0.215f), 1.68f, false);
        aq(BT_TOTEM, F.at(0.42f, 1.0f, -0.215f), F.at(-0.42f, 1.0f, -0.215f), 1.68f, false);
        aq(BT_TOTEM, F.at(-0.42f, 3.2f, 0.215f), F.at(0.42f, 3.2f, 0.215f), 1.68f, false);
        aq(BT_TOTEM, F.at(0.42f, 3.2f, -0.215f), F.at(-0.42f, 3.2f, -0.215f), 1.68f, false);
        mb.set(L_3D, M_EMISSIVE, rgb(120, 190, 255)); mb.box(F, -0.46f, 5.2f, -0.24f, 0.46f, 5.5f, 0.24f, 1.0f, true);
        glow(mb, {BX + bx, 0, BZ + bz}, 6.0f, {BX + bx, 5.35f, BZ + bz}, 1.6f, rgb(140, 190, 255));
    }
    for (const ber::Pt& t : L.terraces) {           // два столика под зонтом
        Frame F(BX + t.x, BZ + t.z, t.a);
        static const Color PC[4] = {{200, 50, 50, 255}, {250, 250, 240, 255}, {40, 110, 80, 255}, {240, 180, 40, 255}};
        for (float e : {-1.2f, 1.2f}) {
            mb.set(L_3D, M_WHITE, rgb(236, 236, 232)); mb.cyl(F, e, 0, 0.72f, 0.76f, 0.42f, 0.42f, 10, 1.0f, true);
            mb.set(L_3D, M_WHITE, darkM); mb.cyl(F, e, 0, 0, 0.72f, 0.04f, 0.04f, 5, 1.0f, false);
            for (float cz : {-0.72f, 0.72f}) { bxF(F, e - 0.2f, cz - 0.2f, e + 0.2f, cz + 0.2f, 0.42f, 0.46f, M_WOOD, rgb(176, 132, 84), 1.0f, true);
                bxF(F, e - 0.2f, cz + (cz > 0 ? 0.16f : -0.2f), e + 0.2f, cz + (cz > 0 ? 0.2f : -0.16f), 0.46f, 0.9f, M_WOOD, rgb(176, 132, 84), 1.0f);
                for (float a : {-0.17f, 0.17f}) for (float bq : {-0.17f, 0.17f}) bxF(F, e + a - 0.02f, cz + bq - 0.02f, e + a + 0.02f, cz + bq + 0.02f, 0, 0.42f, M_WHITE, darkM, 1.0f); }
        }
        mb.set(L_3D, M_WHITE, darkM); mb.cyl(F, 0, 0, 0, 2.5f, 0.035f, 0.035f, 5, 1.0f, false);
        mb.set(L_3D, M_WHITE, PC[t.k % 4]);
        Vector3 ap = F.at(0, 2.75f, 0);
        for (int k = 0; k < 8; k++) { float a0 = k * 0.7854f, a1 = a0 + 0.7854f; Vector3 p0 = F.at(std::cos(a0) * 2.1f, 2.3f, std::sin(a0) * 2.1f), p1 = F.at(std::cos(a1) * 2.1f, 2.3f, std::sin(a1) * 2.1f);
            mb.tri(p0, p1, ap, {0, 0}, {1, 0}, {0.5f, 1}, UP); mb.tri(p0, p1, ap, {0, 0}, {1, 0}, {0.5f, 1}, Vector3{0, -1, 0}); }
    }
    {   // подсветка памятников ночью: большие мягкие пятна света на фасадах и на земле перед ними
        const Color warm = rgb(255, 214, 150);
        const ber::Box& g = L.gate;
        Frame G(BX + g.x, BZ + g.z, g.ang);
        for (float t : {-6.6f, 6.6f}) for (float s = -12.0f; s <= 12.1f; s += 8.0f) { Vector3 gp = G.at(t * 1.8f, 0, s); glow(mb, gp, 12.0f, G.at(t, 9.0f, s), 9.0f, warm); }
        const ber::Box& R = L.reichstag;
        Frame FR(BX + R.x, BZ + R.z, R.ang);
        for (float f = -54.0f; f <= 54.1f; f += 18.0f) { glow(mb, FR.at(f, 0, -R.hr - 9.0f), 14.0f, FR.at(f, 12.0f, -R.hr - 4.2f), 12.0f, warm); glow(mb, FR.at(f, 0, R.hr + 8.0f), 12.0f, FR.at(f, 12.0f, R.hr + 0.6f), 11.0f, warm); }
        for (float r = -36.0f; r <= 36.1f; r += 18.0f) for (float sg : {-1.0f, 1.0f}) glow(mb, FR.at(sg * (R.hf + 8.0f), 0, r), 12.0f, FR.at(sg * (R.hf + 0.6f), 12.0f, r), 11.0f, warm);
        glow(mb, {BX - 6.0f, 26.5f, BZ + 1.0f}, 1.0f, {BX - 6.0f, 36.0f, BZ + 1.0f}, 20.0f, rgb(190, 220, 255));      // купол светится изнутри
        V2 sp = ber::sovietPoint(-4.0f, 0.0f);
        glow(mb, {BX + sp.x, 0, BZ + sp.z + 8.0f}, 14.0f, {BX + sp.x, 12.0f, BZ + sp.z + 2.6f}, 10.0f, warm);
    }
#include "berlin_lm.inc"
    printf("BERLIN mesh: wall quads %d\n", wallQuads);
}
