#!/usr/bin/env python3
"""Apply the scout's cuts to copies of ScummVM v2026.4.0 files in build-host/patched/.
usage: apply-cuts.py <patched dir>   (files must be fresh copies; the result is in scout/classic-path.patch)
Switches at run time (environment): GRIM_DIV=2 (render at 320x240), GRIM_NEAREST=1, GRIM_LEAN=1
(one 16-bit copy of each bitmap), GRIM_DCMEM=<KB> (draw-call memory), GRIM_CLIP=l,t,r,b (rasterise only this part)."""
import sys, re
root = sys.argv[1]
import shutil, os
for f in ('engines/grim/gfx_tinygl.cpp', 'graphics/tinygl/zdirtyrect.cpp', 'graphics/tinygl/zblit.cpp'):
    shutil.copy(root + '.orig/' + f, root + '/' + f)

def edit(path, pairs):
    p = root + '/' + path; s = open(p).read()
    for old, new in pairs:
        if s.count(old) != 1: sys.exit('%s: %d matches for %r' % (path, s.count(old), old[:60]))
        s = s.replace(old, new)
    open(p, 'w').write(s)

# ---------------------------------------------------------------- engines/grim/gfx_tinygl.cpp
HELPERS = r'''
// scout: render at 640/div x 480/div. Game coordinates stay 640x480.
static int s_div = 1;      // GRIM_DIV
static int s_shift = 0;
static bool s_nearest = false; // GRIM_NEAREST
static bool s_lean = false;    // GRIM_LEAN: one 16-bit copy of each bitmap

// Halve a 16-bit surface that sits at game position (x0, y0), so that the samples
// line up with the half-size screen grid. plain: one sample (z values, movie frames).
// Otherwise a box filter; with useKey the result is key when three or four of the four are key.
static void scoutHalve(const Graphics::Surface &src, int x0, int y0, Graphics::Surface &dst, uint32 key, bool useKey, bool plain) {
	assert(src.format.bytesPerPixel == 2);
	int dw = ((x0 + src.w + 1) >> 1) - (x0 >> 1);
	int dh = ((y0 + src.h + 1) >> 1) - (y0 >> 1);
	dst.create(dw, dh, src.format);
	for (int dy = 0; dy < dh; dy++) {
		int sy = 2 * ((y0 >> 1) + dy) - y0;
		int sya = CLIP<int>(sy, 0, src.h - 1), syb = CLIP<int>(sy + 1, 0, src.h - 1);
		const uint16 *ra = (const uint16 *)src.getBasePtr(0, sya);
		const uint16 *rb = (const uint16 *)src.getBasePtr(0, syb);
		uint16 *d = (uint16 *)dst.getBasePtr(0, dy);
		for (int dx = 0; dx < dw; dx++) {
			int sx = 2 * ((x0 >> 1) + dx) - x0;
			int sxa = CLIP<int>(sx, 0, src.w - 1), sxb = CLIP<int>(sx + 1, 0, src.w - 1);
			if (plain) {
				d[dx] = ra[sxa];
				continue;
			}
			uint16 p[4] = { ra[sxa], ra[sxb], rb[sxa], rb[sxb] };
			uint r = 0, g = 0, b = 0, n = 0;
			for (int i = 0; i < 4; i++) {
				if (useKey && p[i] == key)
					continue;
				r += p[i] >> 11; g += (p[i] >> 5) & 63; b += p[i] & 31; n++;
			}
			if (n < 2) { // useKey: three or four of the four are key
				d[dx] = (uint16)key;
				continue;
			}
			uint16 v = ((r / n) << 11) | ((g / n) << 5) | (b / n);
			if (useKey && v == key)
				v ^= 1;
			d[dx] = v;
		}
	}
}
'''
edit('engines/grim/gfx_tinygl.cpp', [
 ('#include "common/config-manager.h"', '#define FORBIDDEN_SYMBOL_ALLOW_ALL\n#include "common/config-manager.h"'),
 ('namespace Grim {\n', 'namespace Grim {\n' + HELPERS),
 ('	TinyGL::createContext(screenW, screenH, _pixelFormat, 256, true, ConfMan.getBool("dirtyrects"));',
  '''	s_div = _gameWidth / screenW; // scout
	s_shift = (s_div == 2) ? 1 : 0;
	s_nearest = getenv("GRIM_NEAREST") != nullptr;
	s_lean = getenv("GRIM_LEAN") != nullptr;
	uint32 dcmem = getenv("GRIM_DCMEM") ? atoi(getenv("GRIM_DCMEM")) * 1024 : 5 * 1024 * 1024;
	TinyGL::createContext(screenW, screenH, _pixelFormat, 256, true, ConfMan.getBool("dirtyrects"), dcmem);'''),
 ('	_storedDisplay->create(_gameWidth, _gameHeight, _pixelFormat);', '	_storedDisplay->create(screenW, screenH, _pixelFormat);'),
 # createBitmap
 ('''		for (int pic = 0; pic < bitmap->_numImages; pic++) {
			Graphics::Surface buffer;
			buffer.create(bitmap->_width, bitmap->_height, Graphics::PixelFormat::createFormatRGBA32());
			uint32 *buf = (uint32 *)buffer.getPixels();
			const uint16 *bufPtr = (const uint16 *)(bitmap->getImageData(pic).getPixels());
			for (int i = 0; i < (bitmap->_width * bitmap->_height); i++) {''',
  '''		for (int pic = 0; pic < bitmap->_numImages; pic++) {
			Graphics::Surface small; // scout
			const Graphics::Surface *use = &bitmap->getImageData(pic);
			if (s_div == 2) {
				scoutHalve(*use, bitmap->_x, bitmap->_y, small, 0, false, true);
				use = &small;
			}
			if (s_lean) { // 16-bit z values; the blit widens them
				imgs[pic] = tglGenBlitImage();
				tglUploadBlitImage(imgs[pic], *use, 0, false, true);
				small.free();
				continue;
			}
			Graphics::Surface buffer;
			buffer.create(use->w, use->h, Graphics::PixelFormat::createFormatRGBA32());
			uint32 *buf = (uint32 *)buffer.getPixels();
			const uint16 *bufPtr = (const uint16 *)(use->getPixels());
			for (int i = 0; i < (use->w * use->h); i++) {'''),
 ('''			bitmap->_data[pic].free();
			bitmap->_data[pic] = buffer;
			imgs[pic] = tglGenBlitImage();''', '''			small.free();
			bitmap->_data[pic].free();
			bitmap->_data[pic] = buffer;
			imgs[pic] = tglGenBlitImage();'''),
 ('''			const Graphics::Surface &imageBuffer = bitmap->getImageData(i);
			tglUploadBlitImage(imgs[i], imageBuffer, imageBuffer.format.ARGBToColor(0, 255, 0, 255), true);
		}
	}
}''', '''			const Graphics::Surface &imageBuffer = bitmap->getImageData(i);
			uint32 key = imageBuffer.format.ARGBToColor(0, 255, 0, 255);
			if (s_div == 2 && imageBuffer.format.bytesPerPixel == 2) { // scout
				Graphics::Surface small;
				scoutHalve(imageBuffer, bitmap->_x, bitmap->_y, small, key, true, false);
				tglUploadBlitImage(imgs[i], small, key, true);
				small.free();
			} else
			tglUploadBlitImage(imgs[i], imageBuffer, key, true);
		}
	}
	if (s_lean)
		for (int i = 0; i < bitmap->_numImages; ++i) // scout: the blit image holds the only copy
			bitmap->_data[i].free();
}'''),
 ('		tglBlit(b[num], x, y);\n		if (bitmap->getHasTransparency()) {', '		tglBlit(b[num], x >> s_shift, y >> s_shift);\n		if (bitmap->getHasTransparency()) {'),
 ('		tglBlitZBuffer(b[num], x, y);', '		tglBlitZBuffer(b[num], x >> s_shift, y >> s_shift);'),
 # text
 ('''		userData[j].image = tglGenBlitImage();
		tglUploadBlitImage(userData[j].image, buf, kKitmapColorkey, true);
		userData[j].x = text->getLineX(j);
		userData[j].y = text->getLineY(j);''', '''		userData[j].image = tglGenBlitImage();
		userData[j].x = text->getLineX(j);
		userData[j].y = text->getLineY(j);
		if (s_div == 2 && buf.format.bytesPerPixel == 2 && buf.w > 0 && buf.h > 0) { // scout
			Graphics::Surface small;
			scoutHalve(buf, userData[j].x, userData[j].y, small, kKitmapColorkey, true, false);
			tglUploadBlitImage(userData[j].image, small, kKitmapColorkey, true);
			small.free();
		} else
		tglUploadBlitImage(userData[j].image, buf, kKitmapColorkey, true);'''),
 ('			tglBlit(userData[i].image, userData[i].x, userData[i].y);', '			tglBlit(userData[i].image, userData[i].x >> s_shift, userData[i].y >> s_shift);'),
 ('	tglTexParameteri(TGL_TEXTURE_2D, TGL_TEXTURE_MAG_FILTER, TGL_LINEAR);\n	tglTexParameteri(TGL_TEXTURE_2D, TGL_TEXTURE_MIN_FILTER, TGL_LINEAR);',
  '	tglTexParameteri(TGL_TEXTURE_2D, TGL_TEXTURE_MAG_FILTER, s_nearest ? TGL_NEAREST : TGL_LINEAR); // scout\n	tglTexParameteri(TGL_TEXTURE_2D, TGL_TEXTURE_MIN_FILTER, s_nearest ? TGL_NEAREST : TGL_LINEAR);'),
 ('	tglUploadBlitImage(_smushImage, *frame, 0, false);', '''	if (s_div == 2 && frame->format.bytesPerPixel == 2) { // scout
		Graphics::Surface small;
		scoutHalve(*frame, 0, 0, small, 0, false, true);
		tglUploadBlitImage(_smushImage, small, 0, false);
		small.free();
		return;
	}
	tglUploadBlitImage(_smushImage, *frame, 0, false);'''),
 ('	tglBlitFast(_smushImage, offsetX, offsetY);', '	tglBlitFast(_smushImage, offsetX >> s_shift, offsetY >> s_shift);'),
])

