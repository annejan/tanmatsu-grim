#!/usr/bin/env python3
"""Round 8: a member of up to 256 KB is read whole through one file handle that stays open for
the archive used last, and handed out as a memory stream (GRIM_LABMEM). Before, every member
opened the archive again: 19 ms for each fopen() on the badge's card, and a costume's 25
keyframe files gave a turn of 2 s at the docks; the field-by-field reads of a keyframe went
through three stream layers to stdio.
usage: apply-cuts15.py <patched dir>"""
import sys
p = sys.argv[1] + "/engines/grim/lab.cpp"
s = open(p).read()
assert "GRIM_LABMEM" not in s
old = "\tscoutOpenLog(_labFileName, path, offset, len);\n\tif (!_stream) {\n"
assert s.count(old) == 1
s = s.replace(old, """\tscoutOpenLog(_labFileName, path, offset, len);
	if (!_stream && len <= 256 * 1024 && scoutLabMem()) {
		// scout: one handle for the archive used last; other threads open members too
		static Common::Mutex lock;
		static Common::File *shared = nullptr;
		static const Lab *sharedOf = nullptr;
		Common::StackLock guard(lock);
		if (sharedOf != this || !shared) {
			delete shared;
			shared = new Common::File();
			sharedOf = this;
			if (!shared->open(_labFileName)) {
				delete shared;
				shared = nullptr;
				return nullptr;
			}
		}
		byte *data = static_cast<byte *>(malloc(len ? len : 1));
		shared->seek(offset, SEEK_SET);
		if (!data || shared->read(data, len) != len) {
			free(data);
			delete shared;
			shared = nullptr;
			return nullptr;
		}
		return new Common::MemoryReadStream(data, len, DisposeAfterUse::YES);
	}
	if (!_stream) {
""")
old = "Common::SeekableReadStream *Lab::createReadStreamForMember(const Common::Path &path) const {"
assert s.count(old) == 1
s = s.replace(old, """static bool scoutLabMem() {
	static int on = -1;
	if (on < 0)
		on = getenv("GRIM_LABMEM") ? 1 : 0;
	return on == 1;
}

""" + old)
if '#include "common/mutex.h"' not in s:
    s = s.replace('#include "common/file.h"', '#include "common/file.h"\n#include "common/mutex.h"', 1)
open(p, "w").write(s)
