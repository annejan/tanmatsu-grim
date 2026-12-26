#!/usr/bin/env python3
"""Third round: six more cuts, each with its own switch. Run after apply-cuts.py on the same patched dir.
GRIM_FREEMOVIE=1  free a finished movie's buffers; stop an in-scene movie at a set change
GRIM_FLUSH=1      empty TinyGL's draw-call lists and free disposed images and textures at a set change
GRIM_NOCACHE=1    no raw file cache (TrueType files stay)
GRIM_ONEBM=1      unpack a bitmap one image at a time, halve it before the next
GRIM_KEYPACK=1    keyframes without their constant channels (bit-exact)
GRIM_TEX8=1       8-bit texel buffers with the colour map as palette (needs GRIM_NEAREST)
Also: the draw-call memory used in a frame is counted (TinyGL::scoutDrawCallPeak)."""
import sys, shutil
root = sys.argv[1]

def edit(path, pairs, fresh=False, marker=None):
    p = root + '/' + path
    if fresh: shutil.copy(root + '.orig/' + path, p)
    s = open(p).read()
    if marker and marker in s: return
    for old, new in pairs:
        if s.count(old) != 1: sys.exit('%s: %d matches for %r' % (path, s.count(old), old[:70]))
        s = s.replace(old, new)
    if 'FORBIDDEN_SYMBOL_ALLOW_ALL' not in s:
        s = '#define FORBIDDEN_SYMBOL_ALLOW_ALL\n#include <stdlib.h>\n#include <string.h>\n' + s
    open(p, 'w').write(s)

SW = '''static bool scoutOn(const char *name) { return getenv(name) != nullptr; }
'''

# ------------------------------------------------------------ movie: free finished movies
edit('engines/grim/movie/movie.cpp', [
 ('''		_videoPause = true;
		return false;
	}
''', '''		_videoPause = true;
		if (getenv("GRIM_FREEMOVIE") && _videoDecoder && _videoDecoder->isVideoLoaded()) {
			// scout: a finished movie is not drawn again; give its buffers back now
			_videoDecoder->close();
			_internalSurface = nullptr;
			_internalPalette = nullptr;
			if (_externalSurface)
				_externalSurface->free();
		}
		return false;
	}
'''),
], fresh=True)

# ------------------------------------------------------------ grim.cpp: set change
edit('engines/grim/grim.cpp', [
 ('''void GrimEngine::setSet(const char *name) {
	setSet(loadSet(name));
}''', '''void GrimEngine::setSet(const char *name) {
	// scout: before the new set loads, let go of what only the old picture needs
	bool change = findSet(name) != _currSet;
	if (change && getenv("GRIM_FREEMOVIE") && g_movie && g_movie->isPlaying() && getMode() != SmushMode)
		g_movie->stop();
	if (change && getenv("GRIM_FLUSH") && _softRenderer)
		TinyGL::scoutFlush();
	setSet(loadSet(name));
	if (change && getenv("GRIM_FLUSH") && _softRenderer)
		TinyGL::scoutFlush();
}'''),
 ('namespace Grim {\n', 'namespace TinyGL { void scoutFlush(); }\n\nnamespace Grim {\n'),
], marker='scoutFlush')

# ------------------------------------------------------------ resource.cpp: no raw file cache
edit('engines/grim/resource.cpp', [
 ('''	path.toLowercase();

	if (cache) {''', '''	path.toLowercase();

	static int noCache = -1; // scout
	if (noCache < 0)
		noCache = getenv("GRIM_NOCACHE") ? 1 : 0;
	if (noCache && !fname.hasSuffixIgnoreCase(".ttf"))
		cache = false;

	if (cache) {'''),
], marker='GRIM_NOCACHE')

# ------------------------------------------------------------ zdirtyrect.cpp: flush, draw-call memory count
edit('graphics/tinygl/zdirtyrect.cpp', [
 ('''void *Internal::allocateFrame(int size) {
	GLContext *c = gl_get_context();''', '''// scout: the most draw-call memory one frame took since the last call
uint32 scoutDrawCallPeak() {
	uint32 m = MAX(s_dcMax, s_dcUsed);
	s_dcMax = 0;
	return m;
}

// scout: forget both frames' draw calls and free what they kept alive. The next frame is drawn in full.
void scoutFlush() {
	GLContext *c = gl_get_context();
	if (!c)
		return;
	c->disposeDrawCallLists();
	c->disposeResources();
	c->_drawCallAllocator[0].reset();
	c->_drawCallAllocator[1].reset();
	s_dcMax = MAX(s_dcMax, s_dcUsed);
	s_dcUsed = 0;
}

void *Internal::allocateFrame(int size) {
	s_dcUsed += size;
	GLContext *c = gl_get_context();'''),
 ('''	_currentAllocatorIndex = (_currentAllocatorIndex + 1) & 0x1;
	_drawCallAllocator[_currentAllocatorIndex].reset();''', '''	_currentAllocatorIndex = (_currentAllocatorIndex + 1) & 0x1;
	_drawCallAllocator[_currentAllocatorIndex].reset();
	s_dcMax = MAX(s_dcMax, s_dcUsed);
	s_dcUsed = 0;'''),
 ('namespace TinyGL {\n', 'namespace TinyGL {\n\nstatic uint32 s_dcUsed, s_dcMax;\nuint32 scoutDrawCallPeak();\nvoid scoutFlush();\n'),
], marker='scoutDrawCallPeak')

