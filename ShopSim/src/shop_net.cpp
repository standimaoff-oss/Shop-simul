// ShopSim - шаг 5.57: магазин в игре по сети. Своё помещение записывается коротким текстом (те же строки, что в сохранении:
// стены и проёмы, отделка, фасад, название, предметы, коробки) и рассылается другим игрокам; чужой текст ставится в помещение,
// которое у нас свободно. Торговля, деньги, персонал и покупатели не передаются: в чужом магазине видно обстановку, но не людей.
#include "shop.h"
#include <sstream>
#include <cstdio>
#include <algorithm>
#include <cmath>

std::string Shop::netLot(int i) const {
    if (i < 0 || i >= (int)lots.size()) return "";
    const Lot& lot = lots[i];
    if (!lot.init || lot.state == 0) return "";
    std::ostringstream f;
    f.setf(std::ios::fixed); f.precision(3);
    f << "lot " << lot.state << " " << lot.name << "\n";
    f << "finish " << lot.floorKind << " " << lot.base << "\n";
    f << "facade " << lot.signStyle << " " << lot.awning << " " << lot.facColor << " " << lot.deco << "\n";
    f << "extend " << lot.extD << "\n";
    f << "biz " << lot.biz << " " << (lot.open ? 1 : 0) << "\n";
    for (const Wall& w : lot.walls) {
        f << "wall " << w.ax << " " << w.ay << " " << w.bx << " " << w.by << " " << w.thick << " " << w.outer << " " << w.ext << " " << w.paint << "\n";
        for (const Opening& o : w.ops) f << "op " << o.kind << " " << o.pos << " " << o.w << " " << o.sill << " " << o.h << "\n";
    }
    const bool pm = planMode && i == cur;               // открыт чертёж: настоящие предметы лежат в planKeep
    for (const PlacedItem& it : (pm ? planKeep : lot.items))
        f << "item " << defs[it.def].id << " " << it.id << " " << it.host << " " << it.x << " " << it.y << " " << it.h << " " << it.ang << " " << it.qty << "\n";
    for (const Crate& c : lot.crates)
        f << "crate " << defs[c.def].id << " " << c.n << " " << c.x << " " << c.y << " " << c.ang << " " << c.h << "\n";
    return f.str();
}

