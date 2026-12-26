#!/usr/bin/env python3
"""apply-cuts4.py <patched dir>: step 2 of the third round, packed draw calls (GRIM_DCPACK=1).
Run after apply-cuts.py and apply-cuts3.py. It changes the layout of RasterizationDrawCall, so the
header is copied too, and vertex.cpp (the only file that creates one) is compiled against the copy.

- The state (about 330 bytes) is no longer inside each call: a call holds a pointer, and a call
  whose state equals that of the call before it shares the block.
- A call whose vertices are all inside the screen (clip code 0, no fog) keeps 28 bytes a vertex
  (the integer screen point: all that the rasteriser reads) in place of the 156-byte GLVertex.
- A call with clipped vertices keeps 68 bytes a vertex: what the clipper reads (clip coordinates,
  colour, texture coordinates) and the screen point. With fog or odd values: whole, as before.
Without GRIM_DCPACK every call has its own state block and whole vertices: the old memory use."""
import sys, os, re, shutil
P = sys.argv[1]
S = os.environ.get('S', os.path.expanduser('~/Projects/tanmatsu-scummvm/components/scummvm/scummvm'))
T = P + '/graphics/tinygl/'

def sub(s, old, new, count=1):
    if old not in s:
        sys.exit('apply-cuts4: text not found: ' + old[:70])
    return s.replace(old, new, count)

# header
h = open(S + '/graphics/tinygl/zdirtyrect.h').read()
h = sub(h, '\tRasterizationState _state;\n\n\tRasterizationState captureState() const;',
        '\tconst RasterizationState *_state; // scout: shared between calls with the same state\n\n\tRasterizationState captureState() const;')
h = sub(h, '\tstruct RasterizationState {', 'public: // scout\n\tstruct RasterizationState {')
open(T + 'zdirtyrect.h', 'w').write(h)

# vertex.cpp against the copied header
orig = P + '.orig/graphics/tinygl/vertex.cpp'
if not os.path.exists(orig):
    shutil.copy(S + '/graphics/tinygl/vertex.cpp', orig)
v = open(orig).read()
v = sub(v, '#include "graphics/tinygl/zgl.h"', '#include "zdirtyrect.h" // scout: the copy beside this file\n#include "graphics/tinygl/zgl.h"')
open(T + 'vertex.cpp', 'w').write(v)

p = T + 'zdirtyrect.cpp'
s = open(p).read()
if 'ScoutPV' in s:
    sys.exit('apply-cuts4: already applied (run apply-cuts.py first)')
s = sub(s, '#include "graphics/tinygl/zdirtyrect.h"', '#include "zdirtyrect.h" // scout: the copy beside this file')
s = sub(s, 'static uint32 s_dcUsed, s_dcMax;', '''static uint32 s_dcUsed, s_dcMax;
// scout: packed draw calls
struct ScoutPV { int16 x, y; int32 z, s, t; uint16 r, g, b, a; uint8 edge, pad[3]; };
// a vertex of a call that has clipped vertices: what the clipper reads, then the screen point
struct ScoutCV { float pc[4]; float color[4]; float tex[2]; ScoutPV p; }; // p.pad[0]: clip code
static const int kScoutPacked = 0x40000000;
static const int kScoutClipPacked = 0x20000000;
static const int kScoutCount = 0x1fffffff;
static int s_dcPack = -1;
static const void *s_lastState; // the state block of the last call of this frame
static uint32 s_stPacked, s_stRaw, s_stRawVerts, s_stPackedVerts, s_stStates, s_stShown, s_stClip, s_stClipVerts; // GRIM_DCSTAT''')
s = sub(s, '''	s_dcMax = MAX(s_dcMax, s_dcUsed);
	s_dcUsed = 0;
}

void GLContext::presentBufferSimple''', '''	if (s_dcUsed > s_stShown + 16384 && getenv("GRIM_DCSTAT")) {
		s_stShown = s_dcUsed;
		warning("dcstat %u bytes: %u packed calls (%u vertices), %u clip-packed calls (%u vertices), %u whole calls (%u vertices), %u state blocks of %u bytes, call object %u bytes",
			s_dcUsed, s_stPacked, s_stPackedVerts, s_stClip, s_stClipVerts, s_stRaw, s_stRawVerts, s_stStates, (uint)sizeof(RasterizationDrawCall::RasterizationState), (uint)sizeof(RasterizationDrawCall));
	}
	s_stPacked = s_stRaw = s_stRawVerts = s_stPackedVerts = s_stStates = s_stClip = s_stClipVerts = 0;
	s_dcMax = MAX(s_dcMax, s_dcUsed);
	s_dcUsed = 0;
}

void GLContext::presentBufferSimple''')
s, n = re.subn(r'(_drawCallAllocator\[[^\]]+\]\.reset\(\);)', r'\1\n\ts_lastState = nullptr;', s)
if n < 4:
    sys.exit('apply-cuts4: allocator resets not found')