# ---------------------------------------------------------------- engines/grim/grim.cpp
if 'GRIM_DIV' not in open(root + '/engines/grim/grim.cpp').read(): edit('engines/grim/grim.cpp', [
 ('		g_driver = createRenderer(640, 480);\n	}\n\n	if (getGameType() == GType_MONKEY4 && getGameLanguage()',
  '		int div = getenv("GRIM_DIV") ? atoi(getenv("GRIM_DIV")) : 1; // scout\n		g_driver = createRenderer(640 / div, 480 / div);\n	}\n\n	if (getGameType() == GType_MONKEY4 && getGameLanguage()'),
])
s = open(root + '/engines/grim/grim.cpp').read()
if 'FORBIDDEN_SYMBOL_ALLOW_ALL' not in s:
    open(root + '/engines/grim/grim.cpp', 'w').write('#define FORBIDDEN_SYMBOL_ALLOW_ALL\n' + s)

# ---------------------------------------------------------------- graphics/tinygl/zdirtyrect.cpp
edit('graphics/tinygl/zdirtyrect.cpp', [
 ('''				Common::Rect dirtyRegion = rect.rectangle;
				if (dirtyRegion.intersects(drawCallRegion)) {''', '''				Common::Rect dirtyRegion = rect.rectangle;
				if (scoutClip()) { // scout: rasterise only one part of the screen
					if (!dirtyRegion.intersects(*scoutClip()))
						continue;
					dirtyRegion.clip(*scoutClip());
				}
				if (dirtyRegion.intersects(drawCallRegion)) {'''),
 ('void GLContext::presentBufferDirtyRects(Common::List<Common::Rect> &dirtyAreas) {', '''static const Common::Rect *scoutClip() {
	static int state = -1;
	static Common::Rect r;
	if (state < 0) {
		const char *e = getenv("GRIM_CLIP");
		int l, t, rr, b;
		state = (e && sscanf(e, "%d,%d,%d,%d", &l, &t, &rr, &b) == 4) ? 1 : 0;
		if (state)
			r = Common::Rect(l, t, rr, b);
	}
	return state ? &r : nullptr;
}

void GLContext::presentBufferDirtyRects(Common::List<Common::Rect> &dirtyAreas) {'''),
])
p = root + '/graphics/tinygl/zdirtyrect.cpp'; s = open(p).read()
open(p, 'w').write('#define FORBIDDEN_SYMBOL_ALLOW_ALL\n#include <stdio.h>\n#include <stdlib.h>\n' + s)