# ------------------------------------------------------------ bitmap.cpp: one image at a time
edit('engines/grim/bitmap.cpp', [
 ('''		} else
			Debug::error(Debug::Bitmaps, "Unknown image codec in BitmapData ctor!");
''', '''		} else
			Debug::error(Debug::Bitmaps, "Unknown image codec in BitmapData ctor!");
		if (getenv("GRIM_ONEBM")) // scout: halve this image before the next one is unpacked
			preHalved = scoutPreHalve(_data[i], _x, _y, _format != 1);
'''),
 ('''	_data = new Graphics::Surface[_numImages];
	data->seek(0x80, SEEK_SET);''', '''	_data = new Graphics::Surface[_numImages];
	bool preHalved = false;
	data->seek(0x80, SEEK_SET);'''),
 ('''	_numTex = 0;
	_texIds = nullptr;

	g_driver->createBitmap(this);
	return true;''', '''	_numTex = 0;
	_texIds = nullptr;

	g_scoutPreHalved = preHalved;
	g_driver->createBitmap(this);
	g_scoutPreHalved = false;
	return true;'''),
 ('namespace Grim {\n', 'namespace Grim {\n\nbool scoutPreHalve(Graphics::Surface &s, int x0, int y0, bool plain); // in gfx_tinygl.cpp\nextern bool g_scoutPreHalved;\n'),
], fresh=True)

# ------------------------------------------------------------ gfx_tinygl.cpp
edit('engines/grim/gfx_tinygl.cpp', [
 # pre-halved data, and free each image's source right after its upload
 ('''			if (s_div == 2) {
				scoutHalve(*use, bitmap->_x, bitmap->_y, small, 0, false, true);
				use = &small;
			}''', '''			if (s_div == 2 && !g_scoutPreHalved) {
				scoutHalve(*use, bitmap->_x, bitmap->_y, small, 0, false, true);
				use = &small;
			}'''),
 ('''				tglUploadBlitImage(imgs[pic], *use, 0, false, true);
				small.free();
				continue;''', '''				tglUploadBlitImage(imgs[pic], *use, 0, false, true);
				small.free();
				bitmap->_data[pic].free();
				continue;'''),
 ('''			if (s_div == 2 && imageBuffer.format.bytesPerPixel == 2) { // scout''', '''			if (s_div == 2 && imageBuffer.format.bytesPerPixel == 2 && !g_scoutPreHalved) { // scout'''),
 ('''			} else
			tglUploadBlitImage(imgs[i], imageBuffer, key, true);
		}''', '''			} else
			tglUploadBlitImage(imgs[i], imageBuffer, key, true);
			if (s_lean)
				bitmap->_data[i].free();
		}'''),
 ('''static void scoutHalve(''', '''bool g_scoutPreHalved = false;
static void scoutHalve(const Graphics::Surface &src, int x0, int y0, Graphics::Surface &dst, uint32 key, bool useKey, bool plain);

// Called by the bitmap loader after each image: halve it in place. False when the render is at full size.
bool scoutPreHalve(Graphics::Surface &s, int x0, int y0, bool plain) {
	if (s_div != 2 || s.format.bytesPerPixel != 2)
		return false;
	Graphics::Surface small;
	scoutHalve(s, x0, y0, small, s.format.ARGBToColor(0, 255, 0, 255), !plain, plain);
	s.free();
	s = small;
	return true;
}

static void scoutHalve('''),
 # 8-bit textures
 ('''	if (cmap != nullptr) { // EMI doesn't have colour-maps''', '''	if (cmap != nullptr && s_nearest && getenv("GRIM_TEX8")) {
		// scout: the texel buffer keeps the 8-bit indices and uses the colour map as palette
		TinyGL::g_scoutPalTex.idx = data;
		TinyGL::g_scoutPalTex.colors = (const byte *)cmap->_colors;
		TinyGL::g_scoutPalTex.alpha = texture->_hasAlpha;
		tglTexImage2D(TGL_TEXTURE_2D, 0, TGL_RGBA, texture->_width, texture->_height, 0, TGL_RGBA, TGL_UNSIGNED_BYTE, data);
		TinyGL::g_scoutPalTex.idx = nullptr;
	} else if (cmap != nullptr) { // EMI doesn't have colour-maps'''),
 ('namespace Grim {\n', 'namespace TinyGL {\nstruct ScoutPalTex { const byte *idx; const byte *colors; bool alpha; };\nextern ScoutPalTex g_scoutPalTex;\n}\n\nnamespace Grim {\n'),
], marker='g_scoutPreHalved')

