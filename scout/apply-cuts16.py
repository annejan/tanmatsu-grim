#!/usr/bin/env python3
"""Round 9, speed: the textured pixel of the rasteriser inside its span loop.
Upstream calls putPixelTexture() for every pixel with 28 arguments, 17 of them references, then
TexelBuffer::getARGBAt() and FrameBuffer::applyModulation() in other files: on RV32 twenty
arguments go over the stack and every interpolated value lives in memory. For the pixels of an
opaque textured triangle (no fog, no stencil, no blending: 32 of the 256 variants) the same
statements are now compiled into the loop. The other variants keep the call. No statement of the
pixel changed: the pictures are the same.
Also: gl_add_op() asked for the context a second time for each call of the API.
usage: apply-cuts16.py <patched dir> <scummvm dir>"""
import shutil, sys, os
P, S = sys.argv[1], sys.argv[2]
for f in ("graphics/tinygl/ztriangle.cpp", "graphics/tinygl/zbuffer.h", "graphics/tinygl/list.cpp"):
    assert not os.path.exists(P + "/" + f), f
    shutil.copy(S + "/" + f, P + "/" + f)
    shutil.copy(S + "/" + f, P + ".orig/" + f)

def sub(path, old, new, count=1):
    s = open(path).read()
    assert s.count(old) == count, (path, old, s.count(old))
    open(path, "w").write(s.replace(old, new))

# --- zbuffer.h: one more member, the pixel as an inline function
ARGS = """(int fbOffset, const TexelBuffer *texture,
						 FrameBuffer::ColorMode colorMode,
	                     uint wrap_s, uint wrap_t, uint *pz, byte *ps, int _a,
	                     int x, int y, uint &z, int &t, int &s,
	                     uint &r, uint &g, uint &b, uint &a,
	                     int &dzdx, int &dsdx, int &dtdx, int &drdx, int &dgdx, int &dbdx, uint dadx,
	                     uint &fog, int fog_r, int fog_g, int fog_b, int &dfdx);
"""
TPL = "	template <bool kDepthWrite, bool kSmoothMode, bool kFogMode, bool kEnableAlphaTest, bool kEnableScissor, bool kEnableBlending, bool kStencilEnabled, bool kDepthTestEnabled>\n"
sub(P + "/graphics/tinygl/zbuffer.h", TPL + "	void putPixelTexture" + ARGS,
    TPL + "	void putPixelTexture" + ARGS + "\n	// scout: the same pixel, compiled into the caller\n" + TPL + "	FORCEINLINE void scoutPutPixelTexture" + ARGS)

