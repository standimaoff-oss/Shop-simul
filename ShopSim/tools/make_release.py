#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Сборка проверенной поставки Windows ShopSim-win64-*.zip.

В проекте нет каталога assets: его мастер-копия лежит в ShopSim-win64.zip
(см. ASSETS_IN_ZIP.txt). Поэтому поставка собирается из эталонного архива:
берётся проверенный ShopSim.exe и все assets, добавляются русский быстрый
старт, план Чунцина и отчёт проверки. Исходники в архив не кладутся.

Если карта и модели пересобраны вне эталонного архива, третьим аргументом
можно передать каталог assets: карта, cq_floor.bin и все models будут взяты
из него, а звук, музыка, шрифты и остальные ресурсы — из эталонного архива.

Запуск:
    python3 tools/make_release.py [ShopSim-win64.zip] [ShopSim-win64-0.5.86.zip] [каталог assets]
"""
import hashlib
import os
import re
import struct
import shutil
import sys
import time
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
VERSION = "0.5.86"


def sha(b):
    return hashlib.sha256(b).hexdigest()


def pe_info(b):
    """Достаточно разбора PE, чтобы не положить в архив не тот файл."""
    assert b[:2] == b"MZ", "нет MZ"
    pe = struct.unpack_from("<I", b, 0x3C)[0]
    assert b[pe:pe + 4] == b"PE\0\0", "нет PE"
    machine, nsec = struct.unpack_from("<HH", b, pe + 4)
    opt = pe + 24
    magic = struct.unpack_from("<H", b, opt)[0]
    assert machine == 0x8664 and magic == 0x20B, "нужен 64-битный PE32+"
    subsystem = struct.unpack_from("<H", b, opt + 68)[0]
    return {"machine": machine, "sections": nsec, "subsystem": subsystem}


def ssm_textures(b):
    """Имена текстур из заголовков SSM1/SSM2 (данные распаковывать не нужно)."""
    if b[:4] == b"SSM2":
        def header(o):
            return o + 1 + b[o] + 12 + 40

        out = []
        o = 32
        for _ in range(struct.unpack_from("<I", b, 4)[0]):
            ln = b[o]
            out.append(b[o + 1:o + 1 + ln].decode("latin1"))
            _, nv, ni = struct.unpack_from("<III", b, o + 1 + ln)
            o = header(o) + nv * 13 + ni * 2
        assert o == len(b), "битый SSM2"
        return out
    assert b[:4] == b"SSM1", "не SSM"
    out = []
    o = 32
    for _ in range(struct.unpack_from("<I", b, 4)[0]):
        ln = b[o]
        out.append(b[o + 1:o + 1 + ln].decode("latin1"))
        _, nv, ni = struct.unpack_from("<III", b, o + 1 + ln)
        o += 1 + ln + 12 + 40 + nv * 14 + ni * 2
    assert o == len(b), "битый SSM1"
    return out


def check_assets(z, names):
    """Все модели карты, предметы и текстуры моделей должны лежать в архиве."""
    base = "ShopSim/assets/"
    m = "ShopSim/assets/models/"
    mp = set(n for n in names if n.startswith(m) and n.endswith(".ssm"))
    text = z.read(base + "chongqing.txt").decode("utf-8")
    refs = set()
    for ln in text.splitlines():
        p = ln.split()
        if p and p[0] in ("M", "G"):
            refs.add(p[1])
        elif p and p[0] == "T" and p[1] != "tree":
            refs.add(p[1])
    miss = sorted(r for r in refs if m + r + ".ssm" not in mp)
    assert not miss, "нет моделей карты: %s" % miss[:10]
    items = z.read(base + "items.txt").decode("utf-8")
    iids = [ln.split()[1] for ln in items.splitlines() if ln.startswith("I ")]
    miss = [i for i in iids if m + i + ".ssm" not in mp]
    assert not miss, "нет моделей предметов: %s" % miss[:10]
    bad_tex = []
    ntex = 0
    for n in sorted(mp):
        for t in ssm_textures(z.read(n)):
            if not t:
                continue
            ntex += 1
            if m + t not in names:
                bad_tex.append((n, t))
    assert not bad_tex, "нет текстур моделей: %s" % bad_tex[:10]
    return {"map_models": len(refs), "items": len(iids), "ssm": len(mp),
            "model_texture_refs": ntex}


def main():
    src = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, "..", "ShopSim-win64.zip")
    out = sys.argv[2] if len(sys.argv) > 2 else os.path.join(ROOT, "..", "ShopSim-win64-%s.zip" % VERSION)
    asset_dir = os.path.abspath(sys.argv[3]) if len(sys.argv) > 3 else None
    if not os.path.exists(src):
        raise SystemExit("нет эталонного архива: " + src)
    if asset_dir:
        assert os.path.isfile(os.path.join(asset_dir, "chongqing.txt")), "нет новой chongqing.txt"
        assert os.path.isfile(os.path.join(asset_dir, "cq_floor.bin")), "нет нового cq_floor.bin"
        assert os.path.isdir(os.path.join(asset_dir, "models")), "нет каталога models"
    t0 = time.time()
    checks = []
    with zipfile.ZipFile(src) as zin:
        assert zin.testzip() is None, "CRC эталонного архива"
        names = set(zin.namelist())
        assert "ShopSim/ShopSim.exe" in names and "ShopSim/assets/chongqing.txt" in names
        exe = zin.read("ShopSim/ShopSim.exe")
        pe = pe_info(exe)
        assert VERSION.encode() in exe, "версия exe не " + VERSION
        checks.append("PE32+ x86-64, GUI, версия %s, %d байт" % (VERSION, len(exe)))
        ac = check_assets(zin, names)
        checks.append("%s: карта %d, предметы %d, .ssm %d, ссылки на текстуры %d — все на месте" %
                      ("эталонный архив" if asset_dir else "модели",
                       ac["map_models"], ac["items"], ac["ssm"], ac["model_texture_refs"]))
        plan = os.path.join(ROOT, "docs", "chongqing_plan.png")
        assert os.path.exists(plan), "сначала python3 tools/make_plan_image.py"
        pb = open(plan, "rb").read()
        assert pb[:8] == b"\x89PNG\r\n\x1a\n" and len(pb) > 100000
        qa = os.path.join(ROOT, "docs", "cq", "street20", "QA_REPORT.md")
        qb = open(qa, "rb").read()
        assert b"PASS" in qb
        quick = """ShopSim 0.5.86 — Windows 64-бит