bool Shop::netApply(int i, unsigned owner, const std::string& ownerName, const std::string& text) {
    if (i < 0 || i >= (int)lots.size() || !owner || text.empty()) return false;
    Lot& lot = lots[i];
    if (lot.state != 0) return false;                   // помещение у нас своё: каждый видит своё (см. README)
    if (lot.peer && lot.peer != owner) return false;    // уже занято третьим игроком
    if (!lot.peer) {
        initLot(i);
        NetKeep k; k.walls = lot.walls; k.items = lot.items; k.crates = lot.crates; k.name = lot.name; k.floorKind = lot.floorKind; k.base = lot.base;
        k.signStyle = lot.signStyle; k.awning = lot.awning; k.facColor = lot.facColor; k.biz = lot.biz; k.nextId = lot.nextId; k.deco = lot.deco;
        netKeep[i] = k;
    }
    std::istringstream in(text);
    std::string line;
    std::vector<Wall> walls; std::vector<PlacedItem> items; std::vector<Crate> crates;
    Wall* lastWall = nullptr; int outerIdx = 0; bool head = false;
    std::string name = lot.name; int floorKind = lot.floorKind, base = lot.base, signStyle = 0, awning = 0, facColor = 0, biz = 0; unsigned deco = 0; float ext = 0;
    while (std::getline(in, line)) {
        std::istringstream ss(line);
        std::string tag; ss >> tag;
        if (tag == "lot") {
            int st = 0; ss >> st;
            std::string nm; std::getline(ss, nm);
            const size_t a = nm.find_first_not_of(' ');
            if (a != std::string::npos) name = nm.substr(a, 64);
            head = true;
        } else if (tag == "finish") { ss >> floorKind >> base; floorKind = std::clamp(floorKind, -1, 7); base = std::clamp(base, 0, 3); }
        else if (tag == "facade") { ss >> signStyle >> awning >> facColor >> deco; signStyle = std::clamp(signStyle, 0, 10); awning = std::clamp(awning, 0, 4); facColor = std::clamp(facColor, 0, 6); deco &= 3u; }
        else if (tag == "extend") {
            ss >> ext; ext = std::clamp(ext, 0.0f, 12.0f);
            // расширение вглубь дома: один раз отодвигаем заднюю стену так же, как это сделал хозяин (обратно не сдвигается)
            if (ext > lot.extD + 0.05f) { applyExtend(i, ext - lot.extD, true); lot.extD = ext; }
            walls.clear(); outerWalls(i, walls, false); outerIdx = 0; lastWall = nullptr;
        } else if (tag == "biz") { ss >> biz; biz = std::clamp(biz, 0, 1); }
        else if (tag == "wall") {
            if (walls.empty()) outerWalls(i, walls, false);
            Wall w; int pt = 0;
            ss >> w.ax >> w.ay >> w.bx >> w.by >> w.thick >> w.outer >> w.ext >> pt;
            if (ss.fail()) continue;
            w.paint = std::clamp(pt, 0, 11); w.thick = std::clamp(w.thick, 0.05f, 0.6f);
            if (w.outer) {
                const int nOuter = (int)city->premises[i].pts.size();
                lastWall = outerIdx < nOuter && outerIdx < (int)walls.size() ? &walls[outerIdx] : nullptr;
                if (lastWall) lastWall->paint = w.paint;
                outerIdx++;
            } else if (walls.size() < 200 && std::fabs(w.ax) < 80 && std::fabs(w.ay) < 80 && std::fabs(w.bx) < 80 && std::fabs(w.by) < 80) {
                w.ops.clear(); walls.push_back(w); lastWall = &walls.back();
            } else lastWall = nullptr;
        } else if (tag == "op" && lastWall) {
            Opening o; ss >> o.kind >> o.pos >> o.w >> o.sill >> o.h;
            if (!ss.fail() && o.w > 0.2f && o.pos > 0 && o.pos < lastWall->len() && lastWall->ops.size() < 24) lastWall->ops.push_back(o);
        } else if (tag == "item") {
            std::string id; PlacedItem it; int q = -1;
            ss >> id >> it.id >> it.host >> it.x >> it.y >> it.h >> it.ang;
            const bool ok = !ss.fail();
            if (ss >> q) it.qty = q;
            it.def = defIndex(id);
            if (ok && it.def >= 0 && it.id > 0 && items.size() < 1500 && std::fabs(it.x) < 80 && std::fabs(it.y) < 80) items.push_back(it);
        } else if (tag == "crate") {
            std::string id; Crate c;
            ss >> id >> c.n >> c.x >> c.y >> c.ang;
            if (!(ss >> c.h)) c.h = 0;
            c.h = std::clamp(c.h, 0.0f, 3.0f); c.def = defIndex(id);
            if (c.def >= 0 && c.n > 0 && crates.size() < 200) crates.push_back(c);
        }
    }
    if (!head) return false;
    if (walls.empty()) outerWalls(i, walls, false);
    // у хозяина наружные стены несут его проёмы (окна, вторые двери): в списке они шли первыми и уже перенесены по номеру
    for (size_t k = items.size(); k-- > 0;) {            // предмет без своей подставки - убираем
        const int hst = items[k].host;
        if (!hst) continue;
        bool found = false;
        for (const PlacedItem& o : items) found = found || o.id == hst;
        if (!found) items.erase(items.begin() + (long)k);
    }
    prepareWalls(walls);
    lot.walls = walls; lot.items = items; lot.crates = crates; lot.name = name; lot.floorKind = floorKind; lot.base = base;
    lot.signStyle = signStyle; lot.awning = awning; lot.facColor = facColor; lot.deco = deco; lot.biz = biz;
    lot.nextId = 1; for (const PlacedItem& o : items) lot.nextId = std::max(lot.nextId, o.id + 1);
    const bool newOwner = lot.peer != owner;
    lot.peer = owner; lot.peerName = ownerName;
    const int keep = cur;
    setCurrent(i); buildMesh(i);
    if (keep >= 0) setCurrent(keep);
    if (keep == i) { buildCols(); rebuildItemFx(); }
    if (newOwner) printf("NETLOT %d owner=%s items=%d walls=%d\n", i, ownerName.c_str(), (int)lot.items.size(), (int)lot.walls.size());
    rebuildSigns();
    return true;
}

void Shop::netDrop(unsigned owner, int only) {
    bool any = false;
    for (size_t i = 0; i < lots.size(); i++) {
        Lot& lot = lots[i];
        if (!lot.peer || (owner && lot.peer != owner) || (only >= 0 && (int)i != only)) continue;
        auto it = netKeep.find((int)i);
        if (it != netKeep.end()) {
            const NetKeep& k = it->second;
            lot.items = k.items; lot.crates = k.crates; lot.name = k.name; lot.floorKind = k.floorKind; lot.base = k.base;
            lot.signStyle = k.signStyle; lot.awning = k.awning; lot.facColor = k.facColor; lot.biz = k.biz; lot.nextId = k.nextId; lot.deco = k.deco;
            netKeep.erase(it);
        } else { lot.items.clear(); lot.crates.clear(); }
        lot.walls.clear(); outerWalls((int)i, lot.walls, true); prepareWalls(lot.walls);      // расширение остаётся: наружные стены строим заново по контуру
        lot.peer = 0; lot.peerName.clear();
        const int keep = cur;
        setCurrent((int)i); buildMesh((int)i);
        if (keep >= 0) setCurrent(keep);
        if (keep == (int)i) { buildCols(); rebuildItemFx(); }
        any = true;
    }
    if (any) rebuildSigns();
}
