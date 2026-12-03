    // ------------------------------------------------------------------ шаг 5.38: ресторан
    // Файл включается внутрь SimImpl. Гости приходят компаниями, садятся за стол, заказывают по меню,
    // кухня готовит (шеф-повар или игрок у плиты), официант носит, гости едят и платят по счёту.
    struct RSeat { int item = -1; P2 p{0, 0}, look{0, 0}, plate{0, 0}, stand{0, 0}; float topY = 0.765f, sitY = 0; };
    struct RTable { int item = -1; std::vector<int> seats; int party = -1; P2 stand{0, 0}; bool bar = false; };
    struct RGuest { ppl::Inst in; P2 p{0, 0}; int seat = -1, dish = 0, st = 0, drink = -1; std::vector<P2> path; size_t pi = 0; float speed = 1.2f, delay = 0; };
    // состояние компании: 0 идут к столу, 1 ждут, когда примут заказ, 2 заказ готовится, 3 готово - ждут подачи, 4 едят, 5 уходят, 6 ушли
    struct RParty { int id = 0, table = -1, state = 0, cooked = 0; std::vector<RGuest> g; float t = 0, wait = 0; bool claimed = false, angry = false, paid = false; };
    struct ROrder { int party = 0, dish = 0; float left = 0; bool cooking = false; };
    struct RWaiter { bool on = false; ppl::Inst in; P2 p{0, 0}, home{0, 0}; std::vector<P2> path; size_t pi = 0; int task = 0, party = 0; float t = 0; };
    std::vector<RWaiter> rws;               // шаг 5.39: официантов до трёх
    P2 rHome{0, 0};
    // шаг 5.39: игрок сам обслуживает: 1 принять заказ, 2 взять блюда на раздаче, 3 подать
    int rAct = 0, rActParty = 0, rCarry = 0, rByPlayer = 0; float rCarryT = 0; bool rTrig = false, rHasBar = false;
    std::vector<RSeat> rSeats;
    std::vector<RTable> rTables;
    std::vector<P2> rStoveAt, rStoveLook;
    std::vector<RParty> rParties;
    std::vector<ROrder> rOrders;
    int rStamp = -1, rLot = -1, rNext = 1, rTablesAll = 0;
    int rServed = 0, rAngry = 0, rGuests = 0;
    float rSpawnT = 4.0f;
    bool rPlayerCook = false, rPlayerBar = false;
    std::vector<P2> rBarAt;                 // шаг 5.39: место бармена за стойкой: напитки и десерт готовятся здесь, без плиты
    static bool rCold(int k) { return DISHES[k].drink || k == 4; }

    void restoBuild() {
        rStamp = stamp; rLot = lot;
        rSeats.clear(); rTables.clear(); rStoveAt.clear(); rStoveLook.clear(); rParties.clear(); rOrders.clear();
        rws.clear(); rTablesAll = 0; rCarry = 0; rAct = 0; rHasBar = false; rBarAt.clear();
        if (lot < 0) return;
        const Lot& L = S.lots[lot];
        const int passDef = S.defIndex("resto_pass");
        bool homeSet = false;
        rHome = doorIn;
        const int barDef = S.defIndex("resto_bar"), stoolDef = S.defIndex("bar_stool");
        std::vector<P2> tmp;
        for (size_t i = 0; i < L.items.size(); i++) {
            const PlacedItem& it = L.items[i];
            const ItemDef& D = S.defs[it.def];
            P2 u = {std::cos(it.ang), std::sin(it.ang)}, v = {-u.y * handK, u.x * handK};
            if (D.stove) {
                float d = D.d * 0.5f + 0.40f;
                rStoveAt.push_back({it.x + v.x * d, it.y + v.y * d});
                rStoveLook.push_back({it.x, it.y});
                if (!homeSet) { int c = nearestFree({it.x + v.x * (d + 0.7f), it.y + v.y * (d + 0.7f)}, 1.6f); if (c >= 0) rHome = centre(c); }
            }
            if (it.def == passDef && passDef >= 0) {
                int c = nearestFree({it.x + v.x * (D.d * 0.5f + 0.45f), it.y + v.y * (D.d * 0.5f + 0.45f)}, 1.6f);
                if (c >= 0) { rHome = centre(c); homeSet = true; }
            }
            if (D.seats <= 0) continue;
            rTablesAll++;
            RTable T; T.item = (int)i;
            int tc = nearestFree({it.x, it.y}, 2.2f);
            if (tc < 0 || !findPath(doorIn, centre(tc), tmp)) continue;
            T.stand = centre(tc);
            for (int k = 0; k < D.seats && k < 8; k++) {
                float sg = (k % 2) ? -1.0f : 1.0f;
                float lx = D.seats >= 4 ? ((k / 2) % 2 ? D.seatx : -D.seatx) : 0.0f;
                RSeat s; s.item = (int)i; s.topY = D.tabley + it.h;
                s.p = {it.x + u.x * lx + v.x * sg * D.seatz, it.y + u.y * lx + v.y * sg * D.seatz};
                s.look = {it.x + u.x * lx, it.y + u.y * lx};
                s.plate = {it.x + u.x * lx + v.x * sg * 0.21f, it.y + u.y * lx + v.y * sg * 0.21f};
                int sc = nearestFree(s.p, 1.5f);
                if (sc < 0 || !findPath(doorIn, centre(sc), tmp)) continue;
                s.stand = centre(sc);
                T.seats.push_back((int)rSeats.size());
                rSeats.push_back(s);
            }
            if (!T.seats.empty()) rTables.push_back(T);
        }
        // барная стойка: каждый барный стул перед ней - место на одного, тарелка и бокал ставятся на стойку
        for (size_t b = 0; b < L.items.size() && barDef >= 0 && stoolDef >= 0; b++) {
            const PlacedItem& B = L.items[b];
            if (B.def != barDef) continue;
            rHasBar = true;
            P2 u = {std::cos(B.ang), std::sin(B.ang)}, v = {-u.y * handK, u.x * handK};
            rBarAt.push_back({B.x - v.x * 0.05f, B.y - v.y * 0.05f});      // между стойкой и шкафом с бутылками
            if (!homeSet && rStoveAt.empty()) { int c = nearestFree({B.x + v.x * 1.1f + u.x * 1.2f, B.y + v.y * 1.1f + u.y * 1.2f}, 1.8f); if (c >= 0) { rHome = centre(c); homeSet = true; } }
            for (size_t i = 0; i < L.items.size(); i++) {
                const PlacedItem& it = L.items[i];
                if (it.def != stoolDef) continue;
                float lx = (it.x - B.x) * u.x + (it.y - B.y) * u.y, lz = (it.x - B.x) * v.x + (it.y - B.y) * v.y;
                if (std::fabs(lx) > 0.95f || lz < 0.55f || lz > 1.45f) continue;
                bool used = false;
                for (const RTable& T : rTables) used = used || T.item == (int)i;
                if (used) continue;
                rTablesAll++;
                int sc = nearestFree({it.x, it.y}, 1.5f);
                if (sc < 0 || !findPath(doorIn, centre(sc), tmp)) continue;
                RSeat s; s.item = (int)i; s.p = {it.x, it.y}; s.sitY = 0.33f; s.topY = 1.10f + B.h;
                s.look = {it.x - v.x * lz, it.y - v.y * lz};
                s.plate = {it.x - v.x * (lz - 0.30f), it.y - v.y * (lz - 0.30f)};
                s.stand = centre(sc);
                RTable T; T.item = (int)i; T.bar = true; T.stand = s.stand;
                T.seats.push_back((int)rSeats.size());
                rSeats.push_back(s);
                rTables.push_back(T);
            }
        }
    }
    void restoEnsure() { if (rStamp != stamp || rLot != lot) restoBuild(); }
    unsigned restoMenu() const {
        const Lot& L = S.lots[lot];
        unsigned m = 0; int lv = S.level();
        for (int k = 0; k < DISH_N; k++) {
            if (!((L.menu >> k) & 1u) || lv < DISHES[k].lvl || (DISHES[k].bar && !rHasBar)) continue;
            if (rStoveAt.empty() && !(rCold(k) && rHasBar)) continue;          // без плиты - только то, что делают за стойкой
            m |= 1u << k;
        }
        return m;
    }
    bool restoCanOpen(std::string& why) {
        restoEnsure();
        if (!navOk) { why = "Вход загорожен"; return false; }
        if (rTables.empty()) { why = rTablesAll ? "К столам не подойти: оставьте проходы шире 70 см" : "Нужны столы с местами: Рынок → «Ресторан»"; return false; }
        if (rStoveAt.empty() && !rHasBar) { why = "Нужна ресторанная плита (ресторан) или барная стойка (кафе-бар): Рынок → «Ресторан»"; return false; }
        if (!restoMenu()) { why = rStoveAt.empty() ? "Без плиты подают только напитки и чизкейк: включите их в меню (компьютер → «Бизнес»)" : "В меню нет блюд: компьютер → «Бизнес»"; return false; }
        return true;
    }
    RParty* restoParty(int id) { for (RParty& p : rParties) if (p.id == id) return &p; return nullptr; }

    void rTurn(ppl::Inst& in, float dx, float dy, float dt, float lim = 8.0f) {
        if (dx * dx + dy * dy < 1e-8f) return;
        float wx = fr.ex.x * dx + fr.ey.x * dy, wz = fr.ex.z * dx + fr.ey.z * dy;
        float want = std::atan2(wx, wz), diff = want - in.ang;
        while (diff > PI) diff -= 2 * PI;
        while (diff < -PI) diff += 2 * PI;
        in.ang += std::clamp(diff, -lim * dt, lim * dt);
    }
    bool rFollow(P2& p, ppl::Inst& in, const std::vector<P2>& path, size_t& pi, float speed, float dt) {
        float step = speed * dt;
        while (step > 0 && pi < path.size()) {
            P2 t = path[pi];
            float dx = t.x - p.x, dy = t.y - p.y, d = std::hypot(dx, dy);
            if (d <= step) { p = t; step -= d; pi++; }
            else { p.x += dx / d * step; p.y += dy / d * step; rTurn(in, dx, dy, dt); step = 0; }
        }
        return pi >= path.size();
    }
    void rAnim(ppl::Inst& in, int clip, float dt, P2 p, float rate = 1.0f) {
        if (in.clip2 != clip) {
            if (in.blend >= 0.5f) { in.clip = in.clip2; in.t = in.t2; }
            in.clip2 = clip; in.t2 = 0; in.blend = 0;
        }
        in.t += dt * rate; in.t2 += dt * rate;
        in.blend = std::min(1.0f, in.blend + dt / 0.22f);
        V2 w = toW(p);
        in.pos = {w.x, p.y > 0.0f ? FY : 0.0f, w.z};
        in.inside = p.y > 0.05f;
    }

    void restoOrder(RParty& P) {
        P.state = 2; P.t = 0; P.cooked = 0;
        for (const RGuest& g : P.g) rOrders.push_back({P.id, g.dish, DISHES[g.dish].time, false});
    }
    void restoServe(RParty& P) {
        P.state = 4; P.claimed = false;
        P.t = 26.0f + 16.0f * rnd() + 3.0f * P.g.size();
    }
    void restoSpawn(int ti) {
        Lot& L = S.lots[lot];
        RTable& T = rTables[ti];
        unsigned menu = restoMenu();
        int seats = (int)T.seats.size();
        int n = seats <= 1 ? 1 : seats == 2 ? (rnd() < 0.65f ? 2 : 1) : 2 + (int)(rnd() * (seats - 1));
        n = std::clamp(n, 1, seats);
        RParty P; P.id = rNext++; P.table = ti;
        float side = rnd() < 0.5f ? -1.0f : 1.0f, along = 5.0f + 4.0f * rnd();
        // вес блюда: дорогое заказывают реже, дешёвое - чаще
        // основное блюдо: за столом - еда (если в меню только напитки, то напиток), за стойкой - напиток или десерт
        float wsum = 0, wk[DISH_N], dsum = 0, dk[DISH_N];
        bool anyFood = false;
        for (int k = 0; k < DISH_N; k++) anyFood = anyFood || (((menu >> k) & 1u) && !DISHES[k].drink);
        bool anyBar = false;
        for (int k = 0; k < DISH_N; k++) anyBar = anyBar || (((menu >> k) & 1u) && (DISHES[k].drink || k == 4));
        for (int k = 0; k < DISH_N; k++) {
            bool on = (menu >> k) & 1u;
            float price = std::max(0.08f, 1.0f - 0.17f * L.menuPr[k]);
            bool main = T.bar && anyBar ? (DISHES[k].drink || k == 4) : (!DISHES[k].drink || !anyFood);
            wk[k] = on && main ? price * (DISHES[k].bar && T.bar ? 1.6f : 1.0f) : 0.0f;
            dk[k] = on && DISHES[k].drink ? price : 0.0f;
            wsum += wk[k]; dsum += dk[k];
        }
        for (int k = 0; k < n; k++) {
            RGuest g;
            g.seat = T.seats[k];
            g.in.sex = rnd() < 0.5f ? 1 : 0;
            g.in.look = hashU(seed ^ (unsigned)(rNext * 7919 + k * 131));
            g.in.clip = g.in.clip2 = ppl::CLIP_WALK; g.in.blend = 1; g.in.t = g.in.t2 = rnd();
            g.speed = ppl::walkSpeed(g.in.sex) * (0.95f + 0.15f * rnd());
            g.delay = 0.9f * k;
            g.p = streetSpot(side, along + 0.7f * k, 1.4f + 0.3f * (k % 2));
            float r = rnd() * wsum; g.dish = 0;
            for (int d = 0; d < DISH_N; d++) { if (wk[d] <= 0) continue; g.dish = d; if (r < wk[d]) break; r -= wk[d]; }
            g.drink = -1;
            if (!DISHES[g.dish].drink && dsum > 0 && rnd() < 0.5f) {           // к еде - напиток
                float q = rnd() * dsum;
                for (int d = 0; d < DISH_N; d++) { if (dk[d] <= 0) continue; g.drink = d; if (q < dk[d]) break; q -= dk[d]; }
            }
            std::vector<P2> in;
            findPath(doorIn, rSeats[g.seat].stand, in);
            g.path.push_back(doorOut); g.path.push_back(doorIn);
            g.path.insert(g.path.end(), in.begin(), in.end());
            g.path.push_back(rSeats[g.seat].stand);
            V2 w = toW(g.p), d = toW(doorOut);
            g.in.ang = std::atan2(d.x - w.x, d.z - w.z);
            P.g.push_back(g);
        }
        T.party = P.id;
        rGuests += n;
        rParties.push_back(P);
        S.dirtAdd(lot, (0.20f + 0.5f * std::max(S.streetMud, S.streetSlush)) * n);
    }
    void restoLeave(RParty& P, bool angry) {
        P.state = 5; P.angry = angry; P.t = 0;
        float side = rnd() < 0.5f ? -1.0f : 1.0f;
        int k = 0;
        for (RGuest& g : P.g) {
            if (g.st == 3) continue;
            P2 from = g.st == 1 ? rSeats[g.seat].stand : g.p;
            if (g.st == 1) g.p = from;
            g.path.clear(); g.pi = 0;
            std::vector<P2> out;
            if (from.y > 0.05f && findPath(from, doorIn, out)) g.path = out;
            g.path.push_back(doorIn); g.path.push_back(doorOut);
            g.path.push_back(streetSpot(side, 6.0f + 3.0f * rnd() + 0.6f * k, 1.4f + 0.4f * (k % 2)));
            g.st = 2; g.delay = 0.7f * k; k++;
        }
    }
    void restoPay(RParty& P) {
        Lot& L = S.lots[lot];
        long long total = 0;
        for (const RGuest& g : P.g) total += S.dishPrice(L, g.dish) + (g.drink >= 0 ? S.dishPrice(L, g.drink) : 0);
        int lv = S.level();
        if (lv >= 9) total += total / 10;                      // чаевые с 9 уровня
        S.money += total;
        L.revenue += total; L.checks++; L.dayRev += total; L.dayChecks++;
        S.xp += P.g.size() >= 3 ? 2 : 1;
        levelUp(lv);
        float pr = 0;
        for (const RGuest& g : P.g) pr += L.menuPr[g.dish];
        pr /= std::max<size_t>(1, P.g.size());
        float s = std::clamp(1.18f - P.wait / 190.0f, 0.25f, 1.0f) * (1.0f - 0.06f * std::max(0.0f, pr - 1.0f)) * (1.0f - 0.30f * S.dirtK(lot));
        L.rating = std::clamp(L.rating * 0.94f + s * 0.06f, 0.0f, 1.0f);
        const PlacedItem& it = L.items[rTables[P.table].item];
        fl.push_back({{it.x, it.y}, 1.35f, TextFormat("+%s ₽", fmtMoney(total)), {130, 240, 150, 255}, 2.4f});
        P.paid = true; rServed++;
        if (S.cur == lot && S.inside) snd::play(snd::CASH, 0.7f);
    }

    void restoWaiters(float dt, int n) {
        if ((int)rws.size() > n) {
            for (size_t k = n; k < rws.size(); k++) if (RParty* P = restoParty(rws[k].party)) P->claimed = false;
            rws.resize(n);
        }
        while ((int)rws.size() < n) {
            RWaiter w; int k = (int)rws.size();
            int c = nearestFree({rHome.x + 0.7f * k, rHome.y}, 1.6f);
            w.home = c >= 0 ? centre(c) : rHome; w.p = w.home; w.on = true;
            w.in.sex = k == 1 ? 0 : 1; w.in.look = 61231u + (unsigned)lot * 7u + (unsigned)k * 977u; w.in.prop = 6;
            w.in.clip = w.in.clip2 = ppl::CLIP_IDLE; w.in.blend = 1;
            rws.push_back(w);
        }
        for (RWaiter& w : rws) restoWaiter(w, dt);
    }
    void restoWaiter(RWaiter& rw, float dt) {
        auto go = [&](P2 to) { rw.path.clear(); rw.pi = 0; if (!findPath(rw.p, to, rw.path)) rw.path.clear(); rw.path.push_back(to); };
        auto pick = [&]() {
            RParty* best = nullptr;
            for (RParty& P : rParties) if (P.state == 3 && !P.claimed && (!best || P.wait > best->wait)) best = &P;
            if (best) { best->claimed = true; rw.party = best->id; rw.task = 2; rw.t = 0; go(rw.home); return true; }
            for (RParty& P : rParties) if (P.state == 1 && !P.claimed && (!best || P.wait > best->wait)) best = &P;
            if (best) { best->claimed = true; rw.party = best->id; rw.task = 1; rw.t = 0; go(rTables[best->table].stand); return true; }
            return false;
        };
        bool moving = false;
        const float sp = 1.75f;
        RParty* P = rw.task >= 1 && rw.task <= 3 ? restoParty(rw.party) : nullptr;
        if (rw.task >= 1 && rw.task <= 3 && (!P || P->state >= 5)) { rw.task = 4; go(rw.home); P = nullptr; }
        switch (rw.task) {
        case 0: pick(); break;
        case 1:
            if (!rFollow(rw.p, rw.in, rw.path, rw.pi, sp, dt)) { moving = true; break; }
            { const PlacedItem& it = S.lots[lot].items[rTables[P->table].item]; rTurn(rw.in, it.x - rw.p.x, it.y - rw.p.y, dt); }
            rw.t += dt;
            if (rw.t > 2.6f) { restoOrder(*P); P->claimed = false; rw.task = 4; go(rw.home); }
            break;
        case 2:
            if (!rFollow(rw.p, rw.in, rw.path, rw.pi, sp, dt)) { moving = true; break; }
            rw.t += dt;
            if (rw.t > 1.0f) { rw.task = 3; rw.t = 0; go(rTables[P->table].stand); }
            break;
        case 3:
            if (!rFollow(rw.p, rw.in, rw.path, rw.pi, sp, dt)) { moving = true; break; }
            { const PlacedItem& it = S.lots[lot].items[rTables[P->table].item]; rTurn(rw.in, it.x - rw.p.x, it.y - rw.p.y, dt); }
            rw.t += dt;
            if (rw.t > 1.4f) { restoServe(*P); rw.task = 4; go(rw.home); }
            break;
        default:
            if (pick()) break;
            if (!rFollow(rw.p, rw.in, rw.path, rw.pi, sp, dt)) moving = true;
            else rw.task = 0;
            break;
        }
        rAnim(rw.in, moving ? ppl::CLIP_WALK : ((rw.task == 1 || rw.task == 3) && rw.t > 0.3f) ? ppl::CLIP_TAKE : ppl::CLIP_IDLE, dt, rw.p, moving ? sp / ppl::walkSpeed(rw.in.sex) : 1.0f);
    }

    void restoStep(float dt, P2 pl) {
        Lot& L = S.lots[lot];
        if (!cu.empty()) clear();
        hw.on = false;
        restoEnsure();
        floorStep(dt, pl);
        if (L.open) {
            std::string why;
            if (!restoCanOpen(why)) { L.open = false; whyClosed = why; S.say("Ресторан закрыт: " + why, 4.5f); }
        }
        const bool chef = L.staff & 64u, waiter = L.staff & 128u;
        rPlayerCook = false;
        if (S.inside && S.cur == lot)
            for (P2 q : rStoveAt) if (std::hypot(pl.x - q.x, pl.y - q.y) < 1.7f) rPlayerCook = true;
        rPlayerBar = false;
        if (S.inside && S.cur == lot)
            for (P2 q : rBarAt) if (std::hypot(pl.x - q.x, pl.y - q.y) < 1.6f) rPlayerBar = true;
        const bool kitchen = (chef || rPlayerCook) && !rStoveAt.empty();
        const bool barOn = rHasBar && (chef || waiter || rPlayerBar);            // за стойкой напитки наливает любой сотрудник или вы сами
        // новые гости
        if (L.open && restoMenu() && S.trafficNow() > 0) {
            rSpawnT -= dt;
            if (rSpawnT <= 0) {
                const Premise& pr = S.city->premises[lot];
                float perMin = 1.0f * (1.0f + pr.traffic * 0.04f) * (0.45f + 0.9f * L.rating) * S.trafficNow() * S.weatherK * (S.level() >= 10 ? 1.25f : 1.0f) * (1.0f - 0.30f * S.dirtK(lot));
                perMin = std::clamp(perMin, 0.35f, 4.0f);
                rSpawnT = 60.0f / perMin * (0.6f + 0.8f * rnd());
                std::vector<int> freeT;
                for (size_t t = 0; t < rTables.size(); t++) if (rTables[t].party < 0) freeT.push_back((int)t);
                if (!freeT.empty()) restoSpawn(freeT[std::min(freeT.size() - 1, (size_t)(rnd() * freeT.size()))]);
            }
        }
        // кухня: одна плита - одно блюдо одновременно
        if (kitchen || barOn) {
            int slots = kitchen ? (int)rStoveAt.size() : 0, barSlots = barOn ? (rPlayerBar ? 2 : 1) : 0;
            float k = rPlayerCook && chef ? 1.5f : rPlayerCook ? 1.25f : 1.0f;
            for (ROrder& o : rOrders) {
                float sp = 0;
                if (rCold(o.dish) && barSlots > 0) { barSlots--; sp = 1.0f; }
                else if (slots > 0) { slots--; sp = k; }
                if (sp <= 0) continue;
                if (!o.cooking) {
                    o.cooking = true;
                    int cost = DISHES[o.dish].cost;
                    S.money -= cost; L.cogs += cost; L.dayCogs += cost;       // продукты покупаются в момент готовки
                }
                o.left -= dt * sp;
            }
            for (size_t i = rOrders.size(); i-- > 0;)
                if (rOrders[i].left <= 0) {
                    if (RParty* P = restoParty(rOrders[i].party)) { P->cooked++; if (P->state == 2 && P->cooked >= (int)P->g.size()) { P->state = 3; P->t = 0; } }
                    rOrders.erase(rOrders.begin() + i);
                }
        }
        restoWaiters(dt, waiter ? std::clamp(L.waiters, 1, 3) : 0);
        // игрок обслуживает сам
        rAct = 0; rActParty = 0;
        if (((S.inside && S.cur == lot) || S.restoAuto) && L.open) {
            P2 me = pl;
            if (S.restoAuto) {                                       // автотест: «игрок» сам подходит куда нужно и жмёт кнопку
                rTrig = S.restoAuto == 1;
                if (RParty* P = restoParty(rCarry)) { const PlacedItem& it = L.items[rTables[P->table].item]; me = {it.x, it.y}; }
                else {
                    me = rHome;
                    for (RParty& P : rParties) if (P.state == 1 && !P.claimed) { const PlacedItem& it = L.items[rTables[P.table].item]; me = {it.x, it.y}; break; }
                }
            }
            auto tableAt = [&](const RParty& P) { const PlacedItem& it = L.items[rTables[P.table].item]; return P2{it.x, it.y}; };
            if (rCarry) {
                RParty* P = restoParty(rCarry);
                rCarryT += dt;
                if (!P || P->state != 3 || rCarryT > 60.0f) { if (P && P->state == 3) P->claimed = false; rCarry = 0; }
                else { P2 q = tableAt(*P); if (std::hypot(me.x - q.x, me.y - q.y) < 2.0f) { rAct = 3; rActParty = P->id; } }
            } else {
                float best = 2.0f;
                for (RParty& P : rParties)
                    if (P.state == 1 && !P.claimed) { P2 q = tableAt(P); float d = std::hypot(me.x - q.x, me.y - q.y); if (d < best) { best = d; rAct = 1; rActParty = P.id; } }
                if (!rAct && (std::hypot(me.x - rHome.x, me.y - rHome.y) < 2.2f || rPlayerCook)) {
                    RParty* b = nullptr;
                    for (RParty& P : rParties) if (P.state == 3 && !P.claimed && (!b || P.wait > b->wait)) b = &P;
                    if (b) { rAct = 2; rActParty = b->id; }
                }
            }
            if (rTrig && rAct) {
                if (RParty* P = restoParty(rActParty)) {
                    if (rAct == 1) restoOrder(*P);
                    else if (rAct == 2) { rCarry = P->id; rCarryT = 0; P->claimed = true; }
                    else { restoServe(*P); rCarry = 0; }
                    rByPlayer++;
                    if (!S.restoAuto) snd::play(snd::BEEP, 0.5f);
                }
                rAct = 0;
            }
        } else if (rCarry) { if (RParty* P = restoParty(rCarry)) P->claimed = false; rCarry = 0; }
        rTrig = false;
        // компании
        for (RParty& P : rParties) {
            bool allSeated = true, allGone = true;
            for (RGuest& g : P.g) {
                if (g.st == 3) continue;
                allGone = false;
                bool moving = false;
                if (g.st == 0 || g.st == 2) {
                    if (g.delay > 0) g.delay -= dt;
                    else if (!rFollow(g.p, g.in, g.path, g.pi, g.speed, dt)) moving = true;
                    else if (g.st == 0) { g.st = 1; g.p = rSeats[g.seat].p; }
                    else { g.st = 3; continue; }
                }
                if (g.st != 1) allSeated = false;
                if (g.st == 1) {
                    const RSeat& s = rSeats[g.seat];
                    rTurn(g.in, s.look.x - s.p.x, s.look.y - s.p.y, dt, 14.0f);
                    rAnim(g.in, ppl::CLIP_SIT, dt, g.p);
                    g.in.pos.y += s.sitY;
                } else rAnim(g.in, moving ? ppl::CLIP_WALK : ppl::CLIP_IDLE, dt, g.p, moving ? g.speed / ppl::walkSpeed(g.in.sex) : 1.0f);
            }
            switch (P.state) {
            case 0: if (allSeated) { P.state = 1; P.t = 0; } break;
            case 1:
                P.t += dt; P.wait += dt;
                if (!P.claimed && P.t > 35.0f) restoOrder(P);     // официанта нет или он не успевает: гости сами идут заказывать к раздаче, это долго
                else if (P.t > 110.0f) restoLeave(P, true);
                break;
            case 2:
                P.t += dt; P.wait += dt;
                if (P.t > 260.0f) restoLeave(P, true);
                break;
            case 3:
                P.t += dt; P.wait += dt;
                if (!P.claimed && P.t > 30.0f) restoServe(P);      // сами забирают блюда с раздачи
                else if (P.t > 150.0f) restoLeave(P, true);
                break;
            case 4:
                P.t -= dt;
                if (P.t <= 0) { restoPay(P); restoLeave(P, false); }
                break;
            default:
                if (allGone) P.state = 6;
                break;
            }
            if (P.state == 5 && P.angry && !P.paid) {
                P.paid = true; rAngry++; L.lost++;
                L.rating = std::clamp(L.rating * 0.93f, 0.0f, 1.0f);
                for (size_t i = rOrders.size(); i-- > 0;) if (rOrders[i].party == P.id) rOrders.erase(rOrders.begin() + i);
                const PlacedItem& it = L.items[rTables[P.table].item];
                fl.push_back({{it.x, it.y}, 1.5f, "Не дождались", {255, 150, 130, 255}, 2.6f});
            }
        }
        for (size_t i = rParties.size(); i-- > 0;) {
            RParty& P = rParties[i];
            // стол освобождается, как только гости отошли от него
            if (P.state >= 5 && P.table >= 0 && P.table < (int)rTables.size() && rTables[P.table].party == P.id) {
                bool up = true;
                for (const RGuest& g : P.g) up = up && (g.st == 3 || (g.st == 2 && g.pi >= 2));
                if (up) rTables[P.table].party = -1;
            }
            if (P.state == 6) { if (rTables[P.table].party == P.id) rTables[P.table].party = -1; rParties.erase(rParties.begin() + i); }
        }
        for (size_t i = fl.size(); i-- > 0;) {
            fl[i].t -= dt; fl[i].h += 0.35f * dt;
            if (fl[i].t <= 0) fl.erase(fl.begin() + i);
        }
    }
