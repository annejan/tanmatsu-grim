#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-3.0-or-later
"""The tick profile by phase of the timed run, with names from the symbol tables (addr2line has
no name for code without debug information: libgcc's soft float, the ROM).

    tools/tphase.py tprofile.bin application.elf grim.plg.elf <seconds at the end line> name:from:to ...

The profile holds the last minute; a window is given in seconds of the badge's log clock.
"""
import bisect, collections, glob, os, struct, subprocess, sys
nm = sorted(glob.glob(os.path.expanduser('~/.espressif/tools/**/riscv32-esp-elf-nm'), recursive=True))[-1]
syms = []
for e in sys.argv[2:4]:
    for l in subprocess.run([nm, '-C', '-n', e], capture_output=True, text=True).stdout.splitlines():
        p = l.split(' ', 2)
        if len(p) == 3 and p[0] and p[1] in 'tTwW':
            a = int(p[0], 16)
            if e.endswith('plg.elf') and a < 0x48000000:
                continue
            syms.append((a, p[2]))
syms.sort()
A = [s[0] for s in syms]
def name(a):
    i = bisect.bisect_right(A, a) - 1
    return syms[i][1][:70] if i >= 0 and a - syms[i][0] < 0x4000 else hex(a & ~0xfff)
d = open(sys.argv[1], 'rb').read()
S = [struct.unpack_from('<23I', d, i) for i in range(0, len(d) - 91, 92)]
end = float(sys.argv[4])
# The file is the ring as it lay in memory when it is full: the newest sample is not the last.
# TPHASE_START = the log clock at the profiler's start puts the samples in order of time.
if os.environ.get('TPHASE_START') and len(S) == 6000:
    k = int((end - float(os.environ['TPHASE_START'])) * 100) % len(S)
    S = S[k:] + S[:k]
for spec in sys.argv[5:]:
    n, t0, t1 = spec.split(':')
    a = len(S) - int((end - float(t0)) * 100); b = len(S) - int((end - float(t1)) * 100)
    w = S[max(a, 0):b]
    c = collections.Counter(name(s[0]) if (s[2] & 0xff) != 2 else 'WAIT: ' + next((name(x) for x in s[3:] if x and not name(x).startswith(('0x', 'xQueue', 'vPort', 'xTask', 'prv', 'pthread_cond', 'pthread_mutex', 'vTask', 'rv_utils', 'sd_host', 'sdmmc', 'esp_', 'xPort', 'ulTask'))), '?') for s in w)
    print('\n== %s: %d samples' % (n, len(w)))
    for k, v in c.most_common(int(os.environ.get("TPHASE_TOP", "22"))):
        print('  %5.1f%%  %s' % (100.0 * v / max(len(w), 1), k))
