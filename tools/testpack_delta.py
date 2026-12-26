#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-3.0-or-later
"""Add to a test pack on the card without sending its LAB files again.

usage: testpack_delta.py <old open log> <new open log> <game folder> <out LAB>

Writes one LAB with the files that the new log names and the old log does not, whatever LAB
they come from. Name it after a LAB the pack does not hold (DATA004.LAB): the engine reads
every data00?.lab it finds. The result is game data: never commit it.
"""
import os
import struct
import sys

old_log, new_log, src, out = sys.argv[1:5]

def names(path):
    d = {}
    for line in open(path):
        lab, name = line.rstrip("\n").split("\t")[:2]
        d.setdefault(os.path.basename(lab), set()).add(name.lower())
    return d

old, new = names(old_log), names(new_log)
keep = []
for lab, wanted in sorted(new.items()):
    wanted = wanted - old.get(lab, set())
    if not wanted or lab == "grim-patch.lab":
        continue
    with open(os.path.join(src, lab), "rb") as f:
        magic, version, count, strsize = struct.unpack("<4sIII", f.read(16))
        table = [struct.unpack("<IIII", f.read(16)) for _ in range(count)]
        strings = f.read(strsize)
        for name_off, start, size, extra in table:
            name = strings[name_off:strings.index(b"\0", name_off)]
            if name.decode("latin-1").lower() in wanted:
                f.seek(start)
                keep.append((name, f.read(size), extra))
    print(f"{lab}: {len(wanted)} more files")
strings = b"".join(n + b"\0" for n, _, _ in keep)
pos = 16 + 16 * len(keep) + len(strings)
head = struct.pack("<4sIII", b"LABN", 0x10000, len(keep), len(strings))
off = 0
for n, data, extra in keep:
    head += struct.pack("<IIII", off, pos, len(data), extra)
    off += len(n) + 1
    pos += len(data)
with open(out, "wb") as o:
    o.write(head + strings)
    for _, data, _ in keep:
        o.write(data)
print(f"{out}: {len(keep)} files, {pos} bytes")