# ------------------------------------------------------------ texelbuffer.cpp: 8-bit texel buffer
edit('graphics/tinygl/texelbuffer.cpp', [
 ('''TexelBuffer *createNearestTexelBuffer(const byte *buf, const Graphics::PixelFormat &pf, uint format, uint type, uint width, uint height, uint textureSize, int internalformat) {
''', '''// scout: 8-bit indices and a palette of 256 RGB triples. Index 0 is black, transparent when the texture has alpha.
struct ScoutPalTex { const byte *idx; const byte *colors; bool alpha; };
ScoutPalTex g_scoutPalTex;

static const byte *scoutPalette(const byte *colors) {
	static byte *pals[512];
	static int n;
	for (int i = 0; i < n; i++)
		if (!memcmp(pals[i], colors, 768))
			return pals[i];
	assert(n < 512);
	pals[n] = (byte *)gl_malloc(768);
	memcpy(pals[n], colors, 768);
	return pals[n++];
}

class PalTexelBuffer final : public TexelBuffer {
public:
	PalTexelBuffer(const ScoutPalTex &p, uint width, uint height, uint textureSize, int internalformat)
	  : TexelBuffer(width, height, textureSize, internalformat), _pal(scoutPalette(p.colors)), _alpha(p.alpha) {
		_idx = (byte *)gl_malloc(width * height);
		memcpy(_idx, p.idx, width * height);
	}
	~PalTexelBuffer() { gl_free(_idx); }

protected:
	void getARGBAt(uint pixel, uint, uint, uint8 &a, uint8 &r, uint8 &g, uint8 &b) const override {
		uint c = _idx[pixel];
		if (c == 0) {
			a = _alpha ? 0 : 0xff;
			r = g = b = 0;
		} else {
			const byte *p = _pal + 3 * c;
			a = 0xff; r = p[0]; g = p[1]; b = p[2];
		}
	}
	byte *_idx;
	const byte *_pal;
	bool _alpha;
};

TexelBuffer *createNearestTexelBuffer(const byte *buf, const Graphics::PixelFormat &pf, uint format, uint type, uint width, uint height, uint textureSize, int internalformat) {
	if (g_scoutPalTex.idx)
		return new PalTexelBuffer(g_scoutPalTex, width, height, textureSize, internalformat);
'''),
], fresh=True)