# --- ztriangle.cpp
z = P + "/graphics/tinygl/ztriangle.cpp"
sub(z, '#include "graphics/tinygl/zbuffer.h"\n', '#include "zbuffer.h" // scout: the copy beside this file\n#include "graphics/tinygl/zbuffer.h"\n')
sub(z, "static const int NB_INTERP = 8;\n", """static const int NB_INTERP = 8;

// scout: TexelBuffer::getARGBAt() and FrameBuffer::applyModulation() as they stand in
// texelbuffer.cpp and zbuffer.cpp, for the pixel that is compiled into the span loop.
struct ScoutTexel : public TexelBuffer {
	static FORCEINLINE uint wrap(uint wrap_mode, int coord, uint fracTextureUnit, uint fracTextureMask) {
		switch (wrap_mode) {
		case TGL_MIRRORED_REPEAT:
			if (coord & fracTextureUnit)
				return fracTextureMask - (coord & fracTextureMask);
			return coord & fracTextureMask;
		case TGL_CLAMP_TO_EDGE:
			if (coord < 0)
				return 0;
			if ((uint) coord > fracTextureMask)
				return fracTextureMask;
			return coord;
		default:
			// Fall through
		case TGL_REPEAT:
			return coord & fracTextureMask;
		}
	}
	static FORCEINLINE void get(const TexelBuffer *texture, uint wrap_s, uint wrap_t, int s, int t, uint8 &a, uint8 &r, uint8 &g, uint8 &b) {
		const ScoutTexel *tb = static_cast<const ScoutTexel *>(texture);
		const uint fracMask = (1 << ZB_POINT_ST_FRAC_BITS) - 1;
		uint x, y;
		x = wrap(wrap_s, s, tb->_fracTextureUnit, tb->_fracTextureMask) * tb->_widthRatio;
		y = wrap(wrap_t, t, tb->_fracTextureUnit, tb->_fracTextureMask) * tb->_heightRatio;
		tb->getARGBAt(
			(x >> ZB_POINT_ST_FRAC_BITS) + (y >> ZB_POINT_ST_FRAC_BITS) * tb->_width,
			x & fracMask, y & fracMask,
			a, r, g, b
		);
	}
};

static FORCEINLINE byte scoutSat16To8(uint32 x) {
	x = (x + 128) >> 8; // rounding 16 to 8
	return (byte)(x | -!!(x >> 8)); // branchfree saturation
}

static FORCEINLINE byte scoutFpMul(byte a, byte b) {
	uint32 r = a * b;
	return (byte)((r + (r >> 8) + 127) >> 8);
}
""")
HEAD = "void FrameBuffer::putPixelTexture(int fbOffset, const TexelBuffer *texture,"
TPLC = "template <bool kDepthWrite, bool kSmoothMode, bool kFogMode, bool kEnableAlphaTest, bool kEnableScissor, bool kEnableBlending, bool kStencilEnabled, bool kDepthTestEnabled>\n"
sub(z, TPLC + HEAD, TPLC + "FORCEINLINE void FrameBuffer::scoutPutPixelTexture(int fbOffset, const TexelBuffer *texture,")
sub(z, """		texture->getARGBAt(wrap_s, wrap_t, s, t, c_a, c_r, c_g, c_b);
		switch (colorMode) {
		case ColorMode::NoInterpolation:
			break;
		case ColorMode::Default:
			applyModulation(a, r, g, b, c_a, c_r, c_g, c_b);
			break;
""", """		if (!kFogMode && !kStencilEnabled && !kEnableBlending)
			ScoutTexel::get(texture, wrap_s, wrap_t, s, t, c_a, c_r, c_g, c_b);
		else
			texture->getARGBAt(wrap_s, wrap_t, s, t, c_a, c_r, c_g, c_b);
		switch (colorMode) {
		case ColorMode::NoInterpolation:
			break;
		case ColorMode::Default:
			if (!kFogMode && !kStencilEnabled && !kEnableBlending) {
				c_a = scoutFpMul(scoutSat16To8(a), c_a);
				c_r = scoutFpMul(scoutSat16To8(r), c_r);
				c_g = scoutFpMul(scoutSat16To8(g), c_g);
				c_b = scoutFpMul(scoutSat16To8(b), c_b);
			} else {
				applyModulation(a, r, g, b, c_a, c_r, c_g, c_b);
			}
			break;
""")
sub(z, "template <bool kDepthWrite, bool kEnableScissor, bool kStencilEnabled, bool kDepthTestEnabled>\nvoid FrameBuffer::putPixelDepth(",
    TPLC + HEAD + """
                                  FrameBuffer::ColorMode colorMode,
                                  uint wrap_s, uint wrap_t, uint *pz, byte *ps, int _a,
                                  int x, int y, uint &z, int &t, int &s,
                                  uint &r, uint &g, uint &b, uint &a,
                                  int &dzdx, int &dsdx, int &dtdx, int &drdx, int &dgdx, int &dbdx, uint dadx,
                                  uint &fog, int fog_r, int fog_g, int fog_b, int &dfdx) {
	scoutPutPixelTexture<kDepthWrite, kSmoothMode, kFogMode, kEnableAlphaTest, kEnableScissor, kEnableBlending, kStencilEnabled, kDepthTestEnabled>
	                    (fbOffset, texture, colorMode, wrap_s, wrap_t, pz, ps, _a, x, y, z, t, s, r, g, b, a, dzdx, dsdx, dtdx, drdx, dgdx, dbdx, dadx, fog, fog_r, fog_g, fog_b, dfdx);
}

template <bool kDepthWrite, bool kEnableScissor, bool kStencilEnabled, bool kDepthTestEnabled>
void FrameBuffer::putPixelDepth(""")
CALL = "putPixelTexture<kDepthWrite, kSmoothMode, kFogMode, kAlphaTestEnabled, kEnableScissor, kBlendingEnabled, kStencilEnabled, kDepthTestEnabled>\n"
s = open(z).read()
assert s.count(CALL) == 2
a = s.index("						" + CALL)
e = s.index(";\n", a) + 2
c1 = s[a:e]
s = s[:a] + "						if (!kFogMode && !kStencilEnabled && !kBlendingEnabled)\n	" + c1.replace("putPixelTexture<", "scoutPutPixelTexture<") + "						else\n	" + c1 + s[e:]
a = s.index("					" + CALL, e + 200)
e = s.index(";\n", a) + 2
c2 = s[a:e]
s = s[:a] + "					if (!kFogMode && !kStencilEnabled && !kBlendingEnabled)\n	" + c2.replace("putPixelTexture<", "scoutPutPixelTexture<") + "					else\n	" + c2 + s[e:]
open(z, "w").write(s)

# --- list.cpp: the context is this
sub(P + "/graphics/tinygl/list.cpp", "void GLContext::gl_add_op(GLParam *p) {\n	GLContext *c = gl_get_context();\n", "void GLContext::gl_add_op(GLParam *p) {\n	GLContext *c = this; // scout: was gl_get_context(), which the caller asked already\n")
