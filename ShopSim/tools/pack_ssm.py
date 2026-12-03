#!/usr/bin/env python3
"""Шаг 5.62: плотная запись моделей. SSM1 -> SSM2 и обратно, без потерь (байт в байт).

SSM2 - тот же файл, что SSM1 (его пишут tools/make_*.py), но данные каждого куска переставлены так,
чтобы архив (zip, apk) сжимал их лучше: вместо вершин подряд по 14 байт идут отдельные полосы
(x младшие байты, x старшие, y ..., нормали, u, v), в каждой полосе - разность с прошлой вершиной;
индексы - разность с прошлым индексом. Пустой байт выравнивания не пишется (13 байт на вершину).
На всех моделях игры архив становится меньше примерно на 4,4 МБ. Игра читает оба вида (src/models.cpp).

  python3 tools/pack_ssm.py assets/models            упаковать все *.ssm в папке (уже упакованные пропускает)
  python3 tools/pack_ssm.py --unpack assets/models   вернуть SSM1
  python3 tools/pack_ssm.py --check assets/models    ничего не менять, проверить: упаковать, распаковать, сравнить
"""
import glob, os, struct, sys
import numpy as np

VT = np.dtype([("p", "<u2", 3), ("n", "u1", 3), ("z", "u1"), ("t", "<u2", 2)])


def _chunks(b, vsz):
    n = struct.unpack_from("<I", b, 4)[0]
    o = 32
    for _ in range(n):
        h0 = o
        o += 1 + b[o]
        _, nv, ni = struct.unpack_from("<III", b, o)
        o += 12 + 40
        yield h0, o, nv, ni
        o += nv * vsz + ni * 2
    if o != len(b):
        raise ValueError("длина файла не сходится")


def _planes(a):
    return a.astype("<u2").view(np.uint8).reshape(-1, 2).T.tobytes()


def _unplanes(b, o, n):
    lo = np.frombuffer(b, np.uint8, n, o).astype(np.uint16)
    hi = np.frombuffer(b, np.uint8, n, o + n).astype(np.uint16)
    return lo | (hi << 8)


def pack(b):
    """SSM1 -> SSM2. Возвращает None, если файл упаковать нельзя (байт выравнивания не нулевой)."""
    if b[:4] != b"SSM1":
        raise ValueError("не SSM1")
    out = [b"SSM2", b[4:32]]
    for h0, o, nv, ni in _chunks(b, 14):
        v = np.frombuffer(b, VT, nv, o)
        ix = np.frombuffer(b, "<u2", ni, o + nv * 14)
        if v["z"].any():
            return None
        out.append(b[h0:o])
        for k in range(3):
            out.append(_planes(np.diff(v["p"][:, k], prepend=np.uint16(0)).astype(np.uint16)))
        for k in range(3):
            out.append(np.diff(v["n"][:, k], prepend=np.uint8(0)).astype(np.uint8).tobytes())
        for k in range(2):
            out.append(_planes(np.diff(v["t"][:, k], prepend=np.uint16(0)).astype(np.uint16)))
        d = np.diff(ix, prepend=np.uint16(0)).astype(np.uint16).view(np.int16)
        out.append(_planes(((d << 1) ^ (d >> 15)).view(np.uint16)))
    return b"".join(out)


def unpack(b):
    """SSM2 -> SSM1."""
    if b[:4] != b"SSM2":
        raise ValueError("не SSM2")
    out = [b"SSM1", b[4:32]]
    for h0, o, nv, ni in _chunks(b, 13):
        v = np.zeros(nv, VT)
        for k in range(3):
            v["p"][:, k] = np.cumsum(_unplanes(b, o + k * 2 * nv, nv), dtype=np.uint16)
        for k in range(3):
            v["n"][:, k] = np.cumsum(np.frombuffer(b, np.uint8, nv, o + (6 + k) * nv), dtype=np.uint8)
        for k in range(2):
            v["t"][:, k] = np.cumsum(_unplanes(b, o + (9 + k * 2) * nv, nv), dtype=np.uint16)
        z = _unplanes(b, o + 13 * nv, ni)
        d = (z >> 1) ^ (np.uint16(0) - (z & 1))
        out += [b[h0:o], v.tobytes(), np.cumsum(d, dtype=np.uint16).astype("<u2").tobytes()]
    return b"".join(out)


def as_ssm1(b):
    """Для скриптов, которые читают модели: вернуть содержимое в виде SSM1, каким бы оно ни было."""
    return unpack(b) if b[:4] == b"SSM2" else b


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    mode = "unpack" if "--unpack" in sys.argv else "check" if "--check" in sys.argv else "pack"
    if not args:
        sys.exit(__doc__)
    files = []
    for a in args:
        files += sorted(glob.glob(os.path.join(a, "**", "*.ssm"), recursive=True)) if os.path.isdir(a) else [a]
    done = skipped = bad = 0
    before = after = 0
    for p in files:
        b = open(p, "rb").read()
        magic = b[:4]
        if mode == "unpack":
            if magic != b"SSM2":
                skipped += 1
                continue
            r = unpack(b)
            if pack(r) != b:
                bad += 1
                print("не сходится:", p)
                continue
        else:
            if magic != b"SSM1":
                skipped += 1
                continue
            r = pack(b)
            if r is None:
                skipped += 1
                print("оставлен как есть (байт выравнивания не пустой):", p)
                continue
            if unpack(r) != b:
                bad += 1
                print("не сходится:", p)
                continue
        before += len(b)
        after += len(r)
        done += 1
        if mode != "check":
            with open(p + ".tmp", "wb") as f:
                f.write(r)
            os.replace(p + ".tmp", p)
    print("%s: файлов %d, пропущено %d, ошибок %d, байт было %d, стало %d" % (mode, done, skipped, bad, before, after))
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
