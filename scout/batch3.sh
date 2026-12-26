#!/bin/sh
# batch3.sh: all runs of the third round on the 32-bit build, one after the other.
# Tours (tour3.sh: 19 sets by a forced set change, then the office and the casino again) and the
# game's own developer jumps (jumps.sh: 10 later points of the game, each from a fresh start).
cd $(dirname $0)
O=${O:-$HOME/scout-data/grim-run/out}
SIX="GRIM_FREEMOVIE=1 GRIM_FLUSH=1 GRIM_NOCACHE=1 GRIM_ONEBM=1 GRIM_KEYPACK=1 GRIM_TEX8=1"
export CODES="gb tc sd cr gh tp tf dm mf ts"
./tour3.sh t_base
./tour3.sh t_base2
./tour3.sh t_six $SIX
DCMEM=640 ./tour3.sh t_pack640 $SIX GRIM_DCPACK=1
DCMEM=768 ./tour3.sh t_pack768 $SIX GRIM_DCPACK=1
./jumps.sh j_base > $O/j_base.table
./jumps.sh j_six $SIX > $O/j_six.table
DCMEM=640 ./jumps.sh j_pack640 $SIX GRIM_DCPACK=1 > $O/j_pack640.table
for c in FREEMOVIE FLUSH NOCACHE ONEBM KEYPACK TEX8; do ./tour3.sh t_$c GRIM_$c=1; done
./tour3.sh t_packonly GRIM_DCPACK=1
echo batch done
