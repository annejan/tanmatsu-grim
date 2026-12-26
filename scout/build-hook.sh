#!/bin/sh
# Compile scout/hook.cpp and link it into a second binary, scummvm-hook. Run in build-host/.
S=${S:-$HOME/Projects/tanmatsu-scummvm/components/scummvm/scummvm}
set -e
${CXX:-g++} -c -O2 -g -std=c++11 -DHAVE_CONFIG_H -I. -I$S -I$S/engines $(sdl2-config --cflags) ../scout/hook.cpp -o hook.o
# link.cmd: the link line of `make -n VERBOSE_BUILD=1 scummvm`
sh -c "$(sed 's/ -o scummvm$/ -o scummvm-hook hook.o -Wl,--wrap=SDL_PollEvent,--wrap=SDL_GetTicks,--wrap=SDL_Delay,--wrap=SDL_OpenAudio,--wrap=SDL_PauseAudio,--wrap=SDL_AddTimer,--wrap=SDL_RemoveTimer/' link.cmd)"
