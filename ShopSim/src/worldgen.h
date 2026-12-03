// ShopSim - превращение данных города в геометрию
#pragma once
#include "city.h"
#include "geo.h"
#include <map>
#include <string>
#include <set>

struct SignCell { float u0, v0, u1, v1, aspect; };

// asModels - виды объектов, которые рисуются 3D-моделями (для них статическая геометрия не строится)
// шаг 5.25: створки двери банка (open - распахнуты внутрь)
void buildBankDoors(const City& city, MeshBuilder& mb, bool open);
void buildIsland(City& city, MeshBuilder& mb);
void buildBerlin(City& city, MeshBuilder& mb);
void buildBeijing(City& city, MeshBuilder& mb);       // шаг 5.32: Пекин (beijing.inc)        // шаг 5.30: Берлин (berlin.inc), отдельная сетка        // шаг 5.28: острова (island.inc), отдельная сетка
void buildWorld(City& city, MeshBuilder& mb, const std::map<std::string, SignCell>& signCells, const std::set<std::string>& asModels);
void pavilionDims(const Building& b, float& cellH, float& fascia);
const float PREMISE_LINTEL = 0.25f;     // на сколько вырез в фасаде выше потолка торгового помещения

// триангуляция многоугольника (earcut): для пола / потолка помещений
void triangulateRing(const std::vector<V2>& ring, std::vector<V2>& outVerts, std::vector<unsigned>& outIdx);
