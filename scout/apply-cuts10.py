#!/usr/bin/env python3
"""Round 5: TinyGL's 4x4 matrix inverse in single precision. It kept its 16 cofactors and the
determinant in double: 31 calls into the soft-double library each time on the badge's
single-precision FPU.
usage: apply-cuts10.py <patched dir>   (zmath.cpp is a new patched file)"""
import sys
p = sys.argv[1] + "/graphics/tinygl/zmath.cpp"
s = open(p).read()
for old, new in (("\tdouble inv[16];", "\tfloat inv[16]; // scout: was double"),
                 ("\tdouble det = m[0]", "\tfloat det = m[0]"),
                 ("\tdet = 1.0 / det;", "\tdet = 1.0f / det;")):
    assert s.count(old) == 1, old
    s = s.replace(old, new)
open(p, "w").write(s)
