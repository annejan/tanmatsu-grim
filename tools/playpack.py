#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-3.0-or-later
"""A pack of Grim Fandango for a first test play: the files that a list of sets needs, found by
following names from the sets' scripts, not by playing.

    tools/playpack.py <game folder> <out folder or "-"> [--log <open log>]... set [set ...]

Taken: DATA000.LAB whole (the scripts of the whole game and what every year shares); of the
other archives the files whose name starts with one of the sets, and every file that those, the
sets' scripts and the scripts they name refer to by name (costumes, models, materials,
animations, sounds, movies, the English speech of the lines in those scripts, the music whose
state the scripts set). --log adds the files of an open log (GRIM_OPENLOG) of a PC run.
With "-" nothing is written: sizes only.
"""
import collections, os, re, struct, sys

def read_lab(path):
    f = open(path, 'rb')
    h = f.read(16)
    n, ss = struct.unpack('<II', h[8:16])
    ent = f.read(16 * n)
    st = f.read(ss)
    out = []
    for i in range(n):
        no, off, sz, _ = struct.unpack_from('<IIII', ent, 16 * i)
        out.append((st[no:st.index(b'\0', no)].decode('latin1'), off, sz))
    return out

def write_lab(path, src, entries):
    names = b''.join(e[0].encode('latin1') + b'\0' for e in entries)
    head = 16 + 16 * len(entries) + len(names)
    with open(path, 'wb') as o, open(src, 'rb') as f:
        o.write(b'LABN' + struct.pack('<III', 0x10000, len(entries), len(names)))
        off = head; no = 0
        for name, _, sz in entries:
            o.write(struct.pack('<IIII', no, off, sz, 0))
            no += len(name) + 1; off += sz
        o.write(names)
        for name, soff, sz in entries:
            f.seek(soff); o.write(f.read(sz))

game, out = sys.argv[1], sys.argv[2]
args = sys.argv[3:]
logs = []
while args and args[0] == '--log':
    logs.append(args[1]); args = args[2:]
sets = args
labs = sorted(f for f in os.listdir(game) if f.lower().endswith('.lab'))
index = {}          # lower name -> (lab, original name, offset, size); the first archive wins, as in the engine
content = {}
for lab in labs:
    for name, off, sz in read_lab(os.path.join(game, lab)):
        index.setdefault(name.lower(), (lab, name, off, sz))
handles = {}
def data(name):
    lab, _, off, sz = index[name]
    f = handles.setdefault(lab, open(os.path.join(game, lab), 'rb'))
    f.seek(off)
    return f.read(sz)

REF = re.compile(rb"[A-Za-z0-9_'\- .]{1,40}\.(?:cos|key|3do|mat|bm|zbm|wav|imu|imc|snm|cmp|lip|set|lua|laf|txt|gsl)", re.I)
LINE = re.compile(rb'/([a-z]{2,6}[0-9]{2,4}[a-z]?)/')
keep = set(n for n, v in index.items() if v[0] == 'DATA000.LAB')
todo = []
def take(name):
    if name in index and name not in seen:
        seen.add(name); keep.add(name); todo.append(name)
seen = set()
logged = set()
setnames = set(n[:-4] for n in index if n.endswith('.set'))
for s in sets:
    for n in index:
        if index[n][0].lower() == 'commentary.lab':
            continue  # the developers' commentary: only what a run opened
        if n.startswith(s + '_') or n in (s + '.set', s + '.lua') or n.startswith('en_' + s):
            take(n)
for log in logs:
    for l in open(log):
        p = l.rstrip('\n').split('\t')
        if len(p) >= 2:
            take(p[1].lower())
            logged.add(p[1].lower())
text = ('.cos', '.set', '.lua', '.3do', '.mat', '.txt')
while todo:
    n = todo.pop()
    if not n.endswith(text):
        continue
    d = data(n)
    for m in REF.finditer(d):
        r = m.group(0).decode('latin1').lower().strip()
        # the longest tail of the match that is a file: names in scripts follow other text
        parts = r.split(' ')
        for i in range(len(parts)):
            c = ' '.join(parts[i:])
            if c in index:
                # a script of a chosen set names other sets (doors): do not walk into those
                if c.endswith('.lua') and c[:-4] in setnames and c[:-4] not in sets:
                    break
                if c.endswith('.set') and c[:-4] not in sets:
                    break
                take(c)
                break
    if n.endswith('.lua'):
        for m in LINE.finditer(d):
            for ext in ('.wav', '.lip'):
                take('en_' + m.group(1).decode() + ext)
by_lab = collections.defaultdict(list)
for n in keep:
    if index[n][0].lower() == 'commentary.lab' and n not in logged:
        continue  # the developers' commentary: only what a run opened
    lab, name, off, sz = index[n]
    by_lab[lab].append((name, off, sz))
total = 0
for lab in labs:
    e = sorted(by_lab.get(lab, []), key=lambda x: x[1])
    size = sum(x[2] for x in e) + 16 + sum(16 + len(x[0]) + 1 for x in e)
    total += size
    print('%-14s %5d files %8.2f MB' % (lab, len(e), size / 1e6))
    if out != '-' and e:
        write_lab(os.path.join(out, lab), os.path.join(game, lab), e)
print('total %.2f MB for sets: %s' % (total / 1e6, ' '.join(sets)))
