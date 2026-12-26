#!/bin/sh
# frames3.sh: instructions a frame in the eight windows of scenes.sh, 64-bit build, 320x240 nearest,
# for the three stages of the third round. Prints framestats.py tables.
cd $(dirname $0)
O=${O:-$HOME/scout-data/grim-run/out}
SIX="GRIM_FREEMOVIE=1 GRIM_FLUSH=1 GRIM_NOCACHE=1 GRIM_ONEBM=1 GRIM_KEYPACK=1 GRIM_TEX8=1"
run() { name=$1; shift; mkdir -p $O/$name; ./scenes.sh $O/$name > $O/$name.txt
  env EXTRA="--random-seed=7" GRIM_DIV=2 GRIM_NEAREST=1 GRIM_LEAN=1 GRIM_ONELANG=1 "$@" ./run.sh $name $O/$name.txt setarch -R > /dev/null 2>&1
  echo "# $name: $*"; python3 framestats.py $O/$name.log | grep -v "^- "; }
run f_base GRIM_DCMEM=3072
run f_six GRIM_DCMEM=3072 $SIX
run f_pack GRIM_DCMEM=640 $SIX GRIM_DCPACK=1
run f_packonly GRIM_DCMEM=3072 GRIM_DCPACK=1
