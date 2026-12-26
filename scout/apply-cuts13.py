#!/usr/bin/env python3
"""Round 7: full-screen cutscenes. The classic path has no film (the remaster keeps them as 1080p
Theora). SmushPlayer falls back to films/<name>.avi, read by the FilmDecoder of scout/film.inc.cpp
(Motion JPEG, decoded by grim_port_jpeg()); a film at the render's size is not halved again.
usage: apply-cuts13.py <patched dir> <upstream dir>   (movie/smush.cpp is a new patched file:
copy it from upstream to <patched dir> and <patched dir>.orig first when it is not there)"""
import os, shutil, sys
pd, up = sys.argv[1], sys.argv[2]
rel = "/engines/grim/movie/smush.cpp"
for d in (pd, pd + ".orig"):
    if not os.path.exists(d + rel):
        shutil.copy(up + rel, d + rel)
s = open(pd + rel).read()
assert "scout: films" not in s
inc = open(os.path.dirname(os.path.abspath(__file__)) + "/film.inc.cpp").read()
old = '#include "video/theora_decoder.h"\n'
assert s.count(old) == 1
s = s.replace(old, old + "\n" + inc)
old = "\t_theoraDecoder = nullptr;\n#endif\n"
assert s.count(old) == 1
s = s.replace(old, old + "\tif (!_theoraDecoder)\n\t\t_theoraDecoder = new FilmDecoder(); // scout\n")
old = "#else\n\t\tsuccess = false;\n#endif\n"
assert s.count(old) == 1
s = s.replace(old, """#else
		// scout: the film that tools/films.sh made of the remaster's own
		Common::String baseName(filename);
		baseName.erase(baseName.size() - 4);
		baseName.toLowercase();
		Common::SeekableReadStream *film = SearchMan.createReadStreamForMember(
			Common::Path("films").appendComponent(baseName + ".avi"));
		success = film && _theoraDecoder->loadStream(film);
		if (success) {
			_videoDecoder = _theoraDecoder;
			_currentVideoIsTheora = true;
		} else {
			warning("No film films/%s.avi (README: tools/films.sh makes the films)", baseName.c_str());
		}
#endif
""")
# The base class closes and deletes _videoDecoder, which is one of the two: upstream deleted the
# film decoder here as well, so leaving the game during a film used freed memory.
old = "SmushPlayer::~SmushPlayer() {\n\tdelete _theoraDecoder;\n}\n"
assert s.count(old) == 1
s = s.replace(old, "SmushPlayer::~SmushPlayer() {\n\tif (_videoDecoder == _theoraDecoder) // scout\n\t\tdelete _smushDecoder;\n\telse\n\t\tdelete _theoraDecoder;\n}\n")
open(pd + rel, "w").write(s)

p = pd + "/engines/grim/gfx_tinygl.cpp"
s = open(p).read()
old = "\tif (s_div == 2 && frame->format.bytesPerPixel == 2) { // scout\n\t\tGraphics::Surface small;\n\t\tscoutHalve(*frame, 0, 0, small, 0, false, true);"
assert s.count(old) == 1
s = s.replace(old, old.replace("bytesPerPixel == 2)", "bytesPerPixel == 2 && !g_scoutFilmSmall)"))
old = "void GfxTinyGL::prepareMovieFrame("
assert s.count(old) == 1
s = s.replace(old, "extern bool g_scoutFilmSmall; // movie/smush.cpp: a film at the render's size\n\n" + old)
open(p, "w").write(s)
