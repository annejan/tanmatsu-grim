#!/bin/sh
# Build scummvm-float in build-host/: like scummvm-classic, but every file of the grim engine,
# TinyGL and math/ compiled again with the flags the badge plugin gets for single precision
# ($FLOATFLAGS and the port's grim_fastmath.h), to see on the PC what they change in the game.
S=${S:-$HOME/Projects/tanmatsu-scummvm/components/scummvm/scummvm}
P=$(dirname $0)/../components/scummvm/port
FLOATFLAGS=${FLOATFLAGS:--fsingle-precision-constant -fno-math-errno -DFORBIDDEN_SYMBOL_ALLOW_ALL -include $P/grim_fastmath.h}
set -e
objs=""
for o in $(find engines/grim graphics/tinygl math -name '*.o' | grep -v '/detection.o$' | sort); do
  f=${o%.o}
  if [ -f patched/$f.cpp ]; then src=patched/$f.cpp; else src=$S/$f.cpp; fi
  [ -f $src ] || continue
  mkdir -p float/obj/$(dirname $f)
  if [ ! -f float/obj/$f.o ] || [ $src -nt float/obj/$f.o ] || [ $P/grim_fastmath.h -nt float/obj/$f.o ]; then
    cmd=$(sed -e "s| -o engines/grim/grim.o| -o float/obj/$f.o|" -e "s|$S/engines/grim/grim.cpp|$src|" -e 's|-MMD -MF "[^"]*" -MQ "[^"]*" -MP||' cc.cmd)
    # A file that does not compile with float constants (a template that gets a double variable
    # and a constant) is compiled without that flag, and named in float/double-files.txt.
    sh -c "$cmd -w $FLOATFLAGS -I$S/$(dirname $f)" 2>/dev/null || {
      echo $f.cpp >> float/double-files.txt
      sh -c "$cmd -w $(echo $FLOATFLAGS | sed 's/-fsingle-precision-constant//') -I$S/$(dirname $f)"
    }
  fi
  objs="$objs float/obj/$f.o"
done
sh -c "$(sed "s| -o scummvm\$| -o scummvm-float hook.o -Wl,--wrap=SDL_PollEvent,--wrap=SDL_GetTicks,--wrap=SDL_Delay,--wrap=SDL_OpenAudio,--wrap=SDL_PauseAudio,--wrap=SDL_AddTimer,--wrap=SDL_RemoveTimer,--wrap=srand,--wrap=rand|; s|engines/grim/libgrim.a|$objs engines/grim/libgrim.a|" link.cmd)"
