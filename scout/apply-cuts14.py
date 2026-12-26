#!/usr/bin/env python3
"""Round 7: one line of text from the port over the picture (the question before leaving, "Saved"),
drawn with the renderer's built-in font just before the flip. The port sets g_scoutNotice.
usage: apply-cuts14.py <patched dir>"""
import sys
p = sys.argv[1] + "/engines/grim/grim.cpp"
s = open(p).read()
assert "g_scoutNotice" not in s
old = "\tif (_showFps && _mode != DrawMode)\n\t\tg_driver->drawEmergString(550, 25, _fps, Color(255, 255, 255));\n\n\tif (_flipEnable)\n"
assert s.count(old) == 1
s = s.replace(old, "\tif (g_scoutNotice && _mode != DrawMode) // scout: in render pixels, 10 a letter\n\t\tg_driver->drawEmergString(4, 4, g_scoutNotice, Color(255, 255, 0));\n\n" + old)
old = "void GrimEngine::doFlip() {"
assert s.count(old) == 1
s = s.replace(old, "const char *g_scoutNotice = nullptr; // scout: set by the port (port/grim_test.cpp)\n\n" + old)
open(p, "w").write(s)
