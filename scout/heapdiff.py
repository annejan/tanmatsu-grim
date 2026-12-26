#!/usr/bin/env python3
"""heapdiff.py <dump a> <dump b> <binary> [top]: live bytes per call stack that grew between two
"heapdump" files of scout/hook.cpp (GRIM_HEAPDUMP=1), with function names from addr2line."""
import subprocess
import sys

def load(p):
    d = {}
    for line in open(p):
        if line.startswith("#"):
            continue
        w = line.split()
        d[tuple(w[2:])] = (int(w[0]), int(w[1]))
    return d

a, b = load(sys.argv[1]), load(sys.argv[2])
top = int(sys.argv[4]) if len(sys.argv) > 4 else 25
rows = sorted(((b.get(k, (0, 0))[0] - a.get(k, (0, 0))[0], k) for k in set(a) | set(b)), reverse=True)
print("total a", sum(v[0] for v in a.values()), "b", sum(v[0] for v in b.values()))
print("grew", sum(r[0] for r in rows if r[0] > 0), "shrank", sum(r[0] for r in rows if r[0] < 0))
addrs = sorted({x for _, k in rows[:top] for x in k if not x.startswith("0x7ff")})
out = subprocess.run(["addr2line", "-f", "-C", "-s", "-e", sys.argv[3]] + addrs, capture_output=True, text=True).stdout.splitlines()
name = {x: out[2 * i][:60] for i, x in enumerate(addrs)}
for d, k in rows[:top]:
    na, nb = a.get(k, (0, 0)), b.get(k, (0, 0))
    print(f"{d:+9d} bytes, blocks {na[1]} -> {nb[1]}: " + " < ".join(name.get(x, "lib") for x in k[:6]))
