#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
"""List a compiled script of Grim Fandango (Lua 3.1, as its LAB files hold it).

  luadis.py <file.LAB> <name.lua> [function name part]   one script from an archive
  luadis.py <compiled file> [function name part]

Prints every function with its constants resolved in the instructions.
The opcode table is read from the engine's lopcodes.h, given by LOPCODES.
"""
import os, re, struct, sys

def opcodes(path):
    ops, on = [], False
    for line in open(path):
        if line.startswith('typedef enum'): on = True; continue
        if on:
            if '}' in line: break
            m = re.match(r'\s*([A-Z][A-Z0-9_]*),?\s*(?://\s*(\S+)(?:\s+(\S+))?)?', line)
            if m:
                a = m.group(2) or '-'; c = m.group(3) or ''
                kind = {'b': 'b', 'w': 'w', 'c': 'b'}.get(a, '')
                if a == 'b' and c == 'c': kind = 'bb'
                if a == 'w' and c == 'c': kind = 'wb'
                ops.append((m.group(1), kind))
    return ops

class R:
    def __init__(s, b): s.b, s.p = b, 0
    def u8(s): s.p += 1; return s.b[s.p - 1]
    def u16(s): v = struct.unpack('>H', s.b[s.p:s.p + 2])[0]; s.p += 2; return v
    def u32(s): v = struct.unpack('>I', s.b[s.p:s.p + 4])[0]; s.p += 4; return v
    def f32(s): v = struct.unpack('<f', s.b[s.p:s.p + 4])[0]; s.p += 4; return v
    def blk(s, n): v = s.b[s.p:s.p + n]; s.p += n; return v
    def tstr(s):
        n = s.u16()
        if not n: return None
        return bytes(c ^ 0xff for c in s.blk(n)).rstrip(b'\0').decode('latin-1')

def func(r):
    f = {'line': r.u16(), 'file': r.tstr()}
    f['code'] = r.blk(r.u32())
    k = []
    for _ in range(r.u16()):
        c = chr(r.u8())
        k.append(('N', r.f32()) if c == 'N' else ('S', r.tstr()) if c == 'S' else ('F', None))
    f['k'] = k
    f['loc'] = [(r.u16(), r.tstr()) for _ in range(r.u16())]
    while chr(r.u8()) == '#':
        i = r.u16(); k[i] = ('F', func(r))
    return f

def show(f, ops, want, name='main'):
    def kk(i):
        t, v = f['k'][i]
        return repr(v) if t == 'S' else ('%g' % v) if t == 'N' else '<function line %d>' % v['line']
    out = []
    code = f['code']; p = 2
    names = {}
    last = None
    while p < len(code):
        at = p; op, kind = ops[code[p]]; p += 1; arg = []
        for c in kind:
            if c == 'b': arg.append(code[p]); p += 1
            else: arg.append(code[p] | code[p + 1] << 8); p += 2   # words are little-endian in the code
        m = re.match(r'(PUSHCONSTANT|GETGLOBAL|GETDOTTED|PUSHSELF|SETGLOBAL)(\d|W)?$', op)
        text = op + ''.join(' %d' % a for a in arg)
        if m:
            i = int(m.group(2)) if m.group(2) and m.group(2).isdigit() else arg[0]
            text += '   ; ' + kk(i)
            if m.group(1) == 'SETGLOBAL' and last is not None: names[last] = f['k'][i][1]
            if m.group(1) == 'PUSHCONSTANT' and f['k'][i][0] == 'F': last = i
        elif 'JMP' in op:
            text += '   ; to %d' % (p - arg[0] if 'UP' in op else p + arg[0])
        if op.startswith('SETLINE'): continue
        out.append('  %4d %s' % (at, text))
    if want is None or want.lower() in name.lower():
        args = code[1] if len(code) > 1 else 0
        print('\nfunction %s (line %d, %d parameters, locals %s)' % (name, f['line'], args,
              ' '.join(n or '-' for _, n in f['loc'])))
        print('\n'.join(out))
    for i, (t, v) in enumerate(f['k']):
        if t == 'F': show(v, ops, want, names.get(i, '%s.<line %d>' % (name, v['line'])))

def from_lab(lab, name):
    b = open(lab, 'rb').read(1 << 20)
    n, strsize = struct.unpack('<II', b[8:16])
    tab = b[16 + 16 * n:16 + 16 * n + strsize]
    for i in range(n):
        no, off, size, _ = struct.unpack('<IIII', b[16 + 16 * i:32 + 16 * i])
        if tab[no:tab.index(b'\0', no)].decode('latin-1').lower() == name.lower():
            with open(lab, 'rb') as fh:
                fh.seek(off); return fh.read(size)
    sys.exit('no %s in %s' % (name, lab))

a = sys.argv[1:]
here = os.path.dirname(os.path.abspath(__file__))
ops = opcodes(os.environ.get('LOPCODES', here + '/../components/scummvm/scummvm/engines/grim/lua/lopcodes.h'))
if a[0].lower().endswith('.lab'): data, want = from_lab(a[0], a[1]), (a[2] if len(a) > 2 else None)
else: data, want = open(a[0], 'rb').read(), (a[1] if len(a) > 1 else None)
r = R(data)
assert r.u8() == 27 and r.blk(3) == b'Lua', 'not a compiled script'
r.blk(6)
show(func(r), ops, want)
