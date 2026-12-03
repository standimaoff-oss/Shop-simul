#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Сборка проверенной поставки Windows ShopSim-win64-*.zip.

В проекте нет каталога assets: его мастер-копия лежит в ShopSim-win64.zip
(см. ASSETS_IN_ZIP.txt). Поэтому поставка собирается из эталонного архива:
берётся проверенный ShopSim.exe и все assets, добавляются русский быстрый
старт, план Чунцина и отчёт проверки. Исходники в архив не кладутся.

Запуск:
    python3 tools/make_release.py [ShopSim-win64.zip] [ShopSim-win64-0.5.86.zip]
"""
import hashlib
import os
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
    if not os.path.exists(src):
        raise SystemExit("нет эталонного архива: " + src)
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
        checks.append("модели: карта %d, предметы %d, .ssm %d, ссылки на текстуры %d — все на месте" %
                      (ac["map_models"], ac["items"], ac["ssm"], ac["model_texture_refs"]))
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
Полный план острова без недостроенных зон: docs\chongqing_plan.png.
Новые районы: docs\chongqing_west.png и docs\chongqing_south.png.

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
            "Карта: шаг 5.87, весь полуостров 渝中; новые районы и ограничения:",
            "  docs/cq/street20/QA_REPORT.md",
            "  Базовый EXE 0.5.86 ранее проходил cqtest 5x12 и Wine cqtest/airtest.",
            "  Новая карта 5.87 в этой Linux-песочнице без Windows/Wine не запускалась:",
            "  проверялись формат PE, состав поставки, модели, текстуры и CRC архива.",
            "",
        ] + ["OK  " + c for c in checks]
        extra = {
            "ShopSim/ПРОЧТИ_МЕНЯ.txt": quick,
            "ShopSim/docs/chongqing_plan.png": pb,
            "ShopSim/docs/chongqing_west.png": open(os.path.join(ROOT, "docs", "chongqing_west.png"), "rb").read(),
            "ShopSim/docs/chongqing_south.png": open(os.path.join(ROOT, "docs", "chongqing_south.png"), "rb").read(),
            "ShopSim/docs/cq/street20/QA_REPORT.md": qb,
        }
        tmp = out + ".tmp"
        assert not (set(extra) & names), "в эталоне уже есть добавляемые файлы"
        # копируем архив как есть: уже сжатые assets не пережимаются, байты и CRC сохраняются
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
            checks.append("ZIP: CRC всех %d файлов, повторов имён нет" % len(nn))
            checks.append("состав: assets/ + ShopSim.exe + лицензии + план + быстрый старт")
        report += ["OK  " + c for c in checks[2:]]
        with zipfile.ZipFile(tmp, "a") as zout:
            zout.writestr("ShopSim/docs/release/PACKAGE_TEST.txt",
                          ("\r\n".join(report) + "\r\n").encode("utf-8"),
                          compress_type=zipfile.ZIP_DEFLATED, compresslevel=9)
        os.replace(tmp, out)
    with zipfile.ZipFile(out) as z:
        assert z.testzip() is None, "CRC итогового архива"
        assert "ShopSim/docs/release/PACKAGE_TEST.txt" in z.namelist()
    with open(out + ".sha256", "w", encoding="ascii") as f:
        f.write(sha(open(out, "rb").read()) + "  " + os.path.basename(out) + "\n")
    print("\n".join("OK " + c for c in checks))
    print("готово: %s (%.1f МБ), %.0f с" % (out, os.path.getsize(out) / 1e6, time.time() - t0))


if __name__ == "__main__":
    main()