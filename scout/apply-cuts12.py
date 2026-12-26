#!/usr/bin/env python3
"""Round 6: an in-scene movie without sound (lxws.snm, the elevator in set lx) has no Wave chunk
in its header; the decoder then makes an audio track at 0 Hz and the mixer's rate converter
asserts. Give such a movie an empty track at 22050 Hz.
usage: apply-cuts12.py <patched dir>   (movie/codecs/smush_decoder.cpp is a new patched file)"""
import sys
p = sys.argv[1] + "/engines/grim/movie/codecs/smush_decoder.cpp"
s = open(p).read()
old = "\t_audioTrack = new SmushAudioTrack(getSoundType(), true, freq, channels);\n\taddTrack(_audioTrack);\n\treturn true;\n"
assert s.count(old) == 1
open(p, "w").write(s.replace(old, "\tif (freq == 0) { // scout: a silent movie\n\t\tfreq = 22050;\n\t\tchannels = 1;\n\t}\n" + old))
