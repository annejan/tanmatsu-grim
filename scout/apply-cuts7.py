#!/usr/bin/env python3
"""Round 4: a log of every file the engine opens from a LAB, or finds there when it asks
whether the file exists (GRIM_OPENLOG=<file>), for tools/testpack.py.
usage: apply-cuts7.py <patched dir>   (after apply-cuts6.py)"""
import sys
p = sys.argv[1] + "/engines/grim/lab.cpp"
s = open(p).read()
assert "GRIM_OPENLOG" not in s

def rep(old, new):
    global s
    assert s.count(old) == 1, old
    s = s.replace(old, new)

rep("""bool Lab::hasFile(const Common::Path &path) const {
	if (ScoutTable *t = scoutTable(this))
		return t->find(scoutName(path).c_str()) >= 0;
""", """// scout: which files are used, for the test pack
static void scoutOpenLog(const Common::Path &lab, const Common::Path &path, uint32 offset, uint32 len) {
	static FILE *log = nullptr;
	static int on = -1;
	if (on < 0) {
		const char *e = getenv("GRIM_OPENLOG");
		on = e ? 1 : 0;
		if (e)
			log = fopen(e, "w");
	}
	if (log) {
		fprintf(log, "%s\\t%s\\t%u\\t%u\\n", lab.toString().c_str(), path.toString().c_str(), (unsigned)offset, (unsigned)len);
		fflush(log);
	}
}

bool Lab::hasFile(const Common::Path &path) const {
	if (ScoutTable *t = scoutTable(this)) {
		bool found = t->find(scoutName(path).c_str()) >= 0;
		if (found)
			scoutOpenLog(_labFileName, path, 0, 0);
		return found;
	}
""")
old = """	if (!_stream) {
		Common::File *file = new Common::File();
		file->open(_labFileName);
		return new Common::SeekableSubReadStream(file, offset, offset + len, DisposeAfterUse::YES);"""
rep(old, "	scoutOpenLog(_labFileName, path, offset, len);\n" + old)
open(p, "w").write(s)
