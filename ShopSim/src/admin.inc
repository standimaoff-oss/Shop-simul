// ShopSim, шаг 5.35: меню администратора (F3) - для проверки игры: деньги, время, погода, время года, транспорт,
// перемещение между городами. Включается внутрь кадра main.cpp (после остального интерфейса).
if (gAdmin) {
    if (cursorLocked) { EnableCursor(); cursorLocked = false; }
    const float k = std::clamp(SH / 720.0f, 0.75f, 1.6f);
    const float pw = 640 * k, ph = 560 * k;
    Rectangle pr = {SW * 0.5f - pw * 0.5f, SH * 0.5f - ph * 0.5f, pw, ph};
    DrawRectangleRounded(pr, 0.03f, 6, {14, 18, 26, 240});
    DrawRectangleRounded({pr.x, pr.y, pw, 36 * k}, 0.3f, 6, {150, 60, 40, 255});
    text("МЕНЮ АДМИНИСТРАТОРА", pr.x + 14 * k, pr.y + 8 * k, 17 * k, WHITE, true, false);
    textCentered("F3 · закрыть", pr.x + pw - 70 * k, pr.y + 18 * k, 13 * k, {255, 226, 214, 255});
    float x = pr.x + 14 * k, y = pr.y + 46 * k;
    const float x0 = x, xr = pr.x + pw - 14 * k, bh = 28 * k;
    const Vector2 mp = GetMousePosition();
    const bool click = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    auto head = [&](const char* t) { if (x > x0) { x = x0; y += bh + 6 * k; } text(t, x, y, 13.5f * k, {170, 186, 210, 255}, true, false); y += 19 * k; };
    auto btn = [&](const char* t, Color c = {52, 62, 80, 255}, bool on = false) -> bool {
        float w = MeasureTextEx(gFont, t, 14 * k, 0).x + 22 * k;
        if (x + w > xr) { x = x0; y += bh + 5 * k; }
        Rectangle r = {x, y, w, bh};
        bool hot = CheckCollisionPointRec(mp, r);
        if (on) c = {40, 130, 76, 255};
        if (hot) { c.r = (unsigned char)std::min(255, c.r + 26); c.g = (unsigned char)std::min(255, c.g + 26); c.b = (unsigned char)std::min(255, c.b + 26); }
        DrawRectangleRounded(r, 0.25f, 6, c);
        textCentered(t, r.x + w / 2, r.y + bh / 2, 14 * k, WHITE, true);
        x += w + 6 * k;
        return hot && click;
    };
    static std::string adminMsg; static float adminMsgT = 0;
    auto note = [&](const std::string& s) { adminMsg = s; adminMsgT = 4.0f; };
    auto leaveAll = [&]() {                                  // выйти из помещений и транспорта перед перемещением
        if (shop.tillUi()) shop.tillEsc();
        if (shop.bankUi()) shop.bankEsc();
        mode = MODE_WALK;
    };
    auto jump = [&](float wx, float wz, float yw, const char* what) { leaveAll(); player = {wx, 1.7f, wz}; yaw = yw; pitch = 0.0f; note(std::string("Перемещение: ") + what); };

    head("Деньги");
    if (btn("+10 000 ₽")) { shop.money += 10000; note("Выдано 10 000 ₽"); }
    if (btn("+100 000 ₽")) { shop.money += 100000; note("Выдано 100 000 ₽"); }
    if (btn("+1 000 000 ₽")) { shop.money += 1000000; note("Выдан 1 000 000 ₽"); }
    if (btn("+10 000 000 ₽")) { shop.money += 10000000; note("Выдано 10 000 000 ₽"); }
    if (btn("Обнулить деньги")) { shop.money = 0; note("Деньги обнулены"); }
    if (btn("Погасить кредит")) { shop.loan.debt = 0; shop.loan.pay = 0; shop.loan.days = 0; note("Кредит погашен"); }

    head(TextFormat("Уровень (сейчас: %d)", shop.level()));
    if (btn("Повысить уровень")) { if (shop.level() < MAX_LEVEL) { shop.xp = shop.xpForLevel(shop.level() + 1); shop.save(); note(TextFormat("Уровень повышен до %d", shop.level())); } else note("Уровень уже максимальный (6)"); }
    if (btn("Максимальный уровень")) { shop.xp = std::max(shop.xp, shop.xpForLevel(MAX_LEVEL)); shop.save(); note("Уровень 10: открыты все группы товаров и кредиты"); }
    head("Время суток");
    static const struct { const char* n; float m; } TM[6] = {{"06:00", 360}, {"09:00", 540}, {"13:00", 780}, {"18:00", 1080}, {"21:30", 1290}, {"02:00", 120}};
    for (const auto& t : TM) if (btn(t.n)) { shop.clockMin = t.m; note(std::string("Время: ") + t.n); }
    if (btn("Конец дня (23:58)")) { shop.clockMin = 1438; note("Через пару минут наступит полночь: расчёт дня"); }

    head(TextFormat("Погода (сейчас: %s%s)", env::kindName(env::S.kind), env::S.forced >= 0 ? ", закреплена" : ""));
    if (btn("Авто", {52, 62, 80, 255}, env::S.forced < 0)) { env::force(-1); note("Погода меняется сама"); }
    for (int w = 0; w < env::KIND_COUNT; w++) if (btn(env::kindName(w), {52, 62, 80, 255}, env::S.forced == w)) { env::force(w); note(std::string("Погода: ") + env::kindName(w)); }

    head(TextFormat("Время года (сейчас: %s)", env::seasonName(env::S.season)));
    for (int s2 = 0; s2 < 4; s2++)
        if (btn(env::seasonName(s2), {52, 62, 80, 255}, env::S.season == s2)) {
            int passed = (int)((std::max(1, shop.day) - 1) * 5.0f / 90.0f);
            env::S.startSeason = ((s2 - passed) % 4 + 4) % 4;
            env::setSnow(s2 == 2 ? 0.9f : 0.0f);
            note(std::string("Время года: ") + env::seasonName(s2));
        }
    if (btn("Снег: насыпать")) { env::setSnow(0.9f); note("Снежный покров 90 %"); }
    if (btn("Снег: убрать")) { env::setSnow(0.0f); note("Снег убран"); }

    head("Транспорт");
    if (btn("Своя машина: выдать и сесть")) {
        leaveAll();
        if (own::debugGive(player) && own::debugDrive(own::count() - 1, player, yaw)) note("Вы за рулём: " + own::car(own::count() - 1).title + ". Нажмите ещё раз - будет следующая машина");
        else note("Свободных машин рядом нет");
    }
    if (btn("Двухэтажный автобус (Берлин)")) {
        leaveAll();
        float yw = 0; V2 a = ber::arrival(yw); player = {a.x, 1.7f, a.z}; yaw = yw;
        note(ber::debugRide() ? "Вы на верхней палубе автобуса в Берлине" : "Автобусов в Берлине сейчас нет");
    }
    if (btn("К автобусной остановке (Самара)")) {
        int bi = -1; float bd = 1e9f; Vector3 bp{0, 0, 0}, bf{0, 0, 1};
        for (int i = 0; i < traffic::busStops(); i++) { Vector3 q, f; if (!traffic::busStopSpot(i, 3.0f, q, f)) continue; float d = std::hypot(q.x - adminHome.x, q.z - adminHome.z); if (d < bd) { bd = d; bi = i; bp = q; bf = f; } }
        if (bi >= 0) jump(bp.x, bp.z, std::atan2(bf.x, -bf.z), "остановка автобуса (дождитесь автобуса, вход - E)"); else note("Остановок нет");
    }

    head("Перемещение");
    if (btn("Самара: свой магазин")) jump(adminHome.x, adminHome.z, adminYaw, "Самара");
    if (city.hasAir && btn("Аэропорт")) jump(city.airO.x - city.airN.x * 4.0f, city.airO.z - city.airN.z * 4.0f, std::atan2(city.airN.x, -city.airN.z), "аэропорт");
    if (btn("Банк")) jump(city.bankDoor.x - city.bankN.x * 6.0f, city.bankDoor.z - city.bankN.z * 6.0f, yaw, "банк");
    if (btn("Острова")) { leaveAll(); float ix = isl::IX + 2.0f, iz = isl::IZ + 96.0f; player = {ix, 1.7f + std::max(isl::SEA, isl::floorY(ix, iz)), iz}; note("Перемещение: острова"); }
    if (ber::layout().ok && btn("Берлин")) { float yw = 0; V2 a = ber::arrival(yw); jump(a.x, a.z, yw, "Берлин"); }
    if (cq::ok() && btn("Чунцин (стройка)")) { float cx, cz, yw; cq::start(cx, cz, yw); jump(cx, cz, yw, "Чунцин, площадь Цзефанбэй"); }      // шаг 5.67
    if (bj::layout().ok && btn("Пекин")) { float yw = 0; V2 a = bj::arrival(yw); jump(a.x, a.z, yw, "Пекин"); }
    if (btn("Швейцария")) { leaveAll(); float yw = 0; V2 a = sw::arrival(yw); player = {a.x, sw::floorY(a.x, a.z) + 1.7f, a.z}; yaw = yw; note("Перемещение: Швейцария"); }

    head("Прочее");
    if (btn("Диагностика графики", {52, 62, 80, 255}, showDiag)) { showDiag = !showDiag; gAdmin = false; }
    if (btn(TextFormat("День игры: %d  (+1)", shop.day))) { shop.day++; note("Номер дня увеличен (без расчёта дня)"); }
    if (btn("Сохранить игру")) { shop.save(); note("Игра сохранена"); }

    if (adminMsgT > 0) {
        adminMsgT -= GetFrameTime();
        DrawRectangleRounded({pr.x + 14 * k, pr.y + ph - 38 * k, pw - 28 * k, 28 * k}, 0.3f, 6, {36, 96, 60, 240});
        textCentered(adminMsg.c_str(), pr.x + pw / 2, pr.y + ph - 24 * k, 14 * k, WHITE, true);
    } else textCentered("Меню для проверки игры: изменения сразу действуют и попадают в сохранение", pr.x + pw / 2, pr.y + ph - 24 * k, 12.5f * k, {150, 162, 180, 255});
}
