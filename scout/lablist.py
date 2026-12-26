#!/usr/bin/env python3
"""List a LucasArts .LAB archive (Grim Fandango): name, offset, size. Read-only."""
import struct, sys, collections, os
def entries(path):
    with open(path, 'rb') as f:
        magic, ver, n, strsz = struct.unpack('<4sIII', f.read(16))
        assert magic == b'LABN', magic
        tab = f.read(16 * n)
        names = f.read(strsz)
    out = []
    for i in range(n):
        no, start, size, _ = struct.unpack_from('<IIII', tab, 16 * i)
        end = names.index(b'\0', no)
        out.append((names[no:end].decode('latin1'), start, size))
    return out
if __name__ == '__main__':
    summary = '-s' in sys.argv
    for p in [a for a in sys.argv[1:] if a != '-s']:
        es = entries(p)
        if summary:
            ext = collections.Counter(); sz = collections.Counter(); mx = {}
            for n, _, s in es:
                e = os.path.splitext(n)[1].lower(); ext[e] += 1; sz[e] += s; mx[e] = max(mx.get(e, 0), s)
            print(os.path.basename(p), len(es), 'files', sum(s for _, _, s in es), 'bytes')
            for e, c in sorted(ext.items(), key=lambda x: -sz[x[0]]):
                print('   %-8s %6d files %12d bytes  largest %10d' % (e, c, sz[e], mx[e]))
        else:
            for n, st, s in es:
                print('%s\t%s\t%d\t%d' % (os.path.basename(p), n, st, s))
