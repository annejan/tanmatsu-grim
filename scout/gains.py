#!/usr/bin/env python3
"""gains.py <out dir> <base run> <run>...: what each run saves against the base run, from the same
rows as peaks.py: smallest and largest gain over the sets while loading and after, and the gain in
the row with the base run's highest peak. MB of 10^6 bytes."""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import importlib.util
spec = importlib.util.spec_from_file_location('peaks', os.path.join(os.path.dirname(os.path.abspath(__file__)), 'peaks.py'))
src = open(spec.origin).read().split('O = sys.argv[1]')[0]
ns = {}; exec(src, ns); read = ns['read']
O = sys.argv[1]; base = read(os.path.join(O, sys.argv[2] + '.log'))
top = max(range(len(base)), key=lambda i: base[i][1])
print('%-14s %-17s %-17s %s' % ('run', 'load, low-high', 'after, low-high', 'at the highest peak (%s, row %d)' % (base[top][0], top + 1)))
for r in sys.argv[3:]:
    d = read(os.path.join(O, r + '.log'))
    gl = [(base[i][1] - d[i][1], base[i][0]) for i in range(len(base))]
    ga = [(base[i][2] - d[i][2], base[i][0]) for i in range(len(base))]
    print('%-14s %5.2f-%5.2f (%s)  %5.2f-%5.2f (%s)  %5.2f' % (r, min(gl)[0], max(gl)[0], max(gl)[1], min(ga)[0], max(ga)[0], max(ga)[1], gl[top][0]))
