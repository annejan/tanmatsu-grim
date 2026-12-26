#!/bin/sh
# Host build of ScummVM v2026.4.0 with only grim + monkey4, TinyGL, no OpenGL at all.
# Out of tree: the port's submodule is read, never written.
S=${S:-$HOME/Projects/tanmatsu-scummvm/components/scummvm/scummvm}
exec "$S/configure" --backend=sdl --enable-release --opengl-mode=none \
 --disable-all-engines --enable-engine=grim,monkey4 --disable-detection-full \
 --disable-mt32emu --disable-fluidsynth --disable-fluidlite --disable-sonivox \
 --disable-translation --disable-cloud --disable-libcurl --disable-sdlnet --disable-enet \
 --disable-tts --disable-discord --disable-libunity --disable-gtk --disable-eventrecorder \
 --disable-taskbar --disable-system-dialogs --disable-scalers --disable-mad --disable-vorbis \
 --disable-ogg --disable-flac --disable-tremor --disable-theoradec --disable-mpeg2 --disable-jpeg \
 --disable-png --disable-gif --disable-faad --disable-vpx --disable-readline --disable-timidity \
 --disable-alsa --disable-seq-midi --disable-sndio --disable-fribidi --disable-nasm "$@"