# ------------------------------------------------------------ keyframe.cpp: constant channels stored once
KF = r'''
// scout: a packed node. 14 channels of 32 bits for each entry (frame, flags, pos, pitch, yaw, roll,
// dpos, dpitch, dyaw, droll). A channel with the same bits in every entry is stored once.
// Bit-exact: no value changes.
struct ScoutKf {
	uint16 mask;      // bit c set: channel c varies
	uint8 nvar;
	uint8 idx[14];    // position of a varying channel in an entry
	uint32 consts[14];
	uint32 data[1];   // numEntries * nvar
};
static bool s_keypack;
static inline uint32 kfRaw(const ScoutKf *k, int i, int c) {
	return (k->mask >> c) & 1 ? k->data[i * k->nvar + k->idx[c]] : k->consts[c];
}
static inline float kfF(const ScoutKf *k, int i, int c) {
	uint32 v = kfRaw(k, i, c);
	float f;
	memcpy(&f, &v, 4);
	return f;
}
static inline uint32 fbits(float f) {
	uint32 v;
	memcpy(&v, &f, 4);
	return v;
}
template<class E> static void *scoutPackNode(E *e, int n) {
	if (n == 0)
		return nullptr;
	uint32 *raw = (uint32 *)malloc(n * 14 * 4);
	for (int i = 0; i < n; i++) {
		uint32 *r = raw + i * 14;
		r[0] = fbits(e[i]._frame); r[1] = (uint32)e[i]._flags;
		r[2] = fbits(e[i]._pos.x()); r[3] = fbits(e[i]._pos.y()); r[4] = fbits(e[i]._pos.z());
		r[5] = fbits(e[i]._pitch.getDegrees()); r[6] = fbits(e[i]._yaw.getDegrees()); r[7] = fbits(e[i]._roll.getDegrees());
		r[8] = fbits(e[i]._dpos.x()); r[9] = fbits(e[i]._dpos.y()); r[10] = fbits(e[i]._dpos.z());
		r[11] = fbits(e[i]._dpitch.getDegrees()); r[12] = fbits(e[i]._dyaw.getDegrees()); r[13] = fbits(e[i]._droll.getDegrees());
	}
	uint16 mask = 0;
	for (int c = 0; c < 14; c++)
		for (int i = 1; i < n; i++)
			if (raw[i * 14 + c] != raw[c]) { mask |= 1 << c; break; }
	int nvar = 0;
	uint8 idx[14];
	for (int c = 0; c < 14; c++)
		idx[c] = (mask >> c) & 1 ? nvar++ : 0;
	ScoutKf *k = (ScoutKf *)malloc(sizeof(ScoutKf) + (n * nvar) * 4);
	k->mask = mask; k->nvar = nvar;
	memcpy(k->idx, idx, 14);
	for (int c = 0; c < 14; c++)
		k->consts[c] = raw[c];
	for (int i = 0; i < n; i++)
		for (int c = 0; c < 14; c++)
			if ((mask >> c) & 1)
				k->data[i * nvar + idx[c]] = raw[i * 14 + c];
	free(raw);
	return k;
}
'''
edit('engines/grim/keyframe.cpp', [
 ('namespace Grim {\n', 'namespace Grim {\n' + KF),
 ('''	_entries = new KeyframeEntry[_numEntries];
	for (int i = 0; i < _numEntries; i++) {
		_entries[i].loadBinary(data);
	}
}''', '''	_entries = new KeyframeEntry[_numEntries];
	for (int i = 0; i < _numEntries; i++) {
		_entries[i].loadBinary(data);
	}
	s_keypack = getenv("GRIM_KEYPACK") != nullptr;
	if (s_keypack) {
		void *k = scoutPackNode(_entries, _numEntries);
		delete[] _entries;
		_entries = (KeyframeEntry *)k;
	}
}'''),
 ('''		_entries[which]._dyaw = dyaw;
		_entries[which]._droll = dr;
	}
}''', '''		_entries[which]._dyaw = dyaw;
		_entries[which]._droll = dr;
	}
	s_keypack = getenv("GRIM_KEYPACK") != nullptr;
	if (s_keypack) {
		void *k = scoutPackNode(_entries, _numEntries);
		delete[] _entries;
		_entries = (KeyframeEntry *)k;
	}
}'''),
 ('''KeyframeAnim::KeyframeNode::~KeyframeNode() {
	delete[] _entries;
}''', '''KeyframeAnim::KeyframeNode::~KeyframeNode() {
	if (s_keypack)
		free((void *)_entries);
	else
		delete[] _entries;
}'''),
 ('''	if (_numEntries == 0)
		return;

	// Do a binary search for the nearest previous frame''', '''	if (_numEntries == 0)
		return;

	if (s_keypack) { // scout: the same steps on the packed node
		const ScoutKf *k = (const ScoutKf *)_entries;
		int lo = 0, hi = _numEntries;
		while (hi > lo + 1) {
			int mid = (lo + hi) / 2;
			if (kfF(k, mid, 0) <= frame)
				lo = mid;
			else
				hi = mid;
		}
		float dt = frame - kfF(k, lo, 0);
		Math::Vector3d pos(kfF(k, lo, 2), kfF(k, lo, 3), kfF(k, lo, 4));
		Math::Angle pitch = kfF(k, lo, 5);
		Math::Angle yaw = kfF(k, lo, 6);
		Math::Angle roll = kfF(k, lo, 7);
		if (useDelta) {
			pos += dt * Math::Vector3d(kfF(k, lo, 8), kfF(k, lo, 9), kfF(k, lo, 10));
			pitch += dt * Math::Angle(kfF(k, lo, 11));
			yaw += dt * Math::Angle(kfF(k, lo, 12));
			roll += dt * Math::Angle(kfF(k, lo, 13));
		}
		node._animPos += (pos - node._pos) * fade;
		Math::Quaternion rotQuat = Math::Quaternion::fromEuler(yaw, pitch, roll, Math::EO_ZXY);
		rotQuat = node._animRot * node._rot.inverse() * rotQuat;
		node._animRot = node._animRot.slerpQuat(rotQuat, fade);
		return;
	}

	// Do a binary search for the nearest previous frame'''),
], fresh=True)
print('cuts3 ok')