a = s.index('RasterizationDrawCall::RasterizationDrawCall() : DrawCall(DrawCall_Rasterization) {')
b = s.index('void RasterizationDrawCall::computeDirtyRegion() {')
s = s[:a] + '''RasterizationDrawCall::RasterizationDrawCall() : DrawCall(DrawCall_Rasterization) {
	GLContext *c = gl_get_context();
	if (s_dcPack < 0)
		s_dcPack = getenv("GRIM_DCPACK") ? 1 : 0;
	_vertexCount = c->vertex_cnt;
	_drawTriangleFront = c->draw_triangle_front;
	_drawTriangleBack = c->draw_triangle_back;

	RasterizationState st = captureState();
	const RasterizationState *last = (const RasterizationState *)s_lastState;
	if (s_dcPack && last && *last == st) {
		_state = last;
	} else {
		RasterizationState *n = (RasterizationState *)Internal::allocateFrame(sizeof(RasterizationState));
		*n = st;
		_state = n;
		s_stStates++;
		if (s_dcPack)
			s_lastState = n;
	}

	bool pack = s_dcPack && !st.fogEnabled && _vertexCount > 0;
	for (int i = 0; pack && i < _vertexCount; i++) {
		const GLVertex &v = c->vertex[i];
		if (v.clip_code || v.zp.x != (int16)v.zp.x || v.zp.y != (int16)v.zp.y ||
		    (((uint32)v.zp.r | (uint32)v.zp.g | (uint32)v.zp.b | (uint32)v.zp.a) > 0xffff) ||
		    (uint32)v.edge_flag > 255)
			pack = false;
	}
	if (pack) {
		ScoutPV *pv = (ScoutPV *)Internal::allocateFrame(_vertexCount * sizeof(ScoutPV));
		int xmax = c->fb->getPixelBufferWidth() - 1;
		int ymax = c->fb->getPixelBufferHeight() - 1;
		int left = xmax, right = 0, top = ymax, bottom = 0;
		for (int i = 0; i < _vertexCount; i++) {
			const GLVertex &v = c->vertex[i];
			ScoutPV &q = pv[i];
			q.x = v.zp.x; q.y = v.zp.y; q.z = v.zp.z; q.s = v.zp.s; q.t = v.zp.t;
			q.r = v.zp.r; q.g = v.zp.g; q.b = v.zp.b; q.a = v.zp.a;
			q.edge = v.edge_flag; q.pad[0] = q.pad[1] = q.pad[2] = 0;
			left = MIN(left, v.zp.x);
			right = MAX(right, v.zp.x);
			bottom = MAX(bottom, v.zp.y);
			top = MIN(top, v.zp.y);
		}
		if (c->_enableDirtyRectangles)
			_dirtyRegion = Common::Rect(MAX(0, left), MAX(0, top), MIN(right, xmax) + 1, MIN(bottom, ymax) + 1);
		_vertex = (GLVertex *)pv;
		s_stPacked++;
		s_stPackedVerts += _vertexCount;
		_vertexCount |= kScoutPacked;
		return;
	}
	pack = s_dcPack && !st.fogEnabled && _vertexCount > 0;
	for (int i = 0; pack && i < _vertexCount; i++) {
		const GLVertex &v = c->vertex[i];
		if ((uint32)v.clip_code > 255 || (uint32)v.edge_flag > 255)
			pack = false;
		else if (!v.clip_code && (v.zp.x != (int16)v.zp.x || v.zp.y != (int16)v.zp.y ||
		    (((uint32)v.zp.r | (uint32)v.zp.g | (uint32)v.zp.b | (uint32)v.zp.a) > 0xffff)))
			pack = false;
	}
	if (pack) {
		ScoutCV *cv = (ScoutCV *)Internal::allocateFrame(_vertexCount * sizeof(ScoutCV));
		int clip_code = 0xf;
		int xmax = c->fb->getPixelBufferWidth() - 1;
		int ymax = c->fb->getPixelBufferHeight() - 1;
		int left = xmax, right = 0, top = ymax, bottom = 0;
		for (int i = 0; i < _vertexCount; i++)
			clip_code &= c->vertex[i].clip_code;
		for (int i = 0; i < _vertexCount; i++) {
			const GLVertex &v = c->vertex[i];
			ScoutCV &q = cv[i];
			memset(&q, 0, sizeof(q));
			memcpy(q.pc, &v.pc, sizeof(q.pc));
			memcpy(q.color, &v.color, sizeof(q.color));
			q.tex[0] = v.tex_coord.X; q.tex[1] = v.tex_coord.Y;
			q.p.edge = v.edge_flag; q.p.pad[0] = v.clip_code;
			if (!v.clip_code) {
				q.p.x = v.zp.x; q.p.y = v.zp.y; q.p.z = v.zp.z; q.p.s = v.zp.s; q.p.t = v.zp.t;
				q.p.r = v.zp.r; q.p.g = v.zp.g; q.p.b = v.zp.b; q.p.a = v.zp.a;
			}
			if (!clip_code && c->_enableDirtyRectangles) {
				// as computeDirtyRegion(), on a copy of the vertex
				GLVertex t = v;
				if (t.clip_code)
					c->gl_transform_to_viewport(&t);
				left =   MIN(left,   t.clip_code & 0x1 ?    0 : t.zp.x);
				right =  MAX(right,  t.clip_code & 0x2 ? xmax : t.zp.x);
				bottom = MAX(bottom, t.clip_code & 0x4 ? ymax : t.zp.y);
				top =    MIN(top,    t.clip_code & 0x8 ?    0 : t.zp.y);
			}
		}
		if (!clip_code && c->_enableDirtyRectangles)
			_dirtyRegion = Common::Rect(MAX(0, left), MAX(0, top), MIN(right, xmax) + 1, MIN(bottom, ymax) + 1);
		_vertex = (GLVertex *)cv;
		s_stClip++;
		s_stClipVerts += _vertexCount;
		_vertexCount |= kScoutClipPacked;
		return;
	}
	_vertex = (GLVertex *) Internal::allocateFrame(_vertexCount * sizeof(GLVertex));
	memcpy(_vertex, c->vertex, sizeof(GLVertex) * _vertexCount);
	if (c->_enableDirtyRectangles) {
		computeDirtyRegion();
	}
}

''' + s[b:]

