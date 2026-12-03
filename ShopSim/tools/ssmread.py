"""Чтение .ssm (обратное к make_models.write_ssm): read(path) -> список частей dict(tex, flags, pos, nrm, uv, idx)."""
import struct
import numpy as np
def read(path):
    d = open(path, "rb").read()
    if d[:4] == b"SSM2":                      # шаг 5.62: плотная запись, см. tools/pack_ssm.py
        import pack_ssm; d = pack_ssm.unpack(d)
    assert d[:4] == b"SSM1"
    n = struct.unpack_from("<I", d, 4)[0]; o = 8 + 24; out = []
    for _ in range(n):
        ln = d[o]; o += 1; tex = d[o:o + ln].decode("latin1"); o += ln
        fl, nv, ni = struct.unpack_from("<III", d, o); o += 12
        b = np.array(struct.unpack_from("<10f", d, o)); o += 40
        v = np.frombuffer(d, dtype=[("p", "<u2", 3), ("n", "i1", 3), ("z", "u1"), ("t", "<u2", 2)], count=nv, offset=o); o += nv * 14      # вершина - 14 байт (до шага 5.62 здесь стояло 12: индексы читались не с того места)
        idx = np.frombuffer(d, dtype="<u2", count=ni, offset=o).astype(int); o += ni * 2
        out.append(dict(tex=tex, flags=fl, pos=b[0:3] + v["p"] / 65535.0 * (b[3:6] - b[0:3]), nrm=v["n"] / 127.0,
                        uv=b[6:8] + v["t"] / 65535.0 * (b[8:10] - b[6:8]), idx=idx))
    return out
