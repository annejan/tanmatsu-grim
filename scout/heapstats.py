#!/usr/bin/env python3
"""Heap in use (MB) per mark of a harness log: at the mark, the highest and the last value before the next mark."""
import sys
hs = []; marks = []
for l in open(sys.argv[1]):
    p = l.split()
    if p[0] == 'h': hs.append((int(p[1]), int(p[2])))
    elif len(p) > 3 and p[2] == 'mark': marks.append((int(p[1]), p[3]))
marks.append((10**9, 'end'))
print('whole run: highest %.1f MB' % (max(h for _, h in hs) / 1e6))
for (a, n), (b, _) in zip(marks, marks[1:]):
    w = [h for f, h in hs if a <= f < b]
    if w: print('%-12s start %6.1f  highest %6.1f  end %6.1f MB' % (n, w[0] / 1e6, max(w) / 1e6, w[-1] / 1e6))