# ---------------------------------------------------------------- graphics/tinygl/zblit.cpp
edit('graphics/tinygl/zblit.cpp', [
 ('''		int size = surface.w * surface.h;
		Graphics::PixelBuffer buffer(surface.format, (byte *)const_cast<void *>(surface.getPixels()));
''', '''		if (scoutLean() && applyColorKey && surface.format.bytesPerPixel == 2 && surface.format == gl_get_context()->fb->getPixelFormat()) {
			// scout: one copy in the frame buffer's format. Opaque: the surface. With key pixels: only the lines.
			const uint16 key = colorKey;
			bool any = false;
			for (int y = 0; y < surface.h && !any; y++) {
				const uint16 *p = (const uint16 *)surface.getBasePtr(0, y);
				for (int x = 0; x < surface.w; x++)
					if (p[x] == key) { any = true; break; }
			}
			_surface.free();
			_opaque = !any;
			if (!any) {
				_surface.copyFrom(surface);
				_binaryTransparent = false;
			} else {
				_binaryTransparent = true;
				_surface.init(surface.w, surface.h, surface.pitch, nullptr, surface.format);
				for (int y = 0; y < surface.h; y++) {
					const uint16 *p = (const uint16 *)surface.getBasePtr(0, y);
					int start = -1;
					for (int x = 0; x < surface.w; ++x) {
						bool t = p[x] == key;
						if (t && start >= 0) {
							_lines.push_back(Line(start, y, x - start, (byte *)const_cast<uint16 *>(p + start), surface.format));
							start = -1;
						} else if (!t && start == -1) {
							start = x;
						}
					}
					if (start >= 0)
						_lines.push_back(Line(start, y, surface.w - start, (byte *)const_cast<uint16 *>(p + start), surface.format));
				}
			}
			_version++;
			return;
		}

		int size = surface.w * surface.h;
		Graphics::PixelBuffer buffer(surface.format, (byte *)const_cast<void *>(surface.getPixels()));
'''),
 ('''		int fbWidth = c->fb->getPixelBufferWidth();

		Graphics::PixelBuffer srcBuf(_surface.format, (byte *)const_cast<void *>(_surface.getPixels())); // Blit image buffer
		Graphics::PixelBuffer dstBuf(_surface.format, (byte *)const_cast<uint *>(c->fb->getZBuffer())); // TinyGL z buffer
''', '''		int fbWidth = c->fb->getPixelBufferWidth();

		if (_surface.format.bytesPerPixel == 2) { // scout: 16-bit z values, widened through a table
			static uint32 *lut = nullptr;
			if (!lut) {
				lut = (uint32 *)gl_malloc(65536 * sizeof(uint32));
				for (uint32 v = 0; v < 65536; v++) {
					uint32 val = (v == 0xf81f) ? 0 : v;
					lut[v] = ((uint32)val) * 0x10000 / 100 / (0x10000 - val) << 14;
				}
			}
			uint *zb = const_cast<uint *>(c->fb->getZBuffer()) + dstY * fbWidth + dstX;
			for (int y = 0; y < clampHeight; y++) {
				const uint16 *s = (const uint16 *)_surface.getBasePtr(srcX, srcY + y);
				for (int x = 0; x < clampWidth; x++)
					zb[x] = lut[s[x]];
				zb += fbWidth;
			}
			return;
		}

		Graphics::PixelBuffer srcBuf(_surface.format, (byte *)const_cast<void *>(_surface.getPixels())); // Blit image buffer
		Graphics::PixelBuffer dstBuf(_surface.format, (byte *)const_cast<uint *>(c->fb->getZBuffer())); // TinyGL z buffer
'''),
 ('struct BlitImage {', '''static bool scoutLean() {
	static int v = -1;
	if (v < 0)
		v = getenv("GRIM_LEAN") ? 1 : 0;
	return v == 1;
}

struct BlitImage {'''),
])
p = root + '/graphics/tinygl/zblit.cpp'; s = open(p).read()
open(p, 'w').write('#define FORBIDDEN_SYMBOL_ALLOW_ALL\n#include <stdlib.h>\n' + s)
print('ok')

