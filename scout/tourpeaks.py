#!/usr/bin/env python3
"""tourpeaks.py <log>: the engine's highest heap (p lines of the harness) and the frames in which
the player's actor talked, for each mark of a tour script."""
import sys
cur = 'start'; peak = {}; order = []; talk = {}
for l in open(sys.argv[1]):
    p = l.split()
    if l.startswith('# ') and ' mark ' in l:
        cur = p[3]; order.append(cur)
    elif p and p[0] == 'p':
        peak[cur] = max(peak.get(cur, 0), int(p[6]))
    elif p and p[0] == 'yaw' and p[3] == '1':
        talk[cur] = talk.get(cur, 0) + 1
print('overall engine peak %.2f MB' % (max(peak.values()) / 1e6))
for c in order:
    if c in peak:
        print('%-10s peak %6.2f MB  talking frames %d' % (c, peak[c] / 1e6, talk.get(c, 0)))
