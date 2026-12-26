#!/usr/bin/env python3
"""Per mark of a harness log: frames, median, mean, 95th percentile and max of the
instructions a frame (millions), and the sum (for a load)."""
import sys, statistics
fs = []; marks = []
for l in open(sys.argv[1]):
    p = l.split()
    if p[0] == 'f': fs.append(int(p[2]))
    elif len(p) > 3 and p[2] == 'mark': marks.append((int(p[1]), p[3]))
for (a, n), (b, _) in zip(marks, marks[1:]):
    w = sorted(fs[a:b])
    if not w: continue
    print('%-12s %4d frames  median %6.2f  mean %6.2f  p95 %6.2f  max %7.2f  sum %8.1f' % (
        n, len(w), statistics.median(w) / 1e6, statistics.mean(w) / 1e6, w[int(len(w) * .95) - 1] / 1e6, w[-1] / 1e6, sum(w) / 1e6))
