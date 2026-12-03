import re, sys, os
t = open(os.path.expanduser('~/.cache/z12_%s.log' % sys.argv[1]), encoding='utf-8', errors='replace').read()
runs = t.split('== seed ')[1:]; keys = ['car_v', 'turns', 'jam', 'car_overlap', 'gave_up', 'late', 'car_hit', 'on_zebra_s', 'on_zebra_walk_s', 'through_car', 'red_run', 'on_red', 'cars_now', 'entered', 'far_over', 'district17', 'stuck_max', 'wait_max']
vals = {k: [] for k in keys}; ok = 0
for r in runs:
    ok += r.rstrip().endswith('PASS') or ' PASS' in r.splitlines()[-1]
    for k in keys:
        m = re.search(r'\b%s=(-?[0-9.]+)' % k, r)
        if m: vals[k].append(float(m.group(1)))
print('runs', len(runs), 'PASS', ok)
for k in keys:
    v = vals[k]
    if v: print('%-16s min %g max %g mean %.2f n=%d' % (k, min(v), max(v), sum(v) / len(v), len(v)))
