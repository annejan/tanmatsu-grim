#!/bin/sh
# tour3.sh <name> [VAR=1 ...]: the third round's tour on the 32-bit build (BIN to change), with the
# round-2 cuts always on and the named switches added. Shots in out/<name>/, log out/<name>.log.
O=${O:-$HOME/scout-data/grim-run/out}
name=$1; shift
SETS=${SETS:-rf cn st dd fe lo pk ga tu le hq bk ce hh ks bw lm mo cn}
mkdir -p $O/$name
{ echo "45 mark office"; WALK=0 python3 $(dirname $0)/mkscript.py $O/$name $SETS; } > $O/$name.txt
env EXTRA="--random-seed=7" GRIM_DIV=2 GRIM_NEAREST=1 GRIM_LEAN=1 GRIM_DCMEM=${DCMEM:-3072} GRIM_ONELANG=1 "$@" \
  BIN=${BIN:-$HOME/Projects/tanmatsu-grim/build-host32/scummvm-classic} $(dirname $0)/run.sh $name $O/$name.txt setarch -R
