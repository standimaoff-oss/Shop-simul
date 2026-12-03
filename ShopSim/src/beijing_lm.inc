    // ======================= шаг 5.32: Пекин - части зданий с крышами, проезды ворот, флаг, колонны хуабяо, убранство ворот Тяньаньмэнь =======================
    // Части зданий взяты с карты (Simple 3D Buildings): у каждой свои низ, высота, форма, высота и цвет крыши.
    // Так собраны ворота Тяньаньмэнь, Дуаньмэнь и Умэнь, залы и стены Запретного города, памятник, мавзолей, музей.
    {
        int np = 0;
        mb.cuts = &bjCuts;                                    // шаг 5.41: стены частей зданий тоже режутся проходами
        for (const bj::Part& p : L.parts) {
            const float top = p.h, eave = std::max(p.minh, top - p.rh);
            const bool yellow = p.roof.r > 200 && p.roof.g > 120 && p.roof.b < 120;
            const Color rc = yellow ? rgb(238, 178, 66) : p.roof, wc = p.wall;
            float da = p.dir * 0.01745329f; V2 dd = {std::sin(da), -std::cos(da)};          // куда спускается односкатная крыша
            float dmin = 1e9f, dmax = -1e9f;
            for (V2 q : p.ring) { float t = q.x * dd.x + q.z * dd.z; dmin = std::min(dmin, t); dmax = std::max(dmax, t); }
            auto hAt = [&](V2 q) { if (p.shape != 1) return eave; float t = (q.x * dd.x + q.z * dd.z - dmin) / std::max(dmax - dmin, 0.01f); return top - p.rh * t; };
            const size_t n = p.ring.size();
            const bool bigPart = ringArea(p.ring) > 220.0f;       // окна - только на больших корпусах, не на обелиске и колоннах
            for (size_t i = 0; i < n; i++) {                  // стены
                V2 a = p.ring[i], b = p.ring[(i + 1) % n];
                float dx = b.x - a.x, dz = b.z - a.z, len = std::hypot(dx, dz), ha = hAt(a), hb = hAt(b);
                if (len < 0.03f || (ha < p.minh + 0.03f && hb < p.minh + 0.03f)) continue;
                const bool stoneWall = wc.r == 206 && wc.g == 198 && wc.b == 186 && p.shape != 1 && hb - p.minh > 4.4f && len > 6.0f && bigPart;
                if (stoneWall) {                          // большие каменные стены (музей, Дом народных собраний): окна по этажам
                    Vector3 nrm = {dz / len, 0, -dx / len};
                    float u1 = std::max(1.0f, std::round(len / 3.6f)) * 0.25f, y = p.minh, v0, v1;
                    int nf = std::max(1, (int)std::lround((hb - p.minh) / 3.8f)); float fh = (hb - p.minh) / nf;
                    mb.set(L_3D, M_BJ_FAC, rgb(250, 244, 232));
                    for (int k = 0; k < nf; k++, y += fh) { bandV(k == 0 && p.minh < 0.5f ? 2 : 1, v0, v1); mb.quad(P3(a, y), P3(b, y), P3(b, y + fh), P3(a, y + fh), {0, v1}, {u1, v1}, {u1, v0}, {0, v0}, nrm); }
                    continue;
                }
                const bool redWall = wc.r > 150 && wc.g < 110 && wc.b < 110;
                const float wh = hb - p.minh;
                if (redWall && yellow && p.shape != 1 && wh > 2.6f && wh < 9.6f && len > 3.0f) {      /* шаг 5.35: дворцовые залы - колонны, двери с решёткой, расписные балки */
                    float bays = std::max(1.0f, std::round(len / (wh * 0.58f)));
                    mb.set(L_3D, M_BJ_PALACE, WHITE);
                    mb.quad(P3(a, p.minh), P3(b, p.minh), P3(b, hb), P3(a, ha), {0, 1}, {bays * 0.5f, 1}, {bays * 0.5f, 0}, {0, 0}, {dz / len, 0, -dx / len});
                    continue;
                }
                float yb0 = p.minh;
                if (redWall && p.minh < 0.5f && wh > 5.0f && len > 3.0f) {                               /* высокие красные стены ворот: цоколь из белого камня */
                    mb.set(L_3D, M_BER_STONE, rgb(232, 228, 220));
                    mb.quad(P3(a, 0), P3(b, 0), P3(b, 1.5f), P3(a, 1.5f), {0, 0}, {len / 2.4f, 0}, {len / 2.4f, 0.62f}, {0, 0.62f}, {dz / len, 0, -dx / len});
                    yb0 = 1.5f;
                }
                mb.set(L_3D, M_PLASTER, wc);
                mb.quad(P3(a, yb0), P3(b, yb0), P3(b, hb), P3(a, ha), {0, 0}, {len / 3, 0}, {len / 3, (hb - yb0) / 3}, {0, (ha - yb0) / 3}, {dz / len, 0, -dx / len});
            }
            Obb o = obbOf(p.ring);
            const bool boxy = n <= 8 && ringArea(p.ring) > 3.0f * o.hf * o.hr && o.hr > 0.4f;
            if (p.shape >= 2 && boxy && p.rh > 0.05f) roofBox(o, p.shape, p.along != 0, eave, p.rh, rc, wc, p.shape == 2 ? 0.0f : 0.0f);
            else {                                            // плоская или односкатная: многоугольник с высотой в каждой вершине
                Tris t = triangulate(polyW({p.ring}));
                mb.set(L_3D, p.shape == 0 && !yellow ? M_CONCRETE : M_BJ_ROOF, p.shape == 0 && !yellow ? Color{(unsigned char)std::min(255, p.roof.r + 40), (unsigned char)std::min(255, p.roof.g + 40), (unsigned char)std::min(255, p.roof.b + 40), 255} : rc);
                for (size_t i = 0; i + 2 < t.idx.size(); i += 3) {
                    V2 a = t.v[t.idx[i]], b = t.v[t.idx[i + 1]], c = t.v[t.idx[i + 2]];
                    float ya = p.shape == 1 ? hAt({a.x - JX, a.z - JZ}) : top, yb = p.shape == 1 ? hAt({b.x - JX, b.z - JZ}) : top, yc = p.shape == 1 ? hAt({c.x - JX, c.z - JZ}) : top;
                    mb.tri({a.x, ya, a.z}, {b.x, yb, b.z}, {c.x, yc, c.z}, {a.x / 2, a.z / 2}, {b.x / 2, b.z / 2}, {c.x / 2, c.z / 2}, UP);
                }
            }
            if (p.minh > 0.5f) { mb.set(L_3D, M_PLASTER, rgb(150, 60, 48)); flat({p.ring}, p.minh, 3.0f, true); }      // низ навесной части
            np++;
        }
        mb.cuts = nullptr;
        printf("BEIJING mesh: parts %d, tunnels %d, through holes %d, wall quads cut %d\n", np, bjTunnels, bjHoles, mb.cutCount);
    }
    // ---- проезды сквозь ворота: тёмный свод изнутри и тёмный проём на стене снаружи
    {
        auto insideAny = [&](float x, float z) {
            for (const bj::Bld& b : L.blds) if (x > b.minx && x < b.maxx && z > b.minz && z < b.maxz && inRing(b.rings[0], x, z)) return true;
            return false;
        };
        for (const bj::Road& r : L.roads) {
            if (r.bridge != 2 || r.pts.size() < 2) continue;
            V2 a = r.pts.front(), b = r.pts.back();
            float dx = b.x - a.x, dz = b.z - a.z, len = std::hypot(dx, dz); if (len < 0.5f) continue;
            float ux = dx / len, uz = dz / len, hw = std::max(r.w * 0.5f, 1.6f), H = 3.6f;
            V2 m = {(a.x + b.x) * 0.5f, (a.z + b.z) * 0.5f};
            if (!insideAny(m.x, m.z)) continue;
            float t0 = 0, t1 = 0;                              // где проход выходит из здания в обе стороны
            for (float t = 0; t < 60.0f; t += 0.25f) { if (!insideAny(m.x - ux * t, m.z - uz * t)) break; t0 = t; }
            for (float t = 0; t < 60.0f; t += 0.25f) { if (!insideAny(m.x + ux * t, m.z + uz * t)) break; t1 = t; }
            V2 p0 = {m.x - ux * (t0 + 0.3f), m.z - uz * (t0 + 0.3f)}, p1 = {m.x + ux * (t1 + 0.3f), m.z + uz * (t1 + 0.3f)};
            float nx = -uz * hw, nz = ux * hw;
            const Color dark = rgb(96, 40, 34);
            mb.set(L_3D, M_PLASTER, dark);
            for (float sg : {-1.0f, 1.0f}) mb.quad(P3({p0.x + nx * sg, p0.z + nz * sg}, 0), P3({p1.x + nx * sg, p1.z + nz * sg}, 0), P3({p1.x + nx * sg, p1.z + nz * sg}, H), P3({p0.x + nx * sg, p0.z + nz * sg}, H), {0, 0}, {len / 3, 0}, {len / 3, 1.5f}, {0, 1.5f}, {-nx * sg, 0, -nz * sg});
            mb.quad(P3({p0.x + nx, p0.z + nz}, H), P3({p1.x + nx, p1.z + nz}, H), P3({p1.x - nx, p1.z - nz}, H), P3({p0.x - nx, p0.z - nz}, H), {0, 0}, {1, 0}, {1, 1}, {0, 1}, {0, -1, 0});
            mb.set(L_3D, M_WHITE, rgb(34, 20, 18));
            for (int e = 0; e < 2; e++) { V2 q = e ? p1 : p0; float sg = e ? 1.0f : -1.0f; q = {q.x + ux * sg * 0.12f, q.z + uz * sg * 0.12f};
                mb.quad(P3({q.x + nx, q.z + nz}, 0.02f), P3({q.x - nx, q.z - nz}, 0.02f), P3({q.x - nx, q.z - nz}, H), P3({q.x + nx, q.z + nz}, H), {0, 0}, {1, 0}, {1, 1}, {0, 1}, {ux * sg, 0, uz * sg});
                mb.set(L_3D, M_BER_STONE, rgb(236, 230, 220));    // каменное обрамление проёма
                for (float sd : {-1.0f, 1.0f}) mb.beam(P3({q.x + nx * sd * 1.06f, q.z + nz * sd * 1.06f}, 0), P3({q.x + nx * sd * 1.06f, q.z + nz * sd * 1.06f}, H + 0.3f), 0.3f, 0.3f);
                mb.beam(P3({q.x + nx * 1.1f, q.z + nz * 1.1f}, H + 0.15f), P3({q.x - nx * 1.1f, q.z - nz * 1.1f}, H + 0.15f), 0.3f, 0.36f);
                mb.set(L_3D, M_WHITE, rgb(34, 20, 18)); }
        }
    }
    // ---- колонны хуабяо: белый мрамор, облачная доска, зверь наверху
    for (const bj::Pt& c : L.columns) {
        Frame F(JX + c.x, JZ + c.z, 0);
        const float k = bj::SC;
        mb.set(L_3D, M_BER_STONE, rgb(246, 244, 238));
        mb.cyl(F, 0, 0, 0, 1.2f * k, 1.5f * k, 1.2f * k, 8, 2.0f, true); mb.cyl(F, 0, 0, 1.2f * k, 8.4f * k, 0.5f * k, 0.42f * k, 10, 2.0f, false);
        bxF(F, -1.6f * k, -0.12f * k, 1.6f * k, 0.12f * k, 6.9f * k, 7.5f * k, M_BER_STONE, rgb(246, 244, 238), 1.0f, true);
        mb.cyl(F, 0, 0, 8.4f * k, 8.7f * k, 0.75f * k, 0.75f * k, 10, 1.0f, true); bxF(F, -0.3f * k, -0.25f * k, 0.4f * k, 0.25f * k, 8.7f * k, 9.5f * k, M_BER_STONE, rgb(240, 238, 230), 1.0f, true);
    }
    // ---- ворота Тяньаньмэнь: портрет над средним проездом, два лозунга, герб; красные фонари; подсветка
    {
        const float k = bj::SC;
        const float zf = -348.0f * k;             // южная грань основания (к площади); если стена здесь не найдена - ищем её
        float zw = zf;
        for (float z = -340.0f * k; z > -372.0f * k; z -= 0.25f) if (bj::blocked(JX + (-9.0f + 22.0f) * k, JZ + z, 0.05f)) { zw = z + 0.3f; break; }
        const float cx = -8.6f * k;
        aq(JT_PORTRAIT, P3({cx - 2.4f * k, zw}, 6.6f * k), P3({cx + 2.4f * k, zw}, 6.6f * k), 6.0f * k, false);
        aq(JT_SLOGAN1, P3({cx - 43.0f * k, zw}, 8.4f * k), P3({cx - 13.0f * k, zw}, 8.4f * k), 2.5f * k, false);
        aq(JT_SLOGAN2, P3({cx + 13.0f * k, zw}, 8.4f * k), P3({cx + 43.0f * k, zw}, 8.4f * k), 2.5f * k, false);
        aq(JT_EMBLEM, P3({cx - 1.7f * k, zw - 4.0f * k}, 22.5f * k), P3({cx + 1.7f * k, zw - 4.0f * k}, 22.5f * k), 3.4f * k, false);
        for (float lx = -24.0f; lx <= 24.1f; lx += 6.0f) if (std::fabs(lx) > 3.0f) { Frame Fl(JX + cx + lx * k, JZ + zw - 2.0f * k, 0); mb.set(L_3D, M_EMISSIVE, rgb(230, 50, 40)); mb.cyl(Fl, 0, 0, 14.6f * k, 16.4f * k, 0.9f * k, 0.9f * k, 8, 1.0f, true); }
        for (float gx = -40.0f; gx <= 40.1f; gx += 16.0f) glow(mb, {JX + cx + gx * k, 0, JZ + zw + 9.0f * k}, 14.0f * k, {JX + cx + gx * k, 12.0f * k, JZ + zw + 0.8f}, 12.0f * k, rgb(255, 196, 130));
        glow(mb, {JX, 0, JZ + 90.0f * k}, 16.0f * k, {JX, 20.0f * k, JZ + 82.0f * k}, 12.0f * k, rgb(255, 230, 190));           // памятник народным героям
        glow(mb, {JX, 0, JZ + 500.0f * k}, 16.0f * k, {JX, 14.0f * k, JZ + 506.0f * k}, 14.0f * k, rgb(255, 196, 130));          // Чжэнъянмэнь
    }
