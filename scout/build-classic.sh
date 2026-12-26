#!/bin/sh
# Build scummvm-classic: the hooked binary with scout/classic-path.patch applied to
# copies of three engine files (build-host/patched/), linked in front of libgrim.a.
# cc.cmd: the compile line of engines/grim/grim.o from `make -n VERBOSE_BUILD=1`.
S=${S:-$HOME/Projects/tanmatsu-scummvm/components/scummvm/scummvm}
set -e
objs=""
for f in engines/grim/grim engines/grim/resource engines/grim/remastered/overlay engines/grim/gfx_tinygl graphics/tinygl/zdirtyrect graphics/tinygl/zblit engines/grim/lab engines/grim/bitmap engines/grim/keyframe engines/grim/movie/movie graphics/tinygl/texelbuffer graphics/tinygl/vertex engines/grim/localize engines/grim/savegame graphics/tinygl/init graphics/tinygl/zmath engines/grim/imuse/imuse_sndmgr engines/grim/movie/codecs/smush_decoder engines/grim/movie/smush $EXTRA_FILES; do
  mkdir -p patched/obj/$(dirname $f)
  cmd=$(sed -e "s| -o engines/grim/grim.o| -o patched/obj/$f.o|" -e "s|$S/engines/grim/grim.cpp|patched/$f.cpp|" -e 's|-MMD -MF "[^"]*" -MQ "[^"]*" -MP||' cc.cmd)
  sh -c "$cmd -I$S/$(dirname $f)"
  objs="$objs patched/obj/$f.o"
done
sh -c "$(sed "s| -o scummvm\$| -o scummvm-classic hook.o -Wl,--wrap=SDL_PollEvent,--wrap=SDL_GetTicks,--wrap=SDL_Delay,--wrap=SDL_OpenAudio,--wrap=SDL_PauseAudio,--wrap=SDL_AddTimer,--wrap=SDL_RemoveTimer,--wrap=srand,--wrap=rand|; s|engines/grim/libgrim.a|$objs engines/grim/libgrim.a|" link.cmd)"
