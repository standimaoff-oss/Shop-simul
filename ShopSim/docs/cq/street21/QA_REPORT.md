# QA Report — Chongqing Island v0.5.87

## Build
- Package: `ShopSim-win64-0.5.87.zip` (85.4 MB)
- SHA-256: `c2447b2064d0c6f30124f0c7cd662b6da21e4f8798eccd26b2b64c8c614c996d`
- Files: 2546 (2315 models + textures + sounds + music + map)
- Game EXE: 0.5.86 (unchanged, PE32+ x86-64 Windows GUI)

## What changed since 0.5.86
- **182 residential buildings** rebuilt with detailed facades:
  - Punched windows with glass panes (1.9 × 1.8 m, 3.3 m floor height)
  - Balconies on street-facing sides (1.0–1.25 m deep, 6.5 m bay)
  - External AC units on non-street facades
  - White horizontal banding between floors
  - Ground-floor shops with vitrines, signs, and canopies preserved
- Model sizes: 5x–16x more geometry per building (958 → 14,246 tris typical)

## Map Validation (cq_mapcheck)
- **BAD 0 of 3929** — all pedestrian paths clear of obstacles
- **ON_ROAD 0** — no paths on road surfaces
- **NET**: 71 parts, 82.6% main network, 3583 paths, 346 crossings, 70.6 km total

## Model Integrity
- CRC: **BAD 0 of 2546**
- Model references: **697 unique, 0 missing**
- Texture references: **0 missing** (all cq_ textures present in models/)
- Duplicate names: 0 (QA_REPORT.md in 20 dirs is expected)

## Island Coverage
- Western barrier at x = −490 m (646 sections, 1.6 m high)
- Content removed west of x = −560 m
- 182 infill buildings in 29 style groups across 20 empty zones
- 516 street props added

## Known Limitations
- **No in-game screenshots** — the sandbox runs headless Linux without GPU/Wine rendering
- Android build not available (no SDK/NDK in sandbox)
- Intel HD 620 FPS not measured (requires running the game on real hardware)
