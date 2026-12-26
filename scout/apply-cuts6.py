#!/usr/bin/env python3
"""apply-cuts6.py <patched dir>: save games written and read in pieces (GRIM_SAVESTREAM=1).
The engine builds each section of a save game whole in memory (the Lua section is several MB)
and the file is compressed. With the switch the file is not compressed, a section goes to the
file through a 64 KB buffer and its size is filled in afterwards; a restore reads through the
same 64 KB window. The file layout is the same (tag, size, data), so both forms read both.
Also: the lean-bitmap switch keeps the pixels of the screenshot bitmap, which the save reads."""
import sys, os, re, shutil
P = sys.argv[1]
S = os.environ.get('S', os.path.expanduser('~/Projects/tanmatsu-scummvm/components/scummvm/scummvm'))
orig = P + '.orig/engines/grim/savegame.cpp'
if not os.path.exists(orig):
    shutil.copy(S + '/engines/grim/savegame.cpp', orig)
s = open(orig).read()
def sub(old, new, count=1):
    global s
    if old not in s: sys.exit('apply-cuts6: text not found: ' + old[:60])
    s = s.replace(old, new, count)

sub('uint SaveGame::SAVEGAME_MAJOR_VERSION', '''// scout: sections in pieces
static int s_stream = -1;
static const uint32 kScoutWindow = 65536;
static uint32 s_flushed;   // saving: bytes of this section already in the file
static int64 s_sizePos;    // saving: where the size of this section goes
static uint32 s_winLen;    // loading: valid bytes in the buffer
static uint32 s_left;      // loading: bytes of this section not yet read from the file
static int64 s_secEnd;     // loading: where this section ends in the file
static bool scoutStream() {
	if (s_stream < 0)
		s_stream = getenv("GRIM_SAVESTREAM") ? 1 : 0;
	return s_stream == 1;
}
static void scoutFill(Common::InSaveFile *f, byte *&buf, uint32 &alloc, uint32 &ptr, uint32 n) {
	uint32 rem = s_winLen - ptr;
	memmove(buf, buf + ptr, rem);
	ptr = 0;
	if (n > alloc) {
		alloc = n;
		buf = (byte *)realloc(buf, alloc);
	}
	uint32 want = MIN(alloc - rem, s_left);
	f->read(buf + rem, want);
	s_left -= want;
	s_winLen = rem + want;
}
#define SCOUT_NEED(n) do { if (scoutStream() && _sectionPtr + (uint32)(n) > s_winLen) scoutFill(_inSaveFile, _sectionBuffer, _sectionAlloc, _sectionPtr, (n)); } while (0)

uint SaveGame::SAVEGAME_MAJOR_VERSION''')
sub('g_system->getSavefileManager()->openForSaving(filename);', 'g_system->getSavefileManager()->openForSaving(filename, !scoutStream());')
# loading: do not read the whole section
sub('''		if (!_sectionBuffer || _sectionAlloc < _sectionSize) {
			_sectionAlloc = _sectionSize;''', '''		if (scoutStream()) {
			s_secEnd = _inSaveFile->pos();
			_inSaveFile->seek(-(int32)_sectionSize, SEEK_CUR);
			if (!_sectionBuffer) {
				_sectionAlloc = kScoutWindow;
				_sectionBuffer = (byte *)malloc(_sectionAlloc);
			}
			s_winLen = 0;
			s_left = _sectionSize;
			_sectionPtr = 0;
			return _sectionSize;
		}
		if (!_sectionBuffer || _sectionAlloc < _sectionSize) {
			_sectionAlloc = _sectionSize;''')
# saving: tag and a place for the size first
sub('''		if (!_sectionBuffer) {
			_sectionAlloc = _allocAmmount;
			_sectionBuffer = (byte *)malloc(_sectionAlloc);
		}''', '''		if (scoutStream()) {
			_outSaveFile->writeUint32BE(_currentSection);
			s_sizePos = _outSaveFile->pos();
			_outSaveFile->writeUint32BE(0);
			s_flushed = 0;
			if (!_sectionBuffer) {
				_sectionAlloc = kScoutWindow;
				_sectionBuffer = (byte *)malloc(_sectionAlloc);
			}
		} else
		if (!_sectionBuffer) {
			_sectionAlloc = _allocAmmount;
			_sectionBuffer = (byte *)malloc(_sectionAlloc);
		}''')
