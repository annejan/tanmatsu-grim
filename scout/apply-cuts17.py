#!/usr/bin/env python3
"""Round 9, speed, second step. No statement that decides a pixel or a vertex changed.
- A span that lies inside the clip rectangle as a whole no longer asks for each pixel.
- The texel of a palette texture (GRIM_TEX8) is read in the span loop; before, a virtual call for
  each pixel with four references. Which kind a texture is, is asked once for each triangle.
- tglVertex, tglNormal and tglTexCoord (27000 calls a frame at the docks) call their operation
  when no display list is recorded, in place of the walk through gl_add_op() and the op table.
usage: apply-cuts17.py <patched dir> <scummvm dir>"""
import shutil, sys, os
P, S = sys.argv[1], sys.argv[2]
for f in ("graphics/tinygl/api.cpp",):
    assert not os.path.exists(P + "/" + f), f
    shutil.copy(S + "/" + f, P + "/" + f)
    shutil.copy(S + "/" + f, P + ".orig/" + f)

def edit(path, fn):
    s = open(path).read(); s = fn(s); open(path, "w").write(s)
def sub(s, old, new, count=1):
    assert s.count(old) == count, (old, s.count(old))
    return s.replace(old, new)
def sub_after(s, anchor, old, new):
    a = s.index(anchor); i = s.index(old, a)
    return s[:i] + new + s[i + len(old):]

EXTRA = ",\n	                     bool scoutIn, const byte *scoutIdx, const byte *scoutPal, bool scoutAlpha"
def zbuffer_h(s):
    return sub_after(s, "FORCEINLINE void scoutPutPixelTexture", "int &dfdx);", "int &dfdx" + EXTRA + ");")
edit(P + "/graphics/tinygl/zbuffer.h", zbuffer_h)

def ztriangle(s):
    s = sub(s, "struct ScoutTexel : public TexelBuffer {", "bool scoutPalTexel(const TexelBuffer *t, const byte *&idx, const byte *&pal, bool &alpha); // texelbuffer.cpp\n\nstruct ScoutTexel : public TexelBuffer {")
    s = sub(s, """			a, r, g, b
		);
	}
};
""", """			a, r, g, b
		);
	}
	// The same for a palette texture: PalTexelBuffer::getARGBAt() as it stands in texelbuffer.cpp.
	static FORCEINLINE void getPal(const TexelBuffer *texture, const byte *idx, const byte *pal, bool alpha, uint wrap_s, uint wrap_t, int s, int t, uint8 &a, uint8 &r, uint8 &g, uint8 &b) {
		const ScoutTexel *tb = static_cast<const ScoutTexel *>(texture);
		uint x, y;
		x = wrap(wrap_s, s, tb->_fracTextureUnit, tb->_fracTextureMask) * tb->_widthRatio;
		y = wrap(wrap_t, t, tb->_fracTextureUnit, tb->_fracTextureMask) * tb->_heightRatio;
		uint c = idx[(x >> ZB_POINT_ST_FRAC_BITS) + (y >> ZB_POINT_ST_FRAC_BITS) * tb->_width];
		if (c == 0) {
			a = alpha ? 0 : 0xff;
			r = g = b = 0;
		} else {
			const byte *p = pal + 3 * c;
			a = 0xff; r = p[0]; g = p[1]; b = p[2];
		}
	}
};
""")
    A = "FORCEINLINE void FrameBuffer::scoutPutPixelTexture("
    s = sub_after(s, A, "int &dfdx) {", "int &dfdx,\n                                  bool scoutIn, const byte *scoutIdx, const byte *scoutPal, bool scoutAlpha) {")
    s = sub_after(s, A, "if (kEnableScissor && scissorPixel(x + _a, y)) {", "if (kEnableScissor && !scoutIn && scissorPixel(x + _a, y)) {")
    s = sub(s, """		if (!kFogMode && !kStencilEnabled && !kEnableBlending)
			ScoutTexel::get(texture, wrap_s, wrap_t, s, t, c_a, c_r, c_g, c_b);
""", """		if (!kFogMode && !kStencilEnabled && !kEnableBlending) {
			if (scoutIdx)
				ScoutTexel::getPal(texture, scoutIdx, scoutPal, scoutAlpha, wrap_s, wrap_t, s, t, c_a, c_r, c_g, c_b);
			else
				ScoutTexel::get(texture, wrap_s, wrap_t, s, t, c_a, c_r, c_g, c_b);
		}
""")
    s = sub(s, "	                    (fbOffset, texture, colorMode, wrap_s, wrap_t, pz, ps, _a, x, y, z, t, s, r, g, b, a, dzdx, dsdx, dtdx, drdx, dgdx, dbdx, dadx, fog, fog_r, fog_g, fog_b, dfdx);",
            "	                    (fbOffset, texture, colorMode, wrap_s, wrap_t, pz, ps, _a, x, y, z, t, s, r, g, b, a, dzdx, dsdx, dtdx, drdx, dgdx, dbdx, dadx, fog, fog_r, fog_g, fog_b, dfdx, false, nullptr, nullptr, false);")
    for a in ("_a", "0"):
        old = "scoutPutPixelTexture<kDepthWrite, kSmoothMode, kFogMode, kAlphaTestEnabled, kEnableScissor, kBlendingEnabled, kStencilEnabled, kDepthTestEnabled>\n"
        tail = "(pp, texture, colorMode, _wrapS, _wrapT, pz, ps, %s, x, y, z, t, s, r, g, b, a, dzdx, dsdx, dtdx, drdx, dgdx, dbdx, dadx, fog, fog_r, fog_g, fog_b, dfdx);" % a
        i = s.index(old); 
        while True:
            j = s.index(tail, i)
            if "putPixelTexture<" not in s[i + len(old):j]: break
            i = s.index(old, i + 1)
        s = s[:j] + tail[:-2] + ", scoutIn, scoutIdx, scoutPal, scoutAlpha);" + s[j + len(tail):]
    s = sub(s, "	const TexelBuffer *texture = nullptr;\n", "	const TexelBuffer *texture = nullptr;\n	const byte *scoutIdx = nullptr, *scoutPal = nullptr; // scout: set for a palette texture\n	bool scoutAlpha = false;\n")
    s = sub(s, "		texture = _currentTexture;\n", "		texture = _currentTexture;\n		if (!kFogMode && !kStencilEnabled && !kBlendingEnabled)\n			scoutPalTexel(texture, scoutIdx, scoutPal, scoutAlpha);\n")
    s = sub(s, """				int dsdx, dtdx;

				n = (x2 >> 16) - x1;
""", """				int dsdx, dtdx;

				n = (x2 >> 16) - x1;
				// scout: the span's pixels are x1 to x2 >> 16 on line y
				const bool scoutIn = kEnableScissor && _clipRectangle.top <= y && y < _clipRectangle.bottom
				                     && _clipRectangle.left <= x1 && (x2 >> 16) < _clipRectangle.right;
""")
    return s
