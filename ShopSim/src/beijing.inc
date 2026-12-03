// Шаг 5.32: Пекин, площадь Тяньаньмэнь - сетка. Основа та же, что у Берлина (berlin.inc): земля с вырезом под воду,
// рвы и каналы ниже берега с мраморными перилами, газоны, улицы с разметкой, здания по контурам. Своё: серые дома хутунов
// под черепицей, красные дворцовые стены, здания у площади; ворота и залы - по частям зданий с крышами (beijing_lm.inc).
void buildBeijing(City& city, MeshBuilder& mb) {
    using namespace bj;
    const bj::Layout& L = layout();
    if (!L.ok) return;
    auto P3 = [&](V2 p, float y) { return Vector3{JX + p.x, y, JZ + p.z}; };
    auto toW = [&](const std::vector<V2>& p) { std::vector<V2> w; w.reserve(p.size()); for (V2 q : p) w.push_back({JX + q.x, JZ + q.z}); return w; };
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
    auto aq = [&](const BjUV& t, Vector3 a, Vector3 b, float h, bool two = true) {
        Vector3 n = Vector3Normalize({-(b.z - a.z), 0, b.x - a.x});       // с этой стороны a - слева, надпись читается
        mb.set(L_3D, M_BJ_ATLAS, WHITE);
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
        for (const bj::GTile& g : L.gtiles) if (g.ix >= 0 && g.iz >= 0 && g.ix < L.gnx && g.iz < L.gnz) special[(size_t)g.iz * L.gnx + g.ix] = 1;
        mb.set(L_GROUND, M_ASPHALT_YARD, rgb(214, 214, 216));       // шаг 5.34: дворы и переулки - серая плитка, не бежевая
        for (int iz = 0; iz < L.gnz; iz++) for (int ix = 0; ix < L.gnx; ix++) {
            if (special[(size_t)iz * L.gnx + ix]) continue;
            float x0 = L.gx0 + ix * L.gs, z0 = L.gz0 + iz * L.gs, x1 = x0 + L.gs, z1 = z0 + L.gs;
            Vector3 a = P3({x0, z0}, 0), b = P3({x0, z1}, 0), c = P3({x1, z1}, 0), d = P3({x1, z0}, 0);
            mb.quad(a, b, c, d, {a.x / 3, a.z / 3}, {b.x / 3, b.z / 3}, {c.x / 3, c.z / 3}, {d.x / 3, d.z / 3}, UP);
        }
        for (const bj::GTile& g : L.gtiles) for (const auto& part : g.parts) flat(part, 0, 3.0f);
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
    for (const bj::Road& r : L.roads) if (r.bridge) for (size_t i = 0; i + 1 < r.pts.size(); i++) deckSegs.push_back({r.pts[i], r.pts[i + 1], r.w * 0.5f + 1.5f});
    auto onDeck = [&](V2 c) {
        for (const DeckSeg& d : deckSegs) {
            float ex = d.b.x - d.a.x, ez = d.b.z - d.a.z, l2 = ex * ex + ez * ez, t = l2 > 1e-6f ? std::clamp(((c.x - d.a.x) * ex + (c.z - d.a.z) * ez) / l2, 0.0f, 1.0f) : 0.0f;
            if (std::hypot(c.x - d.a.x - ex * t, c.z - d.a.z - ez * t) < d.hw) return true;
        }
        for (const bj::Area& a : L.areas) {
            if (a.kind != 6) continue;
            bool in = false;
            for (const auto& r : a.rings) { size_t n = r.size(); for (size_t i = 0; i < n; i++) { V2 p = r[i], q = r[(i + 1) % n]; if ((p.z > c.z) != (q.z > c.z) && c.x < p.x + (q.x - p.x) * (c.z - p.z) / (q.z - p.z)) in = !in; } }
            if (in) return true;
        }
        return false;
    };
    for (const bj::Area& a : L.areas) {
        if (a.kind != 2 || a.surf != 9) continue;
        mb.set(L_GROUND, M_BER_WATER, rgb(255, 255, 255));
        flat(a.rings, WATER_Y, 9.0f);
        for (const auto& r : a.rings) {
            size_t n = r.size();
            for (size_t i = 0; i < n; i++) {
                V2 p = r[i], q = r[(i + 1) % n];
                float dx = q.x - p.x, dz = q.z - p.z, len = std::hypot(dx, dz);
                if (len < 0.05f || p.x > 715 || p.x < -760 || p.z < -890 || p.z > 795) continue;
                Vector3 nrm = {-dz / len, 0, dx / len};           // внутрь русла
                Vector3 A = P3(p, WATER_Y - 0.4f), B = P3(q, WATER_Y - 0.4f), C = P3(q, 0.02f), D = P3(p, 0.02f);
                mb.set(L_3D, M_BER_STONE, rgb(214, 210, 204));
                mb.quad(A, B, C, D, {0, 0}, {len / 2.4f, 0}, {len / 2.4f, 1.5f}, {0, 1.5f}, nrm);
                mb.quad(A, B, C, D, {0, 0}, {len / 2.4f, 0}, {len / 2.4f, 1.5f}, {0, 1.5f}, Vector3Negate(nrm));
                bool play = p.x > L.px0 - 30 && p.x < L.px1 + 30 && p.z > L.pz0 - 30 && p.z < L.pz1 + 30;
                if (!play) continue;
                mb.set(L_3D, M_WHITE, rgb(236, 232, 224));          // перила белого мрамора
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
        for (const bj::Area& a : L.areas) {
            if ((a.kind == 1) != (pass == 0)) continue;
            switch (a.kind) {
            case 0: mb.set(L_GREEN, M_GRASS, rgb(236, 250, 226)); flat(a.rings, 0, 4.0f); break;
            case 1: mb.set(L_GREEN, M_GRASS, rgb(176, 196, 160)); flat(a.rings, 0, 4.0f); break;
            case 2: if (a.surf != 9) { mb.set(L_HARD, M_BER_WATER, rgb(210, 236, 246)); flat(a.rings, 0, 6.0f); } break;
            case 3: if (a.surf == 2) mb.set(L_HARD, M_PAVERS, rgb(222, 226, 236)); else if (a.surf == 0) mb.set(L_HARD, M_ASPHALT_YARD, rgb(226, 226, 226)); else mb.set(L_HARD, M_PAVING, rgb(222, 228, 240));       // шаг 5.34: светло-серый гранит
                    flat(a.rings, 0, a.surf == 2 ? 2.5f : 3.0f); break;
            case 4: mb.set(L_HARD, M_ASPHALT_YARD, rgb(214, 214, 216)); flat(a.rings, 0, 5.0f); break;
            case 5: mb.set(L_GREEN, M_GRASS, rgb(214, 244, 190)); flat(a.rings, 0, 4.0f); break;        // шаг 5.34: цветник - зелень, а не голая земля
            case 7: mb.set(L_HARD, M_SAND, rgb(250, 240, 214)); flat(a.rings, 0, 3.0f); break;
            case 8: mb.set(L_HARD, M_CONCRETE, rgb(204, 200, 192)); flat(a.rings, 0, 4.0f); break;      // пустырь: щебень
            default: break;
            }
        }
    // мосты: настил пишет глубину, чтобы стенки набережной под ним не просвечивали; парапеты
    for (const bj::Area& a : L.areas) if (a.kind == 6) { mb.set(L_GROUND, M_CONCRETE, rgb(214, 212, 206)); flat(a.rings, 0.03f, 3.0f); }
    for (const bj::Road& r : L.roads) {
        if (!r.bridge || r.kind > 5) continue;
        std::vector<V2> w = toW(r.pts);
        mb.set(L_GROUND, M_CONCRETE, rgb(214, 212, 206));
        for (size_t i = 0; i + 1 < r.pts.size(); i++) {
            V2 p = r.pts[i], q = r.pts[i + 1]; float dx = q.x - p.x, dz = q.z - p.z, len = std::hypot(dx, dz); if (len < 0.05f) continue;
            float hw = r.w * 0.5f + 1.3f, nx = -dz / len * hw, nz = dx / len * hw;
            Vector3 A = P3({p.x + nx, p.z + nz}, 0.03f), B = P3({p.x - nx, p.z - nz}, 0.03f), C = P3({q.x - nx, q.z - nz}, 0.03f), D = P3({q.x + nx, q.z + nz}, 0.03f);
            mb.quad(A, B, C, D, {0, 0}, {2 * hw / 3, 0}, {2 * hw / 3, len / 3}, {0, len / 3}, UP);
            if (bj::onWater((p.x + q.x) * 0.5f, (p.z + q.z) * 0.5f)) {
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
            const bj::Road& r = L.roads[i];
            if (r.bridge || r.steps) continue;
            if (r.kind <= 2) { mb.set(L_3D, M_CONCRETE, rgb(200, 197, 190)); made += curb::emit(mb, toW(r.pts), r.w * 0.5f + 0.03f, 0.19f, 0.13f, ix, (int)i, 0.35f); }
            else if ((r.kind == 4 || r.kind == 5) && (r.surf == 1 || r.surf == 2) && r.lanes >= 0) { mb.set(L_3D, M_CONCRETE, rgb(176, 172, 164)); made += curb::emit(mb, toW(r.pts), r.w * 0.5f - 0.03f, 0.09f, 0.06f, ix, (int)i + 100000, 0.12f); }
        }
        printf("CURBS beijing: %d pieces\n", made);
    }
    for (const bj::Road& r : L.roads) {
        std::vector<V2> w = toW(r.pts);
        switch (r.kind) {
        case 4: case 5: case 7: case 9:
            if (r.surf == 3) mb.set(L_PATH, M_CONCRETE, rgb(240, 230, 206)); else if (r.surf == 2) mb.set(L_PATH, M_PAVERS, rgb(236, 230, 220));
            else if (r.surf == 0) mb.set(L_PATH, M_ASPHALT_YARD, rgb(228, 228, 228)); else mb.set(L_PATH, M_PAVING, rgb(246, 240, 230));
            if (r.lanes < 0) mb.set(L_PATH, M_PAVERS, rgb(214, 208, 204));       // шаг 5.34: тротуар вдоль улицы - серая брусчатка
            strip(mb, w, r.w, 2.5f, true);
            if (r.lanes < 0 && r.pts.size() >= 2) {
                mb.set(L_MARK, M_WHITE, rgb(232, 196, 70)); strip(mb, w, 0.32f, 1.0f, false);      // жёлтая тактильная полоса
                mb.set(L_KERB, M_CONCRETE, rgb(190, 188, 184)); strip(mb, w, r.w + 0.5f, 3.0f, true);
                if (r.lanes == -1) {                    // у проспекта - белое ограждение вдоль проезжей части
                    const float sd = r.oneway ? 1.0f : -1.0f;
                    mb.set(L_3D, M_WHITE, rgb(244, 244, 240));
                    float acc = 0;
                    for (size_t i = 0; i + 1 < r.pts.size(); i++) { V2 p = r.pts[i], q = r.pts[i + 1]; float dx = q.x - p.x, dz = q.z - p.z, len = std::hypot(dx, dz); if (len < 0.5f) continue;
                        V2 o = {dz / len * 1.72f * sd, -dx / len * 1.72f * sd}; V2 a = {p.x + o.x, p.z + o.z}, b = {q.x + o.x, q.z + o.z};
                        mb.beam(P3(a, 0.95f), P3(b, 0.95f), 0.05f, 0.06f); mb.beam(P3(a, 0.35f), P3(b, 0.35f), 0.04f, 0.05f);
                        for (float t = (3.0f - acc); t < len; t += 3.0f) { if (t < 0) continue; V2 m = {a.x + dx * t / len, a.z + dz * t / len}; mb.beam(P3(m, 0), P3(m, 1.05f), 0.07f, 0.07f); }
                        acc = std::fmod(acc + len, 3.0f); }
                }
            }
            if (r.steps) { mb.set(L_MARK, M_WHITE, rgb(150, 146, 140)); float acc = 0;
                for (size_t i = 0; i + 1 < r.pts.size(); i++) { V2 p = r.pts[i], q = r.pts[i + 1]; float dx = q.x - p.x, dz = q.z - p.z, len = std::hypot(dx, dz); if (len < 0.05f) continue;
                    for (float s = 0.2f - acc; s < len; s += 0.45f) { if (s < 0) continue; V2 m = {p.x + dx * s / len, p.z + dz * s / len}; float nx = -dz / len * r.w * 0.5f, nz = dx / len * r.w * 0.5f, ex = dx / len * 0.05f, ez = dz / len * 0.05f;
                        mb.quad(P3({m.x + nx - ex, m.z + nz - ez}, 0), P3({m.x - nx - ex, m.z - nz - ez}, 0), P3({m.x - nx + ex, m.z - nz + ez}, 0), P3({m.x + nx + ex, m.z + nz + ez}, 0), {0, 0}, {1, 0}, {1, 1}, {0, 1}, UP); }
                    acc = std::fmod(acc + len, 0.45f); } }
            break;
        case 6: mb.set(L_PATH, M_ASPHALT_YARD, rgb(226, 150, 140)); strip(mb, w, r.w, 2.5f, true); break;
        case 3: mb.set(L_YARD, r.surf == 2 ? M_PAVERS : r.surf == 1 ? M_PAVING : M_ASPHALT_YARD, r.surf == 2 ? rgb(230, 224, 214) : r.surf == 1 ? rgb(236, 230, 220) : rgb(222, 222, 222)); strip(mb, w, r.w, 3.0f, true); break;
        case 0: case 1: case 2:
            mb.set(L_KERB, M_CONCRETE, rgb(206, 204, 200)); strip(mb, w, r.w + 1.4f, 3.0f, true);      // бордюр и полоса под деревья и столбы
            if (r.surf == 2) mb.set(L_ROAD, M_PAVERS, rgb(214, 210, 204)); else mb.set(L_ROAD, M_ASPHALT, rgb(214, 214, 218));
            strip(mb, w, r.w, 5.0f, true);
            break;
        default: break;
        }
    }
    // разметка: осевая на двусторонних улицах, границы полос на односторонних
    mb.set(L_MARK, M_WHITE, rgb(240, 240, 236));
    for (const bj::Road& r : L.roads) {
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
    for (const bj::Pt& c : L.crossings) {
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
    // прямоугольник вокруг контура по самой длинной стороне и крыши по нему: 2 двускатная, 3 вальмовая, 4 шатровая
    struct Obb { float cx, cz, ax, az, hf, hr; };
    auto obbOf = [&](const std::vector<V2>& r) {
        float bl = 0, ax = 1, az = 0;
        for (size_t i = 0; i < r.size(); i++) { V2 p = r[i], q = r[(i + 1) % r.size()]; float l = std::hypot(q.x - p.x, q.z - p.z); if (l > bl) { bl = l; ax = (q.x - p.x) / l; az = (q.z - p.z) / l; } }
        float f0 = 1e9f, f1 = -1e9f, r0 = 1e9f, r1 = -1e9f;
        for (V2 p : r) { float f = p.x * ax + p.z * az, rr = -p.x * az + p.z * ax; f0 = std::min(f0, f); f1 = std::max(f1, f); r0 = std::min(r0, rr); r1 = std::max(r1, rr); }
        float fm = (f0 + f1) * 0.5f, rm = (r0 + r1) * 0.5f;
        return Obb{fm * ax - rm * az, fm * az + rm * ax, ax, az, (f1 - f0) * 0.5f, (r1 - r0) * 0.5f};
    };
    auto ringArea = [](const std::vector<V2>& r) { float a = 0; for (size_t i = 0; i < r.size(); i++) { V2 p = r[i], q = r[(i + 1) % r.size()]; a += p.x * q.z - q.x * p.z; } return std::fabs(a) * 0.5f; };
    auto roofBox = [&](const Obb& o, int shape, bool ridgeAlongF, float y0, float rh, Color roofC, Color wallC, float ov) {
        V2 f = {o.ax, o.az}, r = {-o.az, o.ax}; float hf = o.hf, hr = o.hr;
        if (!ridgeAlongF) { std::swap(f, r); std::swap(hf, hr); r = {-r.x, -r.z}; }
        auto P = [&](float a, float b, float y) { return Vector3{JX + o.cx + f.x * a + r.x * b, y, JZ + o.cz + f.z * a + r.z * b}; };
        const float rl = shape == 2 ? hf + ov : shape == 3 ? std::max(0.0f, hf - hr) : 0.0f, yo = y0 - rh * ov / std::max(hr, 0.5f);
        Vector3 A = P(-hf - ov, -hr - ov, yo), B = P(hf + ov, -hr - ov, yo), C = P(hf + ov, hr + ov, yo), D = P(-hf - ov, hr + ov, yo), R0 = P(-rl, 0, y0 + rh), R1 = P(rl, 0, y0 + rh);
        const float us = 2.0f, sl = std::hypot(hr + ov, rh) / us;
        mb.set(L_3D, M_BJ_ROOF, roofC);
        mb.quad(A, B, R1, R0, {0, 0}, {2 * hf / us, 0}, {(hf + rl) / us, sl}, {(hf - rl) / us, sl}, {-r.x * 0.5f, 1, -r.z * 0.5f});
        mb.quad(C, D, R0, R1, {0, 0}, {2 * hf / us, 0}, {(hf + rl) / us, sl}, {(hf - rl) / us, sl}, {r.x * 0.5f, 1, r.z * 0.5f});
        if (shape == 2) {
            mb.set(L_3D, M_PLASTER, wallC);
            for (float e : {-1.0f, 1.0f}) mb.tri(P(e * hf, -hr, y0), P(e * hf, hr, y0), P(e * hf, 0, y0 + rh), {0, 0}, {1, 0}, {0.5f, 1}, {f.x * e, 0, f.z * e});
        } else {
            mb.tri(D, A, R0, {0, 0}, {2 * hr / us, 0}, {hr / us, sl}, {-f.x * 0.5f, 1, -f.z * 0.5f});
            mb.tri(B, C, R1, {0, 0}, {2 * hr / us, 0}, {hr / us, sl}, {f.x * 0.5f, 1, f.z * 0.5f});
        }
        mb.set(L_3D, M_PLASTER, rgb(120, 60, 50));       // подшивка свеса
        mb.quad(A, B, C, D, {0, 0}, {1, 0}, {1, 1}, {0, 1}, {0, -1, 0});
    };
    // шаг 5.41: сквозные проёмы в стенах построек там, где сквозь них пробит проход (порталы): стены режет MeshBuilder
    static const float HOLE_HW = 0.98f, HOLE_H = 2.58f;
    std::vector<MeshBuilder::WallCut> bjCuts;
    for (size_t pi = 0; pi < L.passHole.size(); pi++) {
        if (L.passHole[pi].size() < 2) continue;
        const V2 a = L.passHole[pi][0], b = L.passHole[pi][1]; const float dx = b.x - a.x, dz = b.z - a.z, len = std::hypot(dx, dz); if (len < 0.2f) continue;
        bjCuts.push_back({JX + a.x, JZ + a.z, dx / len, dz / len, -0.06f, len + 0.06f, HOLE_HW, -50.0f, HOLE_H});
    }
    mb.cutCount = 0;
    mb.cuts = &bjCuts;
    int wallQuads = 0;
    for (const bj::Bld& b : L.blds) {
        if (b.special) continue;
        float h = std::max(2.6f, b.h), y0 = b.minh > 2.5f * bj::SC ? b.minh : 0.0f;
        std::vector<Band> bands;
        float v0, v1;
        int mat = M_BJ_FAC; Color tint = WHITE; float bay = 3.4f;
        static const Color TG[4] = {{255, 255, 255, 255}, {236, 236, 240, 255}, {250, 244, 236, 255}, {226, 228, 232, 255}};
        if (b.style == 8) {                         // красная дворцовая стена с жёлтой черепицей поверху
            for (const auto& r : b.rings) {
                size_t n = r.size();
                for (size_t i = 0; i < n; i++) { V2 a = r[i], c = r[(i + 1) % n]; float dx = c.x - a.x, dz = c.z - a.z, len = std::hypot(dx, dz); if (len < 0.05f) continue;
                    Vector3 nrm = {dz / len, 0, -dx / len};
                    mb.set(L_3D, M_PLASTER, rgb(196, 62, 48)); mb.quad(P3(a, 1.2f), P3(c, 1.2f), P3(c, h), P3(a, h), {0, 0}, {len / 3, 0}, {len / 3, h / 3}, {0, h / 3}, nrm);
                    mb.set(L_3D, M_BER_STONE, rgb(206, 200, 190)); mb.quad(P3(a, 0), P3(c, 0), P3(c, 1.2f), P3(a, 1.2f), {0, 0}, {len / 2.4f, 0}, {len / 2.4f, 0.5f}, {0, 0.5f}, nrm); }
            }
            cornice(b.rings[0], h + 0.35f, 0.5f, 0.35f, rgb(236, 176, 70));
            mb.set(L_3D, M_BJ_ROOF, rgb(236, 176, 70)); flat(b.rings, h + 0.35f, 2.0f);
            continue;
        }
        const V2 bc0 = b.rings[0][0];
        const bool palaceZone = (std::fabs(bc0.x) < 268.0f && bc0.z < -560.0f) || (std::fabs(bc0.x) < 112.0f && bc0.z < -256.0f);       // шаг 5.35: Запретный город
        if (b.style == 9 || (palaceZone && h < 9.0f)) {       // хутун: серый кирпич, двускатная серая черепица; во дворце - красные стены и жёлтая черепица
            const float wh = palaceZone ? std::clamp(h, 3.6f, 5.2f) : 3.3f;
            if (palaceZone) {
                mb.set(L_3D, M_BJ_PALACE, WHITE);
                for (const auto& r : b.rings) { size_t n = r.size();
                    for (size_t i = 0; i < n; i++) { V2 a = r[i], c = r[(i + 1) % n]; float dx = c.x - a.x, dz = c.z - a.z, len = std::hypot(dx, dz); if (len < 0.05f) continue;
                        float bays = std::max(1.0f, std::round(len / (wh * 0.58f)));
                        mb.quad(P3(a, 0), P3(c, 0), P3(c, wh), P3(a, wh), {0, 1}, {bays * 0.5f, 1}, {bays * 0.5f, 0}, {0, 0}, {dz / len, 0, -dx / len}); } }
            }
            else { bandV(0, v0, v1); bands.push_back({0, wh, v0, v1});
                for (const auto& r : b.rings) walls(r, mat, TG[b.seed % 4], bands, 3.2f, 0); }
            const Color roofC = palaceZone ? rgb(238, 178, 66) : rgb(150, 152, 158), ridgeC = palaceZone ? rgb(214, 150, 50) : rgb(96, 98, 104);
            Obb o = obbOf(b.rings[0]);
            if (b.rings.size() == 1 && ringArea(b.rings[0]) > 3.2f * o.hf * o.hr && o.hr > 1.0f) {
                const float rh = std::min(palaceZone ? 3.0f : 2.2f, o.hr * 0.55f);
                roofBox(o, 2, true, wh, rh, roofC, palaceZone ? rgb(176, 52, 40) : rgb(150, 152, 156), palaceZone ? 0.8f : 0.45f);
                mb.set(L_3D, M_BJ_ROOF, ridgeC);          // шаг 5.34: конёк с приподнятыми концами
                V2 e0 = {o.cx - o.ax * (o.hf + 0.45f), o.cz - o.az * (o.hf + 0.45f)}, e1 = {o.cx + o.ax * (o.hf + 0.45f), o.cz + o.az * (o.hf + 0.45f)};
                mb.beam(P3(e0, wh + rh + 0.08f), P3(e1, wh + rh + 0.08f), 0.26f, 0.2f);
                for (V2 e : {e0, e1}) mb.beam(P3(e, wh + rh + 0.1f), P3(e, wh + rh + 0.42f), 0.26f, 0.22f);
            }
            else { mb.set(L_3D, M_BJ_ROOF, roofC); flat(b.rings, wh + 0.02f, 2.0f); }
            wallQuads += (int)b.rings[0].size();
            continue;
        }
        int up = 0, gr = 1; float flH = 3.6f, grH = 4.6f; bool ledge = false, single = false;
        switch (b.style) {
        case 11: up = 1; gr = 2; flH = 4.4f; grH = 5.4f; bay = 4.2f; ledge = true; tint = TG[b.seed % 3]; break;      // здания у площади
        case 10: mat = M_BER_FACC; up = 0; gr = 1; tint = b.seed % 2 ? rgb(250, 244, 232) : rgb(236, 232, 226); break;
        case 2: mat = M_BER_FACC; up = 2; gr = 3; bay = 3.6f; flH = 2.9f; grH = 3.8f; break;
        case 3: mat = M_BER_FACD; up = 0; gr = 1; bay = 4.5f; break;
        default: single = true; break;
        }
        flH *= 0.8f; grH *= 0.8f; bay *= 0.82f;         // шаг 5.34: квартал уменьшен - этажи и пролёты тоже
        if (single) bands.push_back({y0, h, (0 * 256 + 150.0f) / 1024.0f, (0 * 256 + 240.0f) / 1024.0f});
        else if (h - y0 < grH + 2.0f) { bandV(gr, v0, v1); bands.push_back({y0, h, v0, v1}); }
        else {
            if (y0 < 0.1f) { bandV(gr, v0, v1); bands.push_back({0, grH, v0, v1}); y0 = grH; }
            int nf = std::max(1, (int)std::lround((h - y0) / flH));
            float fh = (h - y0) / nf;
            bandV(up, v0, v1);
            for (int kk = 0; kk < nf; kk++) bands.push_back({y0 + kk * fh, y0 + (kk + 1) * fh, v0, v1});
        }
        if (single) { for (const auto& r : b.rings) { size_t n = r.size(); mb.set(L_3D, M_BER_STONE, rgb(206, 206, 204));
            for (size_t i = 0; i < n; i++) { V2 a = r[i], c = r[(i + 1) % n]; float dx = c.x - a.x, dz = c.z - a.z, len = std::hypot(dx, dz); if (len < 0.05f) continue;
                mb.quad(P3(a, y0), P3(c, y0), P3(c, h), P3(a, h), {0, 0}, {len / 2.4f, 0}, {len / 2.4f, (h - y0) / 2.4f}, {0, (h - y0) / 2.4f}, {dz / len, 0, -dx / len}); } } }
        else for (const auto& r : b.rings) { walls(r, mat, tint, bands, bay, b.minh > 2.5f * bj::SC ? b.minh : 0.0f); wallQuads += (int)(r.size() * bands.size()); }
        if (ledge) cornice(b.rings[0], h, 0.6f, 0.45f, tint);
        {   // шаг 5.34: крыши - у невысоких прямоугольных домов вальмовая черепичная со свесом, у остальных плоская с парапетом и надстройками
            Obb o = obbOf(b.rings[0]);
            const float ar = ringArea(b.rings[0]);
            const bool boxy = b.rings.size() == 1 && ar > 3.4f * o.hf * o.hr && o.hr > 2.5f;
            const bool inPlay = b.maxx > L.px0 - 30 && b.minx < L.px1 + 30 && b.maxz > L.pz0 - 30 && b.minz < L.pz1 + 30;
            if (!single && boxy && h < 12.5f && (b.style == 10 || b.style == 11) && o.hr < 16.0f) {
                cornice(b.rings[0], h, 0.35f, 0.3f, rgb(150, 44, 36));
                roofBox(o, 3, true, h, std::min(3.4f, o.hr * 0.42f), b.seed % 3 == 0 ? rgb(92, 128, 104) : rgb(132, 134, 140), tint, 0.9f);
            } else {
                { const int rk = b.seed % 6;
                  if (rk < 2) mb.set(L_3D, M_ASPHALT_YARD, rgb(160, 162, 168)); else if (rk < 4) mb.set(L_3D, M_ASPHALT_YARD, rgb(204, 204, 208));
                  else if (rk == 4) mb.set(L_3D, M_PLASTER, rgb(150, 84, 70)); else mb.set(L_3D, M_CONCRETE, rgb(180, 182, 188)); }
                flat(b.rings, h, 4.0f);
                if (!single && inPlay) {
                    mb.set(L_3D, M_BER_STONE, rgb(214, 210, 202));
                    for (const auto& r : b.rings) { size_t n = r.size(); for (size_t i = 0; i < n; i++) { V2 a = r[i], c = r[(i + 1) % n]; if (std::hypot(c.x - a.x, c.z - a.z) > 0.6f) mb.beam(P3(a, h + 0.27f), P3(c, h + 0.27f), 0.24f, 0.55f, 2.0f); } }
                    RNG rr((uint32_t)(b.seed * 7919 + 13));
                    int want = std::clamp((int)(ar / 160.0f), 1, 7), tries = 0, put = 0;
                    auto inside = [&](float x, float z) { if (!inRing(b.rings[0], x, z)) return false; for (size_t q = 1; q < b.rings.size(); q++) if (inRing(b.rings[q], x, z)) return false; return true; };
                    while (put < want && tries++ < 40) {
                        float x = rr.range(b.minx, b.maxx), z = rr.range(b.minz, b.maxz);
                        int kind = put == 0 ? 0 : rr.irange(1, b.style == 2 ? 4 : 3);
                        float hf = kind == 0 ? 1.8f : kind == 3 ? 1.0f : 0.8f, hr = kind == 0 ? 1.4f : kind == 3 ? 1.0f : 0.6f;
                        bool ok = true;
                        for (float ex : {-1.0f, 1.0f}) for (float ez : {-1.0f, 1.0f}) { float qx = x + o.ax * hf * 1.3f * ex - o.az * hr * 1.3f * ez, qz = z + o.az * hf * 1.3f * ex + o.ax * hr * 1.3f * ez; if (!inside(qx, qz)) ok = false; }
                        if (!ok) continue;
                        Frame F(JX + x, JZ + z, std::atan2(o.az, o.ax));
                        if (kind == 0) { bxF(F, -hf, -hr, hf, hr, h, h + 2.3f, M_BER_STONE, rgb(206, 202, 194), 2.0f); bxF(F, -hf - 0.15f, -hr - 0.15f, hf + 0.15f, hr + 0.15f, h + 2.3f, h + 2.45f, M_CONCRETE, rgb(150, 148, 144), 2.0f, true);
                            bxF(F, hf - 0.02f, -0.45f, hf + 0.04f, 0.45f, h, h + 1.95f, M_WHITE, rgb(70, 86, 104), 1.0f); }          // выход на крышу с дверью
                        else if (kind == 1 || kind == 2) { bxF(F, -hf, -hr, hf, hr, h + 0.15f, h + 1.05f, M_WHITE, rgb(214, 216, 220), 1.0f); bxF(F, -hf * 0.7f, -hr * 0.7f, hf * 0.7f, hr * 0.7f, h + 1.05f, h + 1.1f, M_WHITE, rgb(60, 64, 70), 1.0f);
                            if (kind == 2) bxF(F, hf + 0.5f, -hr, hf + 2.1f, hr, h + 0.15f, h + 1.05f, M_WHITE, rgb(206, 208, 212), 1.0f); }       // кондиционеры
                        else if (kind == 3) { mb.set(L_3D, M_WHITE, rgb(190, 196, 204)); mb.cyl(F, 0, 0, h + 0.7f, h + 2.4f, 0.95f, 0.95f, 10, 1.0f, true);
                            mb.set(L_3D, M_WHITE, darkM); for (float e : {-0.6f, 0.6f}) for (float g : {-0.6f, 0.6f}) mb.beam(F.at(e, h, g), F.at(e, h + 0.7f, g), 0.06f, 0.06f); }      // бак
                        else {                              // солнечный водонагреватель: наклонные трубки и бак
                            Vector3 a0 = F.at(-0.9f, h + 0.25f, 0.6f), a1 = F.at(0.9f, h + 0.25f, 0.6f), b1 = F.at(0.9f, h + 1.25f, -0.5f), b0 = F.at(-0.9f, h + 1.25f, -0.5f);
                            mb.set(L_3D, M_BJ_ATLAS, WHITE);
                            mb.quad(a0, a1, b1, b0, {JT_SOLAR.u0, JT_SOLAR.v1}, {JT_SOLAR.u1, JT_SOLAR.v1}, {JT_SOLAR.u1, JT_SOLAR.v0}, {JT_SOLAR.u0, JT_SOLAR.v0}, UP);
                            mb.set(L_3D, M_WHITE, rgb(226, 228, 232)); mb.beam(F.at(-1.0f, h + 1.35f, -0.55f), F.at(1.0f, h + 1.35f, -0.55f), 0.34f, 0.34f);
                        }
                        put++;
                    }
                }
            }
            // вывески лавок на первых этажах вдоль улиц
            if (!single && inPlay && (b.style == 10 || b.style == 2) && y0 >= 0.0f && b.minh < 0.5f) {
                static const BjUV* SH[12] = {&JT_SHOP0, &JT_SHOP1, &JT_SHOP2, &JT_SHOP3, &JT_SHOP4, &JT_SHOP5, &JT_SHOP6, &JT_SHOP7, &JT_SHOP8, &JT_SHOP9, &JT_SHOP10, &JT_SHOP11};
                const auto& r = b.rings[0]; size_t n = r.size(); int sk = b.seed;
                const float sy = std::min(grH, h) - 0.95f;
                for (size_t i = 0; i < n; i++) { V2 a = r[i], c = r[(i + 1) % n]; float dx = c.x - a.x, dz = c.z - a.z, len = std::hypot(dx, dz); if (len < 6.0f || sy < 2.2f) continue;
                    V2 m = {(a.x + c.x) * 0.5f, (a.z + c.z) * 0.5f}, nn = {dz / len, -dx / len};
                    if (!bj::nearStreet(m.x + nn.x * 6.0f, m.z + nn.z * 6.0f, 7.0f)) continue;
                    int cnt = std::min(4, (int)(len / 7.0f));
                    for (int k = 0; k < cnt; k++) { if ((sk + k) % 5 == 4) continue;
                        float t = (k + 0.5f) / cnt * len, hw = std::min(1.9f, len / cnt * 0.38f);
                        V2 q0 = {a.x + dx / len * (t - hw) + nn.x * 0.12f, a.z + dz / len * (t - hw) + nn.z * 0.12f}, q1 = {a.x + dx / len * (t + hw) + nn.x * 0.12f, a.z + dz / len * (t + hw) + nn.z * 0.12f};
                        aq(*SH[(size_t)((sk * 3 + k * 5 + (int)i) % 12)], P3(q1, sy), P3(q0, sy), hw * 2.0f * 56.0f / 240.0f, false); }
                    sk += 7;
                }
            }
        }
        if (b.minh > 2.5f * bj::SC) { mb.set(L_3D, M_CONCRETE, rgb(206, 204, 200)); flat(b.rings, b.minh, 4.0f, true); }
    }
    mb.cuts = nullptr;

    // ---------------------------------------------------------------- изгороди, ограды, стены
    for (const bj::Line& l : L.lines) {
        for (size_t i = 0; i + 1 < l.pts.size(); i++) {
            V2 p = l.pts[i], q = l.pts[i + 1]; float dx = q.x - p.x, dz = q.z - p.z, len = std::hypot(dx, dz); if (len < 0.1f) continue;
            if ((p.x < L.px0 - 60 || p.x > L.px1 + 60 || p.z < L.pz0 - 60 || p.z > L.pz1 + 60)) continue;
            Frame F(JX + p.x, JZ + p.z, std::atan2(dz, dx));
            if (l.kind == 0) { float h = l.h > 0.2f ? std::min(l.h, 2.2f) : 1.1f; bxF(F, -0.1f, -0.45f, len + 0.1f, 0.45f, 0, h, M_GRASS, rgb(120, 150, 100), 1.5f); }
            else if (l.kind == 2 && l.h > 2.0f && l.h < 2.3f) {       // шаг 5.34: стена двора - серый кирпич под черепичным козырьком
                bxF(F, 0, -0.16f, len, 0.16f, 0, 2.2f, M_BER_STONE, rgb(160, 162, 168), 2.0f);
                bxF(F, -0.05f, -0.3f, len + 0.05f, 0.3f, 2.2f, 2.36f, M_BJ_ROOF, rgb(128, 130, 136), 1.0f, true);
            }
            else if (l.kind == 3) {                 // ворота двора: красные столбы, перекладина, козырёк, фонари; створки распахнуты
                const float h = 2.6f;
                if (l.h < 0 && l.h > -1.5f) { mb.set(L_3D, M_PLASTER, rgb(30, 25, 22));      // у сквозного проёма (h = -2) заглушки нет: сквозь него видно другую сторону      // шаг 5.37: тёмный проём виден только снаружи, изнутри коридора сквозь него видна улица
                    mb.quad(F.at(0.14f, 0, -0.05f), F.at(len - 0.14f, 0, -0.05f), F.at(len - 0.14f, h, -0.05f), F.at(0.14f, h, -0.05f), {0, 0}, {1, 0}, {1, 1}, {0, 1}, F.dir(0, 0, 1)); }       // шаг 5.36: портал в стене постройки - тёмный проём
                for (float e : {0.0f, len}) bxF(F, e - 0.14f, -0.14f, e + 0.14f, 0.14f, 0, h, M_PLASTER, rgb(176, 40, 34), 1.0f);
                bxF(F, -0.3f, -0.12f, len + 0.3f, 0.12f, h, h + 0.3f, M_PLASTER, rgb(40, 90, 110), 1.0f, true);
                bxF(F, -0.6f, -0.55f, len + 0.6f, 0.55f, h + 0.3f, h + 0.5f, M_BJ_ROOF, rgb(128, 130, 136), 1.0f, true);
                bxF(F, -0.4f, -0.2f, len + 0.4f, 0.2f, h + 0.5f, h + 0.7f, M_BJ_ROOF, rgb(110, 112, 118), 1.0f);
                for (float e : {-0.45f, len + 0.45f}) { mb.set(L_3D, M_EMISSIVE, rgb(226, 44, 36)); mb.cyl(F, e, 0.3f, 1.75f, 2.2f, 0.17f, 0.17f, 8, 1.0f, true); mb.set(L_3D, M_WHITE, rgb(230, 190, 70)); mb.cyl(F, e, 0.3f, 2.2f, 2.5f, 0.02f, 0.02f, 4, 1.0f, false); }
                for (float sg : {0.0f, 1.0f}) {     // створки, открытые внутрь двора
                    Vector3 a = F.at(sg * len, 0.05f, -0.1f), b = F.at(sg * len + (sg > 0 ? -0.25f : 0.25f), 0.05f, -1.1f);
                    BjUV t = JT_GATE; float um = (t.u0 + t.u1) * 0.5f; if (sg > 0) t.u0 = um; else t.u1 = um; t.v0 += (t.v1 - t.v0) * 0.16f;
                    aq(t, a, b, 2.4f);
                }
            }
            else if (l.kind == 4) {                 // шаг 5.37: просвет в низкой стенке - два столбика с шарами; в ограде и изгороди - просто разрыв
                if (l.h > 0.2f) for (float e : {0.0f, len}) {
                    bxF(F, e - 0.22f, -0.22f, e + 0.22f, 0.22f, 0, l.h + 0.3f, M_BER_STONE, rgb(214, 208, 198), 1.0f);
                    bxF(F, e - 0.27f, -0.27f, e + 0.27f, 0.27f, l.h + 0.3f, l.h + 0.38f, M_BER_STONE, rgb(190, 184, 176), 1.0f, true);
                    mb.set(L_3D, M_WHITE, rgb(196, 60, 48)); mb.cyl(F, e, 0, l.h + 0.38f, l.h + 0.62f, 0.13f, 0.13f, 8, 1.0f, true);
                }
            }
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
    // шаг 5.37: коридор внутри постройки между двумя порталами - стены, потолок и пол (видны изнутри и снаружи).
    // шаг 5.41: у сквозного проёма стены и потолок коридора строятся только там, где он идёт внутри постройки (проверка
    // по контурам зданий и их частей), поэтому коридор кончается ровно на стене и совпадает с вырезом в ней, даже когда
    // проход пересекает стену наискось или срезает угол дома.
    int bjTunnels = 0, bjHoles = 0;
    for (size_t pi = 0; pi < L.passes.size() && pi < L.passKind.size(); pi++) {
        if (L.passes[pi].size() < 2) continue;
        const bool hole = pi < L.passHole.size() && L.passHole[pi].size() >= 2;
        V2 a = hole ? L.passHole[pi][0] : L.passes[pi][0], b = hole ? L.passHole[pi][1] : L.passes[pi][1]; float dx = b.x - a.x, dz = b.z - a.z, len = std::hypot(dx, dz); if (len < (hole ? 0.2f : 1.0f)) continue;
        if (!hole && L.passKind[pi] != 1) continue;
        Frame F(JX + a.x, JZ + a.z, std::atan2(dz, dx));
        const float x0 = hole ? -0.06f : 0.3f, x1 = hole ? len + 0.06f : len - 0.3f, hw = HOLE_HW, hh = HOLE_H;
        bjTunnels++; bjHoles += hole;
        // где коридор внутри постройки: отрезки вдоль оси для линии со смещением w
        std::vector<const std::vector<std::vector<V2>>*> cb; std::vector<const std::vector<V2>*> cp;
        if (hole) {
            const float mx = (a.x + b.x) * 0.5f, mz = (a.z + b.z) * 0.5f, rr = len * 0.5f + 2.0f;
            for (const bj::Bld& bd : L.blds) if (!bd.special && bd.minh < 2.5f * bj::SC && mx > bd.minx - rr && mx < bd.maxx + rr && mz > bd.minz - rr && mz < bd.maxz + rr) cb.push_back(&bd.rings);
            for (const bj::Part& p : L.parts) if (p.minh < 2.5f * bj::SC && p.h > 1.5f * bj::SC) for (V2 q : p.ring) if (std::fabs(q.x - mx) < rr + 30 && std::fabs(q.z - mz) < rr + 30) { cp.push_back(&p.ring); break; }
        }
        const float ux = dx / len, uz = dz / len;
        auto solidAt = [&](float t, float w) {
            const float x = a.x + ux * t - uz * w, z = a.z + uz * t + ux * w;
            for (const auto* rs : cb) { if (!inRing((*rs)[0], x, z)) continue; bool yard = false; for (size_t k = 1; k < rs->size(); k++) yard = yard || inRing((*rs)[k], x, z); if (!yard) return true; }
            for (const auto* r : cp) if (inRing(*r, x, z)) return true;
            return false;
        };
        auto spans = [&](float w) {
            std::vector<std::pair<float, float>> out;
            if (!hole) { out.push_back({x0, x1}); return out; }
            const float st = 0.04f; bool in = solidAt(x0, w); float s0 = x0, prev = x0;
            for (float t = x0 + st; ; t += st) {
                const bool last = t >= x1; if (last) t = x1;
                const bool now = solidAt(t, w);
                if (now != in) {
                    float lo = prev, hi = t;                  // граница между prev и t: уточняем делением пополам
                    for (int k = 0; k < 8; k++) { const float m = (lo + hi) * 0.5f; if (solidAt(m, w) == in) lo = m; else hi = m; }
                    const float e = (lo + hi) * 0.5f;
                    if (in) { if (e - s0 > 0.02f) out.push_back({s0, e}); } else s0 = e;
                    in = now;
                }
                if (last) { if (in && t - s0 > 0.02f) out.push_back({s0, t}); break; }
                prev = t;
            }
            return out;
        };
        mb.set(L_3D, M_PLASTER, rgb(168, 156, 140));
        for (float sr : {-hw, hw}) for (const auto& sp : spans(sr)) for (int fl = 0; fl < 2; fl++) {
            const float e0 = sp.first, e1 = sp.second;
            Vector3 q0 = F.at(fl ? e1 : e0, 0.02f, sr), q1 = F.at(fl ? e0 : e1, 0.02f, sr), q2 = F.at(fl ? e0 : e1, hh, sr), q3 = F.at(fl ? e1 : e0, hh, sr);
            mb.quad(q0, q1, q2, q3, {e0, 0}, {e1, 0}, {e1, hh}, {e0, hh}, F.dir(0, 0, (fl ? 1.0f : -1.0f) * (sr > 0 ? 1.0f : -1.0f)));
        }
        mb.set(L_3D, M_PLASTER, rgb(132, 122, 110));
        const int NS = hole ? 14 : 1; const float ws = 2 * hw / NS;
        for (int k = 0; k < NS; k++) {
            const float w0 = -hw + k * ws, w1 = w0 + ws;
            for (const auto& sp : spans((w0 + w1) * 0.5f)) for (int fl = 0; fl < 2; fl++) {
                Vector3 q0 = F.at(sp.first, hh, fl ? w1 : w0), q1 = F.at(sp.second, hh, fl ? w1 : w0), q2 = F.at(sp.second, hh, fl ? w0 : w1), q3 = F.at(sp.first, hh, fl ? w0 : w1);
                mb.quad(q0, q1, q2, q3, {sp.first, w0}, {sp.second, w0}, {sp.second, w1}, {sp.first, w1}, {0, fl ? 1.0f : -1.0f, 0});
            }
        }
        // торцы: где коридор кончается внутри постройки (ниша в стене соседнего дома), он закрыт стенкой
        if (hole) {
            mb.set(L_3D, M_PLASTER, rgb(150, 140, 126));
            for (int k = 0; k < NS; k++) {
                const float w0 = -hw + k * ws, w1 = w0 + ws, wm = (w0 + w1) * 0.5f;
                for (int e = 0; e < 2; e++) {
                    const float xe = e ? x1 : x0;
                    if (!solidAt(xe, wm) || !solidAt(xe + (e ? -0.05f : 0.05f), wm)) continue;
                    mb.quad(F.at(xe, 0.02f, w0), F.at(xe, 0.02f, w1), F.at(xe, hh, w1), F.at(xe, hh, w0), {w0, 0}, {w1, 0}, {w1, hh}, {w0, hh}, F.dir(e ? -1.0f : 1.0f, 0, 0));
                }
            }
        }
        mb.set(L_3D, M_BER_STONE, rgb(120, 116, 110));
        { Vector3 q0 = F.at(x0, 0.03f, -hw), q1 = F.at(x0, 0.03f, hw), q2 = F.at(x1, 0.03f, hw), q3 = F.at(x1, 0.03f, -hw); mb.quad(q0, q1, q2, q3, {0, 0}, {2, 0}, {2, len}, {0, len}, {0, 1, 0}); }
    }
    // ---------------------------------------------------------------- уличная мелочь
    for (const bj::Pt& p : L.flags) {              // флагштоки: государственный флаг
        const float ph = std::hypot(p.x, p.z + 174.0f * bj::SC) < 9.0f ? 24.0f : 10.0f, fw = ph > 20 ? 5.0f : 2.4f;
        mb.set(L_3D, M_WHITE, steel); mb.beam(P3({p.x, p.z}, 0), P3({p.x, p.z}, ph), ph > 20 ? 0.3f : 0.1f, ph > 20 ? 0.3f : 0.1f);
        if (ph > 20) { Frame Ff(JX + p.x, JZ + p.z, 0); bxF(Ff, -2.2f, -2.2f, 2.2f, 2.2f, 0, 0.9f, M_BER_STONE, rgb(240, 236, 228), 2.0f); }
        aq(JT_FLAG_CN, P3({p.x + 0.2f, p.z}, ph - fw * 0.68f), P3({p.x + 0.2f + fw, p.z}, ph - fw * 0.68f), fw * 0.66f);
    }
    for (const bj::Pt& p : L.bollards) {
        Frame F(JX + p.x, JZ + p.z, 0);
        if (p.k) bxF(F, -0.4f, -0.4f, 0.4f, 0.4f, 0, 0.6f, M_CONCRETE, rgb(200, 198, 192), 1.0f);
        else { mb.set(L_3D, M_WHITE, darkM); mb.cyl(F, 0, 0, 0, 0.95f, 0.09f, 0.07f, 6, 1.0f, true); }
    }
    for (const bj::Pt& p : L.info) {
        mb.set(L_3D, M_WHITE, darkM);
        for (float e : {-0.55f, 0.55f}) mb.beam(P3({p.x + e, p.z}, 0), P3({p.x + e, p.z}, 2.0f), 0.06f, 0.06f);
        aq(JT_INFO, P3({p.x - 0.55f, p.z}, 0.8f), P3({p.x + 0.55f, p.z}, 0.8f), 1.15f);
    }
    for (const bj::Pt& p : L.bikes) {
        mb.set(L_3D, M_WHITE, steel);
        for (int k = -1; k <= 1; k++) { float x = p.x + k * 0.8f; mb.beam(P3({x, p.z - 0.35f}, 0), P3({x, p.z - 0.35f}, 0.8f), 0.04f, 0.04f); mb.beam(P3({x, p.z + 0.35f}, 0), P3({x, p.z + 0.35f}, 0.8f), 0.04f, 0.04f); mb.beam(P3({x, p.z - 0.35f}, 0.8f), P3({x, p.z + 0.35f}, 0.8f), 0.04f, 0.04f); }
    }
    for (const bj::Label& u : L.subway) {           // вход в метро: ограждение лестницы и знак на столбе
        if (u.x < L.px0 - 40 || u.x > L.px1 + 40 || u.z < L.pz0 - 40 || u.z > L.pz1 + 40) continue;
        Frame F(JX + u.x, JZ + u.z, 0);
        bxF(F, -0.5f, -0.5f, 0.5f, 0.5f, 0, 1.0f, M_BER_STONE, rgb(206, 204, 198), 1.5f);
        mb.set(L_3D, M_WHITE, darkM); mb.beam(F.at(0, 1.0f, 0), F.at(0, 4.2f, 0), 0.09f, 0.09f);
        aq(JT_SIGN_U, F.at(-0.5f, 3.2f, 0.06f), F.at(0.5f, 3.2f, 0.06f), 1.0f);
    }
    for (const bj::Label& q : L.stops) {            // остановка автобуса
        if (q.x < L.px0 - 40 || q.x > L.px1 + 40 || q.z < L.pz0 - 40 || q.z > L.pz1 + 40) continue;
        Frame F(JX + q.x, JZ + q.z, 0);
        mb.set(L_3D, M_WHITE, rgb(240, 214, 40)); mb.beam(F.at(0, 0, 0), F.at(0, 2.9f, 0), 0.07f, 0.07f);
        aq(JT_SIGN_H, F.at(-0.3f, 2.3f, 0.05f), F.at(0.3f, 2.3f, 0.05f), 0.6f);
    }
    for (const bj::Pt& p : L.fountains) {
        Frame F(JX + p.x, JZ + p.z, 0);
        mb.set(L_3D, M_BER_STONE, rgb(224, 220, 212)); mb.cyl(F, 0, 0, 0, 0.5f, 1.4f, 1.3f, 12, 1.5f, true);
        for (int k = 0; k < 2; k++) { float a = k * 1.5708f; aq(JT_JET, F.at(-0.5f * std::cos(a), 0.5f, -0.5f * std::sin(a)), F.at(0.5f * std::cos(a), 0.5f, 0.5f * std::sin(a)), 1.6f); }
    }
    // фонтаны-чаши, нарисованные на карте кругом (Парижская площадь): струя в середине
    for (const bj::Area& a : L.areas) {
        if (a.kind != 2 || a.surf == 9 || a.rings[0].size() < 8) continue;
        float cx = 0, cz = 0, r = 0; for (V2 p : a.rings[0]) { cx += p.x; cz += p.z; } cx /= a.rings[0].size(); cz /= a.rings[0].size();
        for (V2 p : a.rings[0]) r = std::max(r, std::hypot(p.x - cx, p.z - cz));
        if (r > 9.0f) continue;
        Frame F(JX + cx, JZ + cz, 0);
        if (bj::inRiver(L, cx, cz)) {          // шаг 5.36: фонтан посреди реки - только струи от воды, без чаши в воздухе
            for (int k = 0; k < 2; k++) { float an = k * 1.5708f; aq(JT_JET, F.at(-0.9f * std::cos(an), WATER_Y, -0.9f * std::sin(an)), F.at(0.9f * std::cos(an), WATER_Y, 0.9f * std::sin(an)), 3.4f); }
            continue;
        }
        mb.set(L_3D, M_BER_STONE, rgb(224, 220, 212));
        size_t n = a.rings[0].size();
        for (size_t i = 0; i < n; i++) { V2 p = a.rings[0][i], q = a.rings[0][(i + 1) % n]; mb.beam(P3(p, 0.2f), P3(q, 0.2f), 0.35f, 0.4f); }
        for (int k = 0; k < 2; k++) { float an = k * 1.5708f; aq(JT_JET, F.at(-0.9f * std::cos(an), 0.1f, -0.9f * std::sin(an)), F.at(0.9f * std::cos(an), 0.1f, 0.9f * std::sin(an)), 3.2f); }
    }
    for (const bj::Pt& p : L.memorials) {            // памятные камни и скульптуры
        if (p.x < L.px0 || p.x > L.px1 || p.z < L.pz0 || p.z > L.pz1 || bj::blocked(JX + p.x, JZ + p.z, 0.1f)) continue;
        Frame F(JX + p.x, JZ + p.z, rng.range(0, 3.1f));
        if (p.k == 2) bxF(F, -0.35f, -0.16f, 0.35f, 0.16f, 0, 1.3f, M_BER_STONE, rgb(180, 178, 174), 1.0f);
        else { bxF(F, -0.4f, -0.4f, 0.4f, 0.4f, 0, 0.5f, M_BER_STONE, rgb(214, 210, 204), 1.0f); mb.set(L_3D, M_WHITE, rgb(92, 110, 96)); mb.cyl(F, 0, 0, 0.5f, 1.9f, 0.22f, 0.12f, 6, 1.0f, true); }
    }
    // ---------------------------------------------------------------- шаг 5.31: свет фонарей, указатели «в аэропорт», столики кафе, подсветка памятников
    for (const bj::Pt& p : L.lamps) if (p.k == 0 && p.x > L.px0 - 80 && p.x < L.px1 + 80 && p.z > L.pz0 - 80 && p.z < L.pz1 + 80)
        glow(mb, {JX + p.x, 0, JZ + p.z}, 7.5f, {JX + p.x, 7.0f, JZ + p.z}, 0.9f, rgb(255, 214, 150));
    for (size_t e = 0; e < L.exits.size(); e++) {
        V2 q = L.exits[e];
        float bx = q.x + 1.6f, bz = q.z;
        for (float rr = 1.6f; rr < 4.0f; rr += 0.6f) { bool ok = false; for (int k = 0; k < 8 && !ok; k++) { float a = k * 0.7854f; if (!bj::blocked(JX + q.x + std::cos(a) * rr, JZ + q.z + std::sin(a) * rr, 0.5f)) { bx = q.x + std::cos(a) * rr; bz = q.z + std::sin(a) * rr; ok = true; } } if (ok) break; }
        Frame F(JX + bx, JZ + bz, 0.4f);
        bxF(F, -0.42f, -0.2f, 0.42f, 0.2f, 0, 5.2f, M_WHITE, rgb(20, 70, 160), 1.0f);
        aq(JT_TOTEM, F.at(-0.42f, 1.0f, 0.215f), F.at(0.42f, 1.0f, 0.215f), 1.68f, false);
        aq(JT_TOTEM, F.at(0.42f, 1.0f, -0.215f), F.at(-0.42f, 1.0f, -0.215f), 1.68f, false);
        aq(JT_TOTEM, F.at(-0.42f, 3.2f, 0.215f), F.at(0.42f, 3.2f, 0.215f), 1.68f, false);
        aq(JT_TOTEM, F.at(0.42f, 3.2f, -0.215f), F.at(-0.42f, 3.2f, -0.215f), 1.68f, false);
        mb.set(L_3D, M_EMISSIVE, rgb(120, 190, 255)); mb.box(F, -0.46f, 5.2f, -0.24f, 0.46f, 5.5f, 0.24f, 1.0f, true);
        glow(mb, {JX + bx, 0, JZ + bz}, 6.0f, {JX + bx, 5.35f, JZ + bz}, 1.6f, rgb(140, 190, 255));
    }
    for (const bj::Pt& t : L.terraces) {           // два столика под зонтом
        Frame F(JX + t.x, JZ + t.z, t.a);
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
#include "beijing_det.inc"
#include "beijing_lm.inc"
    printf("BEIJING mesh: wall quads %d\n", wallQuads);
    // шаг 5.41: проверка «проход - это дыра»: в готовой сетке не должно быть ни одного треугольника, который заходит в объём
    // прохода: по длине - от входа до выхода (как в проверке «проход проходим»), по ширине 1.2 м, по высоте от 0.3 до 1.95 м.
    // Пол не считается (он ниже 0.3 м); столбы ворот и стены коридора стоят шире 1.2 м.
    {
        const bool dbg = getenv("BJ_WALLDBG") != nullptr;
        int clear = 0, total = 0;
        for (size_t pi = 0; pi < L.passes.size(); pi++) {
            if (L.passes[pi].size() < 2) continue;
            const V2 a = L.passes[pi][0], b = L.passes[pi][1]; const float dx = b.x - a.x, dz = b.z - a.z, len = std::hypot(dx, dz); if (len < 0.1f) continue;
            const float ux = dx / len, uz = dz / len; total++;
            const float T0 = 0.35f, T1 = len - 0.35f, HW = 0.6f, Y0 = 0.3f, Y1 = 1.95f;
            const float ox = JX + a.x, oz = JZ + a.z, rad = len + 1.0f;
            int hits = 0; int hitMat = -1; float hp[9] = {0};
            for (const auto& kv : mb.batches) {
                const Batch& B = kv.second;
                if (kv.first.layer != L_3D) continue;
                if (B.mx.x < ox - rad || B.mn.x > ox + rad || B.mx.z < oz - rad || B.mn.z > oz + rad || B.mx.y < Y0 || B.mn.y > Y1) continue;
                const size_t nt = B.pos.size() / 9;
                for (size_t t = 0; t < nt; t++) {
                    const float* p = &B.pos[t * 9];
                    if (std::min({p[1], p[4], p[7]}) > Y1 || std::max({p[1], p[4], p[7]}) < Y0) continue;
                    if (std::fabs(p[0] - ox) > rad + 60 || std::fabs(p[2] - oz) > rad + 60) continue;
                    // треугольник в координатах прохода (t вдоль, w поперёк, y вверх), отсечение по шести граням объёма
                    float poly[16][3]; int n = 3;
                    for (int k = 0; k < 3; k++) { const float qx = p[k * 3] - ox, qz = p[k * 3 + 2] - oz; poly[k][0] = qx * ux + qz * uz; poly[k][1] = -qx * uz + qz * ux; poly[k][2] = p[k * 3 + 1]; }
                    const float lim[6] = {T0, T1, -HW, HW, Y0, Y1};
                    for (int pl = 0; pl < 6 && n > 0; pl++) {
                        const int ax = pl / 2; const float sg = (pl & 1) ? -1.0f : 1.0f, lv = lim[pl];
                        float out[16][3]; int m = 0;
                        for (int k = 0; k < n; k++) {
                            const float* c = poly[k]; const float* d = poly[(k + 1) % n];
                            const float fc = (c[ax] - lv) * sg, fd = (d[ax] - lv) * sg;
                            if (fc >= 0) { out[m][0] = c[0]; out[m][1] = c[1]; out[m][2] = c[2]; m++; }
                            if ((fc >= 0) != (fd >= 0)) { const float f = fc / (fc - fd); for (int q = 0; q < 3; q++) out[m][q] = c[q] + (d[q] - c[q]) * f; m++; }
                            if (m >= 15) break;
                        }
                        n = m; for (int k = 0; k < n; k++) for (int q = 0; q < 3; q++) poly[k][q] = out[k][q];
                    }
                    if (n < 3) continue;
                    hits++; if (hitMat < 0) { hitMat = kv.first.mat; for (int q = 0; q < 9; q++) hp[q] = p[q] - (q % 3 == 0 ? JX : q % 3 == 2 ? JZ : 0); }
                }
            }
            if (!hits) clear++;
            else if (dbg) printf("BJHOLETEST blocked pass %d kind %d at %.1f %.1f dir %.2f %.2f len %.1f: tris %d mat %d first (%.2f %.2f %.2f) (%.2f %.2f %.2f) (%.2f %.2f %.2f)\n", (int)pi, pi < L.passKind.size() ? L.passKind[pi] : -1, a.x, a.z, ux, uz, len, hits, hitMat, hp[0], hp[1], hp[2], hp[3], hp[4], hp[5], hp[6], hp[7], hp[8]);
        }
        bj::gPassClear = clear; bj::gPassTotal = total;
        printf("BEIJING mesh: passes seen through %d/%d\n", clear, total);
    }
}