s = sub(s, '\tapplyState(_state, clippingRectangle);', '\tapplyState(*_state, clippingRectangle);')
s = sub(s, '''	c->vertex = _vertex;
	c->vertex_cnt = _vertexCount;''', '''	c->vertex = _vertex;
	c->vertex_cnt = _vertexCount & kScoutCount;
	if (_vertexCount & kScoutClipPacked) {
		static GLVertex *buf;
		static int cap;
		int n = c->vertex_cnt;
		if (n > cap) {
			buf = (GLVertex *)realloc(buf, n * sizeof(GLVertex));
			memset((void *)buf, 0, n * sizeof(GLVertex));
			cap = n;
		}
		const ScoutCV *cv = (const ScoutCV *)_vertex;
		for (int i = 0; i < n; i++) {
			GLVertex &v = buf[i];
			const ScoutCV &q = cv[i];
			memcpy(&v.pc, q.pc, sizeof(q.pc));
			memcpy(&v.color, q.color, sizeof(q.color));
			v.tex_coord.X = q.tex[0]; v.tex_coord.Y = q.tex[1];
			v.edge_flag = q.p.edge;
			v.clip_code = q.p.pad[0];
			v.zp.x = q.p.x; v.zp.y = q.p.y; v.zp.z = q.p.z; v.zp.s = q.p.s; v.zp.t = q.p.t;
			v.zp.r = q.p.r; v.zp.g = q.p.g; v.zp.b = q.p.b; v.zp.a = q.p.a;
		}
		c->vertex = buf;
	} else if (_vertexCount & kScoutPacked) {
		// scout: unpack into one buffer that is kept; the rasteriser reads only these fields
		static GLVertex *buf;
		static int cap;
		int n = c->vertex_cnt;
		if (n > cap) {
			buf = (GLVertex *)realloc(buf, n * sizeof(GLVertex));
			memset((void *)buf, 0, n * sizeof(GLVertex));
			cap = n;
		}
		const ScoutPV *pv = (const ScoutPV *)_vertex;
		for (int i = 0; i < n; i++) {
			GLVertex &v = buf[i];
			const ScoutPV &q = pv[i];
			v.edge_flag = q.edge;
			v.clip_code = 0;
			v.zp.x = q.x; v.zp.y = q.y; v.zp.z = q.z; v.zp.s = q.s; v.zp.t = q.t;
			v.zp.r = q.r; v.zp.g = q.g; v.zp.b = q.b; v.zp.a = q.a;
		}
		c->vertex = buf;
	}''')
s = sub(s, '''		_state == other._state) {
		for (int i = 0; i < _vertexCount; i++) {''', '''		(_state == other._state || *_state == *other._state)) {
		if (_vertexCount & kScoutPacked)
			return memcmp(_vertex, other._vertex, (_vertexCount & kScoutCount) * sizeof(ScoutPV)) == 0;
		if (_vertexCount & kScoutClipPacked)
			return memcmp(_vertex, other._vertex, (_vertexCount & kScoutCount) * sizeof(ScoutCV)) == 0;
		for (int i = 0; i < _vertexCount; i++) {''')
open(p, 'w').write(s)
print('cuts4 ok')
