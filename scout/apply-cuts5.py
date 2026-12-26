#!/usr/bin/env python3
"""apply-cuts5.py <patched dir>: an extra cut after step 2, the subtitle table (GRIM_SUBTAB=1).
The remaster's grim.<language>.tab has 9,632 lines "key<TAB>text". The engine keeps them in a
string map (1.7 MB in the 32-bit build). With the switch only an index stays in memory: 16 bytes
a line (hash of the key, where the key and the text are in the file), sorted by hash. A lookup
reads the one text from the file, which stays open."""
import sys, os, shutil
P = sys.argv[1]
S = os.environ.get('S', os.path.expanduser('~/Projects/tanmatsu-scummvm/components/scummvm/scummvm'))
orig = P + '.orig/engines/grim/localize.cpp'
if not os.path.exists(orig):
    shutil.copy(S + '/engines/grim/localize.cpp', orig)
s = open(orig).read()
def sub(old, new):
    global s
    if old not in s: sys.exit('apply-cuts5: text not found: ' + old[:60])
    s = s.replace(old, new, 1)

sub('''Localizer *g_localizer = nullptr;
''', '''Localizer *g_localizer = nullptr;

// scout: the subtitle table as an index into the file
struct ScoutSub { uint32 hash, keyOff, valOff; uint16 valLen; uint8 keyLen, pad; };
static ScoutSub *s_sub;
static uint32 s_subCount;
static Common::SeekableReadStream *s_subFile;
static uint32 scoutHash(const char *p, uint32 n) {
	uint32 h = 2166136261u;
	for (uint32 i = 0; i < n; i++)
		h = (h ^ (byte)p[i]) * 16777619u;
	return h;
}
static int scoutSubCmp(const void *a, const void *b) {
	const ScoutSub *x = (const ScoutSub *)a, *y = (const ScoutSub *)b;
	if (x->hash != y->hash)
		return x->hash < y->hash ? -1 : 1;
	return x->keyOff < y->keyOff ? -1 : (x->keyOff > y->keyOff ? 1 : 0);
}
static bool scoutDelim(char c) { return c == '\\t' || c == '\\n'; }
// The same walk as parseRemasteredData(): tokens between tabs and line ends, a key is trimmed,
// an empty key or one that starts with '#' is skipped, the next token is the text.
static void scoutBuildSubs(const char *data) {
	uint32 len = strlen(data), cap = 0, pos = 0;
	// a new Localizer is made when the language is set: start again
	free(s_sub);
	s_sub = nullptr;
	s_subCount = 0;
	delete s_subFile;
	s_subFile = nullptr;
	bool haveKey = false;
	ScoutSub cur;
	memset(&cur, 0, sizeof(cur));
	while (true) {
		while (pos < len && scoutDelim(data[pos]))
			pos++;
		if (pos >= len)
			break;
		uint32 a = pos;
		while (pos < len && !scoutDelim(data[pos]))
			pos++;
		uint32 b = pos;
		if (!haveKey) {
			while (a < b && Common::isSpace(data[a]))
				a++;
			while (b > a && Common::isSpace(data[b - 1]))
				b--;
			if (b == a || data[a] == '#')
				continue;
			if (b - a > 255)
				error("scout: subtitle key too long");
			cur.hash = scoutHash(data + a, b - a);
			cur.keyOff = a;
			cur.keyLen = b - a;
			haveKey = true;
		} else {
			if (b - a > 65535)
				error("scout: subtitle text too long");
			cur.valOff = a;
			cur.valLen = b - a;
			if (s_subCount == cap) {
				cap = cap ? cap * 2 : 4096;
				s_sub = (ScoutSub *)realloc(s_sub, cap * sizeof(ScoutSub));
			}
			s_sub[s_subCount++] = cur;
			haveKey = false;
		}
	}
	s_sub = (ScoutSub *)realloc(s_sub, s_subCount * sizeof(ScoutSub));
	qsort(s_sub, s_subCount, sizeof(ScoutSub), scoutSubCmp);
}
''')
sub('''	if (g_grim->isRemastered()) {
		parseRemasteredData(Common::String(data));
		delete[] data;
		return;
	}''', '''	if (g_grim->isRemastered()) {
		if (getenv("GRIM_SUBTAB")) {
			scoutBuildSubs(data);
			s_subFile = g_resourceloader->openNewStreamFile(filename);
			if (getenv("GRIM_SUBCHECK")) {
				// both forms, and every entry of the map looked up through the index
				s_subCheck = true;
				parseRemasteredData(Common::String(data));
				uint32 bad = 0, n = 0;
				for (Common::StringMap::iterator it = _entries.begin(); it != _entries.end(); it++, n++) {
					Common::String r;
					if (!scoutLookup(it->_key.c_str(), it->_key.size(), r) || r != it->_value)
						bad++;
				}
				warning("subcheck: %u map entries, %u index lines, %u differ", n, s_subCount, bad);
			}
			delete[] data;
			return;
		}
		parseRemasteredData(Common::String(data));
		delete[] data;
		return;
	}''')
sub('''	Common::String key(str + 1, slash2 - str - 1);
''', '''	if (s_sub && !s_subCheck) {
		Common::String r;
		if (scoutLookup(str + 1, slash2 - str - 1, r))
			return r;
		return slash2 + 1;
	}
	Common::String key(str + 1, slash2 - str - 1);
''')
sub('''// The same walk as parseRemasteredData()''', '''static bool s_subCheck;
// the last line with this key wins, as in the map
static bool scoutLookup(const char *k, uint32 n, Common::String &out) {
	uint32 h = scoutHash(k, n);
	int lo = 0, hi = (int)s_subCount - 1, found = -1;
	while (lo <= hi) {
		int mid = (lo + hi) / 2;
		if (s_sub[mid].hash < h)
			lo = mid + 1;
		else
			hi = mid - 1;
	}
	char key[256];
	for (uint32 i = lo; i < s_subCount && s_sub[i].hash == h; i++) {
		if (s_sub[i].keyLen != n)
			continue;
		s_subFile->seek(s_sub[i].keyOff);
		s_subFile->read(key, n);
		if (!memcmp(key, k, n))
			found = i;
	}
	if (found < 0)
		return false;
	char *buf = new char[s_sub[found].valLen + 1];
	s_subFile->seek(s_sub[found].valOff);
	s_subFile->read(buf, s_sub[found].valLen);
	out = Common::String(buf, s_sub[found].valLen);
	delete[] buf;
	return true;
}
// The same walk as parseRemasteredData()''')
if 'FORBIDDEN_SYMBOL_ALLOW_ALL' not in s:
    i = s.index('#include')
    s = s[:i] + '#define FORBIDDEN_SYMBOL_ALLOW_ALL\n' + s[i:]
open(P + '/engines/grim/localize.cpp', 'w').write(s)
print('cuts5 ok')
