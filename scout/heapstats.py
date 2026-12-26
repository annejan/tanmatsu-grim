#!/usr/bin/env python3
"""Heap per mark of a harness log, in MB (10^6 bytes), without SDL's own blocks when the log has them.
Columns: at the first log line after the mark, the highest value in the mark, the last value;
then the most draw-call memory one frame took in the mark (KB of one memory)."""
import sys
ps = []; ds = {}; marks = []
for l in open(sys.argv[1]):
    p = l.split()
    if not p: continue
    if p[0] == 'p':
        v = [int(x) for x in p[1:]]
        if len(v) >= 6: ps.append((v[0], v[1] - v[4], v[5], v[3]))
        else: ps.append((v[0], v[1], v[2], v[3]))
    elif p[0] == 'd': ds[int(p[1])] = int(p[2])
    elif len(p) > 3 and p[2] == 'mark': marks.append((int(p[1]), p[3]))
marks.append((10**9, 'end'))
print('whole run: highest %.2f MB' % (max(h[2] for h in ps) / 1e6))
for (a, n), (b, _) in zip(marks, marks[1:]):
    w = [h for h in ps if a <= h[0] < b]
    d = [v for f, v in ds.items() if a < f <= b]
    if w: print('%-12s start %6.2f  highest %6.2f  end %6.2f MB  blocks %6d  draw calls %5d KB' % (n, w[0][1] / 1e6, max(x[2] for x in w) / 1e6, w[-1][1] / 1e6, w[-1][3], (max(d) if d else 0) / 1024))
