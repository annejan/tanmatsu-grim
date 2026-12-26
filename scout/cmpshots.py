#!/usr/bin/env python3
"""cmpshots.py <dirA> <dirB>: compare the .ppm screenshots of two runs, file by file.
Prints the pixels that differ, the largest channel difference and the mean absolute difference."""
import sys, os
def ppm(p):
    b = open(p, 'rb').read(); parts = b.split(None, 4)
    return int(parts[1]), int(parts[2]), parts[4]
a, b = sys.argv[1:3]; same = 0; total = 0
for f in sorted(os.listdir(a)):
    if not f.endswith('.ppm') or not os.path.exists(b + '/' + f): continue
    w, h, pa = ppm(a + '/' + f); _, _, pb = ppm(b + '/' + f); total += 1
    if pa == pb: same += 1; print('%-16s same' % f); continue
    npx = 0; mx = 0; sm = 0
    for i in range(0, len(pa), 3):
        d = max(abs(pa[i] - pb[i]), abs(pa[i+1] - pb[i+1]), abs(pa[i+2] - pb[i+2]))
        if d: npx += 1; sm += d; mx = max(mx, d)
    print('%-16s %6d of %d pixels differ (%.2f%%), largest %3d, mean of those %.1f' % (f, npx, w * h, 100.0 * npx / (w * h), mx, sm / npx))
print('%d of %d the same' % (same, total))
