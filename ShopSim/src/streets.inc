// ShopSim, шаг 5.34: общее для кварталов Берлина и Пекина. Файл включается внутрь пространства имён квартала
// и пользуется его типами (Layout, Road, Pt, V2) и картой проходимости (cellAt).
//   streetsPre  - до карты проходимости: дорожки, нарисованные на карте поверх проезжей части, сдвигаются на обочину;
//                 урны, скамейки, фонари и столбики убираются с проезжей части
//   streetsPost - после неё: вдоль улиц без тротуара на карте появляются тротуары (по ним ходят прохожие)
//   snowZone    - описание квартала для карты снега
struct CarSeg { V2 a, b; float hw; int road; };
static std::vector<CarSeg> gCarSegs, gWalkSegs;
struct SegGrid {
    float x0 = 0, z0 = 0, cs = 32.0f; int nx = 0, nz = 0; std::vector<std::vector<int>> cells;
    void build(const std::vector<CarSeg>& segs, float pad) {
        float x1 = -1e9f, z1 = -1e9f; x0 = z0 = 1e9f;
        for (const CarSeg& s : segs) { x0 = std::min(x0, std::min(s.a.x, s.b.x)); z0 = std::min(z0, std::min(s.a.z, s.b.z)); x1 = std::max(x1, std::max(s.a.x, s.b.x)); z1 = std::max(z1, std::max(s.a.z, s.b.z)); }
        if (segs.empty()) { nx = nz = 0; cells.clear(); return; }
        x0 -= pad; z0 -= pad; nx = (int)((x1 + pad - x0) / cs) + 1; nz = (int)((z1 + pad - z0) / cs) + 1;
        cells.assign((size_t)nx * nz, {});
        for (size_t i = 0; i < segs.size(); i++) {
            const CarSeg& s = segs[i]; float m = s.hw + pad;
            int i0 = std::max(0, (int)((std::min(s.a.x, s.b.x) - m - x0) / cs)), i1 = std::min(nx - 1, (int)((std::max(s.a.x, s.b.x) + m - x0) / cs));
            int j0 = std::max(0, (int)((std::min(s.a.z, s.b.z) - m - z0) / cs)), j1 = std::min(nz - 1, (int)((std::max(s.a.z, s.b.z) + m - z0) / cs));
            for (int j = j0; j <= j1; j++) for (int k = i0; k <= i1; k++) cells[(size_t)j * nx + k].push_back((int)i);
        }
    }
    const std::vector<int>* at(float x, float z) const {
        int i = (int)((x - x0) / cs), j = (int)((z - z0) / cs);
        if (i < 0 || j < 0 || i >= nx || j >= nz) return nullptr;
        return &cells[(size_t)j * nx + i];
    }
};
static SegGrid gCarGrid, gWalkGrid;
// ближайший отрезок: расстояние до оси, основание перпендикуляра, направление
static bool nearSeg(const std::vector<CarSeg>& segs, const SegGrid& g, V2 p, float extra, int skipRoad, float& dist, V2& foot, V2& dir, float& hw, int* road = nullptr) {
    const std::vector<int>* c = g.at(p.x, p.z); if (!c) return false;
    bool got = false; float best = 1e9f;
    for (int si : *c) {
        const CarSeg& s = segs[(size_t)si]; if (s.road == skipRoad) continue;
        float dx = s.b.x - s.a.x, dz = s.b.z - s.a.z, l2 = dx * dx + dz * dz; if (l2 < 1e-4f) continue;
        float t = std::clamp(((p.x - s.a.x) * dx + (p.z - s.a.z) * dz) / l2, 0.0f, 1.0f), fx = s.a.x + dx * t, fz = s.a.z + dz * t, d = std::hypot(p.x - fx, p.z - fz);
        if (d > s.hw + extra || d - s.hw >= best) continue;
        best = d - s.hw; got = true; dist = d; foot = {fx, fz}; float l = std::sqrt(l2); dir = {dx / l, dz / l}; hw = s.hw; if (road) *road = s.road;
    }
    return got;
}
static void streetSegs(const Layout& L) {
    gCarSegs.clear(); gWalkSegs.clear();
    for (size_t i = 0; i < L.roads.size(); i++) {
        const Road& r = L.roads[i];
        const bool car = r.kind <= 2, walk = (r.kind == 4 || r.kind == 5 || r.kind == 7) && !r.steps;
        if (!car && !walk) continue;
        for (size_t k = 0; k + 1 < r.pts.size(); k++) (car ? gCarSegs : gWalkSegs).push_back({r.pts[k], r.pts[k + 1], r.w * 0.5f, (int)i});
    }
    gCarGrid.build(gCarSegs, 4.0f); gWalkGrid.build(gWalkSegs, 5.0f);
}
static void roadLen(Road& r) { r.len = 0; for (size_t i = 0; i + 1 < r.pts.size(); i++) r.len += std::hypot(r.pts[i + 1].x - r.pts[i].x, r.pts[i + 1].z - r.pts[i].z); }
static void streetsPre(Layout& L) {
    streetSegs(L);
    int moved = 0, items = 0;
    for (Road& r : L.roads) {
        if (!(r.kind == 4 || r.kind == 5 || r.kind == 7) || r.steps || r.bridge || r.pts.size() < 2) continue;
        bool ch = false;
        const size_t n = r.pts.size();
        for (size_t i = 0; i < n; i++) {
            V2 p = r.pts[i], a = r.pts[i ? i - 1 : 0], b = r.pts[i + 1 < n ? i + 1 : n - 1];
            float wl = std::hypot(b.x - a.x, b.z - a.z); if (wl < 0.05f) continue;
            float d, hw; V2 foot, dir;
            if (!nearSeg(gCarSegs, gCarGrid, p, 0.9f, -1, d, foot, dir, hw)) continue;
            if (std::fabs(((b.x - a.x) * dir.x + (b.z - a.z) * dir.z) / wl) < 0.72f) continue;      // пересекает улицу - это переход, не трогаем
            float nx = p.x - foot.x, nz = p.z - foot.z, nl = std::hypot(nx, nz);
            if (nl < 0.05f) { nx = -dir.z; nz = dir.x; nl = 1; }
            r.pts[i] = {foot.x + nx / nl * (hw + 1.35f), foot.z + nz / nl * (hw + 1.35f)}; ch = true; moved++;
        }
        if (ch) roadLen(r);
    }
    auto push = [&](std::vector<Pt>& v, float clear) {
        for (Pt& p : v) { float d, hw; V2 foot, dir;
            if (!nearSeg(gCarSegs, gCarGrid, {p.x, p.z}, 0.25f, -1, d, foot, dir, hw)) continue;
            float nx = p.x - foot.x, nz = p.z - foot.z, nl = std::hypot(nx, nz);
            if (nl < 0.05f) { nx = -dir.z; nz = dir.x; nl = 1; }
            p.x = foot.x + nx / nl * (hw + clear); p.z = foot.z + nz / nl * (hw + clear); items++; }
    };
    push(L.bins, 0.8f); push(L.benches, 1.0f); push(L.lamps, 0.7f); push(L.bollards, 0.5f); push(L.posts, 0.8f); push(L.info, 0.9f); push(L.bikes, 1.0f);
    // деревья на проезжей части не растут
    L.trees.erase(std::remove_if(L.trees.begin(), L.trees.end(), [&](const Pt& p) { float d, hw; V2 foot, dir; return nearSeg(gCarSegs, gCarGrid, {p.x, p.z}, 0.2f, -1, d, foot, dir, hw); }), L.trees.end());
    streetSegs(L);
    printf("STREETS pre: path points moved %d, items moved %d\n", moved, items);
}
static void streetsPost(Layout& L) {
    int node = 0; for (const Road& r : L.roads) node = std::max(node, std::max(r.a, r.b) + 1);
    const size_t nr = L.roads.size();
    int made = 0; float total = 0;
    auto solidAt = [&](V2 p, V2 dir) { return cellAt(p.x, p.z) && cellAt(p.x + dir.x * 0.9f, p.z + dir.z * 0.9f) && cellAt(p.x - dir.x * 0.9f, p.z - dir.z * 0.9f); };
    for (size_t ri = 0; ri < nr; ri++) {
        const Road r = L.roads[ri];
        if (r.kind > 2 || r.bridge || r.pts.size() < 2 || r.len < 8.0f) continue;
        const float off = r.w * 0.5f + 1.95f;
        for (int side = -1; side <= 1; side += 2) {
            std::vector<V2> run;
            auto flushRun = [&]() {
                float len = 0; for (size_t i = 0; i + 1 < run.size(); i++) len += std::hypot(run[i + 1].x - run[i].x, run[i + 1].z - run[i].z);
                if (len >= 9.0f) { Road s; s.kind = 7; s.w = 2.6f; s.surf = 1; s.a = node++; s.b = node++; s.pts = run; s.len = len; s.lanes = -1 - r.kind; s.oneway = side > 0 ? 1 : 0; /* lanes < 0: тротуар создан игрой (-1 - вид улицы), oneway - с какой стороны улица */ L.roads.push_back(std::move(s)); made++; total += len; }
                run.clear();
            };
            for (size_t i = 0; i + 1 < r.pts.size(); i++) {
                V2 a = r.pts[i], b = r.pts[i + 1]; float dx = b.x - a.x, dz = b.z - a.z, len = std::hypot(dx, dz); if (len < 0.05f) continue;
                V2 d = {dx / len, dz / len};
                const int ns = std::max(1, (int)std::ceil(len / 2.5f));
                for (int k = 0; k <= ns; k++) {
                    if (k == 0 && i > 0) continue;
                    float t = len * k / ns;
                    V2 p = {a.x + d.x * t - d.z * off * side, a.z + d.z * t + d.x * off * side};
                    bool ok = p.x > L.px0 - 60 && p.x < L.px1 + 60 && p.z > L.pz0 - 60 && p.z < L.pz1 + 60;
                    float dd, hw; V2 foot, dir;
                    if (ok && solidAt(p, d) && p.x > L.px0 && p.x < L.px1 && p.z > L.pz0 && p.z < L.pz1) ok = false;                    // дом, вода
                    if (ok && nearSeg(gCarSegs, gCarGrid, p, 0.5f, (int)ri, dd, foot, dir, hw)) ok = false;         // чужая проезжая часть
                    if (ok && nearSeg(gWalkSegs, gWalkGrid, p, 2.6f, -1, dd, foot, dir, hw)) ok = false;            // тротуар уже есть на карте
                    if (ok) run.push_back(p); else flushRun();
                }
            }
            flushRun();
        }
    }
    streetSegs(L);
    printf("STREETS post: sidewalks %d, %.0f m\n", made, total);
}
// прохожие этого кадра (для машин: пропускают людей на переходе)
// шаг 5.35: стелы выезда и подобное - на ближайший тротуар (сначала тротуар вдоль улицы, потом любая пешая дорожка)
static bool snapToSidewalk(const Layout& L, V2& p, float maxD) {
    for (int pass = 0; pass < 2; pass++) {
        V2 best = p; float bd = maxD;
        for (const Road& r : L.roads) {
            if (r.bridge || r.steps || r.pts.size() < 2) continue;
            if (pass == 0 ? !(r.kind == 7 && r.lanes < 0) : !(r.kind == 4 || r.kind == 5 || r.kind == 7)) continue;
            for (size_t i = 0; i + 1 < r.pts.size(); i++) {
                V2 a = r.pts[i], b = r.pts[i + 1]; float len = std::hypot(b.x - a.x, b.z - a.z);
                if (len < 0.05f) continue;
                if (std::min(a.x, b.x) - maxD > p.x || std::max(a.x, b.x) + maxD < p.x || std::min(a.z, b.z) - maxD > p.z || std::max(a.z, b.z) + maxD < p.z) continue;
                for (float t = 0; t <= len; t += 0.8f) {
                    V2 q = {a.x + (b.x - a.x) * t / len, a.z + (b.z - a.z) * t / len};
                    float d = std::hypot(q.x - p.x, q.z - p.z);
                    if (d >= bd) continue;
                    bool free = !cellAt(q.x, q.z); for (int k = 0; k < 8 && free; k++) { float an = k * 0.7853982f; if (cellAt(q.x + std::cos(an) * 0.9f, q.z + std::sin(an) * 0.9f)) free = false; }
                    float dd, hw; V2 foot, dir; if (free && nearSeg(gCarSegs, gCarGrid, q, 0.3f, -1, dd, foot, dir, hw)) free = false;          /* не на проезжей части */
                    if (free) { bd = d; best = q; }
                }
            }
        }
        if (bd < maxD) { p = best; return true; }
    }
    return false;
}
static std::vector<V2> gWalkPos;
static float carYield(float fx, float fz, V2 d, float v, float want) {
    for (V2 w : gWalkPos) { float ox = w.x - fx, oz = w.z - fz, ahead = ox * d.x + oz * d.z, side = std::fabs(-ox * d.z + oz * d.x);
        if (ahead > -0.5f && ahead < 7.0f + v * 0.8f && side < 2.2f) want = std::min(want, std::max(0.0f, (ahead - 2.5f) * 0.8f)); }
    return want;
}
bool nearStreet(float x, float z, float d) { float dd, hw; V2 foot, dir; return nearSeg(gCarSegs, gCarGrid, {x, z}, d, -1, dd, foot, dir, hw); }
static snow::Zone snowZone(const Layout& L, float ox, float oz, float cell) {
    snow::Zone z; z.cell = cell;
    z.x0 = ox + L.px0 - 24.0f; z.z0 = oz + L.pz0 - 24.0f; z.x1 = ox + L.px1 + 24.0f; z.z1 = oz + L.pz1 + 24.0f;
    auto W = [&](const std::vector<V2>& r) { std::vector<V2> o(r.size()); for (size_t i = 0; i < r.size(); i++) o[i] = {r[i].x + ox, r[i].z + oz}; return o; };
    auto WP = [&](const std::vector<std::vector<V2>>& rs) { snow::ZPoly o; for (const auto& r : rs) o.push_back(W(r)); return o; };
    for (const Road& r : L.roads) {
        if (r.pts.size() < 2) continue;
        static const int CLS[10] = {0, 1, 2, 2, 3, 3, 3, 3, 3, 4};
        snow::ZRoad q; q.pts = W(r.pts); q.w = r.w; q.cls = CLS[std::clamp(r.kind, 0, 9)]; q.lanes = std::max(1, r.lanes); q.oneway = r.oneway != 0; q.bridge = r.bridge == 1;
        if (r.kind == 3 && r.surf != 0) q.cls = 3;
        z.roads.push_back(std::move(q));
    }
    for (const Bld& b : L.blds) if (b.minh < 2.5f && !b.rings.empty()) z.blds.push_back(WP(b.rings));
    for (const Area& a : L.areas) {
        if (a.rings.empty()) continue;
        if (a.kind == 3 || a.kind == 4 || a.kind == 7) z.flat.push_back(WP(a.rings));
        else if (a.kind == 2) z.bare.push_back(WP(a.rings));
    }
    for (V2 e : L.exits) z.doors.push_back({ox + e.x, 3.0f, oz + e.z});
    return z;
}
