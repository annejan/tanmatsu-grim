#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-3.0-or-later
"""Make a small copy of the game data for a timed run: only the files a run on the PC opened.

usage: testpack.py <open log> <game folder> <out folder>

The open log comes from the PC build with GRIM_OPENLOG=<file> (scout/apply-cuts7.py): one line
per file read from a LAB archive. Every LAB that was used is written again under its own name
with only those files in it. The loose files the engine reads go along whole (the subtitle
table, the fonts, grim-patch.lab), with GRIMTEST.BIN, by which the app's detection knows the
pack, and test.txt, which starts the timed run. The result is game data: never commit it.
"""
import os
import shutil
import struct
import sys

log, src, out = sys.argv[1:4]
used = {}
for line in open(log):
    lab, name = line.rstrip("\n").split("\t")[:2]
    used.setdefault(os.path.basename(lab), set()).add(name.lower())
os.makedirs(out, exist_ok=True)
total = 0
for lab, names in sorted(used.items()):
    with open(os.path.join(src, lab), "rb") as f:
        magic, version, count, strsize = struct.unpack("<4sIII", f.read(16))
        assert magic == b"LABN", lab
        table = [struct.unpack("<IIII", f.read(16)) for _ in range(count)]
        strings = f.read(strsize)
        keep = []
        for name_off, start, size, extra in table:
            name = strings[name_off:strings.index(b"\0", name_off)]
            if name.decode("latin-1").lower() in names:
                f.seek(start)
                keep.append((name, f.read(size), extra))
    missing = names - {n.decode("latin-1").lower() for n, _, _ in keep}
    assert not missing, (lab, missing)
    newstrings = b"".join(n + b"\0" for n, _, _ in keep)
    pos = 16 + 16 * len(keep) + len(newstrings)
    head = struct.pack("<4sIII", b"LABN", version, len(keep), len(newstrings))
    name_off = 0
    for n, data, extra in keep:
        head += struct.pack("<IIII", name_off, pos, len(data), extra)
        name_off += len(n) + 1
        pos += len(data)
    with open(os.path.join(out, lab), "wb") as o:
        o.write(head + newstrings)
        for _, data, _ in keep:
            o.write(data)
    print(f"{lab}: {len(keep)} of {count} files, {pos} bytes")
    total += pos
for loose in ("grim.en.tab", "grim-patch.lab"):
    if loose not in used:
        shutil.copy(os.path.join(src, loose), os.path.join(out, loose))
        total += os.path.getsize(os.path.join(out, loose))
shutil.copytree(os.path.join(src, "FontsHD"), os.path.join(out, "FontsHD"), dirs_exist_ok=True)
total += sum(os.path.getsize(os.path.join(out, "FontsHD", f)) for f in os.listdir(os.path.join(out, "FontsHD")))
open(os.path.join(out, "GRIMTEST.BIN"), "w").write("test pack\n")
open(os.path.join(out, "test.txt"), "w").write("timed run\n")
print(f"total {total} bytes")
