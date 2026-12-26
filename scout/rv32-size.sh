#!/bin/sh
# RV32 code size of the grim engine as a plugin of tanmatsu-scummvm, without touching the port.
# 1. ScummVM's configure twice, out of tree, with the port's own flags (components/scummvm/CMakeLists.txt):
#    "base" = the port's 22 engines, "grim" = the same plus grim, monkey4 and TinyGL.
# 2. The port's print.mk gives the object lists; the difference is what grim adds to the app.
# 3. Those objects and the plugin's are compiled with the port's compiler and flags
#    (app: -Os, plugin: -O2), and summed with riscv32-esp-elf-size.
# usage: rv32-size.sh <work dir>     (one core: run under taskset)
set -e
W=$(realpath $1); mkdir -p $W
P=$HOME/Projects/tanmatsu-scummvm/components/scummvm
S=$P/scummvm
T=$(ls -d $HOME/.espressif/tools/riscv32-esp-elf/esp-15*/riscv32-esp-elf/bin | tail -1)
export PATH=$T:$PATH
BASE_ENGINES=sky,scumm,scumm-7-8,he,agi,sci,agos,cge,cge2,draci,drascula,dreamweb,got,griffon,hugo,lure,made,parallaction,queen,teenagent,tinsel,zvision
COMMON="--host=riscv32-esp-elf --backend=null --enable-release --disable-debug --disable-all-engines --disable-detection-full
 --disable-mt32emu --disable-seq-midi --disable-timidity --disable-lua --disable-scalers --disable-hq-scalers --disable-edge-scalers
 --disable-aspect --disable-translation --disable-taskbar --disable-cloud --disable-system-dialogs --disable-eventrecorder --disable-tts
 --disable-alsa --disable-ogg --disable-vorbis --disable-tremor --disable-mad --disable-fribidi --disable-flac --disable-zlib
 --disable-opengl-game --disable-opengl-game-classic --disable-opengl-game-shaders --disable-jpeg --disable-png --disable-gif
 --disable-theoradec --disable-vpx --disable-faad --disable-fluidsynth --disable-fluidlite --disable-sonivox --disable-readline
 --disable-libunity --disable-gtk --disable-sndio --disable-sdlnet --disable-libcurl --disable-enet --disable-discord --disable-nuked-opl
 --disable-freetype2"
conf() { # name, extra flags
  mkdir -p $W/$1; cd $W/$1
  [ -f config.h ] || PKG_CONFIG_LIBDIR=$W/none PKG_CONFIG_PATH= CXXFLAGS="-march=rv32imafc_zicsr_zifencei -mabi=ilp32f" \
     sh $S/configure $COMMON $2 > configure.log 2>&1
  grep -q "^POSIX = 1" config.mk || echo "POSIX = 1" >> config.mk
  sed -i -E 's/(ENABLE_[A-Z0-9_]+) = STATIC_PLUGIN/\1 = DYNAMIC_PLUGIN/' config.mk
  sed -i 's/^#undef DYNAMIC_MODULES/#define DYNAMIC_MODULES\n#define UNCACHED_PLUGINS\n#define PLUGIN_SUFFIX ".plg"/' config.h
  make -s -f Makefile -f $P/print.mk print-objs | tr ' ' '\n' | sort -u > objs.txt
  make -s -f Makefile -f $P/print.mk print-plugins 2>&1 | grep "\.o" > plugins.txt
  make -s -f Makefile -f $P/print.mk print-defines > defines.txt
}
conf base "--disable-tinygl --enable-engine=$BASE_ENGINES"
conf grim "--enable-engine=$BASE_ENGINES,grim,monkey4"
cd $W
comm -13 base/objs.txt grim/objs.txt | grep -v "^test/\|^devtools/\|^backends/platform/null" > app-added.txt
grep "^grim " grim/plugins.txt | tr ' ' '\n' | grep "\.o$" > plugin-objs.txt
DEFS=$(sed -e 's/-DDATA_PATH=[^ ]*//' -e 's/-DPLUGIN_DIRECTORY=[^ ]*//' grim/defines.txt)
FLAGS="-march=rv32imafc_zicsr_zifencei -mabi=ilp32f -DHAVE_CONFIG_H $DEFS -DPOSIX -D_GNU_SOURCE -I$W/grim -I$S -I$S/engines -std=gnu++17
 -DDISABLE_FANCY_THEMES -DDISABLE_HELP_STRINGS -DDISABLE_MAME_OPL -DDISABLE_TEXT_CONSOLE -ffunction-sections -fdata-sections -fno-exceptions -w"
build() { # list, opt, out dir
  mkdir -p $3; fail=0
  while read o; do
    src=$S/${o%.o}.cpp; out=$3/$(echo $o | tr / _)
    [ -f $out ] || riscv32-esp-elf-g++ $FLAGS $2 -c $src -o $out 2>> $3/errors.log || { echo "FAILED $o"; fail=$((fail+1)); }
  done < $1
  echo "$1: $(wc -l < $1) objects, $fail failed"
}
build app-added.txt -Os obj-app
build plugin-objs.txt -O2 obj-plugin
build plugin-objs.txt -Os obj-plugin-Os
for d in obj-app obj-plugin obj-plugin-Os; do echo "== $d"; riscv32-esp-elf-size -t $d/*.o | tail -1; done