================================

1. Распакуйте весь архив в отдельную папку.
2. Запустите ShopSim.exe. Рядом обязательно должна быть папка assets.
3. Нужна видеокарта с OpenGL 3.3. Если игра сама не выбрала режим
   для слабого ПК, запустите ShopSim_lowspec.bat.

Сохранение: save\shopsim_save.txt рядом с игрой. Новая игра: ShopSim.exe --newgame.

Чунцин: F3 -> «Перемещение» -> «Чунцин (стройка)».
План достроенного острова: docs\chongqing_plan.png.
Пустоши между кварталами: docs\chongqing_infill.png.
Западнее x = -560 м удалено; барьер в 70 м от края: docs\chongqing_barrier.png.

Это ПК-версия. Телефонная сборка в этот архив не входит.
"""
        quick = quick.replace("\n", "\r\n").encode("utf-8")
        report = [
            "Проверка поставки ShopSim %s" % VERSION,
            "=" * 46,
            "дата: " + time.strftime("%Y-%m-%d %H:%M:%S UTC", time.gmtime()),
            "эталон: " + os.path.basename(src),
            "ShopSim.exe SHA-256: " + sha(exe),
            "план SHA-256: " + sha(pb),
            "",
            "Карта: шаг 5.89, пустоши острова достроены; западнее x = -560 м удалено;",
            "  барьер x = -490 м:",
            "  docs/cq/street20/QA_REPORT.md",
            "  Базовый EXE 0.5.86 ранее проходил cqtest 5x12 и Wine cqtest/airtest.",
            "  Новая карта 5.89 в этой Linux-песочнице без Windows/Wine не запускалась:",
            "  проверялись формат PE, состав поставки, модели, текстуры и CRC архива.",
            "  Карта и модели: " + (asset_dir if asset_dir else "эталонный архив"),
            "",
        ] + ["OK  " + c for c in checks]
        extra = {
            "ShopSim/ПРОЧТИ_МЕНЯ.txt": quick,
            "ShopSim/ASSETS_IN_ZIP.txt": open(os.path.join(ROOT, "ASSETS_IN_ZIP.txt"), "rb").read(),
            "ShopSim/docs/cq/street20/QA_REPORT.md": qb,
        }
        # Галерея должна быть самостоятельной и внутри ZIP: добавляем все фото,
        # на которые ссылаются PHOTOS.md и photos.html.
        docs_dir = os.path.join(ROOT, "docs")
        for base, dirs, files in os.walk(docs_dir):
            dirs[:] = [d for d in dirs if d != "release"]
            for fn in files:
                full = os.path.join(base, fn)
                rel = os.path.relpath(full, docs_dir).replace(os.sep, "/")
                extra["ShopSim/docs/" + rel] = open(full, "rb").read()
        photos = extra["ShopSim/docs/PHOTOS.md"].decode("utf-8")
        local_images = [u for u in re.findall(r"!\[[^\]]*\]\(([^)]+)\)", photos)
                       if not u.startswith(("http://", "https://", "data:"))]
        missing_images = [u for u in local_images if "ShopSim/docs/" + u not in extra]
        assert not missing_images, "нет фото для PHOTOS.md: %s" % missing_images[:5]
        checks.append("галерея: %d локальных изображений, все включены в архив" % len(local_images))
        tmp = out + ".tmp"
        assert not (set(extra) & names), "в эталоне уже есть добавляемые файлы"
        if asset_dir:
            # Меняем только карту, сетку пола и модели. Неизменённые ресурсы
            # копируются с исходными ZipInfo и сжатием.
            replaced = {"ShopSim/assets/chongqing.txt", "ShopSim/assets/cq_floor.bin"}
            with zipfile.ZipFile(tmp, "w") as zout:
                for info in zin.infolist():
                    n = info.filename
                    if n in replaced or n.startswith("ShopSim/assets/models/"):
                        continue
                    zout.writestr(info, zin.read(n))
                for n in ("chongqing.txt", "cq_floor.bin"):
                    zout.write(os.path.join(asset_dir, n), "ShopSim/assets/" + n,
                               compress_type=zipfile.ZIP_DEFLATED, compresslevel=9)
                md = os.path.join(asset_dir, "models")
                for fn in sorted(os.listdir(md)):
                    full = os.path.join(md, fn)
                    if os.path.isfile(full):
                        zout.write(full, "ShopSim/assets/models/" + fn,
                                   compress_type=zipfile.ZIP_DEFLATED, compresslevel=9)
            checks.append("assets: карта, cq_floor.bin и models заменены из " + asset_dir)
        else:
            # копируем архив как есть: уже сжатые assets не пережимаются
            shutil.copyfile(src, tmp)
        with zipfile.ZipFile(tmp, "a") as zout:
            for n, b in extra.items():
                zout.writestr(n, b, compress_type=zipfile.ZIP_DEFLATED, compresslevel=9)
        with zipfile.ZipFile(tmp) as z:
            bad = z.testzip()
            assert bad is None, "CRC нового архива: " + str(bad)
            assert not [n for n in z.namelist() if n.startswith("__MACOSX") or n.endswith(".tmp")]
            nn = z.namelist()
            assert len(nn) == len(set(nn)), "повторы имён"
            final_names = set(nn)
            final_ac = check_assets(z, final_names)
            checks.append("итоговые модели: карта %d, предметы %d, .ssm %d, ссылки на текстуры %d — все на месте" %
                          (final_ac["map_models"], final_ac["items"], final_ac["ssm"],
                           final_ac["model_texture_refs"]))
            final_map = z.read("ShopSim/assets/chongqing.txt").decode("utf-8")
            assert "PLAY -560 -1400 1750 1400" in final_map, "в архив попала не та карта"
            assert "cq_b-9200001" in final_map and "cq_b-9200182" in final_map, "в архиве нет достроенных домов"
            for ln in final_map.splitlines():
                p = ln.split()
                if p and p[0] == "M" and p[1].startswith("cq_b-"):
                    assert float(p[2]) >= -490.0, "новый дом западнее барьера: " + ln
            qtxt = qb.decode("utf-8")
            assert "5.89" in qtxt and "182" in qtxt and "646" in qtxt, "в архив попал не тот отчёт"
            checks.append("карта 5.89: PLAY -560 -1400 1750 1400, 182 новых дома, барьер x = -490")
            checks.append("ZIP: CRC всех %d файлов, повторов имён нет" % len(nn))
            checks.append("состав: assets/ + ShopSim.exe + лицензии + план + галерея + быстрый старт")
        report += ["OK  " + c for c in checks[2:]]
        with zipfile.ZipFile(tmp, "a") as zout:
            zout.writestr("ShopSim/docs/release/PACKAGE_TEST.txt",
                          ("\r\n".join(report) + "\r\n").encode("utf-8"),
                          compress_type=zipfile.ZIP_DEFLATED, compresslevel=9)
        os.replace(tmp, out)
    with zipfile.ZipFile(out) as z:
        assert z.testzip() is None, "CRC итогового архива"
        assert "ShopSim/docs/release/PACKAGE_TEST.txt" in z.namelist()
        check_assets(z, set(z.namelist()))
    with open(out + ".sha256", "w", encoding="ascii") as f:
        f.write(sha(open(out, "rb").read()) + "  " + os.path.basename(out) + "\n")
    print("\n".join("OK " + c for c in checks))
    print("готово: %s (%.1f МБ), %.0f с" % (out, os.path.getsize(out) / 1e6, time.time() - t0))


if __name__ == "__main__":
    main()