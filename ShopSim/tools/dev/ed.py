R = '/home/user/ShopSim/src/'
def edit(path, reps):
    s = open(path, encoding='utf-8').read()
    for r in reps:
        old, new = r[0], r[1]
        cnt = r[2] if len(r) > 2 else 1
        n = s.count(old)
        assert n == cnt, (path, n, cnt, old[:90])
        s = s.replace(old, new)
    open(path, 'w', encoding='utf-8').write(s)
