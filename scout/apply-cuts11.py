#!/usr/bin/env python3
"""Round 6: speech and sound effects of the Remastered edition. Its WAV files carry a LIST chunk
(26 bytes, "Lavf") between "fmt " and "data"; the engine reads the data length at a fixed place,
finds 26, and every effect and spoken line ends after 26 bytes. Walk the chunks instead.
usage: apply-cuts11.py <patched dir>   (imuse/imuse_sndmgr.cpp is a new patched file)"""
import sys
p = sys.argv[1] + "/engines/grim/imuse/imuse_sndmgr.cpp"
s = open(p).read()
old = """		data->seek(5, SEEK_CUR);
		sound->region[0].length = data->readUint32LE();
		headerSize = 44;
"""
new = """		data->seek(1, SEEK_CUR);
		// scout: the chunks after "fmt " up to "data" (the remaster has a LIST chunk here)
		headerSize = 44;
		for (;;) {
			uint32 chunk = data->readUint32BE();
			uint32 size = data->readUint32LE();
			if (chunk == MKTAG('d','a','t','a') || data->eos() || data->err()) {
				sound->region[0].length = size;
				break;
			}
			data->seek(size + (size & 1), SEEK_CUR);
		}
"""
assert s.count(old) == 1
open(p, "w").write(s.replace(old, new))
