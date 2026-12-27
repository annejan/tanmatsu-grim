#!/bin/sh
# Compile scout/hook.cpp to hook.o, and the port's menu (port/grim_menu.cpp) to menu.o. Run in build-host/ (CXX="g++ -m32 ..." in build-host32/). build-classic.sh links it.
S=${S:-$HOME/Projects/tanmatsu-scummvm/components/scummvm/scummvm}
set -e
${CXX:-g++} -c -O2 -g -std=c++11 -DHAVE_CONFIG_H -I. -I$S -I$S/engines $(sdl2-config --cflags) ../scout/hook.cpp -o hook.o
${CXX:-g++} -c -O2 -g -std=c++11 -DHAVE_CONFIG_H -DFORBIDDEN_SYMBOL_ALLOW_ALL -I. -I$S -I$S/engines -I../components/scummvm/port ../components/scummvm/port/grim_menu.cpp -o menu.o
