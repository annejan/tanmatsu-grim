#!/usr/bin/env python3
"""Round 4: the list of dirty rectangles takes its nodes from the port's pool when the port's
header is in front of the file (GRIM_NODE_POOL, components/scummvm/port/grim_fastmath.h):
some 540 heap calls a frame less in the casino.
usage: apply-cuts8.py <patched dir>   (after apply-cuts7.py)"""
import sys
p = sys.argv[1] + "/graphics/tinygl/zdirtyrect.cpp"
s = open(p).read()
assert "GRIM_NODE_POOL" not in s
i = s.index("struct DirtyRectangle {")
j = s.index("\n};\n", i) + 4
s = s[:j] + """
#ifdef GRIM_NODE_POOL
} // namespace TinyGL
namespace Common {
namespace ListInternal {
// scout: no heap call for every rectangle of every frame
template<> struct Node<TinyGL::DirtyRectangle> : public NodeBase {
	TinyGL::DirtyRectangle _data;
	Node(const TinyGL::DirtyRectangle &x) : _data(x) {}
	static void *operator new(size_t n) { static_assert(sizeof(Node) <= GRIM_NODE_SIZE, "node pool block too small"); return grimNodeAlloc(); }
	static void operator delete(void *p) { grimNodeRelease(p); }
};
} // namespace ListInternal
} // namespace Common
namespace TinyGL {
#endif
""" + s[j:]
open(p, "w").write(s)
