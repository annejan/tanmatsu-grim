#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Exclusive cost by source line of one callgrind dump (needs -g): cglines.py <prefix> <n> <frames> [lines] [function filter]"""
import re, sys, collections, glob
pre, n, frames = sys.argv[1], sys.argv[2], float(sys.argv[3])
top = int(sys.argv[4]) if len(sys.argv) > 4 else 40
flt = sys.argv[5] if len(sys.argv) > 5 else ''
files = {}; names = {}
for f in sorted(glob.glob(pre + '*')):
    for l in open(f):
        m = re.match(r'(?:fl|fi|fe|cfi|cfl)=\((\d+)\) (.*)', l.strip())
        if m: files[m.group(1)] = m.group(2)
        m = re.match(r'c?fn=\((\d+)\) (.*)', l.strip())
        if m: names[m.group(1)] = m.group(2)
cost = collections.Counter(); cur = None; incall = False; line = 0; fn = ''
for l in open(pre + '.' + n):
    m = re.match(r'(fl|fi|fe)=\((\d+)\)', l)
    if m: cur = m.group(2); continue
    if l.startswith('fn='): fn = names.get(re.match(r'fn=\((\d+)\)', l).group(1), ''); continue
    if l.startswith('calls='): incall = True; continue
    if l[:1].isdigit() or l[:1] in '+-*':
        p = l.split()
        if len(p) < 2: continue
        a = p[0]
        if a[0] == '+': line += int(a[1:])
        elif a[0] == '-': line -= int(a[1:])
        elif a[0] != '*': line = int(a)
        if incall: incall = False
        elif flt in fn: cost[(cur, line)] += int(p[1])
src = {}
def text(f, ln):
    p = files.get(f, '?')
    if p not in src:
        try: src[p] = open(p).read().split('\n')
        except OSError: src[p] = []
    s = src[p]
    return (s[ln - 1].strip() if 0 < ln <= len(s) else '')[:90]
tot = sum(cost.values()); print('total %.2f M a frame' % (tot / frames / 1e6))
for (f, ln), v in cost.most_common(top):
    print('%7.0f K  %s:%d  %s' % (v / frames / 1e3, files.get(f, '?').split('/')[-1], ln, text(f, ln)))
