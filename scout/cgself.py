#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Exclusive cost by function of one callgrind dump of a run with several dumps (the names of a
later dump stand in the earlier ones): cgself.py <prefix> <n> [lines]"""
import re, sys, collections, glob
pre, n = sys.argv[1], sys.argv[2]
top = int(sys.argv[3]) if len(sys.argv) > 3 else 40
names = {}
for f in sorted(glob.glob(pre + '*')):
    for l in open(f):
        if l[:2] in ('fn', 'cf'):
            m = re.match(r'c?fn=\((\d+)\) (.*)', l.strip())
            if m: names[m.group(1)] = m.group(2)
cost = collections.Counter(); cur = None; incall = False
for l in open(pre + '.' + n):
    if l.startswith('fn='):
        cur = re.match(r'fn=\((\d+)\)', l).group(1); incall = False
    elif l.startswith('calls='): incall = True
    elif l[:1].isdigit() or l[:1] in '+-*':
        p = l.split()
        if len(p) >= 2:
            if incall: incall = False
            else: cost[cur] += int(p[1])
tot = sum(cost.values()); print('total %.1f M' % (tot / 1e6))
for k, v in cost.most_common(top): print('%5.1f%% %8.2fM %s' % (100 * v / tot, v / 1e6, names.get(k, k)[:120]))
