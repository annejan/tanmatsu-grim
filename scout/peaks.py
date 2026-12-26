#!/usr/bin/env python3
"""peaks.py <out dir> <run>...: one row per set of a tour3.sh tour, for each run the highest heap
while the set loads and the highest after that (MB of 10^6 bytes, without SDL's blocks), and for the
last run the draw-call memory one frame took (KB of one of the two memories).
A set that is visited twice has two rows."""
import sys, os
def read(path):
    ps = []; ds = {}; marks = []
    for l in open(path):
        p = l.split()
        if not p: continue
        if p[0] == 'p':
            v = [int(x) for x in p[1:]]; ps.append((v[0], v[1] - v[4], v[5]))
        elif p[0] == 'd': ds[int(p[1])] = int(p[2])
        elif len(p) > 3 and p[2] == 'mark': marks.append((int(p[1]), p[3]))
    marks.append((10**9, 'end'))
    rows = []
    for (a, n), (b, _) in zip(marks, marks[1:]):
        w = [h[2] for h in ps if a <= h[0] < b]
        d = [v for f, v in ds.items() if a < f <= b]
        rows.append([n, max(w) / 1e6 if w else 0, max(d) / 1024 if d else 0])
    # fold: office | load_X | idle_X + walk_X + end_X
    out = []
    for n, h, d in rows:
        if n == 'office': out.append(['mo (start)', h, h, d])
        elif n.startswith('load_'): out.append([n[5:], h, 0, d])
        elif out and n != 'end': out[-1][2] = max(out[-1][2], h); out[-1][3] = max(out[-1][3], d)
    return out
O = sys.argv[1]; runs = sys.argv[2:]
data = [read(os.path.join(O, r + '.log')) for r in runs]
print('%-11s' % 'set' + ''.join(' | %-15s' % r for r in runs) + ' | draw calls')
print('%-11s' % '' + ' |   load   after' * len(runs) + ' | KB')
worst = [[0, 0] for _ in runs]
for i, row in enumerate(data[0]):
    s = '%-11s' % row[0]
    for k, d in enumerate(data):
        if i < len(d):
            s += ' | %6.2f  %6.2f' % (d[i][1], d[i][2]); worst[k][0] = max(worst[k][0], d[i][1]); worst[k][1] = max(worst[k][1], d[i][2])
        else: s += ' |      -       -'
    print(s + ' | %5d' % data[-1][i][3] if i < len(data[-1]) else s)
print('%-11s' % 'highest' + ''.join(' | %6.2f  %6.2f' % (w[0], w[1]) for w in worst))
