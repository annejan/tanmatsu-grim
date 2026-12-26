#!/bin/sh
# batch3b.sh: after batch3.sh: the subtitle-table cut on top of step 2, and a control run that
# only moves the heap (larger draw-call memory, no cut), to see which sets change with the layout.
cd $(dirname $0)
O=${O:-$HOME/scout-data/grim-run/out}
SIX="GRIM_FREEMOVIE=1 GRIM_FLUSH=1 GRIM_NOCACHE=1 GRIM_ONEBM=1 GRIM_KEYPACK=1 GRIM_TEX8=1"
export CODES="gb tc sd cr gh tp tf dm mf ts"
DCMEM=640 ./tour3.sh t_sub $SIX GRIM_DCPACK=1 GRIM_SUBTAB=1
DCMEM=640 ./jumps.sh j_sub $SIX GRIM_DCPACK=1 GRIM_SUBTAB=1 > $O/j_sub.table
DCMEM=3300 ./tour3.sh t_neutral
echo batch done
