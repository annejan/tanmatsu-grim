#!/usr/bin/env python3
"""Heap in use (MB) per mark of a harness log: at the mark, the highest and the last value before the next mark.
Uses the exact 'p' lines (now, highest since the last line, blocks) when the log has them, else the 'h' lines (mallinfo2)."""
import sys
hs = []; ps = []; marks = []
for l in open(sys.argv[1]):
    p = l.split()
    if p[0] == 'h': hs.append((int(p[1]), int(p[2]), int(p[2]), 0))
    elif p[0] == 'p': ps.append((int(p[1]), int(p[2]), int(p[3]), int(p[4])))
    elif len(p) > 3 and p[2] == 'mark': marks.append((int(p[1]), p[3]))
if ps: hs = ps
marks.append((10**9, 'end'))
print('whole run: highest %.2f MB' % (max(h[2] for h in hs) / 1e6))
for (a, n), (b, _) in zip(marks, marks[1:]):
    w = [h for h in hs if a < h[0] <= b] if ps else [h for h in hs if a <= h[0] < b]
    if w: print('%-12s start %6.2f  highest %6.2f  end %6.2f MB  blocks %d' % (n, w[0][1] / 1e6, max(x[2] for x in w) / 1e6, w[-1][1] / 1e6, w[-1][3]))
