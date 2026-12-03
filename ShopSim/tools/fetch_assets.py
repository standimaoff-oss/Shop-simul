#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Загрузка исходников для игры: Sketchfab (только некоммерческие) и Poly Haven (CC0).

Ключ Sketchfab не хранится в проекте и не попадает в отчёты. Задайте его в окружении:
    set SKETCHFAB_API_KEY=...        Windows cmd
    $env:SKETCHFAB_API_KEY="..."     PowerShell
    export SKETCHFAB_API_KEY=...     Linux/macOS
Допускается прежнее имя SKETCHFAB_TOKEN.

Команды:
    python3 tools/fetch_assets.py sketchfab
        поиск по tools/asset_sources.json, без скачивания; сохранить список
    python3 tools/fetch_assets.py sketchfab --download
        скачать найденное, проверить лицензию каждой модели, записать атрибуции
    python3 tools/fetch_assets.py polyhaven
        показать выбранные HDRI и текстуры
    python3 tools/fetch_assets.py polyhaven --download
        скачать выбранные файлы Poly Haven (ключ не нужен, CC0)

Файлы складываются в incoming/ и НЕ попадают в игру автоматически: сначала их
нужно посмотреть, при необходимости упростить и только потом переносить в assets.
"""
import argparse
import datetime
import hashlib
import json
import os
import re
import ssl
import sys
import time
import urllib.error
import urllib.parse
import urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
SOURCES = os.path.join(HERE, "asset_sources.json")
UA = {"User-Agent": "ShopSim-asset-fetch/1.0 (game development; contact: local project)"}


def log(*a):
    print(*a, flush=True)


def request(url, headers=None, timeout=60, tries=3):
    h = dict(UA)
    if headers:
        h.update(headers)
    last = None
    for k in range(tries):
        try:
            req = urllib.request.Request(url, headers=h)
            with urllib.request.urlopen(req, timeout=timeout) as r:
                return r.read()
        except urllib.error.HTTPError as e:
            # 401/403/404 повторять бессмысленно; 429/5xx - можно
            last = e
            if e.code not in (429, 500, 502, 503, 504):
                raise
        except (urllib.error.URLError, ssl.SSLError, TimeoutError) as e:
            last = e
        if k + 1 < tries:
            time.sleep(1.5 * (k + 1))
    raise RuntimeError("сеть недоступна: %s (%s)" % (url, last))


def get_json(url, headers=None, timeout=60):
    return json.loads(request(url, headers, timeout).decode("utf-8"))


def slug(s):
    s = re.sub(r"[^\w.-]+", "_", s, flags=re.UNICODE).strip("._")
    return s[:80] or "asset"


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for b in iter(lambda: f.read(1 << 20), b""):
            h.update(b)
    return h.hexdigest()


def save_json(path, obj):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    tmp = path + ".tmp"
    with open(tmp, "w", encoding="utf-8") as f:
        json.dump(obj, f, ensure_ascii=False, indent=2)
        f.write("\n")
    os.replace(tmp, path)


def load_sources():
    with open(SOURCES, encoding="utf-8") as f:
        return json.load(f)


def token():
    return os.environ.get("SKETCHFAB_API_KEY") or os.environ.get("SKETCHFAB_TOKEN")


def auth_headers():
    t = token()
    if not t:
        raise SystemExit(
            "Нет ключа Sketchfab. Задайте SKETCHFAB_API_KEY в окружении "
            "(ключ в проект не записывается) и повторите команду.")
    return {"Authorization": "Token " + t.strip()}


def host_ok(url, host):
    try:
        return urllib.parse.urlsplit(url).hostname == host
    except ValueError:
        return False


# ------------------------------------------------------------------ Sketchfab
def sk_search(q, lic, limit, headers):
    qs = urllib.parse.urlencode({
        "type": "models", "q": q, "downloadable": "true",
        "license": lic, "sort_by": "-likeCount",
    })
    url = "https://api.sketchfab.com/v3/search?" + qs
    out = []
    while url and len(out) < limit:
        d = get_json(url, headers)
        for m in d.get("results", []):
            if m.get("uid") not in {x.get("uid") for x in out}:
                out.append(m)
                if len(out) >= limit:
                    break
        url = d.get("next")
        if url and not host_ok(url, "api.sketchfab.com"):
            raise RuntimeError("неожиданный адрес следующей страницы: " + url)
    return out[:limit]


def sk_license(m):
    lic = m.get("license") or {}
    return (lic.get("uid") or "").lower(), lic.get("label") or "", lic.get("url") or ""


def sk_model(uid, headers):
    return get_json("https://api.sketchfab.com/v3/models/%s" % uid, headers)


def sk_download(uid, headers):
    d = get_json("https://api.sketchfab.com/v3/models/%s/download" % uid, headers, 120)
    for kind in ("glb", "gltf", "usdz"):
        if isinstance(d.get(kind), dict) and d[kind].get("url"):
            return kind, d[kind]["url"], int(d[kind].get("size") or 0)
    raise RuntimeError("у модели %s нет ссылки на скачивание" % uid)


def cmd_sketchfab(a, cfg):
    headers = auth_headers()
    allowed = set(x.lower() for x in cfg["allowed_licenses"])
    excluded = set(x.lower() for x in cfg["exclude_licenses"])
    per_q = a.limit or int(cfg.get("per_query", 5))
    found = {}
    for q in a.query or cfg["queries"]:
        for lic in sorted(allowed):
            log("поиск:", q, "|", lic)
            try:
                rows = sk_search(q, lic, per_q, headers)
            except Exception as e:
                log("  пропущено:", e)
                continue
            for m in rows:
                uid = m.get("uid")
                uid_lic, label, lurl = sk_license(m)
                if uid_lic in excluded or uid_lic not in allowed:
                    log("  не подходит лицензия:", uid_lic or "?", m.get("name", "")[:60])
                    continue
                if not m.get("isDownloadable", True):
                    continue
                found[uid] = m
            log("  принято всего:", len(found))
    entries = []
    for uid, m in found.items():
        uid_lic, label, lurl = sk_license(m)
        user = m.get("user") or {}
        e = {
            "uid": uid,
            "name": m.get("name", ""),
            "author": user.get("displayName") or user.get("username") or "",
            "author_url": user.get("profileUrl") or ("https://sketchfab.com/" + (user.get("username") or "")),
            "model_url": m.get("viewerUrl") or ("https://sketchfab.com/3d-models/" + uid),
            "license": uid_lic,
            "license_label": label,
            "license_url": lurl,
            "faces": m.get("faceCount"),
            "downloaded": None,
            "sha256": None,
        }
        entries.append(e)
    out = os.path.join(a.out, "sketchfab")
    os.makedirs(out, exist_ok=True)
    save_json(os.path.join(out, "search.json"), entries)
    if not a.download:
        log("без скачивания. Найдено моделей:", len(entries))
        log("список:", os.path.join(out, "search.json"))
        return
    done = []
    for e in entries:
        log("модель:", e["name"], "|", e["license"])
        try:
            detail = sk_model(e["uid"], headers)
            uid_lic, label, lurl = sk_license(detail)
            if uid_lic not in allowed or uid_lic in excluded:
                log("  пропуск: лицензия изменилась на", uid_lic)
                continue
            e["license"], e["license_label"], e["license_url"] = uid_lic, label, lurl
            kind, url, size = sk_download(e["uid"], headers)
            fn = "%s_%s.%s" % (e["uid"], slug(e["name"]), kind)
            path = os.path.join(out, fn)
            data = request(url, timeout=600, tries=2)
            if size and len(data) != size:
                raise RuntimeError("размер не сошёлся: %d вместо %d" % (len(data), size))
            tmp = path + ".tmp"
            with open(tmp, "wb") as f:
                f.write(data)
            os.replace(tmp, path)
            e["downloaded"] = fn
            e["sha256"] = sha256(path)
            e["downloaded_utc"] = datetime.datetime.now(datetime.timezone.utc).isoformat()
            done.append(e)
            log("  OK", fn, len(data), "байт")
        except Exception as ex:
            log("  ОШИБКА:", ex)
    save_json(os.path.join(out, "manifest.json"), done)
    write_sk_licenses(out, done)
    log("скачано:", len(done), "из", len(entries))


def write_sk_licenses(out, entries):
    p = os.path.join(out, "SKETCHFAB_LICENSES.md")
    with open(p, "w", encoding="utf-8") as f:
        f.write("# Модели Sketchfab (некоммерческие лицензии)\n\n")
        f.write("Скачано %s. Перед переносом в игру заполните, как модель изменена.\n\n" %
                datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%d"))
        f.write("| Модель | Автор | Лицензия | Файл | Изменения |\n|---|---|---|---|---|\n")
        for e in entries:
            f.write("| [%s](%s) | [%s](%s) | [%s](%s) | `%s` | не вносились / указать |\n" % (
                e["name"].replace("|", "/"), e["model_url"],
                e["author"].replace("|", "/"), e["author_url"],
                e["license_label"] or e["license"], e["license_url"] or "",
                e["downloaded"]))
    log("атрибуции:", p)


# ------------------------------------------------------------------ Poly Haven
def ph_files(asset):
    return get_json("https://api.polyhaven.com/files/" + urllib.parse.quote(asset))


def ph_pick(node, resolution, fmt):
    """files API: карта -> разрешение -> формат -> {url,size,md5}."""
    if not isinstance(node, dict):
        return None
    if "url" in node:
        return node
    r = node.get(resolution)
    if isinstance(r, dict):
        if fmt in r and isinstance(r[fmt], dict) and "url" in r[fmt]:
            return r[fmt]
        for v in r.values():
            if isinstance(v, dict) and "url" in v:
                return v
    for v in node.values():
        got = ph_pick(v, resolution, fmt)
        if got:
            return got
    return None


def cmd_polyhaven(a, cfg):
    jobs = []
    for h in cfg["hdris"]:
        jobs.append(("hdris", h["asset"], h.get("use", "")))
    for t in cfg["textures"]:
        jobs.append(("textures", t["asset"], t.get("use", "")))
    if not a.download:
        for kind, asset, use in jobs:
            log("%-8s %-42s %s" % (kind, asset, use))
        log("всего:", len(jobs), "| лицензия", cfg["license"])
        return
    out = os.path.join(a.out, "polyhaven")
    manifest = []
    for kind, asset, use in jobs:
        log(kind, asset)
        try:
            files = ph_files(asset)
            wanted = []
            if kind == "hdris":
                wanted = [("tonemapped", files.get("tonemapped"), "jpg"),
                          ("hdr", ph_pick(files.get("hdri"), a.resolution, "hdr"), "hdr")]
            else:
                for mp in cfg["texture_maps"]:
                    wanted.append((mp, ph_pick(files.get(mp), a.resolution, a.format), a.format))
            for mp, node, ext in wanted:
                if not node or not node.get("url"):
                    log("  нет карты", mp)
                    continue
                fn = os.path.join(kind, asset, mp + "." + ext)
                path = os.path.join(out, fn)
                os.makedirs(os.path.dirname(path), exist_ok=True)
                if not os.path.exists(path):
                    data = request(node["url"], timeout=300, tries=2)
                    tmp = path + ".tmp"
                    with open(tmp, "wb") as f:
                        f.write(data)
                    os.replace(tmp, path)
                manifest.append({
                    "asset": asset, "kind": kind, "map": mp, "use": use,
                    "file": fn, "source": "https://polyhaven.com/a/" + asset,
                    "license": cfg["license"], "license_url": cfg["license_url"],
                    "sha256": sha256(path),
                })
                log("  OK", fn, os.path.getsize(path))
        except Exception as e:
            log("  ОШИБКА:", e)
    save_json(os.path.join(out, "manifest.json"), manifest)
    log("готово файлов:", len(manifest), "| список:", os.path.join(out, "manifest.json"))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("source", choices=["sketchfab", "polyhaven"])
    ap.add_argument("--download", action="store_true", help="скачивать; без флага только список")
    ap.add_argument("--query", action="append", help="запрос Sketchfab; можно несколько")
    ap.add_argument("--limit", type=int, default=0, help="сколько моделей на запрос")
    ap.add_argument("--out", default=os.path.join(ROOT, "incoming"))
    ap.add_argument("--resolution", default="1k")
    ap.add_argument("--format", default="jpg")
    a = ap.parse_args()
    cfg = load_sources()
    try:
        if a.source == "sketchfab":
            cmd_sketchfab(a, cfg["sketchfab"])
        else:
            cmd_polyhaven(a, cfg["polyhaven"])
    except SystemExit:
        raise
    except Exception as e:
        log("ОШИБКА:", e)
        log("Если это сетевое ограничение, запустите ту же команду на компьютере с доступом к API.")
        sys.exit(1)


if __name__ == "__main__":
    main()