sub('''	if (_saving) {
		_outSaveFile->writeUint32BE(_currentSection);
		_outSaveFile->writeUint32BE(_sectionSize);
		_outSaveFile->write(_sectionBuffer, _sectionSize);
	}''', '''	if (_saving && scoutStream()) {
		_outSaveFile->write(_sectionBuffer, _sectionSize);
		s_flushed += _sectionSize;
		int64 end = _outSaveFile->pos();
		_outSaveFile->seek(s_sizePos, SEEK_SET);
		_outSaveFile->writeUint32BE(s_flushed);
		_outSaveFile->seek(end, SEEK_SET);
	} else if (_saving) {
		_outSaveFile->writeUint32BE(_currentSection);
		_outSaveFile->writeUint32BE(_sectionSize);
		_outSaveFile->write(_sectionBuffer, _sectionSize);
	} else if (scoutStream()) {
		_inSaveFile->seek(s_secEnd, SEEK_SET);
	}''')
sub('''void SaveGame::checkAlloc(int size) {
''', '''void SaveGame::checkAlloc(int size) {
	if (scoutStream() && _sectionSize + size > _sectionAlloc) {
		// the buffer goes to the file; one write larger than the buffer makes it grow
		_outSaveFile->write(_sectionBuffer, _sectionSize);
		s_flushed += _sectionSize;
		_sectionSize = 0;
	}
''')
# every reader asks for its bytes first
sub('	memcpy(data, &_sectionBuffer[_sectionPtr], size);', '	SCOUT_NEED(size);\n	memcpy(data, &_sectionBuffer[_sectionPtr], size);')
sub('	uint32 data = READ_LE_UINT64(&_sectionBuffer[_sectionPtr]);', '	SCOUT_NEED(8);\n	uint32 data = READ_LE_UINT64(&_sectionBuffer[_sectionPtr]);')
sub('	uint32 data = READ_LE_UINT32(&_sectionBuffer[_sectionPtr]);', '	SCOUT_NEED(4);\n	uint32 data = READ_LE_UINT32(&_sectionBuffer[_sectionPtr]);')
sub('	uint16 data = READ_LE_UINT16(&_sectionBuffer[_sectionPtr]);', '	SCOUT_NEED(2);\n	uint16 data = READ_LE_UINT16(&_sectionBuffer[_sectionPtr]);')
sub('	int32 data = (int32)READ_LE_UINT32(&_sectionBuffer[_sectionPtr]);', '	SCOUT_NEED(4);\n	int32 data = (int32)READ_LE_UINT32(&_sectionBuffer[_sectionPtr]);')
sub('	byte data = _sectionBuffer[_sectionPtr];', '	SCOUT_NEED(1);\n	byte data = _sectionBuffer[_sectionPtr];')
sub('	Common::String s((const char *)&_sectionBuffer[_sectionPtr], len);', '	SCOUT_NEED(len);\n	Common::String s((const char *)&_sectionBuffer[_sectionPtr], len);')
if 'FORBIDDEN_SYMBOL_ALLOW_ALL' not in s:
    i = s.index('#include')
    s = s[:i] + '#define FORBIDDEN_SYMBOL_ALLOW_ALL\n' + s[i:]
open(P + '/engines/grim/savegame.cpp', 'w').write(s)

# the screenshot bitmap keeps its pixels in lean mode
p = P + '/engines/grim/gfx_tinygl.cpp'
g = open(p).read()
if 'scoutKeepPixels' not in g:
    a = '''			if (s_lean)
				bitmap->_data[i].free();'''
    b = '''	if (s_lean)
		for (int i = 0; i < bitmap->_numImages; ++i) // scout: the blit image holds the only copy'''
    if a not in g or b not in g: sys.exit('apply-cuts6: lean free not found')
    g = g.replace(a, '''			if (s_lean && !scoutKeepPixels(bitmap))
				bitmap->_data[i].free();''')
    g = g.replace(b, '''	if (s_lean && !scoutKeepPixels(bitmap))
		for (int i = 0; i < bitmap->_numImages; ++i) // scout: the blit image holds the only copy''')
    k = g.index('void GfxTinyGL::createBitmap(BitmapData *bitmap)')
    g = g[:k] + '// scout: the save game reads the pixels of its screenshot back\nstatic bool scoutKeepPixels(BitmapData *b) { return b->_fname == "screenshot"; }\n\n' + g[k:]
    open(p, 'w').write(g)
print('cuts6 ok')