edit(P + "/graphics/tinygl/ztriangle.cpp", ztriangle)

def texel(s):
    s = sub(s, "class PalTexelBuffer final : public TexelBuffer {\npublic:\n", """// scout: the rasteriser asks once for each triangle whether its texture is one of these (the
// class is final: the address of its virtual table tells), and reads the texels itself.
static const void *g_scoutPalVptr;
bool scoutPalTexel(const TexelBuffer *t, const byte *&idx, const byte *&pal, bool &alpha);

class PalTexelBuffer final : public TexelBuffer {
	friend bool scoutPalTexel(const TexelBuffer *t, const byte *&idx, const byte *&pal, bool &alpha);
public:
""")
    s = sub(s, "		memcpy(_idx, p.idx, width * height);\n	}\n", "		memcpy(_idx, p.idx, width * height);\n		g_scoutPalVptr = *(const void *const *)this;\n	}\n")
    s = sub(s, "TexelBuffer *createNearestTexelBuffer(", """bool scoutPalTexel(const TexelBuffer *t, const byte *&idx, const byte *&pal, bool &alpha) {
	if (!t || !g_scoutPalVptr || *(const void *const *)t != g_scoutPalVptr)
		return false;
	const PalTexelBuffer *p = static_cast<const PalTexelBuffer *>(t);
	idx = p->_idx;
	pal = p->_pal;
	alpha = p->_alpha;
	return true;
}

TexelBuffer *createNearestTexelBuffer(""")
    return s
edit(P + "/graphics/tinygl/texelbuffer.cpp", texel)

def api(s):
    D = "	if (c->exec_flag && !c->compile_flag && !c->print_flag) { // scout: what gl_add_op() does then\n		c->glop%s(p);\n		return;\n	}\n	c->gl_add_op(p);"
    for fn, op in (("void tglVertex4f(", "Vertex"), ("void tglNormal3f(", "Normal"), ("void tglTexCoord4f(", "TexCoord")):
        s = sub_after(s, fn, "	c->gl_add_op(p);", D % op)
    return s
edit(P + "/graphics/tinygl/api.cpp", api)
