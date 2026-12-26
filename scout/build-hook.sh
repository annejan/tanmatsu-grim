#!/bin/sh
# Compile scout/hook.cpp to hook.o. Run in build-host/ (CXX="g++ -m32 ..." in build-host32/). build-classic.sh links it.
S=${S:-$HOME/Projects/tanmatsu-scummvm/components/scummvm/scummvm}
set -e
${CXX:-g++} -c -O2 -g -std=c++11 -DHAVE_CONFIG_H -I. -I$S -I$S/engines $(sdl2-config --cflags) ../scout/hook.cpp -o hook.o