# ---------------------------------------------------------------- engines/grim/lab.cpp
# Compact member table: one sorted array of 12-byte records and one block of names for each archive,
# in place of a HashMap<Path, SharedPtr<LabEntry>>. The header stays as it is; the table hangs
# off a side map. GRIM_ONELANG=1 leaves the other five speech languages out (as a repacked card would).
shutil.copy(root + '.orig/engines/grim/lab.cpp', root + '/engines/grim/lab.cpp')
p = root + '/engines/grim/lab.cpp'; s = open(p).read()
a = s.index('void Lab::parseGrimFileTable(Common::File *file) {')
b = s.index('void Lab::parseMonkey4FileTable(Common::File *file) {')
c = s.index('bool Lab::hasFile(const Common::Path &path) const {')
d = s.index('} // end of namespace Grim')
COMPACT_A = r'''struct ScoutRec { uint32 name, offset, len; };
struct ScoutTable {
	char *names; ScoutRec *recs; uint32 count;
	int find(const char *n) const {
		int lo = 0, hi = (int)count - 1;
		while (lo <= hi) {
			int mid = (lo + hi) / 2;
			int c = strcmp(names + recs[mid].name, n);
			if (c == 0) return mid;
			if (c < 0) lo = mid + 1; else hi = mid - 1;
		}
		return -1;
	}
};
static struct { const void *lab; ScoutTable *table; } s_tables[64];
static int s_numTables;
static const char *s_sortNames;
static int scoutCmp(const void *x, const void *y) {
	return strcmp(s_sortNames + ((const ScoutRec *)x)->name, s_sortNames + ((const ScoutRec *)y)->name);
}
static ScoutTable *scoutTable(const Lab *l) {
	for (int i = 0; i < s_numTables; i++)
		if (s_tables[i].lab == l)
			return s_tables[i].table;
	return nullptr;
}

void Lab::parseGrimFileTable(Common::File *file) {
	uint32 entryCount = file->readUint32LE();
	uint32 stringTableSize = file->readUint32LE();

	char *stringTable = new char[stringTableSize];
	file->seek(16 * (entryCount + 1));
	file->read(stringTable, stringTableSize);
	file->seek(16);
	for (uint32 i = 0; i < stringTableSize; i++)
		stringTable[i] = tolower(stringTable[i]);

	bool oneLang = getenv("GRIM_ONELANG") != nullptr;
	ScoutRec *recs = (ScoutRec *)malloc(entryCount * sizeof(ScoutRec));
	uint32 n = 0, nameBytes = 0;
	for (uint32 i = 0; i < entryCount; i++) {
		uint32 fnameOffset = file->readUint32LE();
		uint32 start = file->readUint32LE();
		uint32 size = file->readUint32LE();
		file->readUint32LE();
		const char *fn = stringTable + fnameOffset;
		if (oneLang && fn[0] && fn[1] && fn[2] == '_' && (!strncmp(fn, "de", 2) || !strncmp(fn, "es", 2) || !strncmp(fn, "fr", 2) || !strncmp(fn, "it", 2) || !strncmp(fn, "pt", 2)))
			continue;
		recs[n].name = fnameOffset; recs[n].offset = start; recs[n].len = size;
		nameBytes += strlen(fn) + 1;
		n++;
	}
	ScoutTable *t = new ScoutTable;
	t->names = (char *)malloc(nameBytes);
	uint32 pos = 0;
	for (uint32 i = 0; i < n; i++) {
		uint32 l = strlen(stringTable + recs[i].name) + 1;
		memcpy(t->names + pos, stringTable + recs[i].name, l);
		recs[i].name = pos;
		pos += l;
	}
	delete[] stringTable;
	s_sortNames = t->names;
	qsort(recs, n, sizeof(ScoutRec), scoutCmp);
	t->recs = (ScoutRec *)realloc(recs, (n ? n : 1) * sizeof(ScoutRec));
	t->count = n;
	assert(s_numTables < 64);
	s_tables[s_numTables].lab = this;
	s_tables[s_numTables++].table = t;
}

'''
COMPACT_B = r'''static Common::String scoutName(const Common::Path &path) {
	Common::String n = path.toString('/');
	n.toLowercase();
	return n;
}

bool Lab::hasFile(const Common::Path &path) const {
	if (ScoutTable *t = scoutTable(this))
		return t->find(scoutName(path).c_str()) >= 0;
	return _entries.contains(path);
}

int Lab::listMembers(Common::ArchiveMemberList &list) const {
	int count = 0;
	if (ScoutTable *t = scoutTable(this)) {
		for (uint32 i = 0; i < t->count; i++) {
			Common::Path p(t->names + t->recs[i].name, Common::Path::kNoSeparator);
			list.push_back(Common::ArchiveMemberPtr(new LabEntry(p, t->recs[i].offset, t->recs[i].len, const_cast<Lab *>(this))));
			++count;
		}
		return count;
	}
	for (LabMap::const_iterator i = _entries.begin(); i != _entries.end(); ++i) {
		list.push_back(Common::ArchiveMemberList::value_type(i->_value));
		++count;
	}
	return count;
}

const Common::ArchiveMemberPtr Lab::getMember(const Common::Path &path) const {
	if (ScoutTable *t = scoutTable(this)) {
		int i = t->find(scoutName(path).c_str());
		if (i < 0)
			return Common::ArchiveMemberPtr();
		Common::Path p(t->names + t->recs[i].name, Common::Path::kNoSeparator);
		return Common::ArchiveMemberPtr(new LabEntry(p, t->recs[i].offset, t->recs[i].len, const_cast<Lab *>(this)));
	}
	if (!_entries.contains(path))
		return Common::ArchiveMemberPtr();
	return _entries[path];
}

Common::SeekableReadStream *Lab::createReadStreamForMember(const Common::Path &path) const {
	uint32 offset, len;
	if (ScoutTable *t = scoutTable(this)) {
		int i = t->find(scoutName(path).c_str());
		if (i < 0)
			return nullptr;
		offset = t->recs[i].offset; len = t->recs[i].len;
	} else {
		if (!hasFile(path))
			return nullptr;
		LabEntryPtr i = _entries[path];
		offset = i->_offset; len = i->_len;
	}

	if (!_stream) {
		Common::File *file = new Common::File();
		file->open(_labFileName);
		return new Common::SeekableSubReadStream(file, offset, offset + len, DisposeAfterUse::YES);
	} else {
		byte *data = static_cast<byte*>(malloc(sizeof(byte) * len));
		_stream->seek(offset, SEEK_SET);
		_stream->read(data, len);
		return new Common::MemoryReadStream(data, len, DisposeAfterUse::YES);
	}
}

'''
s = s[:a] + COMPACT_A + s[b:c] + COMPACT_B + s[d:]
open(p, 'w').write('#define FORBIDDEN_SYMBOL_ALLOW_ALL\n#include <stdlib.h>\n#include <string.h>\n#include <ctype.h>\n' + s)
print('lab ok')
